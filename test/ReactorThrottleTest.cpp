// ======================================================================
/*!
 * \file
 * \brief Regression tests for the limit of simultaneous active requests in Reactor
 */
// ======================================================================

#include "HTTP.h"
#include "Options.h"
#include "Reactor.h"
#include <boost/test/included/unit_test.hpp>
#include <chrono>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace boost::unit_test;
using namespace SmartMet::Spine;

test_suite* init_unit_test_suite(int argc, char* argv[])
{
  const char* name = "Reactor active requests limit tester";
  unit_test_log.set_threshold_level(log_messages);
  framework::master_test_suite().p_name.value = name;
  BOOST_TEST_MESSAGE("");
  BOOST_TEST_MESSAGE(name);
  BOOST_TEST_MESSAGE(std::string(std::strlen(name), '='));
  return nullptr;
}

namespace
{
constexpr unsigned int start_limit = 5;
constexpr unsigned int restart_limit = 5;
constexpr unsigned int final_limit = 8;
constexpr unsigned int increase_rate = 2;
constexpr unsigned int high_load_report_interval = 1;  // seconds

// Only one Reactor can be used in a process: shutdown is a global state
Reactor& test_reactor()
{
  static Options options;
  options.quiet = true;
  options.throttle.start_limit = start_limit;
  options.throttle.restart_limit = restart_limit;
  options.throttle.limit = final_limit;
  options.throttle.increase_rate = increase_rate;
  options.throttle.high_load_report_interval = high_load_report_interval;
  static Reactor reactor(options);
  return reactor;
}

const HTTP::Request& test_request()
{
  static auto parsed = HTTP::parseOneRequest("GET /test HTTP/1.1\r\n\r\n");
  BOOST_REQUIRE(parsed.status == HTTP::ParsingStatus::COMPLETE);
  return *parsed.request;
}

// One request finishes successfully and a new one takes its place
void replace_one(Reactor& reactor, std::vector<std::size_t>& keys)
{
  reactor.removeActiveRequest(keys.back(), HTTP::Status::ok);
  keys.pop_back();
  keys.push_back(reactor.insertActiveRequest(test_request()));
}

void insert(Reactor& reactor, std::vector<std::size_t>& keys, unsigned int count)
{
  for (unsigned int i = 0; i < count; i++)
    keys.push_back(reactor.insertActiveRequest(test_request()));
}

// Unsuccessful requests do not raise the limit
void remove(Reactor& reactor,
            std::vector<std::size_t>& keys,
            unsigned int count,
            HTTP::Status status = HTTP::Status::ok)
{
  for (unsigned int i = 0; i < count; i++)
  {
    reactor.removeActiveRequest(keys.back(), status);
    keys.pop_back();
  }
}
}  // namespace

// Check the high load flag, telling what went wrong if it is not as expected. A macro so that
// a failure is reported at the line of the check.
#define CHECK_LOAD(reactor, keys, expected, reason)                                   \
  BOOST_CHECK_MESSAGE((reactor).isLoadHigh() == (expected),                           \
                      "With " << (keys).size() << " active requests the load should " \
                              << ((expected) ? "" : "not ") << "be high: " << (reason))

