// ======================================================================
/*!
 * \file
 * \brief Regression tests for namespace Json
 */
// ======================================================================

#include "HTTP.h"
#include "Json.h"
#include "JsonCache.h"
#include <boost/algorithm/string.hpp>
#include <dtl/dtl.hpp>
#include <json/json.h>
#include <regression/tframe.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <unistd.h>

//! Protection against conflicts with global functions
namespace JsonTest
{
const char* text1 = R"EOF({
     "producer": "pal_skandinavia",
     "language": "fi",
     "projection":
     {
         "crs": "data",
         "xsize": 500
     },
     "p":
     {
         "qid": "Test",
         "crs": "data",
         "xsize": 500
     },
     "views": [
        {
          "attributes":
          {
             "qid": "main",
             "filter": "shadow"
          }	,
        "layers": [
         {
            "qid": "layer1",
            "layer_type": "isoband",
            "parameter": "Temperature",
            "attributes":
            {
               "fill": "red"
            }
         }
        ]
       }
     ]
  }
)EOF";

// ----------------------------------------------------------------------

void jsoncpp()
{
  Json::Value json;
  Json::Reader reader;

  if (!reader.parse(text1, json))
    TEST_FAILED("Failed to parse the sample json");

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void expand()
{
  Json::Value json;
  Json::Reader reader;

  if (!reader.parse(text1, json))
    TEST_FAILED("Failed to parse the sample json");

  SmartMet::Spine::HTTP::ParamMap params = {
      {"a.b.c.d", "abcd"},  // create a deep path in one go
      {"bbox", "1,2,3,4"},
      {"crs", "WGS84"},
      {"foo.bar", "bar"},  // new top level elements
      {"foo.foo", "foo"},
      {"language", "en"},
      {"layer1.attributes.fill", "none"},
      {"layer1.attributes.stroke", "red"},
      {"layer1.extra.json", "json:foo"},  // new lower level elements
      {"layer1.extra.ref", "ref:bar"},
      {"layer1.extra.test", "bar"},
      {"layer1.parameter", "RoadTemperature"},
      {"main.fill", "none"},
      {"main.filter", "emboss"},
      {"projection.xsize", "666"},
      {"projection.ysize", "666"},
      {"time", "2014-09-05"},
      {"ysize", "777"},
      {"Test.xsize", "400"}};

  SmartMet::Spine::JSON::expand(json, params);

  std::ostringstream out;
  out.str("");
  out << json;

  const char* expected = R"EOF({
	"a" : 
	{
		"b" : 
		{
			"c" : 
			{
				"d" : "abcd"
			}
		}
	},
	"bbox" : "1,2,3,4",
	"crs" : "WGS84",
	"foo" : 
	{
		"bar" : "bar",
		"foo" : "foo"
	},
	"language" : "en",
	"p" : 
	{
		"crs" : "data",
		"qid" : "Test",
		"xsize" : 400
	},
	"producer" : "pal_skandinavia",
	"projection" : 
	{
		"crs" : "data",
		"xsize" : 666,
		"ysize" : 666
	},
	"time" : "2014-09-05",
	"views" : 
	[
		{
			"attributes" : 
			{
				"fill" : "none",
				"filter" : "emboss",
				"qid" : "main"
			},
			"layers" : 
			[
				{
					"attributes" : 
					{
						"fill" : "none",
						"stroke" : "red"
					},
					"extra" : 
					{
						"test" : "bar"
					},
					"layer_type" : "isoband",
					"parameter" : "RoadTemperature",
					"qid" : "layer1"
				}
			]
		}
	],
	"ysize" : 777
})EOF";

  std::string result = out.str();

  if (result != expected)
  {
    std::vector<std::string> expected_lines;
    std::vector<std::string> result_lines;

    boost::algorithm::split(expected_lines, expected, boost::algorithm::is_any_of("\n"));
    boost::algorithm::split(result_lines, result, boost::algorithm::is_any_of("\n"));

    dtl::Diff<std::string> d(expected_lines, result_lines);

    d.compose();
    d.composeUnifiedHunks();
    std::ostringstream tmp;
    d.printUnifiedFormat(tmp);
    std::string ret = tmp.str();

    TEST_FAILED("Incorrect result:\n" + ret);
  }

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void replaceReferences()
{
  Json::Value json;
  Json::Reader reader;

  if (!reader.parse(text1, json))
    TEST_FAILED("Failed to parse the sample json");

  SmartMet::Spine::HTTP::ParamMap params = {{"time", "2014-09-05"},
                                            {"language", "en"},
                                            {"projection.xsize", "666"},
                                            {"projection.ysize", "666"},
                                            {"bbox", "1,2,3,4"},
                                            {"crs", "WGS84"},
                                            {"ysize", "777"},
                                            {"main.filter", "emboss"},
                                            {"main.fill", "none"},
                                            {"layer1.parameter", "RoadTemperature"},
                                            {"layer1.json", "json:foo"},
                                            {"layer1.ref", "ref:bar"}};

  SmartMet::Spine::JSON::replaceReferences(json, params);

  std::ostringstream out;
  out.str("");
  out << json;

  const char* expected = R"EOF({
	"language" : "fi",
	"p" : 
	{
		"crs" : "data",
		"qid" : "Test",
		"xsize" : 500
	},
	"producer" : "pal_skandinavia",
	"projection" : 
	{
		"crs" : "data",
		"xsize" : 500
	},
	"views" : 
	[
		{
			"attributes" : 
			{
				"filter" : "shadow",
				"qid" : "main"
			},
			"layers" : 
			[
				{
					"attributes" : 
					{
						"fill" : "red"
					},
					"json" : "json:foo",
					"layer_type" : "isoband",
					"parameter" : "Temperature",
					"qid" : "layer1",
					"ref" : "ref:bar"
				}
			]
		}
	]
})EOF";

  std::string result = out.str();

  if (result != expected)
  {
    std::vector<std::string> expected_lines;
    std::vector<std::string> result_lines;

    boost::algorithm::split(expected_lines, expected, boost::algorithm::is_any_of("\n"));
    boost::algorithm::split(result_lines, result, boost::algorithm::is_any_of("\n"));

    dtl::Diff<std::string> d(expected_lines, result_lines);

    d.compose();
    d.composeUnifiedHunks();
    std::ostringstream tmp;
    d.printUnifiedFormat(tmp);
    std::string ret = tmp.str();

    TEST_FAILED("Incorrect result:\n" + ret);
  }

  TEST_PASSED();
}

