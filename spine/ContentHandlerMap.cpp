#include "ContentHandlerMap.h"
#include "ConfigTools.h"
#include "Convenience.h"
#include "HTTP.h"
#include "HTTPAuthentication.h"
#include "HostInfo.h"
#include "IPFilter.h"
#include "Options.h"
#include "Reactor.h"
#include "TableFormatter.h"
#include "TableFormatterFactory.h"
#include "TableFormatterOptions.h"
#include <boost/algorithm/string/replace.hpp>
#include <boost/thread.hpp>
#include <macgyver/AnsiEscapeCodes.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <macgyver/ThreadName.h>
#include <macgyver/TimeFormatter.h>
#include <algorithm>
#include <cctype>
#include <exception>
#include <iostream>
#include <libconfig.h++>
#include <memory>
#include <mutex>
#include <sstream>
#include <tuple>
#include <vector>

using SmartMet::Spine::ContentHandler;
using SmartMet::Spine::ContentHandlerMap;
using SmartMet::Spine::HandlerView;
using SmartMet::Spine::Reactor;
using SmartMet::Spine::Table;

using namespace std::string_literals;

namespace p = std::placeholders;

namespace
{
/*
 * getHandlerView() returns a plain pointer which request threads use after the content mutex has
 * been released. A removed view may therefore still be serving requests, so it is not destroyed:
 * its log is flushed and the object is kept for the lifetime of the process. Views are removed
 * only when a plugin is reloaded or the no-match handler is replaced, so very few are retired.
 */
void retireHandlerView(std::unique_ptr<HandlerView>&& view)
{
  if (!view)
    return;

  try
  {
    view->flushLog();
  }
  catch (...)
  {
    Fmi::Exception::Trace(BCP, "Failed to flush the access log").printError();
  }

  static std::mutex mutex;
  static auto* retired = new std::vector<std::unique_ptr<HandlerView>>;
  std::lock_guard<std::mutex> lock(mutex);
  retired->push_back(std::move(view));
}

  using namespace SmartMet::Spine;

  /**
   * @brief Format request handler target name for use in messages
   */
  std::string targetName(
    const ContentHandlerMap::HandlerTarget& target)
  {
    if (std::holds_alternative<SmartMetPlugin *>(target))
    {
      return std::get<SmartMetPlugin*>(target)->getPluginName() + " plugin";
    }
    if (std::holds_alternative<SmartMetEngine*>(target))
    {
      return std::get<SmartMetEngine*>(target)->getEngineName() + " engine";
    }
    if (std::holds_alternative<ContentHandlerMap::NoTarget>(target))
    {
      return "<builtin>";
    }

    throw Fmi::Exception(BCP, "INTERNAL ERROR: Unknown admin request target");
  }

  /**
   * @brief Format string about admin request handler for use in log messages
   */
  std::string adminRequestName(ContentHandlerMap::HandlerTarget target, const std::string& what)
  {
    const bool is_builtin = std::holds_alternative<ContentHandlerMap::NoTarget>(target);
    // Format string for use in log messages
    std::ostringstream nm;
    nm << (is_builtin ? "builtin " : "") << "admin request " << what << " handler";
    if (not is_builtin)
      nm << " for " << targetName(target);
    return nm.str();
  }

  // The longest URI prefix which the resource starts with, followed by a path separator or the
  // end of the resource. Nested prefixes such as /edr and /edr/collections must select the
  // longer one.
  const std::string* longest_matching_prefix(const std::set<std::string>& thePrefixes,
                                             const std::string& theResource)
  {
    const std::string* best = nullptr;
    for (const auto& item : thePrefixes)
    {
      const std::size_t len = item.length();
      if (theResource.compare(0, len, item) == 0 &&
          (theResource.length() == len || theResource[len] == '/') &&
          (best == nullptr || len > best->length()))
        best = &item;
    }
    return best;
  }
}


struct ContentHandlerMap::HandlerOptions::Impl
{
        /**
         *  @brief URI that this handler is responsible for.
         */
        const std::string uri;

        /**
         *  @brief Indicates if the handler should handle all URIs starting with the specified URI
         *
         *  Example: EDR plugin may handle all URIs starting with "/edr" (/edr - landingpage,
         *           /edr/collections - collection of EDR items, etc"). As result @c true
         *           must pe specified.
         */
        bool handlesUriPrefix = false;

        /**
         *  @brief Indicates if the handler is private (not visible through /info) and reported to frontend
         */
        bool isPrivate = false;

        /**
         *  @brief Set of supported Content-Types for POST requests.
         *         Note that x-www-form-urlencoded is always supported and there is no
         *         need to include it in the set (one can however specify it if desired)
         */
        std::set<std::string> supportedPostContentTypes;

        /**
         *  @brief Seconds a request may take (0 = unlimited), unset for the server default
         */
        std::optional<unsigned int> requestTimeout;

        Impl(const std::string& theUri)
            : uri(theUri)
        {
          if (theUri.empty())
            throw Fmi::Exception(BCP, "Handler URI cannot be empty");
        }

        Impl(const Impl& other)
            : uri(other.uri),
              handlesUriPrefix(other.handlesUriPrefix),
              isPrivate(other.isPrivate),
              supportedPostContentTypes(other.supportedPostContentTypes),
              requestTimeout(other.requestTimeout)
        {
        }

        Impl(Impl&&) = default;
        Impl& operator=(Impl&&) = delete;  // uri is const
        Impl& operator=(const Impl& other) = delete;
};


ContentHandlerMap::HandlerOptions::HandlerOptions(const std::string& theUri)
  : itsImpl(std::make_unique<Impl>(theUri))
{
}

ContentHandlerMap::HandlerOptions::HandlerOptions(const HandlerOptions& other)
  : itsImpl(std::make_unique<Impl>(*other.itsImpl))
{
}

ContentHandlerMap::HandlerOptions::~HandlerOptions() = default;

ContentHandlerMap::HandlerOptions& ContentHandlerMap::HandlerOptions::operator=(const HandlerOptions& other)
{
    if (this != &other)
    {
        itsImpl = std::make_unique<Impl>(*other.itsImpl);
    }
    return *this;
}

ContentHandlerMap::HandlerOptions& ContentHandlerMap::HandlerOptions::Private(bool b)
{
    itsImpl->isPrivate = b;
    return *this;
}

ContentHandlerMap::HandlerOptions& ContentHandlerMap::HandlerOptions::IsPrefix(bool b)
{
    itsImpl->handlesUriPrefix = b;
    return *this;
}

ContentHandlerMap::HandlerOptions& ContentHandlerMap::HandlerOptions::addSupportedPostContentType(const std::string& type)
{
    itsImpl->supportedPostContentTypes.insert(type);
    return *this;
}

const std::string& ContentHandlerMap::HandlerOptions::uri() const
{
    return itsImpl->uri;
}

bool ContentHandlerMap::HandlerOptions::getPrivate() const
{
    return itsImpl->isPrivate;
}

bool ContentHandlerMap::HandlerOptions::getIsPrefix() const
{
    return itsImpl->handlesUriPrefix;
}

const std::set<std::string>& ContentHandlerMap::HandlerOptions::supportedPostContentTypes() const
{
    return itsImpl->supportedPostContentTypes;
}

ContentHandlerMap::HandlerOptions& ContentHandlerMap::HandlerOptions::RequestTimeout(unsigned int seconds)
{
    itsImpl->requestTimeout = seconds;
    return *this;
}

