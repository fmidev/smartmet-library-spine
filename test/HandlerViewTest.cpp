// ======================================================================
/*!
 * \file
 * \brief Regression tests for class SmartMet::Spine::HandlerView
 */
// ======================================================================

#define BOOST_TEST_MODULE "HandlerViewTest"

#include "HTTP.h"
#include "HandlerView.h"
#include "LogRange.h"
#include "OTelOptions.h"
#include "Options.h"
#include "Reactor.h"
#include <boost/test/included/unit_test.hpp>
#include <filesystem>
#include <iterator>
#include <string>
#include <unistd.h>

using namespace SmartMet::Spine;

namespace
{
void ok_handler(Reactor& /* theReactor */,
                const HTTP::Request& /* theRequest */,
                HTTP::Response& theResponse)
{
  theResponse.setStatus(HTTP::Status::ok);
}

// Only one Reactor can be used in a process: shutdown is a global state
Reactor& test_reactor()
{
  static Options options;
  options.quiet = true;
  static Reactor reactor(options);
  return reactor;
}

// Handle the request with logging enabled and return the number of logged requests
std::size_t count_logged_requests(Reactor& reactor, const std::string& request_line)
{
  const auto dir = std::filesystem::temp_directory_path() /
                   ("smartmet-spine-handlerviewtest-" + std::to_string(getpid()));
  std::filesystem::remove_all(dir);

  std::size_t count = 0;
  {
    HandlerView view(ok_handler, nullptr, nullptr, "/test", true, false, {}, dir.string(), {});

    auto parsed = HTTP::parseOneRequest(request_line + " HTTP/1.1\r\n\r\n");
    BOOST_REQUIRE(parsed.status == HTTP::ParsingStatus::COMPLETE);

    HTTP::Response response;
    BOOST_CHECK(view.handle(reactor, *parsed.request, response));
    BOOST_CHECK(response.getStatus() == HTTP::Status::ok);

    auto range = view.getLoggedRequests();
    count = std::distance(range.begin(), range.end());
  }

  std::filesystem::remove_all(dir);
  return count;
}
}  // namespace

BOOST_AUTO_TEST_CASE(requests_are_logged)
{
  Reactor& reactor = test_reactor();

  BOOST_CHECK_EQUAL(count_logged_requests(reactor, "GET /test?fmi-apikey=a"), 1U);

  // A repeated API key makes reading the key fail, but the request has been served by then
  // and must be logged too
  BOOST_CHECK_EQUAL(count_logged_requests(reactor, "GET /test?fmi-apikey=a&fmi-apikey=b"), 1U);
}

// Optional whitespace is allowed before the parameters of a media type (RFC 9110)
BOOST_AUTO_TEST_CASE(post_content_type_with_whitespace)
{
  Reactor& reactor = test_reactor();

  const auto dir = std::filesystem::temp_directory_path() /
                   ("smartmet-spine-handlerviewtest-" + std::to_string(getpid()));
  std::filesystem::remove_all(dir);
  {
    HandlerView view(
        ok_handler, nullptr, nullptr, "/test", false, false, {"application/json"}, dir.string(), {});

    for (const std::string type : {"application/json; charset=utf-8",
                                   "application/json ; charset=utf-8",
                                   "application/x-www-form-urlencoded ; charset=UTF-8"})
    {
      auto parsed = HTTP::parseOneRequest("POST /test HTTP/1.1\r\nContent-Type: " + type +
                                          "\r\nContent-Length: 2\r\n\r\n{}");
      BOOST_REQUIRE(parsed.status == HTTP::ParsingStatus::COMPLETE);

      HTTP::Response response;
      view.handle(reactor, *parsed.request, response);
      BOOST_CHECK_MESSAGE(response.getStatus() == HTTP::Status::ok,
                          "Content-Type '" << type << "' gave status "
                                           << static_cast<int>(response.getStatus()));
    }
  }
  std::filesystem::remove_all(dir);
}

// RFC 9110: a recognized method the resource does not support is answered with 405 and Allow
BOOST_AUTO_TEST_CASE(unsupported_methods)
{
  Reactor& reactor = test_reactor();

  const auto dir = std::filesystem::temp_directory_path() /
                   ("smartmet-spine-handlerviewtest-" + std::to_string(getpid()));
  std::filesystem::remove_all(dir);
  {
    HandlerView view(ok_handler, nullptr, nullptr, "/test", false, false, {}, dir.string(), {});

    for (const std::string method : {"PUT", "DELETE", "PATCH"})
    {
      auto parsed =
          HTTP::parseOneRequest(method + " /test HTTP/1.1\r\nContent-Length: 2\r\n\r\n{}");
      BOOST_REQUIRE(parsed.status == HTTP::ParsingStatus::COMPLETE);
      BOOST_CHECK_EQUAL(parsed.request->getMethodString(), method);

      HTTP::Response response;
      BOOST_CHECK(view.handle(reactor, *parsed.request, response));
      BOOST_CHECK(response.getStatus() == HTTP::Status::method_not_allowed);
      BOOST_CHECK_EQUAL(response.getHeader("Allow").value_or(""), "GET, HEAD, POST, OPTIONS");
    }
  }
  std::filesystem::remove_all(dir);
  BOOST_CHECK(HTTP::parseOneRequest("BREW /test HTTP/1.1\r\n\r\n").status ==
              HTTP::ParsingStatus::FAILED);
}
