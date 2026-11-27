// ======================================================================
/*!
 * \file
 * \brief Regression tests for class CsvFormatter
 */
// ======================================================================

#include "CsvFormatter.h"
#include "HTTP.h"
#include "Table.h"
#include "TableFormatter.h"
#include "TableFormatterOptions.h"
#include <regression/tframe.h>
#include <iostream>
#include <set>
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
namespace CsvFormatterTest
{
// ----------------------------------------------------------------------

void format()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names{"a", "b", "c", "d"};

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res = R"("a","b","c","d"
0,"NaN","NaN","NaN"
"NaN","NaN","NaN",31
"NaN",12,"NaN","NaN"
)";

  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::CsvFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "Expected result:\n" + res);

  TEST_PASSED();
}

void format_names_from_table()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names{"a", "b", "c", "d"};
  tab.setNames(names);

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res = R"("a","b","c","d"
0,"NaN","NaN","NaN"
"NaN","NaN","NaN",31
"NaN",12,"NaN","NaN"
)";

  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::CsvFormatter fmt;
  auto out = fmt.format(tab, {}, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "Expected result:\n" + res);

  TEST_PASSED();
}

void format_partial_names_from_table()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names{"a", "b"};
  tab.setNames(names);

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res = R"("a","b","",""
0,"NaN","NaN","NaN"
"NaN","NaN","NaN",31
"NaN",12,"NaN","NaN"
)";

  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::CsvFormatter fmt;
  auto out = fmt.format(tab, {}, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "Expected result:\n" + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void missingtext()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names{"a", "b", "c", "d"};

  tab.set(0, 0, "0");
  tab.set(1, 2, "12");
  tab.set(3, 1, "31");
  tab.set(2, 1, "");

  const char* res = R"("a","b","c","d"
0,"-","-","-"
"-","-","-",31
"-",12,"-","-"
)";

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("missingtext", "-");

  SmartMet::Spine::CsvFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "Expected result:\n" + res);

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
  SmartMet::Spine::TableFormatter::Names names{"a", "b", "c", "d"};
  SmartMet::Spine::HTTP::Request req;

  const char* res = R"("a","b","c","d"
)";

  SmartMet::Spine::CsvFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "Expected result:\n" + res);

  TEST_PASSED();
}

// ----------------------------------------------------------------------
/*!
 * \brief Test that text columns are quoted even if they look like numbers
 */
// ----------------------------------------------------------------------

void text_columns()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names{"Commit", "Count"};
  tab.setTextColumns({0});

  tab.set(0, 0, "827911185398");
  tab.set(1, 0, "12");

  SmartMet::Spine::HTTP::Request req;

  const char* res = R"("Commit","Count"
"827911185398",12
)";

  SmartMet::Spine::CsvFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "Expected result:\n" + res);

  TEST_PASSED();
}

void quotes()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names{"name"};

  tab.set(0, 0, R"(say "hi")");

  SmartMet::Spine::HTTP::Request req;

  // RFC 4180: a quote inside a quoted value is doubled
  const char* res = R"("name"
"say ""hi"""
)";

  SmartMet::Spine::CsvFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "Expected result:\n" + res);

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
    TEST(format);
    TEST(format_names_from_table);
    TEST(format_partial_names_from_table);
    TEST(missingtext);
    TEST(empty);
    TEST(text_columns);
    TEST(quotes);
  }
};

}  // namespace CsvFormatterTest

//! The main program
int main(void)
{
  using namespace std;
  cout << endl << "CsvFormatter tester" << endl << "====================" << endl;
  CsvFormatterTest::tests t;
  return t.run();
}
