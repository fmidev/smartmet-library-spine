#include "Value.h"
#include <boost/test/included/unit_test.hpp>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <libconfig.h++>
#include <optional>
#include <string>
#include <typeinfo>

using namespace boost::unit_test;
using SmartMet::Spine::Value;

test_suite* init_unit_test_suite(int argc, char* argv[])
{
  const char* name = "Value tester";
  unit_test_log.set_threshold_level(log_messages);
  framework::master_test_suite().p_name.value = name;
  BOOST_TEST_MESSAGE("");
  BOOST_TEST_MESSAGE(name);
  BOOST_TEST_MESSAGE(std::string(std::strlen(name), '='));
  return NULL;
}

BOOST_AUTO_TEST_SUITE(brainstorm_value_tests)

BOOST_AUTO_TEST_CASE(test_boolean_value)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing boolean value");

  Value v1;
  bool t1 = true;

  v1.set_bool(false);
  BOOST_CHECK_NO_THROW(t1 = v1.get_bool());
  BOOST_CHECK(not t1);
  BOOST_CHECK_EQUAL(std::string("false"), v1.to_string());
  BOOST_CHECK(not v1.get<bool>());

  v1.set_bool(true);
  BOOST_CHECK_NO_THROW(t1 = v1.get_bool());
  BOOST_CHECK(v1.is<bool>());
  BOOST_CHECK(t1);
  BOOST_CHECK_EQUAL(std::string("true"), v1.to_string());

  BOOST_CHECK(not v1.is<int64_t>());
  BOOST_CHECK_THROW(v1.get_int(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_uint(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_double(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_ptime(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_string(), Fmi::Exception);

  BOOST_CHECK(v1.get<bool>());
}

BOOST_AUTO_TEST_CASE(test_int_value)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing integer value");

  Value v1;
  int64_t i1 = 0;
  bool b1 = false;
  uint64_t u1 = 0;
  double d1;

  v1.set_int(345);
  BOOST_CHECK_NO_THROW(b1 = v1.get_bool());
  BOOST_CHECK(b1);
  BOOST_CHECK_NO_THROW(i1 = v1.get_int());
  BOOST_CHECK_EQUAL((int)i1, 345);
  BOOST_CHECK_NO_THROW(u1 = v1.get_uint());
  BOOST_CHECK_EQUAL((int)u1, 345);
  BOOST_CHECK_NO_THROW(d1 = v1.get_double());
  BOOST_CHECK_CLOSE(d1, 345, 1e-12);
  BOOST_CHECK_THROW(v1.get_ptime(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_string(), Fmi::Exception);
  BOOST_CHECK_EQUAL(std::string("345"), v1.to_string());
  BOOST_CHECK_EQUAL(345, (int)v1.get<int64_t>());

  v1.set_int(0);
  BOOST_CHECK_NO_THROW(b1 = v1.get_bool());
  BOOST_CHECK(not b1);
  BOOST_CHECK_NO_THROW(i1 = v1.get_int());
  BOOST_CHECK_EQUAL((int)i1, 0);
  BOOST_CHECK_NO_THROW(u1 = v1.get_uint());
  BOOST_CHECK_EQUAL((int)u1, 0);
  BOOST_CHECK_NO_THROW(d1 = v1.get_double());
  BOOST_CHECK_CLOSE(d1, 0.0, 1e-12);
  BOOST_CHECK_EQUAL(std::string("0"), v1.to_string());

  v1.set_int(-963);
  BOOST_CHECK_NO_THROW(b1 = v1.get_bool());
  BOOST_CHECK(b1);
  BOOST_CHECK_NO_THROW(i1 = v1.get_int());
  BOOST_CHECK_EQUAL((int)i1, -963);
  BOOST_CHECK_THROW(u1 = v1.get_uint(), Fmi::Exception);
  BOOST_CHECK_NO_THROW(d1 = v1.get_double());
  BOOST_CHECK_CLOSE(d1, -963, 1e-12);
  BOOST_CHECK_EQUAL(std::string("-963"), v1.to_string());
}

BOOST_AUTO_TEST_CASE(test_uint_value)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing unsigned integer value");

  Value v1, v2, v3;
  int64_t i1 = -1;
  bool b1 = false;
  uint64_t u1;
  double d1;

  v1.set_uint(345);
  BOOST_CHECK_NO_THROW(b1 = v1.get_bool());
  BOOST_CHECK(b1);
  BOOST_CHECK_NO_THROW(i1 = v1.get_int());
  BOOST_CHECK_EQUAL((int)i1, 345);
  BOOST_CHECK_NO_THROW(u1 = v1.get_uint());
  BOOST_CHECK_EQUAL((int)u1, 345);
  BOOST_CHECK_NO_THROW(d1 = v1.get_double());
  BOOST_CHECK_CLOSE(d1, 345, 1e-12);
  BOOST_CHECK_THROW(v1.get_ptime(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_string(), Fmi::Exception);
  BOOST_CHECK_EQUAL(std::string("345"), v1.to_string());
  BOOST_CHECK_EQUAL(345, (int)v1.get<uint64_t>());

  v2.set_uint(0);
  BOOST_CHECK_NO_THROW(b1 = v2.get_bool());
  BOOST_CHECK(not b1);
  BOOST_CHECK_NO_THROW(i1 = v2.get_int());
  BOOST_CHECK_EQUAL((int)i1, 0);
  BOOST_CHECK_NO_THROW(u1 = v2.get_uint());
  BOOST_CHECK_EQUAL((int)u1, 0);
  BOOST_CHECK_NO_THROW(d1 = v2.get_double());
  BOOST_CHECK_CLOSE(d1, 0.0, 1e-12);
  BOOST_CHECK_EQUAL(std::string("0"), v2.to_string());

  const uint64_t x1 = 0xFFFFFFFF00000000LLU;
  v3.set_uint(x1);
  BOOST_CHECK_NO_THROW(b1 = v3.get_bool());
  BOOST_CHECK(b1);
  BOOST_CHECK_THROW(v3.get_int(), Fmi::Exception);
  BOOST_CHECK_NO_THROW(u1 = v3.get_uint());
  BOOST_CHECK_EQUAL(u1, x1);
  BOOST_CHECK_NO_THROW(d1 = v3.get_double());
}

BOOST_AUTO_TEST_CASE(test_double_value)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing double value");

  Value v1;
  const double d0 = 234.56;
  double d1;

  v1.set_double(234.56);
  BOOST_CHECK_THROW(v1.get_bool(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_int(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_uint(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_ptime(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_string(), Fmi::Exception);
  BOOST_CHECK_NO_THROW(d1 = v1.get_double());
  BOOST_CHECK_CLOSE(d1, d0, 1e-10);
  BOOST_CHECK_CLOSE(234.56, v1.get<double>(), 1e-10);

  v1.set_double(M_PI);
  BOOST_CHECK_EQUAL(std::string("3.141592653589"), v1.to_string().substr(0, 14));
}

BOOST_AUTO_TEST_CASE(test_ptime_value)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing Fmi::DateTime value");

  Value v1;
  const Fmi::DateTime now = Fmi::SecondClock::universal_time();
  Fmi::DateTime t1;
  v1.set_ptime(now);
  BOOST_CHECK_THROW(v1.get_bool(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_int(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_uint(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_double(), Fmi::Exception);
  BOOST_CHECK_THROW(v1.get_string(), Fmi::Exception);
  BOOST_CHECK_NO_THROW(t1 = v1.get_ptime());
  BOOST_CHECK(t1 == now);
  BOOST_CHECK(now == v1.get<Fmi::DateTime>());

  v1.set_ptime(Fmi::date_time::time_from_string("2012-10-29 17:20:19"));
  BOOST_CHECK_EQUAL(std::string("20121029T172019Z"), v1.to_string());
}

BOOST_AUTO_TEST_CASE(test_string_values)
{
  const Fmi::DateTime now = Fmi::SecondClock::universal_time();

  BOOST_TEST_MESSAGE("+ [Value] Testing string value");

  int64_t i1;
  uint64_t u1;
  double d1;
  std::string s1;
  Fmi::DateTime t1;

  Value v1;
  v1.set_string("123");
  BOOST_CHECK_NO_THROW(i1 = v1.get_int());
  BOOST_CHECK_EQUAL(i1, 123);
  BOOST_CHECK_NO_THROW(u1 = v1.get_uint());
  BOOST_CHECK_EQUAL(u1, 123U);
  BOOST_CHECK_NO_THROW(d1 = v1.get_double());
  BOOST_CHECK_CLOSE(d1, 123.0, 1e-10);
  BOOST_CHECK_NO_THROW(s1 = v1.get_string());
  BOOST_CHECK_EQUAL(s1, std::string("123"));
  BOOST_CHECK_EQUAL(std::string("123"), v1.get<std::string>());
  // BOOST_CHECK_THROW(v1.get_ptime(), Fmi::Exception);

  Value v2;
  v2.set_string("345.67");
  BOOST_CHECK_THROW(v2.get_int(), Fmi::Exception);
  BOOST_CHECK_THROW(v2.get_uint(), Fmi::Exception);
  BOOST_CHECK_NO_THROW(d1 = v2.get_double());
  BOOST_CHECK_CLOSE(d1, 345.67, 1e-10);
  BOOST_CHECK_THROW(v2.get_ptime(), Fmi::Exception);

  Value v3;
  v3.set_string(Fmi::to_iso_string(now));
  BOOST_CHECK_NO_THROW(t1 = v3.get_ptime());
  BOOST_CHECK(t1 == now);
}

BOOST_AUTO_TEST_CASE(test_point_value)
{
  using SmartMet::Spine::Point;

  BOOST_TEST_MESSAGE("+ [Value] Testing parsing SmartMet::Spine::Point from string");

  const char* src1 = "24.0,61.0";
  const char* src2 = "25.0,66.1,EPSG:4258";

  std::string s;
  Point p, p2;

  BOOST_REQUIRE_NO_THROW(p.parse_string(src1));
  BOOST_CHECK_CLOSE(p.x, 24.0, 1e-10);
  BOOST_CHECK_CLOSE(p.y, 61.0, 1e-10);
  BOOST_CHECK_EQUAL(p.crs, "");

  BOOST_REQUIRE_NO_THROW(p.parse_string(src2));
  BOOST_CHECK_CLOSE(p.x, 25.0, 1e-10);
  BOOST_CHECK_CLOSE(p.y, 66.1, 1e-10);
  BOOST_CHECK_EQUAL(p.crs, "EPSG:4258");

  Point p3 = p;
  BOOST_CHECK(p == p);
  BOOST_CHECK(p == p3);

  Value value(p);
  BOOST_REQUIRE_NO_THROW(p2 = value.get_point());
  BOOST_REQUIRE_NO_THROW(value.dump_to_string());

  BOOST_REQUIRE_NO_THROW(s = value.to_string());
  BOOST_CHECK_EQUAL(s, std::string("25 66.1 EPSG:4258"));
  BOOST_CHECK(p == p2);
}

BOOST_AUTO_TEST_CASE(test_bounding_box_value)
{
  using SmartMet::Spine::BoundingBox;

  BOOST_TEST_MESSAGE("+ [Value] Testing parsing SmartMet::Spine::BoundingBox from string");

  std::string s;
  BoundingBox b, b2;

  BOOST_REQUIRE_NO_THROW(b.parse_string("24.1,61.2,25.3,62.4"));
  BOOST_CHECK_CLOSE(b.xMin, 24.1, 1e-10);
  BOOST_CHECK_CLOSE(b.yMin, 61.2, 1e-10);
  BOOST_CHECK_CLOSE(b.xMax, 25.3, 1e-10);
  BOOST_CHECK_CLOSE(b.yMax, 62.4, 1e-10);
  BOOST_CHECK_EQUAL(b.crs, "");

  BOOST_REQUIRE_NO_THROW(b.parse_string("25.1,66.1,25.5,66.6,EPSG:4258"));
  BOOST_CHECK_CLOSE(b.xMin, 25.1, 1e-10);
  BOOST_CHECK_CLOSE(b.yMin, 66.1, 1e-10);
  BOOST_CHECK_CLOSE(b.xMax, 25.5, 1e-10);
  BOOST_CHECK_CLOSE(b.yMax, 66.6, 1e-10);
  BOOST_CHECK_EQUAL(b.crs, "EPSG:4258");

  BoundingBox b3 = b;
  BOOST_CHECK(b == b);
  BOOST_CHECK(b == b3);

  Value value(b);
  BOOST_REQUIRE_NO_THROW(b2 = value.get_bbox());
  BOOST_REQUIRE_NO_THROW(s = value.dump_to_string());
  BOOST_CHECK_EQUAL(s, std::string("(bbox 25.1 66.1 25.5 66.6 EPSG:4258)"));
  BOOST_REQUIRE_NO_THROW(s = value.to_string());
  BOOST_CHECK_EQUAL(s, std::string("25.1 66.1 25.5 66.6 EPSG:4258"));
  BOOST_CHECK(b2 == b);

  BOOST_REQUIRE_NO_THROW(b.parse_string("20,60,40,80,AUTO2:42001,1,25,60"));
  BOOST_CHECK_EQUAL(b.crs, "AUTO2:42001,1,25,60");
}

BOOST_AUTO_TEST_CASE(test_config_input)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing reading value from configuration file");

  libconfig::Config config;
  BOOST_REQUIRE_NO_THROW(config.getRoot().add("a", libconfig::Setting::TypeInt) = 12);
  BOOST_REQUIRE_NO_THROW(config.getRoot().add("b", libconfig::Setting::TypeInt64) = -2LL);
  BOOST_REQUIRE_NO_THROW(config.getRoot().add("c", libconfig::Setting::TypeFloat) = 234.56);
  BOOST_REQUIRE_NO_THROW(config.getRoot().add("d", libconfig::Setting::TypeString) = "foobar");
  BOOST_REQUIRE_NO_THROW(config.getRoot().add("e", libconfig::Setting::TypeString) =
                             "2012-10-29T14:45:47Z");
  BOOST_REQUIRE_NO_THROW(config.getRoot().add("f", libconfig::Setting::TypeString) =
                             "25.0,66.1,25.5,66.6,EPSG:4258");

  int64_t i1;
  double d1;
  Fmi::DateTime t1;
  SmartMet::Spine::BoundingBox b1;

  BOOST_CHECK_NO_THROW(i1 = Value::from_config(config, "a").get_int());
  BOOST_CHECK_EQUAL(i1, 12);
  BOOST_CHECK_NO_THROW(d1 = Value::from_config(config, "c").get_double());
  BOOST_CHECK_CLOSE(d1, 234.56, 1e-10);
  BOOST_CHECK_NO_THROW(t1 = Value::from_config(config, "e").get_ptime());

  BOOST_CHECK_NO_THROW(b1 = Value::from_config(config, "f").get_bbox());
  BOOST_CHECK_CLOSE(b1.xMin, 25.0, 1e-10);
  BOOST_CHECK_CLOSE(b1.yMin, 66.1, 1e-10);
  BOOST_CHECK_CLOSE(b1.xMax, 25.5, 1e-10);
  BOOST_CHECK_CLOSE(b1.yMax, 66.6, 1e-10);
  BOOST_CHECK_EQUAL(b1.crs, "EPSG:4258");
}

BOOST_AUTO_TEST_CASE(test_checking_uint_limits_with_negative_lower_limit)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing range check of unsigned value with a negative lower limit");

  const Value lower_limit(-1);
  const Value upper_limit(10);

  BOOST_CHECK_NO_THROW(Value(5UL).check_limits(lower_limit, upper_limit));
  BOOST_CHECK(Value(5UL).inside_limits(lower_limit, upper_limit));
  BOOST_CHECK_THROW(Value(11UL).check_limits(lower_limit, upper_limit), Fmi::Exception);
  BOOST_CHECK(!Value(11UL).inside_limits(lower_limit, upper_limit));
}

BOOST_AUTO_TEST_CASE(test_checking_int_limits)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing range check of integer value");

  const Value lower_limit(100);
  const Value upper_limit(222);

  BOOST_CHECK_THROW(Value(1).check_limits(lower_limit, upper_limit), Fmi::Exception);
  BOOST_CHECK_THROW(Value(99).check_limits(lower_limit, upper_limit), Fmi::Exception);
  BOOST_CHECK_NO_THROW(Value(100).check_limits(lower_limit, upper_limit));
  BOOST_CHECK_NO_THROW(Value(120).check_limits(lower_limit, upper_limit));
  BOOST_CHECK_NO_THROW(Value(222).check_limits(lower_limit, upper_limit));
  BOOST_CHECK_THROW(Value(223).check_limits(lower_limit, upper_limit), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(test_checking_ptime_limits)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing range check of Fmi::DateTime value");

  const Value lower_limit(Fmi::date_time::time_from_string("2013-01-01 00:00:00"));
  std::optional<Value> upper_limit;

  BOOST_CHECK_THROW(
      Value(Fmi::date_time::time_from_string("2011-03-04 12:13:13")).check_limits(lower_limit, upper_limit),
      Fmi::Exception);
  BOOST_CHECK_THROW(
      Value(Fmi::date_time::time_from_string("2012-12-31 23:59:59")).check_limits(lower_limit, upper_limit),
      Fmi::Exception);
  BOOST_CHECK_NO_THROW(
      Value(Fmi::date_time::time_from_string("2013-01-01 00:00:00")).check_limits(lower_limit, upper_limit));
  BOOST_CHECK_NO_THROW(
      Value(Fmi::date_time::time_from_string("2014-02-03 11:23:21")).check_limits(lower_limit, upper_limit));

  const Value tmp(Fmi::date_time::time_from_string("2014-02-03 11:23:21"));
  BOOST_CHECK_NO_THROW(tmp.check_limits(lower_limit, upper_limit));
}

BOOST_AUTO_TEST_CASE(test_checking_ptime_limits_2)
{
  BOOST_TEST_MESSAGE("+ [Value] Testing range check of Fmi::DateTime value");

  const Value lower_limit(Fmi::date_time::time_from_string("2013-01-01 00:00:00"));
  std::optional<Value> upper_limit;

  BOOST_CHECK(not Value(Fmi::date_time::time_from_string("2011-03-04 12:13:13"))
                      .inside_limits(lower_limit, upper_limit));
  BOOST_CHECK(not Value(Fmi::date_time::time_from_string("2012-12-31 23:59:59"))
                      .inside_limits(lower_limit, upper_limit));
  BOOST_CHECK(
      Value(Fmi::date_time::time_from_string("2013-01-01 00:00:00")).inside_limits(lower_limit, upper_limit));
  BOOST_CHECK(
      Value(Fmi::date_time::time_from_string("2014-02-03 11:23:21")).inside_limits(lower_limit, upper_limit));
}

BOOST_AUTO_TEST_CASE(test_checking_value_cast)
{
  BOOST_TEST_MESSAGE("+ [Value] Test casting value content");

  const Value v1("1");
  auto v1a = v1.to_int();
  BOOST_CHECK(typeid(int64_t) == v1a.type());
  BOOST_CHECK_EQUAL(1, (int)v1a.get_int());

  const Value v2("2013-01-01 00:00:00");
  auto v2a = v2.to_ptime();
  BOOST_CHECK(typeid(Fmi::DateTime) == v2a.type());
  BOOST_CHECK_EQUAL(Fmi::date_time::time_from_string("2013-01-01 00:00:00"), v2a.get_ptime());
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(string2ptime_tests)

//*************************************************
//
// Tests for string2ptime
//
//*************************************************

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_1)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE("+ [string2ptime()] Testing parsing relative time: value 'now'");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:20:19");
  Fmi::DateTime t1;
  Fmi::TimeDuration dt;

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("now", t_ref));
  dt = t_ref - t1;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 0);
}

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_2)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE(
      "+ [string2ptime()] Testing parsing relative time: values 'n Fmi::Seconds ago' and 'after n "
      "Fmi::Seconds'");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:20:19");
  Fmi::DateTime t1;
  Fmi::TimeDuration dt;

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("123 seconds ago", t_ref));
  dt = t_ref - t1;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 123);

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("after 123 seconds", t_ref));
  dt = t1 - t_ref;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 123);
}

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_3)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE(
      "+ [string2ptime()] Testing parsing relative time: values 'n Fmi::Minutes ago' and 'after n "
      "Fmi::Minutes'");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:20:19");
  Fmi::DateTime t1;
  Fmi::TimeDuration dt;

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("64 minutes ago", t_ref));
  dt = t_ref - t1;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 64 * 60);

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("after 64 minutes", t_ref));
  dt = t1 - t_ref;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 64 * 60);
}

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_large_offset)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE(
      "+ [string2ptime()] Testing parsing relative time: offsets which do not fit into an int");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:20:19");
  Fmi::DateTime t1;

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("30000 days ago", t_ref));
  BOOST_CHECK_EQUAL((t_ref - t1).total_hours(), 30000L * 24);

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("after 50000 days", t_ref));
  BOOST_CHECK_EQUAL((t1 - t_ref).total_hours(), 50000L * 24);
}

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_4)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE(
      "+ [string2ptime()] Testing parsing relative time: values 'n Fmi::SecondClock ago' and 'after n Fmi::SecondClock'");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:20:19");
  Fmi::DateTime t1;
  Fmi::TimeDuration dt;

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("12 hours ago", t_ref));
  dt = t_ref - t1;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 12 * 3600);

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("after 12 hours", t_ref));
  dt = t1 - t_ref;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 12 * 3600);
}

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_5)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE(
      "+ [string2ptime()] Testing parsing relative time: values 'n days ago' and 'after n days'");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:20:19");
  Fmi::DateTime t1;
  Fmi::TimeDuration dt;

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("3 days ago", t_ref));
  dt = t_ref - t1;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 3 * 86400);

  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("after 3 days", t_ref));
  dt = t1 - t_ref;
  BOOST_CHECK_EQUAL(dt.total_seconds(), 3 * 86400);
}

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_with_rounding)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE("+ [string2ptime()] Testing parsing relative time with rounding");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:22:19");

  Fmi::DateTime t1;
  Fmi::DateTime t1_exp = Fmi::date_time::time_from_string("2012-10-29 15:20:00");
  BOOST_REQUIRE_NO_THROW(t1 = string2ptime("2 hours ago rounded 5 min", t_ref));
  BOOST_CHECK_EQUAL(t1_exp, t1);

  Fmi::DateTime t2;
  Fmi::DateTime t2_exp = Fmi::date_time::time_from_string("2012-10-29 18:15:00");
  BOOST_REQUIRE_NO_THROW(t2 = string2ptime("after 1 hour rounded 15 minutes", t_ref));
  BOOST_CHECK_EQUAL(t2_exp, t2);

  Fmi::DateTime t3;
  Fmi::DateTime t3_exp = Fmi::date_time::time_from_string("2012-10-29 17:00:00");
  BOOST_REQUIRE_NO_THROW(t3 = string2ptime("now rounded 60 min", t_ref));
  BOOST_CHECK_EQUAL(t3_exp, t3);

  Fmi::DateTime t4;
  Fmi::DateTime t4_exp = Fmi::date_time::time_from_string("2012-10-29 15:25:00");
  BOOST_REQUIRE_NO_THROW(t4 = string2ptime("2 hours ago rounded up 5 min", t_ref));
  BOOST_CHECK_EQUAL(t4_exp, t4);

  Fmi::DateTime t5;
  Fmi::DateTime t_ref5 = Fmi::date_time::time_from_string("2012-10-29 22:56:17");
  Fmi::DateTime t5_exp = Fmi::date_time::time_from_string("2012-10-30 00:00:00");
  BOOST_REQUIRE_NO_THROW(t5 = string2ptime("after 1 hour rounded up 5 min", t_ref5));
  BOOST_CHECK_EQUAL(t5_exp, t5);
}

