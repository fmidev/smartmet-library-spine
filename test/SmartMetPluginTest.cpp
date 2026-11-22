// ======================================================================
/*!
 * \file
 * \brief Regression tests for class SmartMetPlugin
 */
// ======================================================================

#define BOOST_TEST_MODULE "SmartMetPluginTest"

#include "HTTP.h"
#include "Options.h"
#include "Reactor.h"
#include "SmartMetPlugin.h"
#include <boost/test/included/unit_test.hpp>
#include <stdexcept>
#include <string>

using namespace SmartMet::Spine;

namespace
{
class TestPlugin : public SmartMetPlugin
{
 public:
  const std::string& getPluginName() const override { return itsName; }
  int getRequiredAPIVersion() const override { return SMARTMET_API_VERSION; }

  unsigned long long requests() const { return requestCounter; }
  unsigned long long responses() const { return responseCounter; }

 protected:
  void init() override {}
  void shutdown() override {}
  void requestHandler(Reactor& /* theReactor */,
                      const HTTP::Request& theRequest,
                      HTTP::Response& theResponse) override
  {
    if (theRequest.getParameter("fail"))
      throw std::runtime_error("Request failed");
    theResponse.setStatus(HTTP::Status::ok);
  }

 private:
  const std::string itsName = "Test";
};
}  // namespace

// shutdownPlugin() waits until all the requests have been answered. A request ending in
// an exception must be counted as answered too, or the shutdown never completes.
BOOST_AUTO_TEST_CASE(failed_request_is_counted_as_completed)
{
  Options options;
  options.quiet = true;
  Reactor reactor(options);

  TestPlugin plugin;

  HTTP::Request request;
  request.setResource("/test");
  HTTP::Response response;

  BOOST_CHECK_NO_THROW(plugin.callRequestHandler(reactor, request, response));
  BOOST_CHECK_EQUAL(plugin.requests(), 1U);
  BOOST_CHECK_EQUAL(plugin.responses(), 1U);

  request.setParameter("fail", "1");
  BOOST_CHECK_THROW(plugin.callRequestHandler(reactor, request, response), Fmi::Exception);
  BOOST_CHECK_EQUAL(plugin.requests(), 2U);
  BOOST_CHECK_EQUAL(plugin.responses(), 2U);
}