void expand_replaced_qid()
{
  // A parameter may replace the part of the JSON which contains the object another
  // parameter refers to with a qid. The latter must not be written to the destroyed object.
  Json::Value json;
  Json::Reader reader;
  if (!reader.parse(R"({"views":[{"qid":"v1","layers":[{"qid":"zz","a":1}]}]})", json))
    TEST_FAILED("Failed to parse the test JSON");

  std::map<std::string, Json::Value> params;
  params["views"] = 1;
  params["zz.foo"] = 2;
  SmartMet::Spine::JSON::expand(json, params, "", false);

  Json::Value expected;
  if (!reader.parse(R"({"views":1,"zz":{"foo":2}})", expected))
    TEST_FAILED("Failed to parse the expected JSON");

  if (json != expected)
    TEST_FAILED("Incorrect result: " + json.toStyledString());

  TEST_PASSED();
}

void preprocess_cyclic_include()
{
  // A file which includes itself must give an error, not overflow the stack
  const auto dir = std::filesystem::path("/tmp") / std::to_string(int(getuid())) / "bsjsontest";
  std::filesystem::create_directories(dir);
  {
    std::ofstream out((dir / "cycle.json").c_str(), std::ios::trunc);
    out << R"({"a": "json:cycle.json"})";
  }

  Json::Value json("json:cycle.json");
  SmartMet::Spine::JsonCache cache;
  try
  {
    SmartMet::Spine::JSON::preprocess(json, dir.string(), dir.string(), cache);
  }
  catch (const std::exception&)
  {
    TEST_PASSED();
  }
  TEST_FAILED("A cyclic json: include should throw");
}

// ----------------------------------------------------------------------
/*!
 * The actual test suite
 */
// ----------------------------------------------------------------------

class tests : public tframe::tests
{
  virtual const char* error_message_prefix() const { return "\n\t"; }
  void test(void)
  {
    TEST(jsoncpp);
    TEST(expand);
    TEST(replaceReferences);
    TEST(expand_replaced_qid);
    TEST(preprocess_cyclic_include);
  }
};

}  // namespace JsonTest

//! The main program
int main(void)
{
  using namespace std;
  cout << endl << "Json tester" << endl << "===========" << endl;
  JsonTest::tests t;
  return t.run();
}

// ======================================================================
