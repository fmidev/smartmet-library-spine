#include "PluginTest.h"
#include <boost/program_options.hpp>
#include <macgyver/DebugTools.h>
#include <macgyver/PostgreSQLConnection.h>
#include <macgyver/StaticCleanup.h>
#include <iostream>
#include <optional>
#include <sstream>
#include <thread>
#include <csignal>
#include <unistd.h>
#include <fontconfig/fontconfig.h>
#include <gis/GdalRegister.h>

using namespace std;

namespace
{
void prelude(
  SmartMet::Spine::Reactor& reactor,
  const std::optional<std::string>& handler_path)
{
  try
  {
    if (handler_path)
    {
      // Wait for plugin to be available
      int timeout = 300;
      while (!reactor.getPluginName(*handler_path) && (--timeout >= 0))
      {
        std::this_thread::sleep_for(std::chrono::seconds(1));
      }

      if (timeout < 0)
      {
        std::cout << "### Available handlers" << std::endl;
        reactor.dumpURIs(std::cout);
        std::cout << "### Expected: " << *handler_path << std::endl;
        throw Fmi::Exception::Trace(BCP, "Timed out waiting for plugin to start");
      }

      cout << endl
           << "Testing " << *reactor.getPluginName(*handler_path) << "  plugin" << std::endl
           << "============================" << std::endl;
    }
    else
    {
      using namespace SmartMet::Spine;
      // FIXME: get actual admin handler path from config instead of hardcoding it here
      const std::string& request = "GET /admin?what=waitforready HTTP/1.0\r\n\r\n";
      auto [status, req] = HTTP::parseRequest(request);
      if (status != HTTP::ParsingStatus::COMPLETE)
      {
        throw Fmi::Exception::Trace(BCP, "Failed to parse request: " + request);
      }
      // A local admin request, like the test requests (see PluginTest::run): the
      // admin IP filter accepts only local and private networks by default
      req->setClientIP("127.0.0.1");
      std::cout << "Wait for Reactor initialization to be done"
      //  << " by sending request " << request
        << std::endl;
      auto *handlerView = reactor.getHandlerView(*req);
      if (!handlerView)
      {
        std::cout << "### Available handlers" << std::endl;
        reactor.dumpURIs(std::cout);
        std::cout << "### Expected: /admin?what=waitforready" << std::endl;
        throw Fmi::Exception::Trace(BCP, "Failed to find handler for request: " + request);
      }
      HTTP::Response response;
      handlerView->handle(reactor, *req, response);
      if (response.getStatus() != HTTP::Status::ok)
      {
        std::cout << "### Response status: " << response.getStatus() << std::endl;
        std::cout << "### Response content: " << response.getContent() << std::endl;
        throw Fmi::Exception::Trace(BCP, "Failed to wait for Reactor initialization: " + response.getContent());
      }


      if (response.getContent().substr(0, 9) != "ready in ")
      {
        std::cout << "### Response content: " << response.getContent() << std::endl;
        throw Fmi::Exception::Trace(BCP, "Failed to wait for Reactor initialization: " + response.getContent());
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Prelude failed!", nullptr);
  }
}

[[noreturn]] void alarm_handler(int /*unused*/)
{
  // Not std::cerr: it is not async-signal-safe, and its output may be captured by
  // the thread which happens to handle the signal (see PluginTest.cpp)
  const char msg[] = "\nTimeout: test terminated\n\n";
  (void)!write(STDERR_FILENO, msg, sizeof(msg) - 1);
  abort();
}
}  // namespace

struct FontConfigInit
{
    FontConfigInit()
    {
        FcInit();
    }

    ~FontConfigInit()
    {
        FcFini();
    }
};

namespace
{
FontConfigInit fcInit;
}  // namespace

#define nm_help "help"
#define nm_config "reactor-config"
#define nm_input "input-dir"
#define nm_expected "expected-output-dir"
#define nm_failures "failures-dir"
#define nm_filter "filter"
#define nm_threads "num-threads"
#define nm_ignore "ignore"
#define nm_timeout "timeout"
#define nm_handler "handler"
#define nm_force_stack_trace "force-stack-trace"
#define nm_tolerance "tolerance"
#define nm_min_psnr "min-psnr"
#define nm_warn_psnr "warn-psnr"

int main(int argc, char* argv[])
{
  Fmi::Exception::ForceStackTrace force_stack_trace;

  Fmi::StaticCleanup::AtExit cleanup;

  // NOLINTNEXTLINE(concurrency-mt-unsafe): set at startup before any threads are started
  if (std::setlocale(LC_ALL, "en_US.UTF-8") == nullptr)
  {
    std::cerr << "Failed to set locale en_US.UTF-8\n";
    return 1;
  }

  Fmi::Database::PostgreSQLConnection::disableReconnect();

  try
  {
    namespace po = boost::program_options;

    po::options_description desc("Allowed options");

    Fmi::gdalRegisterAll();

    // clang-format off
    desc.add_options()
        (nm_help ",h", "Show this help message")
        (nm_handler ",H", po::value<std::string>(), "Handler path (for example '/wfs'")
        (nm_config ",c", po::value<std::string>(), "Reactor config file")
        (nm_input ",i", po::value<std::string>(), "Tests input directory (default 'input')")
        (nm_expected ",e", po::value<std::string>(), "Expected output directory (default 'output')")
        (nm_failures ",f", po::value<std::string>(), "Directory where to write actual output in case of failures (default value 'failures')")
        (nm_threads ",n", po::value<int>(), "Number of threads (default 10)")
        (nm_ignore ",I", po::value<std::vector<std::string> >(), "Optional parameter to specify files containing lists of tests to be skipped. File .testignore from input directory is used of none specified. May be provided 0 or more times")
        (nm_timeout, po::value<unsigned>(), "Timeout of entire test run in seconds (missing or value  0 means no timeout")
        (nm_filter, po::value<std::string>(), "Filter for test names to include(regex pattern,\n"
                                               "all tests not excluded by ignore lists are included by default)")
        (nm_tolerance, po::value<double>()->default_value(1e-9),
                       "Tolerance of numbers in JSON responses: |a-b| <= tolerance * max(1,|a|,|b|).\n"
                       "Integers must match exactly, as must strings even if they contain numbers.")
        (nm_min_psnr, po::value<double>()->default_value(30),
                      "Smallest accepted PSNR (dB) of image responses which differ from the expected image.\n"
                      "The smaller the difference is, the larger is the PSNR. SVG is compared as text.")
        (nm_warn_psnr, po::value<double>()->default_value(50),
                       "Accepted images with a smaller PSNR (dB) than this are marked with WARN")
        (nm_force_stack_trace, "Force stack trace on all exceptions including those for which output or stack trace\n"
                               "is disabled (for debugging)")
        ;
    // clang-format on

    po::variables_map opt;
    po::store(po::parse_command_line(argc, argv, desc), opt);

    po::notify(opt);

    if (opt.count(nm_help))
    {
      std::cout << desc << std::endl;
      return 1;
    }

    SmartMet::Spine::Options options;
    if (opt.count(nm_config))
    {
      options.configfile = opt[nm_config].as<std::string>();
    }
    else
    {
      throw Fmi::Exception::Trace(BCP,
                                  "Mandatory command line option --reactor-config (or -c) missing");
    }
    options.quiet = true;
    options.defaultlogging = false;
    options.accesslogdir = "/tmp";

    if (Fmi::tracerPid())
    {
      if (signal(SIGALRM, SIG_IGN) == SIG_ERR)
        throw Fmi::Exception(BCP, "Failed to ignore SIGALRM");
    }
    else
    {
      if (signal(SIGALRM, alarm_handler) == SIG_ERR)
        throw Fmi::Exception(BCP, "Failed to et SIGALRM handler");
    }

    if (opt.count(nm_force_stack_trace))
    {
      Fmi::Exception::global_force_stack_trace = true;
    }

    try
    {
      SmartMet::Spine::PluginTest tester;
      SmartMet::Spine::PreludeFunction prelude_funct;
      if (opt.count(nm_input))
      {
        tester.setInputDir(opt[nm_input].as<std::string>());
      }
      if (opt.count(nm_timeout))
      {
        alarm(opt[nm_timeout].as<unsigned>());
      }
      if (opt.count(nm_expected))
      {
        tester.setOutputDir(opt[nm_expected].as<std::string>());
      }
      if (opt.count(nm_filter))
      {
        tester.setFilter(opt[nm_filter].as<std::string>());
      }
      if (opt.count(nm_failures))
      {
        tester.setFailDir(opt[nm_failures].as<std::string>());
      }
      tester.setTolerance(opt[nm_tolerance].as<double>());
      SmartMet::Spine::ImageCompare::Limits image_limits;
      image_limits.error = opt[nm_min_psnr].as<double>();
      image_limits.warning = opt[nm_warn_psnr].as<double>();
      tester.setImageLimits(image_limits);
      if (opt.count(nm_threads))
      {
        tester.setNumberOfThreads(opt[nm_threads].as<int>());
      }
      if (opt.count(nm_ignore))
      {
        auto ignore_lists = opt[nm_ignore].as<std::vector<std::string> >();
        for (const auto& fn : ignore_lists)
          tester.addIgnoreList(fn);
      }

      std::optional<std::string> handler_path;
      if (opt.count(nm_handler))
      {
        handler_path = opt[nm_handler].as<std::string>();
      }

      prelude_funct = [handler_path](SmartMet::Spine::Reactor& reactor)
                      {
                        prelude(reactor, handler_path);
                      };

      return tester.run(options, prelude_funct);
    }
    catch (const libconfig::ParseException& err)
    {
      std::ostringstream msg;
      msg << "Exception '" << Fmi::current_exception_type()
          << "' thrown while parsing configuration file " << options.configfile << "' at line "
          << err.getLine() << ": " << err.getError();
      throw Fmi::Exception(BCP, msg.str());
    }
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Operation failed!", nullptr);
  }

}