BOOST_AUTO_TEST_CASE(limit_rises_under_load_after_start_and_drops_later)
{
  BOOST_TEST_MESSAGE("+ [Reactor] Active requests limit under load after the start and later");

  Reactor& reactor = test_reactor();
  std::vector<std::size_t> keys;

  // The start limit is reached

  insert(reactor, keys, start_limit - 1);
  BOOST_CHECK_EQUAL(reactor.activeRequestCount(), keys.size());
  CHECK_LOAD(reactor, keys, false, "the start limit has not been reached");
  insert(reactor, keys, 1);
  CHECK_LOAD(reactor, keys, true, "the start limit has been reached");

  // The load stays at the limit: every finished request is replaced at once. The successful
  // requests must still raise the limit up to its final value.

  for (unsigned int i = 0; i < (final_limit - start_limit) * increase_rate; i++)
    replace_one(reactor, keys);

  const std::string not_risen =
      "the limit did not rise from the start limit to the final limit while the load stayed "
      "at the limit after the start";
  CHECK_LOAD(reactor, keys, false, not_risen);
  insert(reactor, keys, final_limit - start_limit - 1);
  CHECK_LOAD(reactor, keys, false, not_risen);
  insert(reactor, keys, 1);
  CHECK_LOAD(reactor, keys, true, "the final limit has been reached");

  // Reaching the final limit drops the limit to the restart limit. Requests that do not raise
  // the limit are used to see where it is.

  const std::string not_dropped =
      "the limit was not dropped to the restart limit when the final limit was reached";
  remove(reactor, keys, final_limit - restart_limit, HTTP::Status::not_modified);
  CHECK_LOAD(reactor, keys, true, not_dropped);
  remove(reactor, keys, 1, HTTP::Status::not_modified);
  CHECK_LOAD(reactor, keys, false, not_dropped);

  // After the start the limit does not rise while the load stays at the limit

  insert(reactor, keys, 1);
  CHECK_LOAD(reactor, keys, true, "the restart limit has been reached");
  for (unsigned int i = 0; i < 4 * increase_rate; i++)
  {
    replace_one(reactor, keys);
    if (!reactor.isLoadHigh())
    {
      CHECK_LOAD(reactor,
                 keys,
                 true,
                 "the limit rose above the restart limit while the load stayed at the limit "
                 "after the final limit had been reached");
      break;
    }
  }

  const auto requests = reactor.tryGetActiveRequests();
  BOOST_REQUIRE(requests);
  BOOST_CHECK_EQUAL(requests->size(), reactor.activeRequestCount());

  const auto expected = reactor.completedRequestCount() + keys.size();
  remove(reactor, keys, keys.size());
  BOOST_CHECK_EQUAL(reactor.completedRequestCount(), expected);
  BOOST_CHECK_EQUAL(reactor.activeRequestCount(), 0U);
  CHECK_LOAD(reactor, keys, false, "no requests are active");
}

// The active requests are printed to stderr when requests are rejected, but not more often
// than the configured interval
BOOST_AUTO_TEST_CASE(active_requests_report_is_rate_limited)
{
  BOOST_TEST_MESSAGE("+ [Reactor] Active requests report is rate limited");

  Reactor& reactor = test_reactor();

  static auto parsed = HTTP::parseOneRequest("GET /slow?param=value HTTP/1.1\r\n\r\n");
  BOOST_REQUIRE(parsed.status == HTTP::ParsingStatus::COMPLETE);
  const auto key = reactor.insertActiveRequest(*parsed.request);

  std::ostringstream output;
  auto* old_buffer = std::cerr.rdbuf(output.rdbuf());

  const bool first = reactor.reportActiveRequests("Test queue was full");
  const std::string first_output = output.str();
  const bool second = reactor.reportActiveRequests("Test queue was full");
  const std::string second_output = output.str();
  std::this_thread::sleep_for(std::chrono::milliseconds(1000 * high_load_report_interval + 100));
  const bool third = reactor.reportActiveRequests("Test queue was full");
  const std::string third_output = output.str();

  std::cerr.rdbuf(old_buffer);
  reactor.removeActiveRequest(key, HTTP::Status::ok);

  BOOST_CHECK_MESSAGE(first, "the first report must be printed");
  BOOST_CHECK_MESSAGE(first_output.find("Test queue was full") != std::string::npos,
                      "the reason is missing from the report: " << first_output);
  BOOST_CHECK_MESSAGE(first_output.find("/slow?param=value") != std::string::npos,
                      "the URL of the active request is missing from the report: " << first_output);
  BOOST_CHECK_MESSAGE(
      first_output.find(" s  ") != std::string::npos,
      "the duration of the active request is missing from the report: " << first_output);
  BOOST_CHECK_MESSAGE(!second, "a report within the interval must not be printed");
  BOOST_CHECK_EQUAL(second_output, first_output);
  BOOST_CHECK_MESSAGE(third, "a report must be printed again after the interval has passed");
  BOOST_CHECK_MESSAGE(third_output.size() > first_output.size(), "the second report is missing");
}
