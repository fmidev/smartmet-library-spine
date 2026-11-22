// ======================================================================
/*!
 * \file
 * \brief Regression tests for class SmartMet::Spine::AccessLogger
 */
// ======================================================================

#define BOOST_TEST_MODULE "AccessLoggerTest"

#include "AccessLogger.h"
#include "LoggedRequest.h"
#include <boost/test/included/unit_test.hpp>
#include <macgyver/DateTime.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace SmartMet::Spine;

namespace
{
// Log one request with the given API key and return the lines written to the access log
std::vector<std::string> log_with_apikey(const std::string& apikey)
{
  const auto dir = std::filesystem::temp_directory_path() /
                   ("smartmet-spine-accessloggertest-" + std::to_string(getpid()));
  std::filesystem::remove_all(dir);

  {
    AccessLogger logger("/test", dir.string());
    logger.start();
    const Fmi::DateTime endtime(Fmi::Date(2026, 1, 2), Fmi::TimeDuration(3, 4, 5));
    logger.log(LoggedRequest("/test?x=1",
                             endtime,
                             Fmi::Seconds(1),
                             "200",
                             "127.0.0.1",
                             "GET",
                             "1.1",
                             10,
                             "-",
                             apikey));
    logger.flush();
    logger.stop();
  }

  std::vector<std::string> lines;
  std::ifstream in(dir / "test-access-log");
  std::string line;
  while (std::getline(in, line))
    lines.push_back(line);

  std::filesystem::remove_all(dir);
  return lines;
}
}  // namespace

BOOST_AUTO_TEST_CASE(plain_apikey)
{
  auto lines = log_with_apikey("abc-123_XYZ");
  BOOST_REQUIRE_EQUAL(lines.size(), 1U);
  BOOST_CHECK_EQUAL(lines[0],
                    "127.0.0.1 - - [2026-01-02T03:04:05] \"GET /test?x=1 HTTP/1.1\" 200 "
                    "[2026-01-02T03:04:04] 1000 10 - abc-123_XYZ");
}

// The API key is a percent-decoded request parameter. It must not be able to add lines or
// fields to the access log.
BOOST_AUTO_TEST_CASE(apikey_with_line_feed_and_spaces)
{
  auto lines = log_with_apikey("x\n10.0.0.1 - - [FORGED]\r\"y\"");
  BOOST_REQUIRE_EQUAL(lines.size(), 1U);
  BOOST_CHECK_EQUAL(lines[0],
                    "127.0.0.1 - - [2026-01-02T03:04:05] \"GET /test?x=1 HTTP/1.1\" 200 "
                    "[2026-01-02T03:04:04] 1000 10 - "
                    "x%0A10.0.0.1%20-%20-%20[FORGED]%0D%22y%22");
}
