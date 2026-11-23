// ======================================================================
/*!
 * \file
 * \brief Regression tests for class XmlFormatter
 */
// ======================================================================

#include "HTTP.h"
#include "Table.h"
#include <macgyver/Exception.h>
#include "TableFormatter.h"
#include "TableFormatterOptions.h"
#include "XmlFormatter.h"
#include <regression/tframe.h>
#include <libconfig.h++>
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
namespace XmlFormatterTest
{
// ----------------------------------------------------------------------

void attributestyle()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");
  names.push_back("col2");
  names.push_back("col3");

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res =
      "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<result>\n<row col0=\"0\" col1=\"nan\" "
      "col2=\"nan\" col3=\"nan\"/>\n<row col0=\"nan\" col1=\"nan\" col2=\"nan\" "
      "col3=\"31\"/>\n<row col0=\"nan\" col1=\"12\" col2=\"nan\" col3=\"nan\"/>\n</result>\n";

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("xmlstyle", "attributes");

  SmartMet::Spine::XmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected:\n" + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void tagstyle()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");
  names.push_back("col2");
  names.push_back("col3");

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res =
      "<?xml version=\"1.0\" encoding=\"UTF-8\" "
      "?>\n<result>\n<row>\n<col0>0</col0>\n<col1>nan</col1>\n<col2>nan</col2>\n<col3>nan</"
      "col3>\n</row>\n<row>\n<col0>nan</col0>\n<col1>nan</col1>\n<col2>nan</col2>\n<col3>31</"
      "col3>\n</row>\n<row>\n<col0>nan</col0>\n<col1>12</col1>\n<col2>nan</col2>\n<col3>nan</"
      "col3>\n</row>\n</result>\n";

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("xmlstyle", "tags");

  SmartMet::Spine::XmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected:\n" + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void mixedstyle()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");
  names.push_back("col2");
  names.push_back("col3");

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res =
      "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<result>\n<row col1=\"nan\" "
      "col2=\"nan\">\n<col0>0</col0>\n<col3>nan</col3>\n</row>\n<row col1=\"nan\" "
      "col2=\"nan\">\n<col0>nan</col0>\n<col3>31</col3>\n</row>\n<row col1=\"12\" "
      "col2=\"nan\">\n<col0>nan</col0>\n<col3>nan</col3>\n</row>\n</result>\n";

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("xmlstyle", "mixed");
  req.setParameter("attributes", "col2,col1");

  SmartMet::Spine::XmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected:\n" + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void missingtext()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");
  names.push_back("col2");
  names.push_back("col3");

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res =
      "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<result>\n<row col0=\"0\" col1=\"-\" "
      "col2=\"-\" col3=\"-\"/>\n<row col0=\"-\" col1=\"-\" col2=\"-\" col3=\"31\"/>\n<row "
      "col0=\"-\" col1=\"12\" col2=\"-\" col3=\"-\"/>\n</result>\n";

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("missingtext", "-");

  SmartMet::Spine::XmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected:\n" + res);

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

  SmartMet::Spine::XmlFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  const char* res = "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<result>\n</result>\n";

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected:\n" + res);

  TEST_PASSED();
}

void escaping()
{
  // The characters & and < are not allowed as such in XML
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");

  tab.set(0, 0, "a&b<c\"d");
  tab.set(1, 0, "");

  for (const std::string style : {"attributes", "tags", "mixed"})
  {
    SmartMet::Spine::HTTP::Request req;
    req.setParameter("xmlstyle", style);
    req.setParameter("attributes", "col0");
    req.setParameter("missingtext", "<x>&");

    SmartMet::Spine::XmlFormatter fmt;
    auto out = fmt.format(tab, names, req, config);

    if (out.find("a&amp;b&lt;c&quot;d") == std::string::npos)
      TEST_FAILED("The value was not escaped with xmlstyle=" + style + ": " + out);

    if (out.find("&lt;x>&amp;") == std::string::npos)
      TEST_FAILED("The missing text was not escaped with xmlstyle=" + style + ": " + out);
  }

  TEST_PASSED();
}

void configdefaults()
{
  // A configuration without xml.tag and wxml settings must give the same defaults as the
  // default constructor, the tag used to be empty: <>...</>
  libconfig::Config cfg;
  SmartMet::Spine::TableFormatterOptions opt(cfg);

  if (opt.xmlTag() != config.xmlTag())
    TEST_FAILED("Incorrect default xml tag: '" + opt.xmlTag() + "'");
  if (opt.wxmlSchema() != config.wxmlSchema())
    TEST_FAILED("Incorrect default wxml schema: '" + opt.wxmlSchema() + "'");

  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::XmlFormatter fmt;
  auto out = fmt.format(tab, names, req, opt);

  const char* res = "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\n<result>\n</result>\n";

  if (out != res)
    TEST_FAILED("Incorrect result: " + out + "\nExpected:\n" + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------
/*!
 * The actual test suite
 */
// ----------------------------------------------------------------------

void toofewnames()
{
  // There must be a name for every column, the formatter used to read past the names
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names = {"col0"};
  tab.set(0, 0, "a");
  tab.set(1, 0, "b");
  tab.set(2, 0, "c");
  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::XmlFormatter fmt;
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

  TEST_PASSED();
}

class tests : public tframe::tests
{
  virtual const char* error_message_prefix() const { return "\n\t"; }
  void test(void)
  {
    TEST(attributestyle);
    TEST(tagstyle);
    TEST(mixedstyle);
    TEST(missingtext);
    TEST(empty);
    TEST(escaping);
    TEST(configdefaults);
    TEST(toofewnames);
  }
};

}  // namespace XmlFormatterTest

//! The main program
int main(void)
{
  using namespace std;
  cout << endl << "XmlFormatter tester" << endl << "===================" << endl;
  XmlFormatterTest::tests t;
  return t.run();
}

// ======================================================================
