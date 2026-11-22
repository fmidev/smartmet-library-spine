// ======================================================================
/*!
 * \file
 * \brief Regression tests for class DebugFormatter
 */
// ======================================================================

#include "DebugFormatter.h"
#include "HTTP.h"
#include "HtmlFormatter.h"
#include "Table.h"
#include "TableFormatter.h"
#include "TableFormatterOptions.h"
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
namespace DebugFormatterTest
{
// ----------------------------------------------------------------------

void basic()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");
  names.push_back("col2");
  names.push_back("col3");

  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++)
      tab.set(i, j, tostr(10 * i + j));

  const char* res =
      "<!DOCTYPE html><html><head><title>Debug mode output</title><style>table {border-collapse: "
      "collapse;}th, td {border-bottom: 1px solid black; padding: 3px 0.5em 3px 0.5em; text-align: "
      "center;}tr:nth-child(even) {background-color: #f2f2f2;}tr:hover {background-color: "
      "#e2e2e2;}</style>\n</head><body>\n<table><tr><th>col0</th><th>col1</th><th>col2</"
      "th><th>col3</th></tr><tr>\n<td>0</td><td>10</td><td>20</td><td>30</td></tr><tr>\n<td>1</"
      "td><td>11</td><td>21</td><td>31</td></tr><tr>\n<td>2</td><td>12</td><td>22</td><td>32</td></"
      "tr><tr>\n<td>3</td><td>13</td><td>23</td><td>33</td></tr></table></body></html>";

  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::DebugFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "\nexpected:\n" + res);

  TEST_PASSED();
}

void basic_names_from_table()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");
  names.push_back("col2");
  names.push_back("col3");
  tab.setNames(names);

  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++)
      tab.set(i, j, tostr(10 * i + j));

  const char* res =
      "<!DOCTYPE html><html><head><title>Debug mode output</title><style>table {border-collapse: "
      "collapse;}th, td {border-bottom: 1px solid black; padding: 3px 0.5em 3px 0.5em; text-align: "
      "center;}tr:nth-child(even) {background-color: #f2f2f2;}tr:hover {background-color: "
      "#e2e2e2;}</style>\n</head><body>\n<table><tr><th>col0</th><th>col1</th><th>col2</"
      "th><th>col3</th></tr><tr>\n<td>0</td><td>10</td><td>20</td><td>30</td></tr><tr>\n<td>1</"
      "td><td>11</td><td>21</td><td>31</td></tr><tr>\n<td>2</td><td>12</td><td>22</td><td>32</td></"
      "tr><tr>\n<td>3</td><td>13</td><td>23</td><td>33</td></tr></table></body></html>";

  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::DebugFormatter fmt;
  auto out = fmt.format(tab, {}, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "\nexpected:\n" + res);

  TEST_PASSED();
}

void basic_incomplete_names_from_table()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");
  tab.setNames(names);

  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++)
      tab.set(i, j, tostr(10 * i + j));

  const char* res =
      "<!DOCTYPE html><html><head><title>Debug mode output</title><style>table {border-collapse: "
      "collapse;}th, td {border-bottom: 1px solid black; padding: 3px 0.5em 3px 0.5em; text-align: "
      "center;}tr:nth-child(even) {background-color: #f2f2f2;}tr:hover {background-color: "
      "#e2e2e2;}</style>\n</head><body>\n<table><tr><th>col0</th><th>col1</th><th></"
      "th><th></th></tr><tr>\n<td>0</td><td>10</td><td>20</td><td>30</td></tr><tr>\n<td>1</"
      "td><td>11</td><td>21</td><td>31</td></tr><tr>\n<td>2</td><td>12</td><td>22</td><td>32</td></"
      "tr><tr>\n<td>3</td><td>13</td><td>23</td><td>33</td></tr></table></body></html>";

  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::DebugFormatter fmt;
  auto out = fmt.format(tab, {}, req, config);

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "\nexpected:\n" + res);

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

  SmartMet::Spine::DebugFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  if (out !=
      "<!DOCTYPE html><html><head><title>Debug mode output</title><style>table {border-collapse: "
      "collapse;}th, td {border-bottom: 1px solid black; padding: 3px 0.5em 3px 0.5em; text-align: "
      "center;}tr:nth-child(even) {background-color: #f2f2f2;}tr:hover {background-color: "
      "#e2e2e2;}</style>\n</head><body>\n<table><tr></tr></table></body></html>")
    TEST_FAILED("Incorrect result:\n" + out);

  TEST_PASSED();
}

// ----------------------------------------------------------------------
/*!
 * \brief Test that the lines of a multiline value are separated
 */
// ----------------------------------------------------------------------

void multiline()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("text");
  tab.set(0, 0, "- first <change>\n- second change");

  SmartMet::Spine::HTTP::Request req;

  SmartMet::Spine::DebugFormatter fmt;
  auto out = fmt.format(tab, names, req, config);

  const char* res =
      "<!DOCTYPE html><html><head><title>Debug mode output</title><style>table {border-collapse: "
      "collapse;}th, td {border-bottom: 1px solid black; padding: 3px 0.5em 3px 0.5em; text-align: "
      "center;}tr:nth-child(even) {background-color: #f2f2f2;}tr:hover {background-color: "
      "#e2e2e2;}</style>\n</head><body>\n<table><tr><th>text</th></tr><tr>\n"
      "<td style=\"text-align: left\">- first &lt;change&gt;<br>- second change</td></tr>"
      "</table></body></html>";

  if (out != res)
    TEST_FAILED("Incorrect result:\n" + out + "\nexpected:\n" + res);

  TEST_PASSED();
}

// The missing text is a request parameter and must be escaped like the values are.
// The same applies to HtmlFormatter, which has no test program of its own.
void missingtext_escaping()
{
  SmartMet::Spine::Table tab;
  SmartMet::Spine::TableFormatter::Names names;
  names.push_back("col0");
  names.push_back("col1");

  tab.set(0, 0, "");
  tab.set(1, 0, "x");

  SmartMet::Spine::HTTP::Request req;
  req.setParameter("missingtext", "<script>alert(1)</script>");

  SmartMet::Spine::DebugFormatter debugfmt;
  auto out = debugfmt.format(tab, names, req, config);
  if (out.find("<script>") != std::string::npos)
    TEST_FAILED("DebugFormatter did not escape the missing text: " + out);
  if (out.find("&lt;script&gt;alert(1)&lt;/script&gt;") == std::string::npos)
    TEST_FAILED("DebugFormatter did not print the escaped missing text: " + out);

  SmartMet::Spine::HtmlFormatter htmlfmt;
  out = htmlfmt.format(tab, names, req, config);
  if (out.find("<script>") != std::string::npos)
    TEST_FAILED("HtmlFormatter did not escape the missing text: " + out);
  if (out.find("&lt;script&gt;alert(1)&lt;/script&gt;") == std::string::npos)
    TEST_FAILED("HtmlFormatter did not print the escaped missing text: " + out);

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
    TEST(basic);
    TEST(basic_names_from_table);
    TEST(basic_incomplete_names_from_table);
    TEST(empty);
    TEST(multiline);
    TEST(missingtext_escaping);
  }
};

}  // namespace DebugFormatterTest

//! The main program
int main(void)
{
  using namespace std;
  cout << endl << "DebugFormatter tester" << endl << "=====================" << endl;
  DebugFormatterTest::tests t;
  return t.run();
}

// ======================================================================