BOOST_AUTO_TEST_CASE(test_parsing_relative_time_strict)
{
  using namespace SmartMet::Spine;

  BOOST_TEST_MESSAGE("+ [string2ptime()] Testing relative times with trailing garbage");

  Fmi::DateTime t_ref = Fmi::date_time::time_from_string("2012-10-29 17:22:19");

  // Forms used in WFS stored query configurations
  for (const char* str : {"12 hours ago",
                          "1 hour ago",
                          "5 minutes ago",
                          "31 days ago",
                          "after 36 hour",
                          "after 36 hours ",
                          "now rounded down 1440 min",
                          "now rounded 15 min",
                          "now rounded up 180 min",
                          "11 minutes ago rounded down 1 min",
                          "after 11 hours rounded up 60 min",
                          "7 days ago rounded down 1 min",
                          "now rounded down 60 minutes",
                          "now rounded down 60 minute",
                          "now rounded down 60 mins"})
    BOOST_CHECK_NO_THROW(string2ptime(str, t_ref));

  BOOST_CHECK_EQUAL(string2ptime("now rounded down 60 minutes", t_ref),
                    Fmi::date_time::time_from_string("2012-10-29 17:00:00"));

  for (const char* str : {"nowhere",
                          "now please",
                          "1 hour ago or so",
                          "after 2 days maybe",
                          "now rounded down 60 minutesx",
                          "now rounded down 60 min and more"})
    BOOST_CHECK_THROW(string2ptime(str, t_ref), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(test_parse_xml_time)
{
  using namespace SmartMet::Spine;

  Fmi::DateTime t1;

  BOOST_CHECK_NO_THROW(t1 = parse_xml_time("2013-05-15T12:59:12Z"));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 12:59:12"));

  BOOST_CHECK_NO_THROW(t1 = parse_xml_time("2013-05-15T12:59:12+03:00"));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 09:59:12"));

  BOOST_CHECK_NO_THROW(t1 = parse_xml_time("2013-05-15T12:59:12-03:01"));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 16:00:12"));

  // We support leaving leaving seconds out (in the real format they are mandatory)
  BOOST_CHECK_NO_THROW(t1 = parse_xml_time("2013-05-15T13:05Z"));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 13:05:00"));

  BOOST_CHECK_NO_THROW(t1 = parse_xml_time("2013-05-15T13:05+03:00"));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 10:05:00"));

  Value test("2013-05-15T12:59:12+03:00");
  BOOST_CHECK_NO_THROW(t1 = test.get_ptime(true));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 09:59:12"));

  BOOST_CHECK_NO_THROW(t1 = test.get_ptime(false));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 09:59:12"));

  // Test fall-back to Fmi::TimeParser
  test.set_string("20130515131723");
  BOOST_CHECK_NO_THROW(t1 = test.get_ptime(false));
  BOOST_CHECK_EQUAL(t1, Fmi::date_time::time_from_string("2013-05-15 13:17:23"));
}

BOOST_AUTO_TEST_SUITE_END()
