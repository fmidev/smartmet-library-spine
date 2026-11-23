// ======================================================================
/*!
 * \file
 * \brief Regression tests for class WxmlFormatter
 */
// ======================================================================

#include "HTTP.h"
#include "Table.h"
#include "TableFormatter.h"
#include "TableFormatterOptions.h"
#include "WxmlFormatter.h"
#include <macgyver/Exception.h>
#include <regression/tframe.h>
#include <iostream>
#include <sstream>
#include <string>

template <typename T>
std::string tostr(const T& theValue)
{
  std::ostringstream out;
  out << theValue;
  return out.str();
}

SmartMet::Spine::TableFormatterOptions config;

//! Protection against conflicts with global functions
namespace WxmlFormatterTest
{
// ----------------------------------------------------------------------

void version1()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");

  names.push_back("origintime");
  names.push_back("xmltime");
  names.push_back("weekday");
  names.push_back("timestring");
  names.push_back("name");
  names.push_back("geoid");
  names.push_back("longitude");
  names.push_back("latitude");

  tab.set(0, 0, "0");
  tab.set(0, 1, "1");
  tab.set(1, 0, "2");
  tab.set(1, 1, "3");

  for (int i = 0; i < 2; i++)
  {
    tab.set(2, i, "origintime" + tostr(i));
    tab.set(3, i, "xmltime" + tostr(i));
    tab.set(4, i, "weekday" + tostr(i));
    tab.set(5, i, "timestring" + tostr(i));
    tab.set(6, i, "name" + tostr(i));
    tab.set(7, i, "geoid" + tostr(i));
    tab.set(8, i, "longitude" + tostr(i));
    tab.set(9, i, "latitude" + tostr(i));
  }

  const char* res =
      "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<pointweather "
      "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
      "xsi:schemaLocation=\"http://services.weatherproof.fi/schemas/"
      "pointweather_1.00.xsd\">\n<meta>\n<updated></updated>\n</meta>\n<location "
      "name=\"name0\" id=\"geoid0\" lon=\"longitude0\" lat=\"latitude0\">\n<forecast "
      "time=\"xmltime0\" day=\"weekday0\">\n<param name=\"col0\" value=\"0\"/>\n<param "
      "name=\"col1\" value=\"2\"/>\n</forecast>\n</location>\n<location name=\"name1\" "
      "id=\"geoid1\" lon=\"longitude1\" lat=\"latitude1\">\n<forecast time=\"xmltime1\" "
      "day=\"weekday1\">\n<param name=\"col0\" value=\"1\"/>\n<param name=\"col1\" "
      "value=\"3\"/>\n</forecast>\n</location>\n</pointweather>\n";

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("version", "1.00");

  SmartMet::Spine::WxmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected result: " + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void version2()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");

  names.push_back("origintime");
  names.push_back("xmltime");
  names.push_back("weekday");
  names.push_back("timestring");
  names.push_back("name");
  names.push_back("geoid");
  names.push_back("longitude");
  names.push_back("latitude");

  tab.set(0, 0, "0");
  tab.set(0, 1, "1");
  tab.set(1, 0, "2");
  tab.set(1, 1, "3");

  for (int i = 0; i < 2; i++)
  {
    tab.set(2, i, "origintime" + tostr(i));
    tab.set(3, i, "xmltime" + tostr(i));
    tab.set(4, i, "weekday" + tostr(i));
    tab.set(5, i, "timestring" + tostr(i));
    tab.set(6, i, "name" + tostr(i));
    tab.set(7, i, "geoid" + tostr(i));
    tab.set(8, i, "longitude" + tostr(i));
    tab.set(9, i, "latitude" + tostr(i));
  }

  const char* res =
      "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<pointweather "
      "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
      "xsi:schemaLocation=\"http://services.weatherproof.fi/schemas/"
      "pointweather_2.00.xsd\">\n<meta>\n<updated></updated>\n</meta>\n<location "
      "name=\"name0\" id=\"geoid0\" lon=\"longitude0\" lat=\"latitude0\">\n<forecast "
      "time=\"xmltime0\" timestring=\"timestring0\">\n<param name=\"col0\" value=\"0\"/>\n<param "
      "name=\"col1\" value=\"2\"/>\n</forecast>\n</location>\n<location name=\"name1\" "
      "id=\"geoid1\" lon=\"longitude1\" lat=\"latitude1\">\n<forecast time=\"xmltime1\" "
      "timestring=\"timestring1\">\n<param name=\"col0\" value=\"1\"/>\n<param name=\"col1\" "
      "value=\"3\"/>\n</forecast>\n</location>\n</pointweather>\n";

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("version", "2.00");

  SmartMet::Spine::WxmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected result: " + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------
/*!
 * \brief Test formatting an empty table
 */
// ----------------------------------------------------------------------

