// ======================================================================
/*!
 * \brief Implementation of class Reactor
 */
// ======================================================================

#include "Reactor.h"
#include "Backtrace.h"
#include "ConfigTools.h"
#include "Convenience.h"
#include "DynamicPlugin.h"
#include "FmiApiKey.h"
#include "HostInfo.h"
#include "LoadedPackages.h"
#include "LogRange.h"
#include "LoggedRequest.h"
#include "MallocStats.h"
#include "Names.h"
#include "OTelMetricsExporter.h"
#include "OTelOptions.h"
#include "OpenApi.h"
#include "Options.h"
#include "RequestWatcher.h"
#include "SmartMetEngine.h"
#include "SmartMetPlugin.h"

// sleep?t=n queries only in debug mode
#ifndef NDEBUG
#endif

#include <boost/algorithm/string.hpp>
#include <boost/algorithm/string/case_conv.hpp>
#include <boost/bind/bind.hpp>
#include <boost/locale.hpp>
#include <boost/regex.hpp>
#include <boost/thread.hpp>
#include <boost/thread/condition_variable.hpp>
#include <boost/thread/mutex.hpp>
#include <boost/timer/timer.hpp>
#include <fmt/format.h>
#include <macgyver/AnsiEscapeCodes.h>
#include <macgyver/DateTime.h>
#include <macgyver/DebugTools.h>
#include <macgyver/Exception.h>
#include <macgyver/Join.h>
#include <macgyver/PostgreSQLConnection.h>
#include <macgyver/StringConversion.h>
#include <macgyver/ThreadName.h>
#include <macgyver/TimeFormatter.h>
#include <macgyver/TypeName.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <exception>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <libconfig.h++>
#include <locale>
#include <mutex>
#include <mysql.h>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <typeinfo>

extern "C"
{
#include <unistd.h>
}

using namespace boost::placeholders;
using namespace std::string_literals;
namespace fs = std::filesystem;

namespace
{
std::atomic_bool gInitDone{false};
std::atomic_bool gIsShuttingDown{false};
std::atomic_bool gShutdownComplete{false};

// True until the limit for simultaneous active requests has risen from its start value to the
// final value for the first time. Until then, reaching the limit does not reset the count of
// successful requests nor drop the limit: otherwise a load above the start limit would keep
// the limit from ever rising, and the server would report high load until the load eased.
// Not a Reactor member in order to keep the ABI.
std::atomic_bool gActiveRequestsRampUp{true};

boost::mutex shutdownRequestedMutex;
boost::mutex shutdownFinishedMutex;
boost::mutex initDoneMutex;
boost::condition_variable shutdownRequestedCond;
boost::condition_variable shutdownFinishedCond;
boost::condition_variable initDoneCond;

// Map long engine/plugin names to short tags so the lifecycle thread names
// (ld-p-*, ld-e-*, sd-p-*, sd-e-*) stay within the 15-character thread-name
// limit. Unknown names are returned lowercased as-is.
std::string short_tag(const std::string& name)
{
  const std::string lower = Fmi::ascii_tolower_copy(name);
  static const std::map<std::string, std::string> tags = {{"observation", "obs"},
                                                           {"authentication", "auth"},
                                                           {"autocomplete", "acomp"},
                                                           {"cross_section", "xsect"},
                                                           {"timeseries", "tseries"}};
  const auto it = tags.find(lower);
  return it != tags.end() ? it->second : lower;
}

void absolutize_path(std::string& file_name)
{
  if (!file_name.empty() && fs::exists(file_name))
  {
    fs::path path(file_name);
    if (!path.is_absolute())
    {
      path = fs::canonical(path);
      file_name = path.string();
    }
  }
}

int is_file_readable(const std::string& file_name)
{
  int handle = 0;
  // Open appears to be the only practical solution
  // Use POSIX syscalls here for most efficient solution
  if ((handle = open(file_name.c_str(), O_RDONLY | O_CLOEXEC)) >= 0)
  {
    // Open is not enough: directory might be opened but is not readable
    // On NFS: open(2) man page says reading might fail even if open succeeds
    const std::size_t nbytes = 1;
    char buf[nbytes];
    auto rdtest = read(handle, static_cast<void*>(buf), nbytes);
    close(handle);
    if (rdtest < 0)  // 0 bytes might be returned, if file has no data
      return errno;
    return 0;
  }
  return errno;
}

}  // namespace

