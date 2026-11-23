// ======================================================================
/*!
 * \file
 * \brief Regression tests for struct SmartMet::Spine::Options
 */
// ======================================================================

#define BOOST_TEST_MODULE "OptionsTest"

#include "Options.h"
#include <boost/test/included/unit_test.hpp>

using namespace SmartMet::Spine;

// -N and -Q are the short options of the slow pool. The options of the admin pool were
// later given the same letters, after which both letters were rejected as ambiguous.
BOOST_AUTO_TEST_CASE(short_options_of_the_slow_pool)
{
  Options options;
  const char* argv[] = {"smartmetd", "-N", "5", "-Q", "7", "-n", "3", "-q", "9"};
  BOOST_REQUIRE_NO_THROW(options.parseOptions(9, const_cast<char**>(argv)));
  BOOST_CHECK_EQUAL(options.slowpool.minsize, 5U);
  BOOST_CHECK_EQUAL(options.slowpool.maxrequeuesize, 7U);
  BOOST_CHECK_EQUAL(options.fastpool.minsize, 3U);
  BOOST_CHECK_EQUAL(options.fastpool.maxrequeuesize, 9U);
}

BOOST_AUTO_TEST_CASE(long_options_of_the_admin_pool)
{
  Options options;
  const char* argv[] = {"smartmetd", "--adminthreads", "4", "--maxadminrequeuesize", "6"};
  BOOST_REQUIRE_NO_THROW(options.parseOptions(5, const_cast<char**>(argv)));
  BOOST_CHECK_EQUAL(options.adminpool.minsize, 4U);
  BOOST_CHECK_EQUAL(options.adminpool.maxrequeuesize, 6U);
}