std::optional<unsigned int> ContentHandlerMap::HandlerOptions::getRequestTimeout() const
{
    return itsImpl->requestTimeout;
}

ContentHandlerMap::ContentHandlerMap(const Options& options)
try
    : itsOptions(options)
    , itsAdminHandlerInfo(new AdminHandlerInfo(options))
{
  // Register some admin request handlers

  // FIXME: get value of itsAdminUri from options
  // FIXME: setup IP access rules for admin requests from configuration
  if (itsAdminHandlerInfo->itsAdminUri)
  {
    addContentHandler(
      nullptr,
      HandlerOptions(*itsAdminHandlerInfo->itsAdminUri).Private(true),
      std::bind(&ContentHandlerMap::handleAdminRequest, this, p::_2, p::_3)
    );
  }

  if (itsAdminHandlerInfo->itsInfoUri)
  {
    addContentHandler(
      nullptr,
      HandlerOptions(*itsAdminHandlerInfo->itsInfoUri),
      std::bind(&ContentHandlerMap::handleAdminRequest, this, p::_2, p::_3)
    );
  }

  // Register request to list available requests
  addAdminTableRequestHandler(
    NoTarget{},
    "list",
    AdminRequestAccess::Public,
    [this](Reactor&, const HTTP::Request& request) -> std::unique_ptr<Table>
    {
      const std::string resource = request.getResource();
      const bool isInfo = itsAdminHandlerInfo->itsInfoUri && resource == *itsAdminHandlerInfo->itsInfoUri;
      return getAdminRequestsImpl(std::nullopt, isInfo);
    },
    "List all admin requests");

  addAdminTableRequestHandler(
    NoTarget{},
    "getlogging",
    AdminRequestAccess::Private,
    std::bind(&ContentHandlerMap::getLoggingRequest, this, p::_1, p::_2),
    "Get logging status");

  addAdminBoolRequestHandler(
    NoTarget{},
    "setlogging",
    AdminRequestAccess::RequiresAuthentication,
    std::bind(&ContentHandlerMap::setLoggingRequest, this, p::_1, p::_2), "Set logging status");

  addAdminTableRequestHandler(
    NoTarget{},
    "serviceinfo",
    AdminRequestAccess::Public,
    std::bind(&ContentHandlerMap::serviceInfoRequest, this, p::_1, p::_2), "Get info about available services");

  addAdminBoolRequestHandler(
    NoTarget{},
    "settimeout",
    AdminRequestAccess::RequiresAuthentication,
    std::bind(&ContentHandlerMap::setTimeoutRequest, this, p::_1, p::_2),
    "Set the request time limit of a URI in seconds until the plugin is reinitialized "
    "(uri=/name&timeout=seconds, 0 = unlimited)");

  // The time limits are plugin specific since the server wide setting was removed
  if (itsOptions.itsConfig.exists("request_timeout"))
    std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED
              << " The server wide request_timeout setting is not used, set "
                 "plugins.<name>.request_timeout instead"
              << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}


ContentHandlerMap::~ContentHandlerMap()
{
  // Stop the log cleaner before the objects it uses are destroyed
  try
  {
    if (itsLogCleanerThread && itsLogCleanerThread->joinable())
    {
      itsLogCleanerThread->interrupt();
      itsLogCleanerThread->join();
    }
  }
  catch (...)
  {
    Fmi::Exception::Trace(BCP, "Failed to stop the log cleaner thread").printError();
  }

  itsAdminHandlerInfo.reset();

  int count = 0;
  for (const auto& handler : itsHandlers)
  {
    std::cout << "Remaining content handler: " << handler.first << std::endl;
    count++;
  }

  for (const auto& item1 : itsAdminRequestHandlers)
  {
    for (const auto& item2 : item1.second)
    {
      std::cout << "Remaining admin request handler: ?what=" << item1.first
        << " for " << targetName(item2.first) << std::endl;
      count++;
    }
  }

  if (count > 0)
  {
    std::cout << "INTERNAL ERROR: There were " << count << " remaining handlers" << std::endl;
  }
}

namespace
{
  // Protects itsLogLastCleaned, which is set by the log cleaner thread and by the requests
  // changing the logging mode, and read by the requests listing the log. Not a member in
  // order to keep the layout of the class as it is; there is only one reactor in a process.
  std::mutex log_last_cleaned_mutex;

  std::string plugin_name(const SmartMetPlugin* plugin)
  {
    return plugin ? plugin->getPluginName() : "<builtin>";
  }

  // IP filters are configured under the plugin's section name (for example
  // "grid-gui"), but found by the name the plugin reports ("GridGui"). Compare
  // the names ignoring case, dashes and underscores.
  std::string filter_key(const std::string& name)
  {
    std::string key;
    for (char ch : name)
      if (ch != '-' && ch != '_')
        key += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return key;
  }

  // Cancellation settings of the requests of a plugin in the server configuration
  struct RequestCancellation
  {
    std::optional<unsigned int> timeout;  // plugins.<name>.request_timeout
    bool cancelOnDisconnect = false;      // plugins.<name>.cancel_on_disconnect or the default
  };

  // The plugin section is found like that of the IP filters. Host specific overrides apply.
  RequestCancellation request_cancellation(const libconfig::Config& theConfig,
                                           const std::string& thePluginName)
  {
    RequestCancellation result;
    lookupHostSetting(theConfig, result.cancelOnDisconnect, "cancel_on_disconnect");

    if (!theConfig.exists("plugins"))
      return result;

    const libconfig::Setting& plugins = theConfig.lookup("plugins");
    const std::string key = filter_key(thePluginName);
    for (int i = 0; i < plugins.getLength(); i++)
    {
      const char* name = plugins[i].getName();
      if (name == nullptr || filter_key(name) != key)
        continue;

      const std::string section = "plugins."s + name;
      int timeout = 0;
      if (lookupHostSetting(theConfig, timeout, section + ".request_timeout"))
      {
        if (timeout < 0)
          throw Fmi::Exception(BCP, section + ".request_timeout must not be negative");
        result.timeout = static_cast<unsigned int>(timeout);
      }
      lookupHostSetting(theConfig, result.cancelOnDisconnect, section + ".cancel_on_disconnect");
      break;
    }
    return result;
  }
}

void ContentHandlerMap::setNoMatchHandler(const ContentHandler& theHandler,
                                          const std::optional<std::string>& accessLogName)