void empty()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::WxmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  const char* res =
      "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<pointweather "
      "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
      "xsi:schemaLocation=\"http://services.weatherproof.fi/schemas/pointweather_2.00.xsd\">\n</"
      "pointweather>";

  if (out != res)
    TEST_FAILED("Incorrect result: '" + out + "'\nExpected: '" + res + "'");

  TEST_PASSED();
}

void paging()
{
  // The first row printed is not row zero when paging is used
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names = {"col0",    "col1",       "origintime", "xmltime",
                                                  "weekday", "timestring", "name",       "geoid",
                                                  "longitude", "latitude"};
  for (int j = 0; j < 3; j++)
    for (int i = 0; i < 10; i++)
      tab.set(i, j, names[i] + tostr(j));

  tab.setPaging(1, 0);

  for (const std::string version : {"1.00", "2.00"})
  {
    SmartMet::Spine::HTTP::Request req;
    req.setParameter("version", version);

    SmartMet::Spine::WxmlFormatter fmt;
    auto out = fmt.format(tab, names, req, config);

    if (out.find("</meta>\n<location name=\"name1\"") == std::string::npos)
      TEST_FAILED("The first location should follow the meta element in version " + version +
                  ": " + out);

    if (out.find("name0") != std::string::npos)
      TEST_FAILED("The first row should have been skipped in version " + version);
  }

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void escaping()
{
  // The characters &, < and " are not allowed as such in attribute values
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names = {"col0",    "col1",       "origintime", "xmltime",
                                                  "weekday", "timestring", "name",       "geoid",
                                                  "longitude", "latitude"};
  for (int i = 0; i < 10; i++)
    tab.set(i, 0, names[i] + "0");
  tab.set(0, 0, "x<y & \"z\"");
  tab.set(6, 0, "A \"B\" & <C>");

  for (const std::string version : {"1.00", "2.00"})
  {
    SmartMet::Spine::HTTP::Request req;
    req.setParameter("version", version);

    SmartMet::Spine::WxmlFormatter fmt;
    auto out = fmt.format(tab, names, req, config);

    if (out.find("<location name=\"A &quot;B&quot; &amp; &lt;C>\" id=") == std::string::npos)
      TEST_FAILED("The location name was not escaped in version " + version + ": " + out);

    if (out.find("<param name=\"col0\" text=\"x&lt;y &amp; &quot;z&quot;\"/>") ==
        std::string::npos)
      TEST_FAILED("The parameter value was not escaped in version " + version + ": " + out);
  }

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void toofewcolumns()
{
  // The last 8 columns are required. Fewer columns used to read and pop from an empty vector.
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names = {"col0", "col1"};
  tab.set(0, 0, "a");
  tab.set(1, 0, "b");

  for (const std::string version : {"1.00", "2.00"})
  {
    SmartMet::Spine::HTTP::Request req;
    req.setParameter("version", version);

    SmartMet::Spine::WxmlFormatter fmt;
    try
    {
      auto out = fmt.format(tab, names, req, config);
      TEST_FAILED("Should throw for a table with 2 columns in version " + version + ": " + out);
    }
    catch (const Fmi::Exception& e)
    {
      std::string msg = e.getFirstException()->what();
      if (msg.find("at least 8 columns") == std::string::npos)
        TEST_FAILED("Incorrect error message in version " + version + ": " + msg);
    }
  }

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void toofewnames()
{
  // There must be a name for every column, the formatter used to read past the names
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names = {"col0"};
  // Two parameter columns followed by the 8 fixed ones
  for (int i = 0; i < 10; i++)
    tab.set(i, 0, "a");
  for (const std::string version : {"1.00", "2.00"})
  {
    SmartMet::Spine::HTTP::Request req;
    req.setParameter("version", version);

    SmartMet::Spine::WxmlFormatter fmt;
    try
    {
      auto out = fmt.format(tab, names, req, config);
      TEST_FAILED("Should throw when there are fewer names than columns: " + out);
    }
    catch (const std::exception& e)
    {
      std::string msg = e.what();
      if (const auto* ex = dynamic_cast<const Fmi::Exception*>(&e))
        msg = ex->getFirstException()->what();
      if (msg.find("column names are provided") == std::string::npos)
        TEST_FAILED("Incorrect error message: " + msg);
    }
  }

  TEST_PASSED();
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
    TEST(version1);
    TEST(version2);
    TEST(empty);
    TEST(paging);
    TEST(escaping);
    TEST(toofewcolumns);
    TEST(toofewnames);
  }
};

}  // namespace WxmlFormatterTest

//! The main program
int main(void)
{
  using namespace std;
  cout << endl << "WxmlFormatter tester" << endl << "====================" << endl;
  WxmlFormatterTest::tests t;
  return t.run();
}

// ======================================================================