namespace SmartMet
{
namespace Spine
{
std::atomic<Reactor*> Reactor::instance{nullptr};

// ----------------------------------------------------------------------
/*!
 * \brief Destructor
 */
// ----------------------------------------------------------------------

Reactor::~Reactor()
{
  try
  {
    shutdown();
    if (shutdownWatchThread.joinable())
    {
      shutdownWatchThread.join();
    }
    maybeRemoveTerminateHandler();
  }
  catch (...)
  {
    std::cout << Fmi::Exception::Trace(BCP,
                                       "Exception caught in SmartMet::Spine::Reactor destructor");
  }

  // Debug output
  std::cout << "SmartMet Server stopping..." << std::endl;
}

// ----------------------------------------------------------------------
/*!
 * \brief Construct from given options
 */
// ----------------------------------------------------------------------

Reactor::Reactor(const Options& options)
    : ContentHandlerMap(options),
      itsOptions(options),
      itsInitTasks(new Fmi::AsyncTaskGroup),
      itsRequestWatcher(std::make_unique<RequestWatcher>())
{
  if (instance.exchange(this))
  {
    std::cerr << "ERROR: Only one instance of SmartMet::Spine::Reactor is allowed";
    abort();
  }

  try
  {
    // Startup message
    if (!itsOptions.quiet)
    {
      std::cout << ANSI_ITALIC_ON << "+ SmartMet Server "
                << "(compiled on " __DATE__ " " __TIME__ ", PID=" << getpid() << ")" << std::endl
                << "  Copyright (c) Finnish Meteorological Institute" << ANSI_ITALIC_OFF
                << std::endl
                << std::endl;
    }

    shutdownTimeoutSec = 60;
    options.itsConfig.lookupValue("shutdownTimeout", shutdownTimeoutSec);

    if (itsOptions.verbose)
      itsOptions.report();

    installTerminateHandler();

    // Initial limit for simultaneous active requests
    itsActiveRequestsLimit = itsOptions.throttle.start_limit;
    gActiveRequestsRampUp = (itsOptions.throttle.start_limit < itsOptions.throttle.limit);

    // Configure client-IP reverse-DNS resolution before any request handling
    // starts, so that slow/missing PTR records can never block a request thread.
    {
      HostInfo::Options hostinfo_options;
      hostinfo_options.enabled = itsOptions.resolveClientHostName;
      hostinfo_options.cache_size = itsOptions.clientHostNameCacheSize;
      hostinfo_options.positive_ttl_s = itsOptions.clientHostNamePositiveTtl;
      hostinfo_options.negative_ttl_s = itsOptions.clientHostNameNegativeTtl;
      hostinfo_options.threads = itsOptions.clientHostNameThreads;
      hostinfo_options.max_queue_size = itsOptions.clientHostNameMaxQueueSize;
      HostInfo::configure(hostinfo_options);
    }

    // This has to be done before threading starts
    mysql_library_init(0, nullptr, nullptr);

    // Initialize the locale before engines are loaded

    boost::locale::generator gen;
    std::locale::global(gen(itsOptions.locale));
    std::cout.imbue(std::locale());

    itsInitTasks->stop_on_error(true);

    itsInitTasks->on_task_error(
        [this](const std::string& name)
        {
          if (!initFailed.exchange(true))
          {
            auto exception =
                Fmi::Exception::Trace(BCP, "Operation failed").addParameter("Name", name);

            if (!exception.stackTraceDisabled())
              std::cerr << exception.getStackTrace();
            else if (!exception.loggingDisabled())
              std::cerr << SmartMet::Spine::log_time_str() + " Error: " + exception.what()
                        << std::endl;

            requestShutdown();
          }
        });

    shutdownWatchThread = std::thread(
        [this]() -> void
        {
          Fmi::set_thread_name("sd-watch");
          try
          {
            waitForShutdownStart();
            shutdown_impl();
            notifyShutdownComplete();
          }
          catch (...)
          {
            std::cout << Fmi::Exception::Trace(BCP, "Exception in Reactor shutdown thread")
                      << std::endl;
          }
        });

    addAdminTableRequestHandler(
        NoTarget{},
        "lastrequests",
        AdminRequestAccess::Private,
        std::bind(&Reactor::requestLastRequests, this, std::placeholders::_2),
        "Get last requests");

    addAdminTableRequestHandler(
        NoTarget{},
        "activerequests",
        AdminRequestAccess::Private,
        std::bind(&Reactor::requestActiveRequests, this, std::placeholders::_2),
        "Get active request info");

    addAdminTableRequestHandler(NoTarget{},
                                "cachestats",
                                AdminRequestAccess::Private,
                                std::bind(&Reactor::requestCacheStats, this, std::placeholders::_2),
                                "Request cache stats");

    addAdminTableRequestHandler(
        NoTarget{},
        "servicestats",
        AdminRequestAccess::Private,
        std::bind(&Reactor::requestServiceStats, this, std::placeholders::_2),
        "Request service stats");

    addAdminTableRequestHandler(
        NoTarget{},
        "engineinfo",
        AdminRequestAccess::Private,
        std::bind(&Reactor::requestEngineInfo, this, std::placeholders::_2),
        "Request engine info");

    addAdminTableRequestHandler(
        NoTarget{},
        "plugininfo",
        AdminRequestAccess::Private,
        std::bind(&Reactor::requestPluginInfo, this, std::placeholders::_2),
        "Request plugin info");

    addAdminTableRequestHandler(
        NoTarget{},
        "packages",
        AdminRequestAccess::Private,
        [](Reactor& /* theReactor */, const HTTP::Request& theRequest)
        { return LoadedPackages::requestPackages(theRequest); },
        "Versions of the loaded packages (all=1 lists all libraries)");

    addAdminTableRequestHandler(
        NoTarget{},
        "changelog",
        AdminRequestAccess::Private,
        [](Reactor& /* theReactor */, const HTTP::Request& theRequest)
        { return LoadedPackages::requestChangelog(theRequest); },
        "Recent changelog entries of the loaded packages (days=N, default 30)");

    addAdminCustomRequestHandler(
        NoTarget{},
        "waitforready",
        AdminRequestAccess::Private,
        std::bind(&Reactor::waitForReady, this, std::placeholders::_2, std::placeholders::_3),
        "Wait until initialization is done (parameters timeout in seconds, default 60)");

    addAdminStringRequestHandler(
        NoTarget{},
        "mallocstats",
        AdminRequestAccess::Private,
        std::bind(&Reactor::requestMallocStats, this, std::placeholders::_2),
        "Allocator stats (jemalloc / mimalloc). Optional `opts` query "
        "parameter is passed verbatim to jemalloc's malloc_stats_print "
        "(default \"J\" = JSON output)");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}


void Reactor::init()
{
  try
  {
    // Load engines - all or just the requested ones

    const auto& config = itsOptions.itsConfig;

    if (!config.exists("engines"))
    {
      std::cerr << "Warning: engines setting missing from the server configuration file - are you "
                   "sure you do not need any?"
                << std::endl;
    }
    else
    {
      auto libs = findLibraries("engine");
      itsEngineCount = libs.size();

      for (const auto& lib_item : libs)
        loadEngine(lib_item.first, lib_item.second, itsOptions.verbose);
    }

    // Load plugins

    if (!config.exists("plugins"))
    {
      throw Fmi::Exception(BCP, "plugins setting missing from the server configuration file");
    }

    auto libs = findLibraries("plugin");

    itsPluginCount = libs.size();

    // Then load them in parallel, keeping track of how many have been loaded
    for (const auto& lib_item : libs)
      loadPlugin(lib_item.first, lib_item.second, itsOptions.verbose);

    try
    {
      itsInitTasks->wait();
    }
    catch (...)
    {
      std::cout << ANSI_FG_RED << "* SmartMet::Spine::Reactor: initialization failed\n"
                << ANSI_FG_DEFAULT;
      throw Fmi::Exception(BCP, "At least one of initialization tasks failed");
    }
    addRobotsHandler();
    addApiCatalogHandler();

    // Set ContentEngine default logging. Do this after plugins are loaded so handlers are
    // recognized

    setLogging(itsOptions.defaultlogging);

    // Start OTel cache-statistics metrics export if configured
    if (itsOptions.otel.enabled && itsOptions.otel.metrics_interval_s > 0)
    {
      itsOTelMetrics = std::make_unique<OTelMetricsExporter>(
          itsOptions.otel,
          [this]() { return getCacheStats(); });
      itsOTelMetrics->start();
    }

    itsInitializing = false;

    initDone();
  }
  catch (...)
  {
    reportFailure("SmartMet::Spine::Reactor initialization failed");
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Serve the file named by the robots_txt setting as /robots.txt
 *
 * Nothing is served without the setting. The file is read at startup.
 */
// ----------------------------------------------------------------------

void Reactor::addRobotsHandler()
{
  try
  {
    const auto& config = itsOptions.itsConfig;
    if (!config.exists("robots_txt"))
      return;

    const std::string file = config.lookup("robots_txt");
    std::ifstream in(file);
    if (!in)
      throw Fmi::Exception(BCP, "Failed to read the robots_txt file").addParameter("File", file);
    const std::string content{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};

    const std::string uri = "/robots.txt";
    if (hasHandlerView(uri))
      throw Fmi::Exception(BCP, "robots_txt is set but a plugin already serves " + uri);

    addContentHandler(nullptr,
                             HandlerOptions(uri).Private(true),
                             [content](Reactor& /* theReactor */,
                                       const HTTP::Request& /* theRequest */,
                                       HTTP::Response& theResponse)
                             {
                               theResponse.setStatus(HTTP::Status::ok);
                               theResponse.setHeader("Content-Type", "text/plain; charset=UTF-8");
                               theResponse.setHeader("Cache-Control", "public, max-age=86400");
                               theResponse.setContent(content);
                             });
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to set up /robots.txt");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Serve the API catalog of the APIs of the plugins
 *
 * Nothing is served if no plugin added an API to the catalog, or if a plugin
 * (the frontend) serves the catalog itself.
 */
// ----------------------------------------------------------------------

void Reactor::addApiCatalogHandler()
{
  try
  {
    auto settings = OpenAPI::CatalogSettings::parse(itsOptions.itsConfig);
    if (!settings.openapi.enabled || OpenAPI::localCatalogEntries().empty())
      return;

    if (hasHandlerView("/api") || hasHandlerView("/.well-known/api-catalog"))
      return;

    auto catalog = std::make_shared<OpenAPI::Catalog>(std::move(settings));
    auto handler = [catalog](Reactor& /* theReactor */,
                             const HTTP::Request& theRequest,
                             HTTP::Response& theResponse)
    {
      if (!catalog->handle(theRequest, theResponse, OpenAPI::localCatalogEntries()))
      {
        theResponse.setStatus(HTTP::Status::not_found);
        theResponse.setHeader("Content-Type", "text/plain; charset=UTF-8");
        theResponse.setContent("Not found\n");
      }
    };

    // Public, so that the backends tell the frontend they have a catalog
    addContentHandler(nullptr, HandlerOptions("/api"), handler);
    addContentHandler(nullptr, HandlerOptions("/.well-known/api-catalog"), handler);
    if (catalog->settings().openapi.ui)
      addContentHandler(nullptr, HandlerOptions("/api/docs").IsPrefix(true), handler);
    // Private: not announced to the frontends, which serve their own explorer, and the
    // catalog lets only the clients of explorer_ip_filters use it
    if (catalog->settings().explorer)
      addContentHandler(
          nullptr, HandlerOptions("/api/explorer").Private(true).IsPrefix(true), handler);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to set up the API catalog");
  }
}

void Reactor::initDone()
{
  std::cout << SmartMet::Spine::log_time_str() << ' '
            << ANSI_FG_GREEN << "* SmartMet::Spine::Reactor: initialization done\n"
            << ANSI_FG_DEFAULT
            << std::flush;
  gInitDone = true;
  boost::lock_guard<boost::mutex> lock(initDoneMutex);
  initDoneCond.notify_all();
}

// ----------------------------------------------------------------------
/*!
 * \brief Find enabled libraries or plugins from the configuration
 */
// ----------------------------------------------------------------------

std::vector<std::pair<std::string, std::string> > Reactor::findLibraries(
    const std::string& theName) const
{
  const auto& name = theName;
  const auto names = theName + "s";

  const auto moduledir = itsOptions.directory + "/" + names;

  const auto& config = itsOptions.itsConfig;
  const auto& modules = config.lookup(names);

  if (!modules.isGroup())
    throw Fmi::Exception(BCP, names + "-setting must be a group of settings");

  // Collect all enabled modules

  std::vector<std::pair<std::string, std::string> > libs;

  for (int i = 0; i < modules.getLength(); i++)
  {
    auto& settings = modules[i];

    if (!settings.isGroup())
      throw Fmi::Exception(BCP, name + " settings must be groups");

    if (settings.getName() == nullptr)
      throw Fmi::Exception(BCP, name + " settings must have names");

    std::string module_name = settings.getName();
    std::string libfile = moduledir + "/" + module_name + ".so";
    lookupPathSetting(config, libfile, names + "." + module_name + ".libfile");

    bool disabled = false;
    lookupHostSetting(itsOptions.itsConfig, disabled, names + "." + module_name + ".disabled");

    if (!disabled)
      libs.emplace_back(module_name, libfile);
    else if (itsOptions.verbose)
    {
      std::cout << Spine::log_time_str() << ANSI_FG_YELLOW << "\t  + [Ignoring " << name << " '"
                << module_name << "' since disabled flag is true]" << ANSI_FG_DEFAULT << std::endl;
    }
  }
  return libs;
}

// ----------------------------------------------------------------------
/*!
 * \brief Required API version
 */
// ----------------------------------------------------------------------

int Reactor::getRequiredAPIVersion() const
{
  return APIVersion;
}

// ----------------------------------------------------------------------
/*!
 * \brief Getting lazy linking mode
 */
// ----------------------------------------------------------------------

bool Reactor::lazyLinking() const
{
  return itsOptions.lazylinking;
}

// ----------------------------------------------------------------------
/*!
 * \brief Return true if the load is high
 */
// ----------------------------------------------------------------------

bool Reactor::isLoadHigh() const
{
  return itsHighLoadFlag;
}

// ----------------------------------------------------------------------
/*!
 * \brief Get a copy of active requests
 */
// ----------------------------------------------------------------------

ActiveRequests::Requests Reactor::getActiveRequests() const
{
  return itsActiveRequests.requests();
}

std::optional<ActiveRequests::Requests> Reactor::tryGetActiveRequests() const
{
  return itsActiveRequests.tryRequests();
}

// ----------------------------------------------------------------------
/*!
 * \brief Add a new active request
 */
// ----------------------------------------------------------------------

std::size_t Reactor::insertActiveRequest(const HTTP::Request& theRequest)
{
  auto key = itsActiveRequests.insert(theRequest);

  // Forward the client IP (and the X-Forwarded-For origin, if any) to the
  // background reverse-DNS resolver. This is a non-blocking enqueue: the host
  // names are resolved off the request thread and read from the cache later by
  // admin output / diagnostics (see Spine::HostInfo).
  HostInfo::prefetch(theRequest.getClientIP());
  if (auto originIP = theRequest.getHeader("X-Forwarded-For"))
  {
    const auto loc = originIP->find(',');
    HostInfo::prefetch(loc == std::string::npos ? *originIP : originIP->substr(0, loc));
  }

  // Check if we should report high load

  auto n = itsActiveRequests.size();

  if (n < itsActiveRequestsLimit)
  {
    itsHighLoadFlag = false;
    return key;
  }

  // Load is now high

  itsHighLoadFlag = true;

  if (itsOptions.verbose)
    std::cerr << Spine::log_time_str() << " " << itsActiveRequests.size()
              << " active requests, limit is " << itsActiveRequestsLimit << "/"
              << itsOptions.throttle.limit << '\n';

  // While the limit is still rising after the start, successful requests keep raising it
  if (gActiveRequestsRampUp)
    return key;

  itsActiveRequestsCounter = 0;  // no new finished active requests yet

  // Reduce the limit back down unless already smaller due to being just started
  if (itsActiveRequestsLimit > itsOptions.throttle.restart_limit)
  {
    itsActiveRequestsLimit = itsOptions.throttle.restart_limit;
    if (itsOptions.verbose)
      std::cerr << Spine::log_time_str() << " dropping active requests limit to "
                << itsOptions.throttle.restart_limit << "/" << itsOptions.throttle.limit
                << '\n';
  }

  return key;
}

// ----------------------------------------------------------------------
/*!
 * \brief Print the active requests to stderr when requests are rejected due to high load
 *
 * The requests being handled are the ones keeping the server busy, hence their URLs and
 * durations tell why requests are being rejected. Rejections come in bursts, hence the
 * report is printed at most once per activerequests.high_load_report_interval seconds. Only one of
 * simultaneous callers prints, the others return at the cost of one atomic load.
 *
 * Returns true if the report was printed.
 */
// ----------------------------------------------------------------------

bool Reactor::reportActiveRequests(const std::string& theReason) const
{
  const auto interval = itsOptions.throttle.high_load_report_interval;
  if (interval == 0)
    return false;

  // Zero means no report has been printed, hence a zero clock reading is avoided
  const auto now_ns =
      std::max<std::int64_t>(1,
                             std::chrono::duration_cast<std::chrono::nanoseconds>(
                                 std::chrono::steady_clock::now().time_since_epoch())
                                 .count());

  auto last_ns = itsActiveRequestsReportTime.load();
  if (last_ns != 0 && now_ns - last_ns < std::int64_t{interval} * 1000000000)
    return false;
  if (!itsActiveRequestsReportTime.compare_exchange_strong(last_ns, now_ns))
    return false;  // another thread is printing

  try
  {
    const auto requests = getActiveRequests();
    const auto now = Fmi::MicrosecClock::universal_time();

    // Build the report first so that it is written at once and not mixed with other output.
    // The requests are in starting order, hence the longest running ones are listed first.
    std::string report = fmt::format("{} {}, {} active requests (limit {}/{})\n",
                                     Spine::log_time_str(),
                                     theReason,
                                     requests.size(),
                                     itsActiveRequestsLimit.load(),
                                     itsOptions.throttle.limit);
    for (const auto& id_info : requests)
    {
      const auto& info = id_info.second;
      report += fmt::format("  {:10.3f} s  {}  {}\n",
                            (now - info.time).total_milliseconds() / 1000.0,
                            info.request.getClientIP(),
                            info.request.getURI());
    }
    std::cerr << report << std::flush;
    return true;
  }
  catch (...)
  {
    // Failing to print diagnostics must not disturb rejecting the request
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Remove an old active request
 */
// ----------------------------------------------------------------------

void Reactor::removeActiveRequest(std::size_t theKey, HTTP::Status theStatusCode)
{
  itsActiveRequests.remove(theKey);

  if (itsActiveRequests.size() < itsActiveRequestsLimit)
    itsHighLoadFlag = false;

  // Update current limit for simultaneous requests only if the request was a success
  //
  // We also ignore the 204 No content response, which the backend uses to indicate
  // the etagged result is still valid, since generating no content successfully
  // does not mean the server is not having load problems for example due to i/o issues.

  if (theStatusCode != HTTP::ok)
    return;

  if (++itsActiveRequestsCounter % itsOptions.throttle.increase_rate == 0)
  {
    if (itsActiveRequestsLimit < itsOptions.throttle.limit)
    {
      auto new_limit = ++itsActiveRequestsLimit;

      if (new_limit >= itsOptions.throttle.limit)
        gActiveRequestsRampUp = false;

      if (itsOptions.verbose)
        std::cerr << Spine::log_time_str() << " increased active requests limit to " << new_limit
                  << "/" << itsOptions.throttle.limit << '\n';
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The watcher interrupting the threads handling cancelled requests
 */
// ----------------------------------------------------------------------

RequestWatcher& Reactor::getRequestWatcher()
{
  return *itsRequestWatcher;
}

// ----------------------------------------------------------------------
/*!
 * \brief Start a new active request to a backend
 */
// ----------------------------------------------------------------------

void Reactor::startBackendRequest(const std::string& theHost, int thePort)
{
  itsActiveBackends.start(theHost, thePort);
}

// ----------------------------------------------------------------------
/*!
 * \brief Stop a request to a backend
 */
// ----------------------------------------------------------------------

void Reactor::stopBackendRequest(const std::string& theHost, int thePort)
{
  itsActiveBackends.stop(theHost, thePort);
}

// ----------------------------------------------------------------------
/*!
 * \brief Reset request count to a backend
 */
// ----------------------------------------------------------------------

void Reactor::resetBackendRequest(const std::string& theHost, int thePort)
{
  itsActiveBackends.reset(theHost, thePort);
}

// ----------------------------------------------------------------------
/*!
 * \brief Remove request counter to a backend
 */
// ----------------------------------------------------------------------

void Reactor::removeBackendRequests(const std::string& theHost, int thePort)
{
  itsActiveBackends.remove(theHost, thePort);
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the counts for active backend requests
 */
// ----------------------------------------------------------------------

ActiveBackends::Status Reactor::getBackendRequestStatus() const
{
  return itsActiveBackends.status();
}

// ----------------------------------------------------------------------
/*!
 * \brief Copies of the plugin and engine lists
 *
 * The server starts to serve requests while the plugins and engines are still being loaded,
 * and may be finishing some while they are shut down. The lists are hence modified only
 * with itsInitMutex locked, and readers work on copies taken with it locked.
 */
// ----------------------------------------------------------------------

Reactor::PluginList Reactor::getPlugins() const
{
  boost::unique_lock<boost::mutex> lock(itsInitMutex);
  return itsPlugins;
}

Reactor::SingletonList Reactor::getSingletons() const
{
  boost::unique_lock<boost::mutex> lock(itsInitMutex);
  return itsSingletons;
}

// ----------------------------------------------------------------------
/*!
 * \brief List the names of the loaded plugins
 */
// ----------------------------------------------------------------------

void Reactor::listPlugins() const
{
  try
  {
    // List all plugins

    std::cout << std::endl << "List of plugins:" << std::endl;

    const auto plugins = getPlugins();

    for (const auto& plugin : plugins)
    {
      std::cout << "  " << plugin->filename() << '\t' << plugin->pluginname() << '\t'
                << plugin->apiversion() << '\n';
    }

    // Number of plugins
    std::cout << plugins.size() << " plugin(s) loaded in memory." << '\n' << '\n'
              << std::flush;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Load a new plugin
 */
// ----------------------------------------------------------------------

bool Reactor::loadPlugin(const std::string& sectionName,
                         const std::string& theFilename,
                         bool /* verbose */)
{
  try
  {
    std::string pluginname = Names::plugin_name(sectionName);

    std::string configfile;
    lookupConfigSetting(itsOptions.itsConfig, configfile, "plugins." + sectionName);

    if (!configfile.empty())
    {
      absolutize_path(configfile);

      if (is_file_readable(configfile) != 0)
        throw Fmi::Exception(BCP,
                             "plugin " + pluginname + " config " + configfile + " is unreadable: " +
                                 std::strerror(errno));  // NOLINT not thread safe
    }

    // Find the ip filters
    std::vector<std::string> filterTokens;
    lookupHostStringSettings(
        itsOptions.itsConfig, filterTokens, "plugins." + sectionName + ".ip_filters");

    if (not filterTokens.empty())
      addIPFilters(pluginname, filterTokens);

    std::shared_ptr<DynamicPlugin> plugin(new DynamicPlugin(theFilename, configfile, *this));

    if (plugin != nullptr)
    {
      // Start to initialize the plugin

      itsInitTasks->add("ld-p-" + short_tag(pluginname),
                        [this, plugin, pluginname]()
                        { initializePlugin(plugin.get(), pluginname); });

      // Requests are served while the plugins are still being loaded
      boost::unique_lock<boost::mutex> lock(itsInitMutex);
      itsPlugins.push_back(plugin);
      return true;
    }

    return false;  // Should we throw??
  }
  catch (...)
  {
    reportFailure("Failed to load or init plugin");
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Method to create a new instance of loaded class
 */
// ----------------------------------------------------------------------

std::shared_ptr<SmartMetEngine>
Reactor::newInstance(const std::string& theClassName, void* user_data)
{
  try
  {
    // Search for the class creator

    auto it = itsEngines.find(theClassName);
    if (it == itsEngines.end())
    {
      std::cerr << ANSI_FG_RED << "Unable to create a new instance of engine class '"
                << theClassName << "'" << std::endl
                << "No such class was found loaded in the EngineHood" << ANSI_FG_DEFAULT
                << '\n';
      return nullptr;
    }

    // config names are all lower case
    std::string name = Fmi::ascii_tolower_copy(theClassName);
    auto it2 = itsEngineConfigs.find(name);
    if (it2 == itsEngineConfigs.end())
    {
      throw Fmi::Exception(BCP,
                           "[INTERNAL error] : itsEngineConfigs does not contain"
                           " entry for engine")
          .addParameter("theClassName", theClassName)
          .addParameter("name", name);
    }
    std::string configfile = it2->second;

    // Construct the new engine instance
    void* engineInstance = it->second(configfile.c_str(), user_data);
    std::shared_ptr<SmartMetEngine> theEngine(reinterpret_cast<SmartMetEngine*>(engineInstance));
    if (!theEngine)
    {
      std::cerr << ANSI_FG_RED << "Unable to create a new instance of engine class '"
                << theClassName << "'" << std::endl
                << "The class creator returned a null pointer or reinterpret_cast failed" << ANSI_FG_DEFAULT
                << '\n';
      return nullptr;
    }

    // Fire the initialization thread
    itsInitTasks->add("ld-e-" + short_tag(theClassName),
                      [this, theEngine, theClassName]()
                      { initializeEngine(theEngine.get(), theClassName); });

    return theEngine;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("Class", theClassName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Method to create a new instance of loaded class
 */
// ----------------------------------------------------------------------

std::shared_ptr<SmartMetEngine>
Reactor::getSingleton(const std::string& theClassName, void* user_data)
{
  try
  {
    if (isShuttingDown())
    {
      // Notice that this exception most likely terminates a plugin's initialization
      // phase when the plugin requests an engine. This exception is usually
      // caught in the plugin's initPlugin() method.

      throw Fmi::Exception(BCP, "Shutdown active!").disableStackTrace();
    }

    const auto get_engine_ptr = [this, &theClassName, user_data]() -> std::shared_ptr<SmartMetEngine>
    {
      (void)user_data;  // suppress unused warning
      boost::unique_lock<boost::mutex> lock(itsInitMutex);
      auto it = itsSingletons.find(theClassName);
      if (it != itsSingletons.end())
        return it->second;
      return nullptr;
    };

    // Search for the singleton in
    auto engine = get_engine_ptr();

    if (!engine)
    {
      // Log error and return with zero
      std::cout << ANSI_FG_RED << "No engine '" << theClassName << "' was found loaded in memory."
                << ANSI_FG_DEFAULT << std::endl;

      return nullptr;
    }

    // Engines must be wait() - ed before use, do it here so plugins don't have worry about it

    engine->wait();

    // Shutdown check after wait: if shutdown started while waiting, return nullptr
    return isShuttingDown() ? nullptr : engine;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("ClassName", theClassName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Dynamic Engine loader
 */
// ----------------------------------------------------------------------

bool Reactor::loadEngine(const std::string& sectionName,
                         const std::string& theFilename,
                         bool /* verbose */)
{
  try
  {
    // Open the dynamic library specified by private data
    // member module_filename

    std::string enginename = Names::engine_name(theFilename);

    std::string configfile;
    lookupConfigSetting(itsOptions.itsConfig, configfile, "engines." + sectionName);

    if (!configfile.empty())
    {
      absolutize_path(configfile);
      if (is_file_readable(configfile) != 0)
        throw Fmi::Exception(BCP,
                             "engine " + enginename + " config " + configfile + " is unreadable: " +
                                 std::strerror(errno));  // NOLINT not thread safe
    }

    itsEngineConfigs.insert(ConfigList::value_type(sectionName, configfile));

    void* itsHandle = dlopen(theFilename.c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (itsHandle == nullptr)
    {
      // Error occurred while opening the dynamic library
      const char* err_msg_c = dlerror();  // NOLINT
      const std::string err_msg = err_msg_c ? err_msg_c : "";
      static const boost::regex r_sym(R"(undefined\ symbol:\ (_Z[^\s]*))");
      Fmi::Exception error(
          BCP,
          "Unable to load dynamic engine class library: " + err_msg);  // NOLINT not thread safe
      error.addParameter("Library", theFilename);
      boost::match_results<std::string::const_iterator> what;
      if (boost::regex_search(err_msg, what, r_sym, boost::match_default))
      {
        const std::string mangled_sym_name(what[1].first, what[1].second);
        const std::string demangled_sym_name = boost::core::demangle(mangled_sym_name.c_str());
        if (demangled_sym_name != mangled_sym_name)
        {
          error.addParameter("Demangled symbol name", demangled_sym_name);
        }
      }
      throw error;
    }

    // Load the symbols (pointers to functions in dynamic library)

    auto itsNamePointer = reinterpret_cast<EngineNamePointer>(dlsym(itsHandle, "engine_name"));

    auto itsCreatorPointer =
        reinterpret_cast<EngineInstanceCreator>(dlsym(itsHandle, "engine_class_creator"));

    // Check that pointers to function were loaded successfully
    if (itsNamePointer == nullptr || itsCreatorPointer == nullptr)
    {
      throw Fmi::Exception(BCP,
                           "Cannot resolve dynamic library symbols: " +
                               std::string(dlerror()));  // NOLINT not thread safe
    }

    // Create a permanent string out of engines human readable name

    if (!itsEngines.insert(EngineList::value_type((*itsNamePointer)(), itsCreatorPointer)).second)
      return false;

    // Begin constructing the engine
    std::shared_ptr<SmartMetEngine> engine = newInstance(itsNamePointer(), nullptr);

    // Check whether the preliminary creation succeeded
    if (!engine)
    {
      // Log error and return with zero
      std::cout << ANSI_FG_RED << "No engine '" << itsNamePointer()
                << "' was found loaded in memory." << ANSI_FG_DEFAULT << std::endl;

      return false;
    }

    boost::unique_lock<boost::mutex> lock(itsInitMutex);
    itsSingletons.insert(SingletonList::value_type(itsNamePointer(), engine));

    return true;
  }
  catch (...)
  {
    auto error = Fmi::Exception::Trace(BCP, "Operation failed!");
    error.addParameter("Section", sectionName);
    error.addParameter("Engine", theFilename);
    std::ostringstream msg;
    msg << "*** Failed to load or init engine:\n";
    msg << error;
    reportFailure(msg.str());
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize an engine
 */
// ----------------------------------------------------------------------

void Reactor::initializeEngine(SmartMetEngine* theEngine, const std::string& theName)
{
  itsInitTasks->add(
      "ld-e-" + short_tag(theName),
      [this, theEngine, theName]()
      {
        try
        {
          boost::timer::cpu_timer timer;
          theEngine->construct(theName, this);
          timer.stop();

          auto now_initialized = itsInitializedEngineCount.fetch_add(1) + 1;

          std::string report =
              (std::string(ANSI_FG_GREEN) + "Engine [" + theName +
               "] initialized in %t sec CPU, %w sec real (" + std::to_string(now_initialized) +
               "/" + std::to_string(itsEngineCount) + ")" + ANSI_FG_DEFAULT);

          std::cout << Spine::log_time_str() << " " << timer.format(2, report) << std::endl;

          if (now_initialized == itsEngineCount)
            std::cout << log_time_str()
                      << std::string(ANSI_FG_GREEN) + std::string(" *** All ") +
                             std::to_string(itsEngineCount) + " engines initialized" +
                             ANSI_FG_DEFAULT
                      << std::endl;
        }
        catch (...)
        {
          auto ex = Fmi::Exception::Trace(BCP, "Engine initialization failed!");
          ex.addParameter("Engine", theName);
          if (!isShuttingDown())
          {
            Fmi::Exception::ForceStackTrace force_stack_trace;
            std::cerr << ex.getStackTrace() << std::flush;
          }
          throw ex;
        }
      });
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize a plugin
 */
// ----------------------------------------------------------------------

void Reactor::initializePlugin(DynamicPlugin* thePlugin, const std::string& theName)
{
  try
  {
    boost::timer::cpu_timer timer;
    thePlugin->initializePlugin();
    timer.stop();

    auto now_initialized = itsInitializedPluginCount.fetch_add(1) + 1;

    std::string report =
        (std::string(ANSI_FG_GREEN) + "Plugin [" + theName +
         "] initialized in %t sec CPU, %w sec real (" + std::to_string(now_initialized) + "/" +
         std::to_string(itsPluginCount) + ")" + ANSI_FG_DEFAULT);

    std::cout << Spine::log_time_str() << " " << timer.format(2, report) << '\n';

    if (now_initialized == itsPluginCount)
      std::cout << log_time_str()
                << std::string(ANSI_FG_GREEN) + std::string(" *** All ") +
                       std::to_string(itsPluginCount) + " plugins initialized" + ANSI_FG_DEFAULT
                << '\n';
    std::cout << std::flush;
  }
  catch (...)
  {
    auto ex = Fmi::Exception::Trace(BCP, "Plugin initialization failed!");
    ex.addParameter("Plugin", theName);
    throw ex;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief List the names of the loaded engines
 */
// ----------------------------------------------------------------------

void Reactor::listEngines() const
{
  try
  {
    std::cout << std::endl << "List of engines:" << std::endl;

    for (const auto& engine : itsEngines)
    {
      std::cout << "  " << engine.first << '\n';
    }

    // Number of engines
    std::cout << itsEngines.size() << " engines(s) loaded in memory." << '\n' << '\n' << std::flush;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool Reactor::addClientConnectionStartedHook(const std::string& hookName,
                                             const ClientConnectionStartedHook& theHook)
{
  try
  {
    WriteLock lock(itsHookMutex);
    return itsClientConnectionStartedHooks.insert(std::make_pair(hookName, theHook)).second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool Reactor::addBackendConnectionFinishedHook(const std::string& hookName,
                                               const BackendConnectionFinishedHook& theHook)
{
  try
  {
    WriteLock lock(itsHookMutex);
    return itsBackendConnectionFinishedHooks.insert(std::make_pair(hookName, theHook)).second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool Reactor::addClientConnectionFinishedHook(const std::string& hookName,
                                              const ClientConnectionFinishedHook& theHook)
{
  try
  {
    WriteLock lock(itsHookMutex);
    return itsClientConnectionFinishedHooks.insert(std::make_pair(hookName, theHook)).second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Reactor::callClientConnectionStartedHooks(const std::string& theClientIP)
{
  try
  {
    ReadLock lock(itsHookMutex);

    for (auto& pair : itsClientConnectionStartedHooks)
    {
      pair.second(theClientIP);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Reactor::callBackendConnectionFinishedHooks(
    const std::string& theHostName,
    int thePort,
    Spine::HTTP::ContentStreamer::StreamerStatus theStatus)
{
  try
  {
    ReadLock lock(itsHookMutex);

    for (auto& pair : itsBackendConnectionFinishedHooks)
    {
      pair.second(theHostName, thePort, theStatus);
    }
  }
  catch (...)
  {
    // This is called by the Connection destructor, hence we must not throw
    Fmi::Exception ex(BCP, "Connections destructing, not calling hooks anymore", nullptr);
    ex.printError();
    // Fall through to the destructor
  }
}

void Reactor::callClientConnectionFinishedHooks(const std::string& theClientIP,
                                                const boost::system::error_code& theError)
{
  try
  {
    ReadLock lock(itsHookMutex);
    for (auto& pair : itsClientConnectionFinishedHooks)
    {
      pair.second(theClientIP, theError);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::shared_ptr<SmartMetEngine>
Reactor::getEnginePtr(const std::string& theClassName, void* user_data)
{
  if (isShuttingDown())
  {
    throw Fmi::Exception::Trace(
        BCP, "Shutdown in progress - engine " + theClassName + " is not available")
        .disableStackTrace();
  }

  std::shared_ptr<SmartMetEngine> ptr = getSingleton(theClassName, user_data);
  if (ptr)
    return ptr;

  Fmi::Exception error(BCP, "No " + theClassName + " engine available");
  error.addParameter("Available (case sensitive)", Fmi::join(
    getSingletons(), [](const auto& pair) { return pair.first; }, ", "));
  throw error;
}

bool Reactor::isShuttingDown()
{
  return gIsShuttingDown;
}

bool Reactor::isInitializing() const
{
  return itsInitializing;
}

void Reactor::shutdown()
{
  requestShutdown();
  waitForShutdownComplete();
}

void Reactor::shutdown_impl()
{
  try
  {
    // We are no more interested about init task errors when shutdown has been requested
    itsInitTasks->stop_on_error(false);

    itsInitTasks->stop();
    // All init task should also be ended before we begin to destroy objects
    itsInitTasks->wait();

    // Stop the background reverse-DNS resolver threads. Done here, after init
    // tasks have finished but before plugins/engines are torn down: a worker
    // parked in a non-interruptible getnameinfo() may delay the join by up to a
    // DNS timeout, and this overlaps with nothing critical. getHostName() and
    // prefetch() are safe to call after this (they no-op / read the cache),
    // which matters because plugins may still log during their own shutdown.
    HostInfo::shutdown();

    // Stop exporting the cache statistics. The exporter thread asks for them from the plugins
    // and engines, which are about to be deleted.
    itsOTelMetrics.reset();

    //---------------------------------------------------------------------------------------------
    // Perform preliminary cleanup of base class ContentHandlerMap to avoid some objects
    // staying around after plugins and engines have been deleted.
    //
    // At first clean all generic (not associated by some plugin or engine) admin request handlers
    //
    // Also reset the no-match handler to avoid calls to deleted objects later on (it is most likely
    // associated with some plugin, but it is not known here. As result it must be reset before any
    // plugin is deleted.
    //---------------------------------------------------------------------------------------------
    setNoMatchHandler(ContentHandler());
    removeContentHandlers(NoTarget{});

    //---------------------------------------------------------------------------------------------
    // Now we can safely shutdown and delete all plugins.
    // Perform plugin shutdown in parallel.
    //---------------------------------------------------------------------------------------------
    shutdown_plugins();

    //---------------------------------------------------------------------------------------------
    // Now we can safely shutdown and delete all engines.
    // Perform engine shutdown in parallel, but postpone specific engine deletions to later phase
    // if shared_ptr reference count is more than one.
    //---------------------------------------------------------------------------------------------
    shutdown_engines();
    destroy_engines();

    std::cout << ANSI_FG_RED << "* SmartMet::Spine::Reactor: shutdown complete" << ANSI_FG_DEFAULT
              << std::endl;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Shutdown operation failed!");
  }
}



void Reactor::shutdown_plugins()
{
  // Requesting all plugins to shutdown. Notice that now the plugins know
  // how many requests they have received and how many responses they have sent.
  // In the other words, the plugins wait until the number of responses equals to
  // the number of the requests. This was implemented on the top level, because
  // this way we can relatively safely shutdown all plugins even if the do not
  // implement their own shutdown() method.

  std::cout << ANSI_FG_RED << ANSI_BOLD_ON << "\nShutdown plugins" << ANSI_BOLD_OFF
            << ANSI_FG_DEFAULT << std::endl;

  // Requests still in progress may be listing the plugins, hence the list is emptied first
  // and the plugins are then shut down through a list of our own.
  PluginList plugins;
  {
    boost::unique_lock<boost::mutex> lock(itsInitMutex);
    plugins.swap(itsPlugins);
  }

  for (auto& plugin : plugins)
  {
    std::cout << ANSI_FG_RED << "* Plugin [" << plugin->pluginname() << "] shutting down\n"
              << ANSI_FG_DEFAULT;
    shutdownTasks.add("sd-p-" + short_tag(plugin->pluginname()),
                     [this, &plugin]()
                      {
                        // Better be sure that all handlers are removed before plugin is shut down
                          const auto name = plugin->pluginname();
                          const auto begin = Fmi::MicrosecClock::universal_time();
                          removeContentHandlers(plugin->getPlugin());
                          plugin->shutdownPlugin();
                          plugin.reset();
                          const auto end = Fmi::MicrosecClock::universal_time();
                          const double duration = (end - begin).total_milliseconds() / 1000.0;
                          std::ostringstream tmp;
                          tmp << ANSI_FG_MAGENTA
                              << "* Plugin [" << name << "] shutdown complete"
                              << " (duration: " << fmt::format("{:.3f}", duration) << " seconds)"
                              << ANSI_FG_DEFAULT << '\n';
                          std::cout << tmp.str() << std::flush;
                        });
  }

  shutdownTasks.wait();
  plugins.clear();
  std::cout << ANSI_FG_RED << "* Plugin shutdown completed" << ANSI_FG_DEFAULT << std::endl;
}


void Reactor::shutdown_engines()
{
  // STEP 4: Requesting all engines to shutdown.

  std::cout << ANSI_FG_RED << ANSI_BOLD_ON << "\nShutdown engines" << ANSI_BOLD_OFF
            << ANSI_FG_DEFAULT << std::endl;

  boost::unique_lock<boost::mutex> lock(itsInitMutex);
  for (const auto& singleton : itsSingletons)
  {
    std::ostringstream tmp1;
    tmp1 << ANSI_FG_RED << "* Engine [" << singleton.first << "] shutting down" << ANSI_FG_DEFAULT
         << '\n';
    std::cout << tmp1.str() << std::flush;
    std::shared_ptr<SmartMetEngine> engine = singleton.second;
    shutdownTasks.add("sd-e-" + short_tag(singleton.first),
                      [this, engine, singleton]()
                      {
                        // Better be sure that all handlers are removed before engine is shut down
                        const auto begin = Fmi::MicrosecClock::universal_time();
                        removeContentHandlers(engine.get());
                        engine->shutdownEngine();
                        const auto end = Fmi::MicrosecClock::universal_time();
                        const double duration = (end - begin).total_milliseconds() / 1000.0;
                        std::ostringstream tmp2;
                        tmp2 << ANSI_FG_MAGENTA
                             << "* Engine [" << singleton.first << "] shutdown complete"
                             << " (duration: " << fmt::format("{:.3f}", duration) << " seconds)"
                             << ANSI_FG_DEFAULT << '\n';
                        std::cout << tmp2.str() << std::flush;
                      });
  }

  shutdownTasks.wait();
  std::cout << ANSI_FG_RED << "* Engine shutdown completed" << ANSI_FG_DEFAULT << std::endl;
}


void Reactor::destroy_engines()
{
  // STEP 5: Deleting engines. We should not delete engines before they are all shutted down
  //         because they might use other engines (for example, obsengine => geoengine).

  std::cout << ANSI_FG_RED << ANSI_BOLD_ON << "\nDeleting engines and plugins" << ANSI_BOLD_OFF
            << ANSI_FG_DEFAULT << std::endl;

  for (int cnt = 0; cnt < 20; cnt++)
  {
    unsigned num_deleted = 0;
    decltype(itsSingletons)::iterator it1 = itsSingletons.begin();
    decltype(itsSingletons)::iterator it2;
    while (it1 != itsSingletons.end())
    {
      it2 = it1;
      ++it2;
      if (it1->second.use_count() > 1)
      {
        std::ostringstream tmp;
        tmp << ANSI_FG_RED
            << "* WARNING: Engine [" << it1->first << "] is still in use. Postponing destruction"
            << " (use_count = " << it1->second.use_count() << ")"
            << ANSI_FG_DEFAULT << '\n';
        std::cout << tmp.str() << std::flush;
      }
      else
      {
        std::cout << ANSI_FG_RED << "* Deleting engine [" << it1->first << "]" << ANSI_FG_DEFAULT
                  << std::endl;
        const auto name = it1->first;
        const auto begin = Fmi::MicrosecClock::universal_time();
        {
          boost::this_thread::disable_interruption do_not_disturb;
          // Requests still in progress may be copying the list, hence the engine is removed
          // from it with the lock on and deleted with the lock off
          std::shared_ptr<SmartMetEngine> engine;
          {
            boost::unique_lock<boost::mutex> lock(itsInitMutex);
            engine = std::move(it1->second);
            itsSingletons.erase(it1);
          }
          engine.reset();
        }
        const auto end = Fmi::MicrosecClock::universal_time();
        const double duration = (end - begin).total_milliseconds() / 1000.0;
        std::ostringstream tmp;
        tmp << ANSI_FG_MAGENTA
            << "* Engine [" << name << "] deletion complete"
            << " (duration: " << fmt::format("{:.3f}", duration) << " seconds)"
            << ANSI_FG_DEFAULT << '\n';
        std::cout << tmp.str() << std::flush;
        num_deleted++;
      }
      it1 = it2;
    }

    if (num_deleted == 0 && !getSingletons().empty())
    {
      std::ostringstream tmp;
      tmp << ANSI_FG_RED
          << "* ERROR: No engines could be deleted in pass " << (cnt + 1)
          << ", giving up..."
          << ANSI_FG_DEFAULT << '\n';
      std::cout << tmp.str() << std::flush;
      break;
    }
  }

  SingletonList remaining;
  {
    boost::unique_lock<boost::mutex> lock(itsInitMutex);
    remaining.swap(itsSingletons);
  }
  remaining.clear();
}


Fmi::Cache::CacheStatistics Reactor::getCacheStats() const
{
  Fmi::Cache::CacheStatistics ret;

  // Engines
  for (const auto& engine_item : getSingletons())
  {
    auto engine = engine_item.second;
    if (engine && engine->ready())
    {
      Fmi::Cache::CacheStatistics engine_stats = engine->getCacheStats();
      if (!engine_stats.empty())
        ret.insert(engine_stats.begin(), engine_stats.end());
    }
  }

  // Plugins
  for (const auto& plugin_item : getPlugins())
  {
    auto* smartmet_plugin = plugin_item->getPlugin();
    if (smartmet_plugin && !smartmet_plugin->isInitActive())
    {
      Fmi::Cache::CacheStatistics plugin_stats = smartmet_plugin->getCacheStats();
      ret.insert(plugin_stats.begin(), plugin_stats.end());
    }
  }

  // Spine-internal caches
  ret.insert(std::make_pair("Spine::HostInfo::dns_cache", HostInfo::getCacheStats()));

  return ret;
}

void Reactor::reportFailure(const std::string& message)
{
  if (requestShutdown())
  {
    std::cerr << ANSI_FG_RED
              << "* SmartMet::Spine::Reactor: failure reported and shutdown initiated: " << message
              << ANSI_FG_DEFAULT;

    const std::exception_ptr curr_exc = std::current_exception();
    if (curr_exc)
    {
      Fmi::Exception::ForceStackTrace force_stack_trace;
      std::cerr << Fmi::Exception::Trace(BCP, "Operation failed") << std::endl;
    }
  }
}

bool Reactor::requestShutdown()
{
  boost::unique_lock<boost::mutex> lock(shutdownRequestedMutex);
  // Ignore call if shutdown was already requested
  bool alreadyRequested = gIsShuttingDown.exchange(true);

  // Wake up pending waitforready requests (flag must be set before notifying)
  {
    boost::unique_lock<boost::mutex> initLock(initDoneMutex);
    initDoneCond.notify_all();
  }

  if (!alreadyRequested)
  {
    Fmi::Database::PostgreSQLConnection::shutdownAll();
    shutdownRequestedCond.notify_one();
  }
  return not alreadyRequested;
}

void Reactor::waitForShutdownStart()
{
  boost::unique_lock<boost::mutex> lock(shutdownRequestedMutex);
  shutdownRequestedCond.wait(lock, []() -> bool { return gIsShuttingDown; });
}

namespace
{
// Print the names of active tasks, if there are any
void printActiveTasks(const char* title, const std::vector<std::string>& names)
{
  if (names.empty())
    return;

  std::cout << ANSI_FG_RED << ANSI_BOLD_ON << title << ANSI_BOLD_OFF << ANSI_FG_DEFAULT
            << std::endl;
  for (const std::string& name : names)
    std::cout << "         " << name << std::endl;
}
}  // namespace

void Reactor::waitForShutdownComplete()
{
  // Check if leak sanitizer is loaded and get pointer to its leak check function
  auto* leakCheck = reinterpret_cast<int (*)()>(dlsym(RTLD_DEFAULT, "__lsan_do_leak_check"));

  const auto complete = []() -> bool { return gShutdownComplete; };

  bool timeoutAlways = false;
  boost::unique_lock<boost::mutex> lock(shutdownFinishedMutex);
  for (bool done = false; not done;)
  {
    int tracerPid = Fmi::tracerPid();
    if (!timeoutAlways && tracerPid)
    {
      // Debugger attached
      std::cout << "Debugging detected (tracerPid=" << tracerPid << "). Disabled shutdown timeout."
                << std::endl;
      shutdownFinishedCond.wait(lock, complete);
      done = true;
    }
    else if (leakCheck != nullptr)
    {
      // Leak sanitizer is running, disable timeout (it may make shutdown very slow
      // and we want to see the full leak report)
      std::cout << "Leak sanitizer detected. Disabled shutdown timeout." << std::endl;
      shutdownFinishedCond.wait(lock, complete);
      // Commented out to allow other ASAN checks to run at program termination in case of memory leaks
      // Run leak check now when shutdown is complete
      // leakCheck();
      done = true;
    }
    else if (shutdownTimeoutSec <= 0)
    {
      // No timeout
      std::cout << "No shutdown timeout configured (shutdownTimeoutSec=" << shutdownTimeoutSec
                <<  "). Waiting indefinitely." << std::endl;
      shutdownFinishedCond.wait(lock, complete);
      done = true;
    }
    else
    {
      // Ensure that timeout countdown is only started when shutdown is in progress
      waitForShutdownStart();

      // Now one can initiate shutdown timeout countdown
      if (shutdownFinishedCond.wait_for(lock, boost::chrono::seconds(shutdownTimeoutSec), complete))
      {
        done = true;
      }
      else
      {
        // Check once more for debuggugging (one may attach debugger while shutdown is ongoing)
        if (!timeoutAlways && Fmi::tracerPid())
          continue;

        // Shutdown last for too long time
        reportShutdownTimeout();
      }
    }
  }
}

// Report the active tasks after a shutdown timeout and run the timeout callback
void Reactor::reportShutdownTimeout()
{
  std::cout << ANSI_FG_RED << ANSI_BOLD_ON << "\nReactor shutdown timed expired"
            << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
  std::vector<std::string> names;
  if (itsInitTasks)
    names = itsInitTasks->active_task_names();

  printActiveTasks("Active Reactor initialization tasks:", names);
  names = shutdownTasks.active_task_names();
  printActiveTasks("Active Reactor shutdown tasks:", names);

  if (shutdownTimedOutCallback)
  {
    try
    {
      shutdownTimedOutCallback();
    }
    catch(const std::exception&)
    {
      std::cerr << Fmi::Exception::Trace(BCP, "Unexpected exception in shutdown timeout callback")
                << std::endl;
    }
    abort();
  }
}

bool Reactor::isShutdownFinished()
{
  return gShutdownComplete;
}

void Reactor::notifyShutdownComplete()
{
  boost::unique_lock<boost::mutex> lock(shutdownFinishedMutex);
  gShutdownComplete = true;
  shutdownFinishedCond.notify_all();
}

//////////////////////////////////////////////////////////////////////////////////////////////////////
// Admin requests handled by Reactor
//////////////////////////////////////////////////////////////////////////////////////////////////////
namespace
{
std::string average_and_format(long total_microsecs, unsigned long requests)
{
  try
  {
    // Average global request time
    double average_time = total_microsecs / (1000.0 * requests);
    if (std::isnan(average_time))
      return "Not available";

    std::stringstream ss;
    ss << std::setprecision(4) << average_time;
    return ss.str();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}
using LastRequestFieldFn = std::function<std::string(const LoggedRequest&, const std::string&)>;

// Formatters of the last requests fields
std::map<std::string, LastRequestFieldFn> lastRequestFormatters(
    const std::shared_ptr<Fmi::TimeFormatter>& timeFormatter, bool decode_request)
{
  using LR = Spine::LoggedRequest;

  return {
      {"time", [timeFormatter](const LR& r, const std::string&) {
         if (timeFormatter)
           return timeFormatter->format(r.getRequestEndTime());
         return Fmi::to_iso_extended_string(r.getRequestEndTime().time_of_day());
       }},
      {"endtime", [timeFormatter](const LR& r, const std::string&) {
         if (timeFormatter)
           return timeFormatter->format(r.getRequestEndTime());
         return Fmi::to_iso_extended_string(r.getRequestEndTime());
       }},
      {"starttime", [timeFormatter](const LR& r, const std::string&) {
         if (timeFormatter)
           return timeFormatter->format(r.getRequestStartTime());
         return Fmi::to_iso_extended_string(r.getRequestStartTime());
       }},
      {"duration", [](const LR& r, const std::string&) {
         // Integer milliseconds, matching the format the access-log
         // writer (AccessLogger.cpp) uses on disk and the units
         // every downstream tool already speaks.
         return Fmi::to_string(r.getAccessDuration().total_milliseconds());
       }},
      {"cpu", [](const LR& r, const std::string&) {
         return Fmi::to_string(r.getCpuDuration().total_milliseconds());
       }},
      {"ip", [](const LR& r, const std::string&) { return r.getIP(); }},
      {"status", [](const LR& r, const std::string&) { return r.getStatus(); }},
      {"size", [](const LR& r, const std::string&) {
         // Plain integer bytes for now. A future ``sizeformat=
         // readable`` parameter could format this as KB / MB / GB
         // for human consumers without changing the field key.
         return Fmi::to_string(r.getContentLength());
       }},
      {"method", [](const LR& r, const std::string&) { return r.getMethod(); }},
      {"version", [](const LR& r, const std::string&) { return r.getVersion(); }},
      {"etag", [](const LR& r, const std::string&) { return r.getETag(); }},
      {"apikey", [](const LR& r, const std::string&) { return r.getApiKey(); }},
      {"plugin", [](const LR&, const std::string& plugin) { return plugin; }},
      {"url", [decode_request](const LR& r, const std::string&) {
         const auto& s = r.getRequestString();
         return decode_request ? HTTP::urldecode(s) : s;
       }},
  };
}

// Selected last requests fields, all fields if none of the requested ones is known
std::vector<std::string> selectLastRequestFields(
    const std::string& fields_param,
    const std::vector<std::pair<std::string, std::string>>& field_order,
    const std::map<std::string, std::string>& field_aliases,
    const std::map<std::string, LastRequestFieldFn>& formatters)
{
  std::vector<std::string> selected;
  if (fields_param.empty() || fields_param == "all")
  {
    for (const auto& kv : field_order)
      selected.push_back(kv.first);
  }
  else
  {
    std::vector<std::string> tokens;
    boost::algorithm::split(tokens, fields_param, boost::is_any_of(","));
    for (auto& t : tokens)
    {
      boost::algorithm::trim(t);
      boost::algorithm::to_lower(t);
      // Resolve aliases first, then accept the canonical key.
      auto alias_it = field_aliases.find(t);
      if (alias_it != field_aliases.end())
        t = alias_it->second;
      if (!t.empty() && formatters.count(t))
        selected.push_back(t);
      // Unknown field names are silently dropped — forward-compat
      // for clients probing with future field names.
    }
    if (selected.empty())
    {
      // Caller passed fields= but nothing matched — fall back to
      // the all-fields view rather than emitting an empty table.
      for (const auto& kv : field_order)
        selected.push_back(kv.first);
    }
  }
  return selected;
}
}  // namespace

std::unique_ptr<Table> Reactor::requestLastRequests(const HTTP::Request& theRequest) const
try
{
  // Get optional parameters from the request
  const std::string s_minutes = optional_string(theRequest.getParameter("minutes"), "1");
  const std::string pluginName = optional_string(theRequest.getParameter("plugin"), "all");
  const unsigned minutes = std::min(1440UL, std::max(1UL, Fmi::stoul(s_minutes)));

  const std::string format = optional_string(theRequest.getParameter("format"), "");
  const bool decode_request = (format == "debug" || format == "html");

  // Optional ?fields=... selector. Any subset of the field keys
  // listed below, comma-separated. ``fields=all`` returns every
  // log field. Empty / absent keeps the historical default
  // (Time, Duration, RequestString) so older callers (operator
  // scripts, smwebmon prior to its IP-flow extension) keep
  // working unchanged. Unknown field names are silently dropped
  // so a forward-rolling caller can request optimistically.
  const std::string fields_param = optional_string(theRequest.getParameter("fields"), "");

  using LR = Spine::LoggedRequest;

  // Field registry. Order matters: ``fields=all`` emits columns in
  // the order they appear here. ``time`` keeps the historical
  // HH:MM:SS.fff time-of-day shape; ``end`` / ``start`` carry the
  // full datetime. Both honour the ``timeformat`` query parameter
  // (iso / xml / sql / epoch / timestamp — same vocabulary
  // every other admin endpoint uses) when given.
  // Field key → output column header. ``requeststring`` is kept
  // as an alias of ``url`` so callers using the historical name
  // (e.g. operators referring to the old admin docs) continue to
  // work without change.
  const std::vector<std::pair<std::string, std::string>> field_order = {
      {"time",       "Time"},
      {"endtime",    "EndTime"},
      {"starttime",  "StartTime"},
      {"duration",   "Duration"},
      {"cpu",        "Cpu"},
      {"ip",         "IP"},
      {"status",     "Status"},
      {"size",       "ContentLength"},
      {"method",     "Method"},
      {"version",    "Version"},
      {"etag",       "ETag"},
      {"apikey",     "Apikey"},
      {"plugin",     "Plugin"},
      {"url",        "URL"},
  };
  // Aliases — accepted on input, mapped to the canonical key.
  const std::map<std::string, std::string> field_aliases = {
      {"requeststring", "url"},
      {"bytes",         "size"},
  };

  // Optional time formatter. When ``timeformat`` is supplied, the
  // time / end / start fields are formatted via Fmi::TimeFormatter
  // for ``epoch`` (Unix seconds), ``iso`` (compact YYYYMMDDTHHMMSS),
  // ``xml`` (extended YYYY-MM-DDTHH:MM:SS), ``sql``, ``timestamp``.
  // Empty / absent keeps the legacy default — ``time`` shows
  // HH:MM:SS.fff time-of-day, ``end`` and ``start`` use the
  // historical to_iso_extended_string output.
  const std::string time_format =
      optional_string(theRequest.getParameter("timeformat"), "");
  std::shared_ptr<Fmi::TimeFormatter> timeFormatter;
  if (!time_format.empty())
    timeFormatter.reset(Fmi::TimeFormatter::create(time_format));

  const auto formatters = lastRequestFormatters(timeFormatter, decode_request);

  // Resolve column selection. Default (no ``fields=``) returns
  // every field so an interactive operator hitting the URL gets a
  // useful overview without having to learn the field-set syntax.
  // Bandwidth-conscious callers (e.g. smwebmon's IP-flow poll)
  // pass an explicit comma-separated subset.
  std::vector<std::string> selected =
      selectLastRequestFields(fields_param, field_order, field_aliases, formatters);

  std::map<std::string, std::string> key_to_header;
  for (const auto& kv : field_order)
    key_to_header.emplace(kv.first, kv.second);

  std::vector<std::string> headers;
  headers.reserve(selected.size());
  for (const auto& k : selected)
    headers.push_back(key_to_header.at(k));

  auto result = std::make_unique<Table>();
  result->setTitle("Last requests of " +
                   (pluginName == "all" ? "all plugins" : pluginName + " plugin") +
                   " for last " + Fmi::to_string(minutes) + " minute" + (minutes == 1 ? "" : "s"));
  result->setNames(headers);
  // Alignment in default debug format for table admin request handlers is not very usable.
  // Choose "html" instead for better readability. User may of course say otherwise, but that
  // is not handled here.
  result->setDefaultFormat("html");

  // Copy-then-format. The LogRanges in ``currentRequests`` hold a
  // reader-count pin that prevents the cleaner from purging
  // entries for the duration of their lifetime. Snapshotting the
  // requested time-window into a local vector first — then
  // letting ``currentRequests`` go out of scope — releases the
  // pin before we do the table-formatting work, which on a
  // multi-hour pull can dominate. The pin is held only for the
  // copy itself (microseconds per entry, no I/O); the slow
  // formatting + serialization happens unpinned.
  std::vector<std::pair<std::string, LR>> snapshot;
  {
    const auto currentRequests = getLoggedRequests(pluginName);
    const auto firstValidTime = Fmi::SecondClock::local_time() - Fmi::Minutes(minutes);
    for (const auto& req : std::get<1>(currentRequests))
    {
      auto firstConsidered = std::find_if(req.second.begin(),
                                          req.second.end(),
                                          [&firstValidTime](const LR& cmp)
                                          { return cmp.getRequestEndTime() > firstValidTime; });
      for (auto it = firstConsidered; it != req.second.end(); ++it)
        snapshot.emplace_back(req.first, *it);
    }
  }  // currentRequests destructed; LogRange pins released.

  std::size_t row = 0;
  for (const auto& entry : snapshot)
  {
    const auto& plugin = entry.first;
    const auto& req = entry.second;
    std::size_t column = 0;
    for (const auto& key : selected)
      result->set(column++, row, formatters.at(key)(req, plugin));
    ++row;
  }

  return result;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

std::unique_ptr<Table> Reactor::requestActiveRequests(const HTTP::Request& theRequest) const
{
  std::unique_ptr<Table> reqTable = std::make_unique<Table>();

  // Obtain logging information
  auto requests = getActiveRequests();

  auto now = Fmi::MicrosecClock::universal_time();

  const std::string format = optional_string(theRequest.getParameter("format"), "");
  const bool decode_request = (format == "debug" || format == "html");

  std::size_t row = 0;
  for (const auto& id_info : requests)
  {
    const auto id = id_info.first;
    const auto& time = id_info.second.time;
    const auto& req = id_info.second.request;

    const auto ip = req.getClientIP();
    const auto hostname = Spine::HostInfo::getHostName(ip);

    auto duration = now - time;

    const bool check_access_token = true;
    auto apikey = Spine::FmiApiKey::getFmiApiKey(req, check_access_token);

    auto originIP = req.getHeader("X-Forwarded-For");
    auto originhostname = ""s;
    if (originIP)
    {
      auto loc = originIP->find(',');
      if (loc == std::string::npos)
        originhostname = Spine::HostInfo::getHostName(*originIP);
      else
        originhostname = Spine::HostInfo::getHostName(originIP->substr(0, loc));
    }

    const std::string uri = req.getURI();

    std::size_t column = 0;
    reqTable->set(column++, row, Fmi::to_string(id));
    reqTable->set(column++, row, Fmi::to_iso_extended_string(time.time_of_day()));
    reqTable->set(column++, row, Fmi::to_string(duration.total_milliseconds() / 1000.0));
    reqTable->set(column++, row, ip);
    reqTable->set(column++, row, hostname);
    reqTable->set(column++, row, (originIP ? *originIP : ""s));
    reqTable->set(column++, row, originhostname);
    reqTable->set(column++, row, apikey ? *apikey : "-");
    reqTable->set(column++, row, decode_request ? HTTP::urldecode(uri) : uri);
    ++row;
  }

  reqTable->setNames({"Id",
                      "Time",
                      "Duration",
                      "ClientIP",
                      "ClientHost",
                      "OriginIP",
                      "OriginHost",
                      "Apikey",
                      "RequestString"});
  reqTable->setTitle("Active requests");
  return reqTable;
}

std::unique_ptr<Table> Reactor::requestCacheStats(const HTTP::Request& theRequest) const
{
  std::unique_ptr<Table> data_table = std::make_unique<Table>();
  data_table->setNames({"#",
                        "cache_name",
                        "maxsize",
                        "size",
                        "inserts",
                        "hits",
                        "misses",
                        "hitrate",
                        "hits/min",
                        "inserts/min",
                        "created",
                        "age"});
  data_table->setTitle("Cache statistics");

  auto now = Fmi::MicrosecClock::universal_time();
  auto cache_stats = getCacheStats();

  auto timeFormat = Spine::optional_string(theRequest.getParameter("timeformat"), "sql");
  std::unique_ptr<Fmi::TimeFormatter> timeFormatter(Fmi::TimeFormatter::create(timeFormat));

  size_t row = 1;
  for (const auto& item : cache_stats)
  {
    const auto& name = item.first;
    const auto& stat = item.second;

    data_table->set(0, row, Fmi::to_string(row));
    data_table->set(1, row, name);
    data_table->set(2, row, Fmi::to_string(stat.maxsize));
    data_table->set(3, row, Fmi::to_string(stat.size));
    data_table->set(4, row, Fmi::to_string(stat.inserts));
    data_table->set(5, row, Fmi::to_string(stat.hits));
    data_table->set(6, row, Fmi::to_string(stat.misses));

    try
    {
      auto duration = (now - stat.starttime).total_seconds();
      auto n = stat.hits + stat.misses;
      auto hit_rate = (n == 0 ? 0.0 : stat.hits * 100.0 / n);
      auto hits_per_min = (duration == 0 ? 0.0 : 60.0 * stat.hits / duration);
      auto inserts_per_min = (duration == 0 ? 0.0 : 60.0 * stat.inserts / duration);

      data_table->set(7, row, Fmi::to_string("%.1f", hit_rate));
      data_table->set(8, row, Fmi::to_string("%.1f", hits_per_min));
      data_table->set(9, row, Fmi::to_string("%.1f", inserts_per_min));
      data_table->set(10, row, timeFormatter->format(stat.starttime));
      data_table->set(11, row, Fmi::to_simple_string(now - stat.starttime));
    }
    catch (...)
    {
      data_table->set(7, row, "?");
      data_table->set(8, row, "?");
      data_table->set(9, row, "?");
      data_table->set(10, row, "?");
      data_table->set(11, row, "?");
    }
    row++;
  }
  return data_table;
}

std::unique_ptr<Table> Reactor::requestServiceStats(const HTTP::Request& theRequest) const
try
{
  // AverageCPUMs added at the end so existing JSON consumers that
  // ignored unknown columns continue to work unchanged. The
  // smartmet-monitor Heap / Services panel reads the new column to
  // expose CPU-bound vs wait-bound handlers at a glance.
  const std::vector<std::string> headers{"Handler",
                                         "LastMinute",
                                         "LastHour",
                                         "Last24Hours",
                                         "AverageDuration",
                                         "AverageCPUMs"};
  std::unique_ptr<Table> statsTable = std::make_unique<Table>();
  statsTable->setTitle("Service statistics");
  statsTable->setNames(headers);

  std::string pluginName = Spine::optional_string(theRequest.getParameter("plugin"), "all");
  auto currentRequests =
      getLoggedRequests(pluginName);  // This is type tuple<bool,LogRange,DateTime>

  auto currentTime = Fmi::MicrosecClock::local_time();

  std::size_t row = 0;
  unsigned long total_minute = 0;
  unsigned long total_hour = 0;
  unsigned long total_day = 0;
  long global_microsecs = 0;
  long global_cpu_microsecs = 0;

  for (const auto& reqpair : std::get<1>(currentRequests))
  {
    // Lets calculate how many hits we have in minute,hour and day and since start
    unsigned long inMinute = 0;
    unsigned long inHour = 0;
    unsigned long inDay = 0;
    long total_microsecs = 0;
    long total_cpu_microsecs = 0;
    // We go from newest to oldest

    for (const auto& item : reqpair.second)
    {
      auto sinceDuration = currentTime - item.getRequestEndTime();
      auto accessDuration = item.getAccessDuration();
      auto cpuDuration = item.getCpuDuration();

      total_microsecs += accessDuration.total_microseconds();
      total_cpu_microsecs += cpuDuration.total_microseconds();

      global_microsecs += accessDuration.total_microseconds();
      global_cpu_microsecs += cpuDuration.total_microseconds();

      if (sinceDuration < Fmi::Hours(24))
      {
        ++inDay;
        ++total_day;
        if (sinceDuration < Fmi::Hours(1))
        {
          ++inHour;
          ++total_hour;
          if (sinceDuration < Fmi::Minutes(1))
          {
            ++inMinute;
            ++total_minute;
          }
        }
      }
    }

    std::size_t column = 0;

    statsTable->set(column, row, reqpair.first);
    ++column;

    statsTable->set(column, row, Fmi::to_string(inMinute));
    ++column;

    statsTable->set(column, row, Fmi::to_string(inHour));
    ++column;

    statsTable->set(column, row, Fmi::to_string(inDay));
    ++column;

    std::string msecs = average_and_format(total_microsecs, inDay);
    statsTable->set(column, row, msecs);
    ++column;

    std::string cpu_msecs = average_and_format(total_cpu_microsecs, inDay);
    statsTable->set(column, row, cpu_msecs);

    ++row;
  }

  // Finally insert totals
  std::size_t column = 0;

  statsTable->set(column, row, "Total requests");
  ++column;

  statsTable->set(column, row, Fmi::to_string(total_minute));
  ++column;

  statsTable->set(column, row, Fmi::to_string(total_hour));
  ++column;

  statsTable->set(column, row, Fmi::to_string(total_day));
  ++column;

  std::string msecs = average_and_format(global_microsecs, total_day);
  statsTable->set(column, row, msecs);
  ++column;

  std::string cpu_msecs = average_and_format(global_cpu_microsecs, total_day);
  statsTable->set(column, row, cpu_msecs);

  return statsTable;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

std::unique_ptr<Table> Reactor::requestEngineInfo(const HTTP::Request& /*theRequest*/) const
try
{
  const std::vector<std::string> headers{"Engine", "Ready", "Class name"};
  std::unique_ptr<Table> table = std::make_unique<Table>();
  table->setTitle("SmartMet Engine information");
  table->setNames(headers);

  std::size_t row = 0;
  for (const auto& item : getSingletons())
  {
    const std::string name = item.first;
    const bool ready = item.second->ready();
    const auto& singleton = *item.second;
    const std::string className = Fmi::demangle_cpp_type_name(typeid(singleton).name());
    std::size_t column = 0;
    table->set(column++, row, name);
    table->set(column++, row, ready ? "yes" : "no");
    table->set(column++, row, className);
    ++row;
  }

  return table;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

std::unique_ptr<Table> Reactor::requestPluginInfo(const HTTP::Request& /*theRequest*/) const
try
{
  const std::vector<std::string> headers{"Plugin", "Ready", "Class name", "File name", "Config file"};
  std::unique_ptr<Table> table = std::make_unique<Table>();
  table->setTitle("SmartMet Plugin information");
  table->setNames(headers);

  std::size_t row = 0;
  for (const auto& item : getPlugins())
  {
    const SmartMetPlugin* plugin = item->getPlugin();

    const std::string name = plugin->getPluginName();
    const bool ready = not plugin->isInitActive();
    const std::string className = Fmi::demangle_cpp_type_name(typeid(*plugin).name());
    const std::string fileName = item->filename();
    const std::string configFile = item->configfile();

    std::size_t column = 0;
    table->set(column++, row, name);
    table->set(column++, row, ready ? "yes" : "no");
    table->set(column++, row, className);
    table->set(column++, row, fileName);
    table->set(column++, row, configFile);
    ++row;
  }

  return table;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}


void Reactor::waitForReady(const HTTP::Request& request, HTTP::Response& response)
try
{
  const auto reply = [&response](HTTP::Status status, const std::string& content)
  {
    response.setStatus(status);
    response.setHeader("Content-Type", "text/plain; charset=UTF-8");
    response.setContent(content);
  };

  int timeout = 60;
  const auto timeoutParam = request.getParameter("timeout");
  if (timeoutParam)
  {
    try
    {
      timeout = std::max(0, std::min(300, Fmi::stoi(*timeoutParam)));
    }
    catch (...)
    {
      reply(HTTP::Status::bad_request, "invalid timeout '" + *timeoutParam + "'\r\n");
      return;
    }
  }

  bool wait_ok = false;
  bool shuttingDown = false;
  Fmi::DateTime start;

  // Restrict number of concurrent waitForReady calls to avoid DoS attack.
  // This is not a perfect solution, but it is better than nothing.
  static std::atomic<int> nUses{0};

  // I would prefer to use std::scope_exit here, but is available
  // from C++23 only according to. I did not want to use similar
  // functionality from boost
  try
  {
    if (nUses.fetch_add(1) >= 5)
    {
      nUses.fetch_sub(1);
      reply(HTTP::Status::service_unavailable,
            "Too many concurrent waitForReady calls, try again later\r\n");
      return;
    }

    start = Fmi::MicrosecClock::universal_time();

    boost::unique_lock<boost::mutex> lock(initDoneMutex);
    wait_ok = initDoneCond.wait_for(
      lock,
      boost::chrono::seconds(timeout),
      [] { return gInitDone.load() || gIsShuttingDown.load(); });

    shuttingDown = gIsShuttingDown.load();
    lock.unlock();
    nUses.fetch_sub(1);
  }
  catch (...)
  {
    nUses.fetch_sub(1);
    throw;
  }

  if (shuttingDown)
  {
    reply(HTTP::Status::service_unavailable, "interrupted (shutting down)\r\n");
    return;
  }

  if (!wait_ok)
  {
    reply(HTTP::Status::service_unavailable,
          "timeout in " + Fmi::to_string(timeout) + " seconds\r\n");
    return;
  }

  auto end = Fmi::MicrosecClock::universal_time();
  reply(HTTP::Status::ok,
        "ready in " + Fmi::to_string(0.001 * (end - start).total_milliseconds()) +
            " seconds\r\n");
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

std::string Reactor::requestMallocStats(const HTTP::Request& theRequest) const
try
{
  // Optional `opts` query parameter is forwarded to jemalloc's
  // malloc_stats_print as-is. Default "J" requests JSON; the
  // smtop-side parser knows how to handle that shape. mimalloc
  // ignores `opts` and always emits its text format.
  const auto opts = theRequest.getParameter("opts");
  return getMallocStats(opts ? *opts : std::string{"J"});
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

namespace
{
// This is a static variable to hold the original terminate handler
std::atomic<Reactor*> g_reactor = nullptr;
void (*original_terminate_handler)() = nullptr;
std::atomic<bool> itsTerminateHandlerInstalled{false};
std::atomic<int> terminateCnt = 0;
std::mutex terminateHandlerMutex;
bool lastRequestsLogged = false;

[[noreturn]] void handleTerminate() noexcept
try
{
  using namespace SmartMet::Spine;

  terminateCnt += 1;
  std::unique_lock<std::mutex> lock(terminateHandlerMutex);

  std::this_thread::sleep_for(std::chrono::seconds(1));

  // Restore the original terminate handler at first (we do not want recursion)

  std::cout << std::endl;
  std::cout << log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED << " std::terminate called"
            << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
  std::cout << std::endl;

  // Check whether there is an active exception
  std::exception_ptr eptr = std::current_exception();
  if (eptr)
  {
    std::cout << log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED " Uncaught exception found"
              << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
    Fmi::Exception::ForceStackTrace forceStackTrace;
    try
    {
      std::rethrow_exception(eptr);
    }
    catch (Fmi::Exception&)
    {
      std::cout << Fmi::Exception::Trace(BCP, "Uncaught exception") << std::endl;
    }
    catch (...)
    {
      std::cout << Fmi::Exception::Trace(BCP, "Uncaught exception") << std::endl;
    }
  }

  if (!lastRequestsLogged)
  {
    // Print out the active requests (only once in case of multiple terminate calls)
    const ActiveRequests::Requests requests = g_reactor.load()->getActiveRequests();
    std::cout << log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED
              << " Active requests at the time of termination" << ANSI_BOLD_OFF << ANSI_FG_DEFAULT
              << std::endl;
    std::cout << requests << std::endl;
    lastRequestsLogged = true;
  }

  const std::string backtrace = Backtrace::make_backtrace();
  if (!backtrace.empty())
  {
    std::cout << log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED << " Backtrace\n"
              << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << backtrace << '\n'
              << std::endl;
  }

  const int prev_count = terminateCnt.fetch_sub(1);
  lock.unlock();

  if (prev_count > 1 && prev_count < 10)
  {
    // We have another pending terminate call, so put the thread to sleep for a while,
    // to get messages also from than one.
    //
    // Do not however accept to many either (10 seconds should be enough)
    std::this_thread::sleep_for(std::chrono::seconds(10));
    std::abort();
  }
  else
  {
    std::set_terminate(original_terminate_handler);
    abort();
  }
}
catch (...)
{
  // If we get here, something went wrong in the terminate handler itself

  // Restore the original terminate handler at first (we do not want recursion)
  std::set_terminate(original_terminate_handler);
  try
  {
    std::cerr << Fmi::Exception(BCP, "Exception thrown in terminate handler") << std::endl;
  }
  catch (...)
  {
  }

  std::abort();
}

}  // namespace

bool Reactor::installTerminateHandler()
{
  try
  {
    if (itsTerminateHandlerInstalled.exchange(true))
      return false;

    // Save the original terminate handler
    original_terminate_handler = std::set_terminate(handleTerminate);

    // Set the reactor pointer for use in terminate handler
    g_reactor = this;

    std::cout << log_time_str() << " Installing our terminate handler" << std::endl;
    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Reactor::maybeRemoveTerminateHandler()
{
  try
  {
    const Reactor* tmp = g_reactor.load();
    if (tmp == nullptr)
      return;

    // Currently Reactor object is singleton. Play however safe if that is going to change
    if (tmp != this)
      return;

    std::cout << log_time_str() << " Restoring original terminate handler" << std::endl;
    std::set_terminate(original_terminate_handler);
    g_reactor = nullptr;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Spine
}  // namespace SmartMet