try
{
  // setLogging goes through the handlers with only itsLoggingMutex locked
  WriteLock lock(itsContentMutex);
  WriteLock lock2(itsLoggingMutex);
  if (theHandler)
  {
    retireHandlerView(std::move(itsCatchNoMatchHandler));
    itsCatchNoMatchHandler.reset(
      new HandlerView(
        theHandler,
        itsOptions.accesslogdir,
        accessLogName,
        itsOptions.otel));
  }
  else
  {
    retireHandlerView(std::move(itsCatchNoMatchHandler));
  }
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

void ContentHandlerMap::setAdminUri(const std::string& theUri)
{
  WriteLock lock(itsContentMutex);
  itsAdminHandlerInfo->itsAdminUri = theUri;
}

#ifndef SPINE_REMOVE_DEPRECATED
bool ContentHandlerMap::addContentHandlerImpl(SmartMetPlugin* thePlugin,
                                              const std::string& theUri,
                                              const ContentHandler& theHandler,
                                              const std::set<std::string>& supportedPostContentTypes,
                                              bool handlesUriPrefix,
                                              bool isPrivate)
try
{
  HandlerOptions options(theUri);
  options.Private(isPrivate);
  options.addSupportedPostContentTypes(supportedPostContentTypes.begin(), supportedPostContentTypes.end());
  options.IsPrefix(handlesUriPrefix);
  return addContentHandler(thePlugin, options, theHandler);
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}
#endif // SPINE_REMOVE_DEPRECATED

bool ContentHandlerMap::addContentHandler(SmartMetPlugin* thePlugin,
                                          const HandlerOptions& options,
                                          const ContentHandler& theHandler)
try
{
  WriteLock lock(itsContentMutex);
  WriteLock lock2(itsLoggingMutex);

  if (!theHandler)
    throw Fmi::Exception(BCP, "Cannot add null content handler for URI " + options.uri());

  if (Reactor::isShuttingDown())
    throw Fmi::Exception(BCP, "Cannot add content handler for URI " + options.uri() +
                                   " - shutdown in progress");

  const std::string pluginName = plugin_name(thePlugin);

  // Get IP filter for the content handler (if any)
  std::shared_ptr<IPFilter::IPFilter> filter;
  if (thePlugin)
  {
    auto itsFilterIterator = itsIPFilters.find(filter_key(pluginName));
    if (itsFilterIterator != itsIPFilters.end())
      filter = itsFilterIterator->second;

    std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_GREEN << " Registered "
          << (options.getPrivate() ? "private " : "") << "URI " << options.uri() << " for plugin "
          << pluginName << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;

    // Private handlers are only left out of the service lists; without a filter
    // any client reaching this server directly could use them. Unless the
    // plugin has its own ip_filters, accept only local and private network
    // addresses.
    if (options.getPrivate() && !filter)
    {
      filter = std::make_shared<IPFilter::IPFilter>(IPFilter::IPFilter::privateNetworks());
      std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_BLUE << " Private URI "
                << options.uri() << " of plugin " << pluginName
                << " accepts only local and private network addresses (set plugins."
                << pluginName << ".ip_filters to change this)" << ANSI_BOLD_OFF << ANSI_FG_DEFAULT
                << std::endl;
    }
  }
  else
  {
    std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_GREEN << " Registered "
          << (options.getPrivate() ? "private " : "") << " request handler for URI "
          << options.uri() << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
    // We have built in admin request handler (no plugin). Use its IP filter if available.
    if (itsAdminHandlerInfo->itsAdminUri && options.uri() == *itsAdminHandlerInfo->itsAdminUri)
      filter = itsAdminHandlerInfo->itsIPFilter;
  }

  // Create a new handler and add it to the map
  std::unique_ptr<HandlerView> handler(new HandlerView(theHandler,
                                                       filter,
                                                       thePlugin,
                                                       options.uri(),
                                                       itsLoggingEnabled,
                                                       options.getPrivate(),
                                                       options.supportedPostContentTypes(),
                                                       itsOptions.accesslogdir,
                                                       itsOptions.otel));

  // Cancellation of the requests of a plugin: the configuration overrides the handler options.
  // The admin and info requests are not limited.
  if (thePlugin)
  {
    const auto cancellation = request_cancellation(itsOptions.itsConfig, pluginName);
    const unsigned int timeout =
        cancellation.timeout.value_or(options.getRequestTimeout().value_or(0));
    handler->setRequestTimeout(timeout);
    handler->setCancelOnDisconnect(cancellation.cancelOnDisconnect);
    if (timeout > 0)
      std::cout << Spine::log_time_str() << " Requests to URI " << options.uri()
                << " are cancelled after " << timeout << " seconds" << std::endl;
  }

  if (options.getIsPrefix())
  {
    itsUriPrefixes.insert(options.uri());
  }

  const auto result = itsHandlers.emplace(options.uri(), std::move(handler));
  if (not result.second)
  {
    const std::string name = result.first->second->getPluginName();
    std::ostringstream msg;
    msg << "Attempt to register URI " << options.uri() << " for plugin " << pluginName
        << " failed: URI already registered for plugin " << name;
    throw Fmi::Exception(BCP, msg.str());
  }

  return true;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

std::size_t ContentHandlerMap::removeUriHandlers(HandlerTarget currentTarget)
{
  std::size_t count = 0;
  // We do not support content handlers for engines
  if (std::holds_alternative<SmartMetEngine*>(currentTarget))
    return count;

  // For some reason std::get_if<> returned 1 for NoTarget, so we need to check it separately (c++20, clang++-18)
  const bool no_target = std::holds_alternative<NoTarget>(currentTarget);

  // Reset no-match admin request handler when removing builtin handlers
  if (no_target && itsAdminHandlerInfo)
  {
    itsAdminHandlerInfo->itsNoMatchAdminRequestHandler = NoMatchAdminRequestHandler();
  }
  const SmartMetPlugin* thePlugin = no_target ? nullptr : std::get<SmartMetPlugin*>(currentTarget);
  for (auto it = itsHandlers.begin(); it != itsHandlers.end();)
  {
    auto curr = it++;
    if (curr->second and curr->second->usesPlugin(thePlugin))
    {
      const std::string uri = curr->first;
      const std::string name = targetName(currentTarget);
      const bool is_private = curr->second->isPrivate();
      retireHandlerView(std::move(curr->second));
      itsHandlers.erase(curr);
      itsUriPrefixes.erase(uri);
      count++;
      std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_GREEN << " Removed "
          << (no_target ? "builtin " : "") << (is_private ? "private " : "")
          << "URI " << uri << (no_target ? "" : " provided by " + name)
          << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
    }
  }
  return count;
}

std::size_t ContentHandlerMap::removeAdminRequestHandlers(const HandlerTarget& currentTarget)
{
  std::size_t count = 0;

  // Remove all admin request handlers provided by the target.
  for (auto it1 = itsAdminRequestHandlers.begin(); it1 != itsAdminRequestHandlers.end(); )
  {
    int erased = 0;
    auto curr = it1++;
    const std::string what = curr->first;
    for (auto it2 = curr->second.begin(); it2 != curr->second.end(); )
    {
      auto item = it2++;
      const HandlerTarget target = item->first;
      if (target == currentTarget)
      {
        curr->second.erase(item);
        std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_BLUE << " Removed "
            << adminRequestName(currentTarget, what)
            << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
        if (itsUniqueAdminRequests.count(what))
        {
          itsUniqueAdminRequests.erase(what);
        }
        erased++;
      }
    }

    if (erased && curr->second.empty())
    {
      itsAdminRequestHandlers.erase(curr);
      count += erased;
    }
  }
  return count;
}

std::size_t ContentHandlerMap::removeContentHandlers(HandlerTarget currentTarget)
try
{
  // setLogging goes through the handlers with only itsLoggingMutex locked
  WriteLock lock(itsContentMutex);
  WriteLock lock2(itsLoggingMutex);

  std::size_t count = removeUriHandlers(currentTarget);
  count += removeAdminRequestHandlers(currentTarget);
  return count;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

HandlerView* ContentHandlerMap::getHandlerView(const HTTP::Request& theRequest)
try
{
  ReadLock lock(itsContentMutex);

  std::string resource = theRequest.getResource();
  const std::string* prefix = longest_matching_prefix(itsUriPrefixes, resource);
  const bool remapped = (prefix != nullptr);
  if (remapped)
    resource = *prefix;

  // Try to find a content handler
  auto it = itsHandlers.find(resource);
  if (it == itsHandlers.end())
  {
    if (remapped)
    {
      // Should never happen
      throw Fmi::Exception(BCP,
                          "[INTERNAL ERROR] URI remapping defined, but"
                          " handler not found for " +
                           resource);
    }

    // No specific match found, decide what we should do
    // Return with true, as this was caught by external handler (or nullptr if not provided)
    return itsCatchNoMatchHandler.get();
  }

  return it->second.get();
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}


bool ContentHandlerMap::hasHandlerView(const std::string& resource_) const
{
  std::string resource = resource_;
  ReadLock lock(itsContentMutex);
  if (const std::string* prefix = longest_matching_prefix(itsUriPrefixes, resource))
    resource = *prefix;

  // Try to find a content handler
  return itsHandlers.find(resource) != itsHandlers.end();
}


void ContentHandlerMap::addIPFilters(const std::string& pluginName, const std::vector<std::string>& filterTokens)
try
{
  // A malformed rule throws: a plugin must not be left unfiltered because of a typo
  auto theFilter = std::make_shared<IPFilter::IPFilter>(filterTokens);
  std::cout << "IP Filter registered for plugin: " << pluginName << std::endl;

  auto inserted = itsIPFilters.insert(std::make_pair(filter_key(pluginName), theFilter));
  if (!inserted.second)
  {
    // Plugin name is not unique
    std::cout << "No IP filter for plugin: " << pluginName << ". Reason: plugin name not unique"
              << std::endl;
  }
}
catch (...)
{
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
}


SmartMet::Spine::URIMap ContentHandlerMap::getURIMap() const
try
{
  ReadLock lock(itsContentMutex);
  SmartMet::Spine::URIMap theMap;

  for (const auto& handlerPair : itsHandlers)
  {
    // Getting plugin names during shutdown may throw due to a call to a pure virtual method.
    // This mitigates the problem, but does not solve it. The shutdown flag should be
    // locked for the duration of this loop.
    if (Reactor::isShuttingDown())
      return {};

    if (not handlerPair.second->isPrivate())
    {
      theMap.insert(std::make_pair(handlerPair.first, handlerPair.second->getPluginName()));
    }
  }

  return theMap;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

SmartMet::Spine::AccessLogStruct ContentHandlerMap::getLoggedRequests(const std::string& thePlugin) const
try
{
    if (itsLoggingEnabled)
    {
      std::string pluginNameInLowerCase = Fmi::ascii_tolower_copy(thePlugin);
      LoggedRequests requests;
      ReadLock lock(itsContentMutex);
      for (const auto& handler : itsHandlers)
      {
        if (pluginNameInLowerCase == "all" ||
            pluginNameInLowerCase == Fmi::ascii_tolower_copy(handler.second->getPluginName()))
          requests.insert(std::make_pair(handler.first, handler.second->getLoggedRequests()));
      }
      std::lock_guard<std::mutex> timelock(log_last_cleaned_mutex);
      return std::make_tuple(true, requests, itsLogLastCleaned);
    }

    return std::make_tuple(false, LoggedRequests(), Fmi::DateTime());
}
catch(const std::exception&)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

std::optional<std::string> ContentHandlerMap::getPluginName(const std::string& uri) const
{
  ReadLock lock(itsContentMutex);
  auto it = itsHandlers.find(uri);
  if (it != itsHandlers.end())
    return it->second->getPluginName();
  return std::nullopt;
}


void ContentHandlerMap::dumpURIs(std::ostream& output) const
{
  ReadLock lock(itsContentMutex);
  for (const auto& item : itsHandlers)
  {
      output << item.first << " --> " << item.second->getPluginName() << '\n';
  }
}

void ContentHandlerMap::setLogging(bool loggingEnabled)
try
{
  WriteLock lock(itsLoggingMutex);

  // Check for no change in status
  if (itsLoggingEnabled == loggingEnabled)
    return;

  const auto kill_cleaner_thread = [&]()
  {
    if (itsLogCleanerThread != nullptr && itsLogCleanerThread->joinable())
    {
      itsLogCleanerThread->interrupt();
      itsLogCleanerThread->join();
    }
  };

  itsLoggingEnabled = loggingEnabled;

  if (itsLoggingEnabled)
  {
    // See if cleaner thread is running for some reason
    kill_cleaner_thread();

    // Launch log cleaner thread
    itsLogCleanerThread = std::make_shared<boost::thread>(
        [this]()
        {
          Fmi::set_thread_name("upd-logclean");
          cleanLog();
        });

    // Set log cleanup time
    std::lock_guard<std::mutex> timelock(log_last_cleaned_mutex);
    itsLogLastCleaned = Fmi::SecondClock::local_time();
  }
  else
  {
    // Status set to false, make the transition true->false
    // Erase log, stop cleaning thread
    kill_cleaner_thread();
  }

  // Set logging status for ALL plugins. itsContentMutex is not locked here: executeAdminRequest
  // unlocks it before the request is run, and locking it here would be in the wrong order with
  // respect to itsLoggingMutex. This is safe because the handlers are added and removed only
  // with both mutexes locked.
  for (auto& handlerPair : itsHandlers)
  {
    handlerPair.second->setLogging(itsLoggingEnabled);
  }

  // Additionally set logging status for no-match handler (if any).
  // HandlerView::setLogging will ignore the call if no access log is defined
  // for the no-match handler.
  if (itsCatchNoMatchHandler)
  {
    itsCatchNoMatchHandler->setLogging(itsLoggingEnabled);
  }
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

/* [[noreturn]] */ void ContentHandlerMap::cleanLog()
try
{
  // This function must be called as an argument to the cleaner thread

  auto maxAge = Fmi::Hours(24);  // Here we give the maximum log time span, 24 Fmi::SecondClock

  while (!Reactor::isShuttingDown())
  {
    // Sleep for some time
    try
    {
      boost::this_thread::sleep_for(boost::chrono::seconds(5));

      auto firstValidTime = Fmi::SecondClock::local_time() - maxAge;

      // Never wait for the mutex here: setLogging joins this thread with itsLoggingMutex
      // locked, and the handlers are added and removed with itsContentMutex locked first
      // and itsLoggingMutex second. Waiting here could then stop all three for good.
      ReadLock lock(itsContentMutex, std::try_to_lock);
      if (!lock.owns_lock())
        continue;  // the handlers are being changed, clean the logs on the next round

      if (itsCatchNoMatchHandler)
        itsCatchNoMatchHandler->cleanLog(firstValidTime, true);

      for (auto& handlerPair : itsHandlers)
      {
        if (Reactor::isShuttingDown())
          return;

        handlerPair.second->cleanLog(firstValidTime, true);
      }

      std::lock_guard<std::mutex> timelock(log_last_cleaned_mutex);
      if (itsLogLastCleaned < firstValidTime)
      {
        itsLogLastCleaned = firstValidTime;
      }
    }
    catch(const std::exception& e)
    {
      std::cerr << e.what() << '\n';
    }
  }
}
catch (...)
{
  std::cout << Fmi::Exception::Trace(BCP, "Operation failed!") << std::endl;
}

bool ContentHandlerMap::isURIPrefix(const std::string& uri) const
{
  return itsUriPrefixes.count(uri) > 0;
}



void ContentHandlerMap::handleAdminRequest(
    const HTTP::Request& request,
    HTTP::Response& response)
try
{
  Reactor* theReactor = getReactor();
  if (theReactor)
  {
    theReactor->executeAdminRequest(
        request,
        response,
        itsAdminHandlerInfo->itsAdminAuthenticationCallback);
  }
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}


bool ContentHandlerMap::addAdminRequestHandlerImpl(
    HandlerTarget target,
    const std::string& what,
    AdminRequestAccess access,
    AdminRequestHandler theHandler,
    const std::string& description)
try
{
  bool unique = not std::holds_alternative<AdminBoolRequestHandler>(theHandler);

  if (Reactor::isShuttingDown())
    throw Fmi::Exception(BCP, "Cannot add admin request handler for " + what +
                                   " - shutdown in progress");

  WriteLock lock(itsContentMutex);

  std::shared_ptr<IPFilter::IPFilter> filter;

  auto handler = std::make_unique<AdminRequestInfo>();
  handler->what = what;
  handler->target = target;
  handler->requiresAuthentication = access == AdminRequestAccess::RequiresAuthentication;
  handler->isPublic = access == AdminRequestAccess::Public;
  handler->handler = std::move(theHandler);
  handler->description = description;

  // Register the request even if no authentication is configured: the caller
  // is told the truth, the request is listed, and executeAdminRequest() answers
  // it with 403 Forbidden unless an authentication callback is available.
  if (handler->requiresAuthentication && !itsAdminHandlerInfo->itsAdminAuthenticationCallback)
  {
    std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED
              << " Admin request '" << what << "' requires authentication, but "
              << "admin.user and admin.password are not set: the request will be refused"
              << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
  }

  // Try adding plugin entry for admin requests. It does not matter whether
  // plugin is already present as pos1.first is always valid is always valid
  const auto pos1 = itsAdminRequestHandlers.emplace(what,
    std::map<HandlerTarget, std::shared_ptr<AdminRequestInfo>>());

  // Should be new entry if unique==true
  if (pos1.second)
  {
    if (itsUniqueAdminRequests.count(what))
    {
      // Already defined and some earlier request required to be unique : report error
      std::ostringstream err;
      err << "Failed to add " << adminRequestName(target, what) << " (already defined and required to be unique)";
      throw Fmi::Exception(BCP, err.str());
    }
  }
  else
  {
    if (unique)
    {
      // Already defined and required to be unique : report error
      std::ostringstream err;
      err << "Failed to add " << adminRequestName(target, what) << " (already defined and required to be unique)";
      throw Fmi::Exception(BCP, err.str());
    }
  }

  auto& dest_map = pos1.first->second;

  const auto result = dest_map.emplace(target, std::move(handler));
  if (not result.second)
  {
    std::ostringstream err;
    err << "Failed to add " << adminRequestName(target, what) << " (already defined)";
    throw Fmi::Exception(BCP, err.str());
  }

  if (unique)
  {
    itsUniqueAdminRequests.insert(what);
  }

  std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_BLUE
            << " Registered " << adminRequestName(target, what)
            << ANSI_BOLD_OFF << ANSI_FG_DEFAULT
            << std::endl;

  return true;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

bool ContentHandlerMap::removeAdminRequestHandler(HandlerTarget target,
                                                 const std::string& what)
try
{
  WriteLock lock(itsContentMutex);

  const auto it1 = itsAdminRequestHandlers.find(what);
  if (it1 != itsAdminRequestHandlers.end())
  {
    auto& dest_map = it1->second;
    const auto it2 = dest_map.find(target);
    if (it2 != dest_map.end())
    {
      dest_map.erase(it2);
      if (dest_map.empty())
        itsAdminRequestHandlers.erase(it1);
      if (itsUniqueAdminRequests.count(what))
      {
        itsUniqueAdminRequests.erase(what);
      }
      return true;
    }
  }

  std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED
            << " Admin request handler not found for " << targetName(target)
            << ' ' << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << " (what='" << what << "')"
            << std::endl;
  return false;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}


void ContentHandlerMap::addNoMatchAdminRequestHandler(NoMatchAdminRequestHandler theHandler)
{
  try
  {
    WriteLock lock(itsContentMutex);
    if (itsAdminHandlerInfo)
    {
      itsAdminHandlerInfo->itsNoMatchAdminRequestHandler = std::move(theHandler);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

namespace
{
// Authenticate an admin request requiring authentication, false if the request was rejected
bool authenticateAdminRequest(
    const HTTP::Request& theRequest,
    HTTP::Response& theResponse,
    const std::function<bool(const HTTP::Request&, HTTP::Response&)>& authCallback)
{
  if (authCallback)
  {
    try
    {
      theResponse.setContent (""); // Clear any previous content
      bool authPassed = authCallback(theRequest, theResponse);
      if (not authPassed)
      {
        if (theResponse.getContent().empty())
        {
          theResponse.setStatus(HTTP::Status::unauthorized);
          theResponse.setContent("Unauthorized");
        }
        return false;
      }
    }
    catch (const Fmi::Exception&)
    {
      theResponse.setStatus(HTTP::Status::bad_request);
      theResponse.setContent("Corrupt Authorization header");
      return false;
    }
  } else {
    theResponse.setStatus(HTTP::Status::forbidden);
    theResponse.setContent("Authentication required but callback not provided");
    return false;
  }
  return true;
}

// Set the caching and CORS headers of an admin response
void setAdminResponseHeaders(HTTP::Response& theResponse)
{
  // We return JSON, hence we should enable CORS
  theResponse.setHeader("Access-Control-Allow-Origin", "*");

  // Adding response headers

  Fmi::DateTime t_now = Fmi::SecondClock::universal_time();
  std::shared_ptr<Fmi::TimeFormatter> tformat(Fmi::TimeFormatter::create("http"));
  std::string modification = tformat->format(t_now);

  // Admin responses can contain operator-only data (e.g. the active requests
  // listing includes other clients' API keys). They must never be stored by a
  // shared cache, so use private/no-store instead of the former "public".
  theResponse.setHeader("Cache-Control", "private, no-store");
  theResponse.setHeader("Last-Modified", modification);
}
}  // namespace

// Answer an unknown admin request using the no-match handler if there is one
void ContentHandlerMap::answerUnknownAdminRequest(Reactor& reactor,
                                                  const HTTP::Request& theRequest,
                                                  HTTP::Response& theResponse,
                                                  bool isInfo,
                                                  const std::string& what)
{
  // Check if there's a custom no-match handler
  if (itsAdminHandlerInfo->itsNoMatchAdminRequestHandler)
  {
    itsAdminHandlerInfo->itsNoMatchAdminRequestHandler(reactor, theRequest, theResponse);
  }
  else
  {
    theResponse.setStatus(HTTP::Status::not_found);
    theResponse.setContent("Unknown "s
      + (isInfo ? "info" : "admin")
      + " request: "
      + what);
  }
}

// Run a single admin request handler
void ContentHandlerMap::runAdminRequestHandler(std::ostream& errors,
                                               bool& ok,
                                               const AdminRequestInfo& info,
                                               Reactor& theReactor,
                                               const HTTP::Request& theRequest,
                                               HTTP::Response& theResponse)
{
  const AdminRequestHandler& handler = info.handler;
  if (std::holds_alternative<AdminBoolRequestHandler>(handler))
  {
    const std::string id = "Handler: {" + targetName(info.target) + ":" + info.what
           + "} - " + info.description;
    try
    {
      bool currOk = handleAdminBoolRequest(
        errors,
        std::get<AdminBoolRequestHandler>(handler),
        theReactor,
        theRequest);
      ok = ok && currOk;
      errors << (currOk ? "OK    : " : "ERROR  ") << id << '\n';
    }
    catch (...)
    {
      ok = false;
      errors << "ERROR : " << id << '\n';
    }
  }
  else
  {
    if (std::holds_alternative<AdminStringRequestHandler>(handler))
    {
      handleAdminStringRequest(
        errors,
        std::get<AdminStringRequestHandler>(handler),
        theReactor,
        theRequest,
        theResponse);
    }
    else if (std::holds_alternative<AdminTableRequestHandler>(handler))
    {
      handleAdminTableRequest(
        errors,
        std::get<AdminTableRequestHandler>(handler),
        theReactor,
        theRequest, theResponse);
    }
    else if (std::holds_alternative<AdminCustomRequestHandler>(handler))
    {
      handleAdminCustomRequest(
        errors,
        std::get<AdminCustomRequestHandler>(handler),
        theReactor,
        theRequest,
        theResponse);
    }
    else
    {
      throw Fmi::Exception(BCP, "INTERNAL ERROR: Unknown admin request handler type");
    }
  }
}

// Check that the handlers are either all bool handlers or a single other handler, true if
// they are bool handlers
bool ContentHandlerMap::checkAdminHandlerTypes(
    const std::map<HandlerTarget, std::shared_ptr<AdminRequestInfo>>& handlers)
{
  bool haveBoolAdminRequests = false;
  bool haveNonBoolAdminRequests = false;
  for (const auto& item : handlers)
  {
    // FIXME: what to do if one handler of several throws an exception?
    const AdminRequestHandler& handler = item.second->handler;
    const bool is_bool_handler = std::holds_alternative<AdminBoolRequestHandler>(handler);
    haveBoolAdminRequests = haveBoolAdminRequests || is_bool_handler;
    haveNonBoolAdminRequests = haveNonBoolAdminRequests || !is_bool_handler;
  }

  if (haveBoolAdminRequests && haveNonBoolAdminRequests)
  {
    // Should never happen due to earlier checks when adding them
    throw Fmi::Exception(BCP, "INTERNAL ERROR: Mixed admin request handlers");
  }

  if (haveNonBoolAdminRequests && handlers.size() > 1)
  {
    // Should never happen due to earlier checks when adding them
    throw Fmi::Exception(BCP, "INTERNAL ERROR: Multiple non-bool admin request handlers");
  }
  return haveBoolAdminRequests;
}

bool ContentHandlerMap::executeAdminRequest(
    const HTTP::Request& theRequest,
    HTTP::Response& theResponse,
    const std::function<bool(const HTTP::Request&, HTTP::Response&)>& authCallback)
{
  try
  {
    // Force stack trace to be generated in case of an exception
    Fmi::Exception::ForceStackTrace force_stack_trace;

    Reactor* reactor = getReactor();
    if (!reactor)
    {
      throw Fmi::Exception(BCP, "INTERNAL ERROR: Reactor not available");
    }

    ReadLock lock(itsContentMutex);

    const std::string resource = theRequest.getResource();
    const bool isInfo = itsAdminHandlerInfo->itsInfoUri && resource == *itsAdminHandlerInfo->itsInfoUri;

    const auto what = theRequest.getParameter("what");
    if (not what)
    {
      theResponse.setStatus(HTTP::Status::bad_request);
      theResponse.setContent("Missing 'what' parameter\n");
      return false;
    }

    // Look for the handler
    const auto it = itsAdminRequestHandlers.find(*what);
    if (it == itsAdminRequestHandlers.end())
    {
      answerUnknownAdminRequest(*reactor, theRequest, theResponse, isInfo, *what);
      return false;
    }

    // Only accept public handlers for info requests
    if (isInfo)
    {
      const bool isPublic = std::any_of(it->second.begin(),
                                        it->second.end(),
                                        [](const auto& item) { return item.second->isPublic; });

      if (not isPublic)
      {
        answerUnknownAdminRequest(*reactor, theRequest, theResponse, isInfo, *what);
        return false;
      }
    }

    // Check whether any of the handlers require authentication
    // Assume that all handlers for the same 'what' require the same authentication
    const bool requiresAuth =
        std::any_of(it->second.begin(),
                    it->second.end(),
                    [](const auto& item) { return item.second->requiresAuthentication; });

    if (requiresAuth && !authenticateAdminRequest(theRequest, theResponse, authCallback))
      return false;

    // Make a local copy before unlocking the mutex
    bool ok = true;
    const std::map<HandlerTarget, std::shared_ptr<AdminRequestInfo>> handlers = it->second;
    const bool haveBoolAdminRequests = checkAdminHandlerTypes(handlers);

    //============================  FIXME  ====================
    // It is not thread safe to unlock theContentMutex here, but otherwise attempt to add
    // or remove content or admin request handlers will cause deadlock.
    //==========================================================
    lock.unlock();

    std::ostringstream errors;

    for (const auto& item : handlers)
    {
      // FIXME: what to do if one handler of several throws an exception?
      if (isInfo && !item.second->isPublic)
      {
        // Skip non-public handlers when /info URI is used
        continue;
      }

      runAdminRequestHandler(errors, ok, *item.second, *reactor, theRequest, theResponse);
    }

    setAdminResponseHeaders(theResponse);

    /* This will need some thought
             if(response.first.size() == 0)
             {
             std::cerr << "Warning: Empty input for request "
             << theRequest.getOriginalQueryString()
             << " from "
             << theRequest.getClientIP()
             << std::endl;
             }
    */
#ifdef MYDEBUG
      std::cout << "Output:" << std::endl << response << std::endl;
#endif

    if (haveBoolAdminRequests)
    {
      theResponse.setStatus(ok ? HTTP::Status::ok : HTTP::Status::internal_server_error);
      theResponse.setContent(errors.str());
    }

    return true;
  }
  catch (...)
  {
    const std::string format = Spine::optional_string(theRequest.getParameter("format"), "debug");
    const bool isdebug = (format == "debug");

    // Catching all exceptions

    Fmi::Exception exception(BCP, "Request processing exception!", nullptr);
    exception.addParameter("URI", theRequest.getURI());
    exception.addParameter("ClientIP", theRequest.getClientIP());
    exception.addParameter("HostName", Spine::HostInfo::getHostName(theRequest.getClientIP()));
    exception.printError();

    if (isdebug)
    {
      // Delivering the exception information as HTTP content
      std::string fullMessage = exception.getHtmlStackTrace();
      theResponse.setContent(fullMessage);
      theResponse.setStatus(Spine::HTTP::Status::ok);
    }
    else
    {
      theResponse.setStatus(Spine::HTTP::Status::bad_request);
    }

    // Adding the first exception information into the response header

    std::string firstMessage = exception.what();
    boost::algorithm::replace_all(firstMessage, "\n", " ");
    if (firstMessage.size() > 300)
      firstMessage.resize(300);
    theResponse.setHeader("X-Admin-Error", firstMessage);
    return false;
  }
}

std::optional<std::string> ContentHandlerMap::getAdminUri() const
{
  return itsAdminHandlerInfo->itsAdminUri;
}

std::optional<std::string> ContentHandlerMap::getInfoUri() const
{
  return itsAdminHandlerInfo->itsInfoUri;
}

std::set<std::string> ContentHandlerMap::getAdminRequestNames(
  bool includeBuiltin,
  bool includeNonPublic) const
{
  std::set<std::string> result;
  ReadLock lock(itsContentMutex);
  for (const auto& item1 : itsAdminRequestHandlers)
  {
    const std::string& what = item1.first;
    for (const auto& item2 : item1.second)
    {
      const HandlerTarget& target = item2.first;
      const std::shared_ptr<AdminRequestInfo>& info = item2.second;
      if (includeNonPublic || info->isPublic)
      {
        const bool is_builtin = std::holds_alternative<NoTarget>(target);
        if ((includeBuiltin || !is_builtin))
        {
          result.insert(what);
        }
      }
    }
  }
  return result;
}

std::unique_ptr<SmartMet::Spine::Table> ContentHandlerMap::getAdminRequests() const
{
  return getAdminRequestsImpl(std::nullopt, false);
}

std::unique_ptr<SmartMet::Spine::Table> ContentHandlerMap::getTargetAdminRequests(HandlerTarget target) const
{
  return getAdminRequestsImpl(target, false);
}

std::unique_ptr<SmartMet::Spine::Table> ContentHandlerMap::getAdminRequestsImpl(
      std::optional<HandlerTarget> target,
      bool publicOnly) const
{
  int y = 0;
  auto result = std::make_unique<SmartMet::Spine::Table>();

  if (publicOnly)
  {
    result->setTitle("Info requests summary");
    result->setNames({"What", "Target", "Description"});
  }
  else
  {
    result->setTitle("Admin requests summary");
    result->setNames({"What", "Target", "Authentication", "Public", "Unique", "Description"});
  }

  ReadLock lock(itsContentMutex);
  for (const auto& item1 : itsAdminRequestHandlers)
  {
    const std::string& what = item1.first;
    for (const auto& item2 : item1.second)
    {
      if (publicOnly && !item2.second->isPublic)
        continue;

      if (target && item2.first != *target)
        continue;

      const std::string& plugin_name = targetName(item2.second->target);
      const std::string& description = item2.second->description;
      const std::string authInfo = item2.second->requiresAuthentication ? "yes" : "no";
      const std::string isPublic = item2.second->isPublic ? "yes" : "no";
      const std::string unique = itsUniqueAdminRequests.count(what) ? "yes" : "no";
      int col = 0;
      result->set(col++, y, what);
      result->set(col++, y, plugin_name);
      if (!publicOnly)
      {
        result->set(col++, y, authInfo);
        result->set(col++, y, isPublic);
        result->set(col++, y, unique);
      }
      result->set(col++, y, description);
      y++;
    }
  }
  return result;
}


bool ContentHandlerMap::addAdminBoolRequestHandler(
    HandlerTarget target,
    const std::string& what,
    AdminRequestAccess access,
    std::function<bool(Reactor&, const HTTP::Request&)> theHandler,
    const std::string& description)
{
  // FIXME: separate parameter for specifying whether request is public
  return addAdminRequestHandlerImpl(target, what, access,
    AdminRequestHandler(theHandler), description);
}


bool ContentHandlerMap::handleAdminBoolRequest(
    std::ostream& errors,
    const AdminBoolRequestHandler& handler,
    Reactor& reactor,
    const HTTP::Request& request)
try
{
  std::ostringstream info;
  return handler(reactor, request);
}
catch (const std::exception& err)
{
  // FIXME: use Fmi::Exception
  errors << "Exception: " << err.what() << '\n';
  return false;
}
catch (...)
{
  errors << "Unknown exception" << '\n';
  return false;
}

namespace
{
// Report the exception being handled to the client and to the log
void handleAdminRequestError(const HTTP::Request& request, HTTP::Response& response)
{
  Fmi::Exception ex(BCP, "Admin request failed!", nullptr);
  ex.addParameter("URI", request.getURI());
  ex.printError();

  response.setStatus(ex.isServiceUnavailable() ? HTTP::Status::service_unavailable
                                               : HTTP::Status::internal_server_error);
  response.setHeader("Content-Type", "text/plain; charset=UTF-8");
  response.setContent(std::string("Admin request failed: ") + ex.getFirstException()->what() + "\n");
}
}  // namespace

bool ContentHandlerMap::addAdminTableRequestHandler(
        HandlerTarget target,
        const std::string& what,
        AdminRequestAccess access,
        std::function<std::unique_ptr<Table>(Reactor&, const HTTP::Request&)> theHandler,
        const std::string& description)
{
  // FIXME: separate parameter for specifying whether request is public
  return addAdminRequestHandlerImpl(target, what, access,
      AdminRequestHandler(theHandler), description);
}

void ContentHandlerMap::handleAdminTableRequest(std::ostream& /*errors*/,
                                                const AdminTableRequestHandler& handler,
                                                Reactor& reactor,
                                                const HTTP::Request& request,
                                                HTTP::Response& response)
try
{
  using namespace SmartMet::Spine;
  std::unique_ptr<Table> result = handler(reactor, request);
  const std::string fmt = optional_string(request.getParameter("format"), result->getDefaultFormat());
  TableFormatterOptions opt;
  std::unique_ptr<TableFormatter> formatter(TableFormatterFactory::create(fmt));
  const std::string formattedResult = formatter->format(*result, {}, request, opt);
  std::string mime = formatter->mimetype() + "; charset=UTF-8";
  response.setHeader("Content-Type", mime);
  response.setContent(formattedResult);
  response.setStatus(HTTP::Status::ok);
}
catch (...)
{
  handleAdminRequestError(request, response);
}


bool ContentHandlerMap::addAdminStringRequestHandler(
        HandlerTarget target,
        const std::string& what,
        AdminRequestAccess access,
        std::function<std::string(Reactor&, const HTTP::Request&)> theHandler,
        const std::string& description)
{
  // FIXME: separate parameter for specifying whether request is public
  return addAdminRequestHandlerImpl(target, what, access,
    AdminRequestHandler(theHandler), description);
}

void ContentHandlerMap::handleAdminStringRequest(std::ostream& /*errors*/,
                                                 const AdminStringRequestHandler& handler,
                                                 Reactor& reactor,
                                                 const HTTP::Request& request,
                                                 HTTP::Response& response)
try
{
  std::string result = handler(reactor, request);
  response.setContent(result);
  response.setStatus(HTTP::Status::ok);
}
catch (...)
{
  handleAdminRequestError(request, response);
}


bool ContentHandlerMap::addAdminCustomRequestHandler(
        HandlerTarget target,
        const std::string& what,
        AdminRequestAccess access,
        std::function<void(Reactor&, const HTTP::Request&, HTTP::Response&)> theHandler,
        const std::string& description)
{
  // FIXME: separate parameter for specifying whether request is public
  return addAdminRequestHandlerImpl(target, what, access,
    AdminRequestHandler(theHandler), description);
}

void ContentHandlerMap::handleAdminCustomRequest(std::ostream& /*errors*/,
                                                 const AdminCustomRequestHandler& handler,
                                                 Reactor& reactor,
                                                 const HTTP::Request& request,
                                                 HTTP::Response& response)
try
{
  handler(reactor, request, response);
}
catch (...)
{
  handleAdminRequestError(request, response);
}

std::unique_ptr<Table> ContentHandlerMap::getLoggingRequest(
    const Reactor& /*reactor*/, const HTTP::Request& /*theRequest*/) const
try
{
  std::unique_ptr<Table> result(new SmartMet::Spine::Table);
  result->setNames({"LoggingStatus"});

  bool isCurrentlyLogging = getLogging();
  if (isCurrentlyLogging)
    result->set(0, 0, "Enabled");
  else
    result->set(0, 0, "Disabled");

  return result;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

bool ContentHandlerMap::setLoggingRequest(const Reactor& /*reactor*/,
                                          const HTTP::Request& theRequest)
{
    // First parse if logging status change is requested
    auto loggingFlag = theRequest.getParameter("status");
    if (!loggingFlag)
      throw Fmi::Exception(BCP, "Logging parameter value not set.");

    const std::string& flag = *loggingFlag;
    // Logging status change requested
    if (flag == "enable")
    {
      setLogging(true);
      return true;
    }
    if (flag == "disable")
    {
      setLogging(false);
      return true;
    }
    throw Fmi::Exception(BCP, "Invalid logging parameter value: " + flag);
}

std::unique_ptr<Table> ContentHandlerMap::serviceInfoRequest(const Reactor& /*unused*/,
                                                             const HTTP::Request& theRequest)
try
{
  // The settings of the request cancellation are shown only through the admin URI
  const auto& adminUri = itsAdminHandlerInfo->itsAdminUri;
  const bool isAdmin = adminUri && theRequest.getResource() == *adminUri;

  std::unique_ptr<Table> result(new SmartMet::Spine::Table);
  result->setTitle("Available services");
  if (isAdmin)
    result->setNames({"   URI   ",
                      "   Is prefix   ",
                      "   Provided by   ",
                      "   Request timeout   ",
                      "   Cancel on disconnect   "});
  else
    result->setNames({"   URI   ", "   Is prefix   ", "   Provided by   "});
  ReadLock lock(itsContentMutex);
  int row = 0;
  for (const auto& item : itsHandlers)
  {
    const std::unique_ptr<HandlerView>& handler = item.second;
    const std::string& name = item.first;
    const SmartMetPlugin* plugin = handler->getPlugin();
    result->set(0, row, name);
    result->set(1, row, (itsUriPrefixes.count(name) ? "yes" : "no"));
    result->set(2, row, (plugin ? plugin->getPluginName() + " plugin" : "<builtin>" ));
    if (isAdmin)
    {
      const auto timeout = handler->getRequestTimeout();
      result->set(3, row, (timeout > 0 ? Fmi::to_string(timeout) : "-"));
      result->set(4, row, (handler->getCancelOnDisconnect() ? "yes" : "no"));
    }
    row++;
  }
  return result;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

bool ContentHandlerMap::setTimeoutRequest(const Reactor& /*unused*/,
                                          const HTTP::Request& theRequest)
try
{
  const auto uri = theRequest.getParameter("uri");
  const auto timeout = theRequest.getParameter("timeout");
  if (!uri || !timeout)
    throw Fmi::Exception(BCP, "Parameters uri and timeout are required");

  int seconds = 0;
  try
  {
    seconds = Fmi::stoi(*timeout);
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Invalid timeout value: " + *timeout);
  }
  if (seconds < 0)
    throw Fmi::Exception(BCP, "The timeout must not be negative");

  ReadLock lock(itsContentMutex);
  const auto pos = itsHandlers.find(*uri);
  if (pos == itsHandlers.end())
    throw Fmi::Exception(BCP, "Unknown URI: " + *uri);
  if (pos->second->getPlugin() == nullptr)
    throw Fmi::Exception(BCP, "The requests to " + *uri + " are not limited");

  pos->second->setRequestTimeout(static_cast<unsigned int>(seconds));
  std::cout << Spine::log_time_str() << " Request timeout of URI " << *uri << " set to "
            << seconds << " seconds" << std::endl;
  return true;
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

Reactor* ContentHandlerMap::getReactor()
{
  // Currently Reactor is class derived from ContentHandlerMap
  return dynamic_cast<Reactor*>(this);
}

ContentHandlerMap::AdminHandlerInfo::AdminHandlerInfo(const Options& options)
try
  : itsInfoUri("/info")  // FIXME: get from configuration instead
{
  maybe_setup_admin_handler(options);
  maybe_setup_info_handler(options);
}
catch (...)
{
  throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

void ContentHandlerMap::AdminHandlerInfo::maybe_setup_admin_handler(const Options& options)
try
{
  std::string uri = "/admin";
  const bool admin_uri_configured = options.itsConfig.lookupValue("admin.uri", uri);

    // Cannot handle admin requests here is no URI is provided
    // One can do this however by registering content handler in some plugin
  if (uri.empty())
    return;

  itsAdminUri = uri;

  if (options.itsConfig.exists("admin.user") ^ options.itsConfig.exists("admin.password"))
  {
    throw Fmi::Exception(BCP,
                         "Config error in " + options.configfile +
                             ": Both admin.user and admin.password or none of them must be "
                             "provided together with admin.uri");
  }

    if (options.itsConfig.exists("admin.user") && options.itsConfig.exists("admin.password"))
    {
      std::string user;
      std::string password;
      options.itsConfig.lookupValue("admin.user", user);
      options.itsConfig.lookupValue("admin.password", password);

      itsAuthenticator.reset(new HTTP::Authentication());
      itsAuthenticator->addUser(user, password);

      itsAdminAuthenticationCallback =
        std::bind(
          &HTTP::Authentication::authenticateRequest,
          itsAuthenticator.get(),
          p::_1,
          p::_2);
    }
    else
    {
      std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_RED
                << " WARNING: No authentication for admin requests provided." << '\n'
                << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
    }

    // Find the ip filters
    std::vector<std::string> filterTokens;
    lookupHostStringSettings(options.itsConfig, filterTokens, "admin.ip_filters");
    // Fail safe: an admin endpoint must never be reachable with no protection at all.
    // If neither an IP filter nor password authentication is configured, default the IP
    // filter to localhost only. Previously this default was applied only for the built-in
    // /admin URI, so configuring a custom admin.uri without ip_filters (and without a
    // password) left the admin endpoints open to every client.
    if (filterTokens.empty() && !itsAdminAuthenticationCallback)
    {
      filterTokens = {"127.0.0.1", "::1"};

      std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_BLUE
                << " Admin request IP filter defaults to localhost only"
                << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
    }
    else if (filterTokens.empty())
    {
      // A password protects only the RequiresAuthentication requests. Private
      // requests (not advertised, no authentication) would otherwise be reachable
      // from anywhere, exposing e.g. the active-requests API-key listing. Default
      // the IP filter to private networks so those requests are not public; set
      // admin.ip_filters explicitly to allow authenticated admin from elsewhere.
      filterTokens = IPFilter::IPFilter::privateNetworks();

      std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_BLUE
                << " Admin request IP filter defaults to private networks"
                << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
    }

    if (!filterTokens.empty())
      itsIPFilter = std::make_shared<IPFilter::IPFilter>(filterTokens);

    if (!admin_uri_configured)
    {
      std::cout << Spine::log_time_str() << ANSI_BOLD_ON << ANSI_FG_BLUE
                << " Admin request URI defaults to /admin"
                << ANSI_BOLD_OFF << ANSI_FG_DEFAULT << std::endl;
    }
}
catch (...)
{
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
}

void ContentHandlerMap::AdminHandlerInfo::maybe_setup_info_handler(const Options& options)
try
{
  (void) options;
  // FIXME: get the URI from the configuration and possibly other settings from configuration
}
catch (...)
{
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
}
