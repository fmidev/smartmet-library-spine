// ======================================================================
/*!
 * \brief Implementation of class WxmlFormatter
 */
// ======================================================================

#include "WxmlFormatter.h"
#include "HTTP.h"
#include "Table.h"
#include "TableFormatterOptions.h"
#include <boost/algorithm/string/replace.hpp>
#include <boost/math/special_functions/fpclassify.hpp>
#include <boost/spirit/include/qi.hpp>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/TimeParser.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>
#include <vector>

namespace SmartMet
{
namespace Spine
{
namespace
{
// Escape the characters which are not allowed as such in XML content or attribute values
std::string xmlescape(std::string value)
{
  boost::algorithm::replace_all(value, "&", "&amp;");
  boost::algorithm::replace_all(value, "<", "&lt;");
  boost::algorithm::replace_all(value, "\"", "&quot;");
  return value;
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if string looks like a number or is -INF, INF or NaN.
 */
// ----------------------------------------------------------------------

bool looks_number(const std::string& theValue)
{
  try
  {
    // Allow correct case special values
    if (theValue == "-INF" || theValue == "INF" || theValue == "NaN")
    {
      return true;
    }

    double result = NAN;
    auto begin = theValue.cbegin();
    auto end = theValue.cend();
    if (boost::spirit::qi::parse(begin, end, boost::spirit::qi::double_, result))
      if (begin == end)
        return boost::math::isfinite(result);  // just in case spirit accepts nan, Inf etc
    return false;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if a string looks like a time stamp
 */
// ----------------------------------------------------------------------

bool looks_time(const std::string& theValue)
{
  bool utc = false;
  Fmi::DateTime t = Fmi::TimeParser::try_parse_iso(theValue, &utc);
  return !t.is_not_a_date_time();
}


// Latest origintime in the given column
std::string latest_origintime(const Table& theTable,
                              std::size_t col_origintime,
                              const Table::Indexes& rows)
{
  std::string origintime;
  for (std::size_t j : rows)
  {
    const auto& t = theTable.get(col_origintime, j);
    if (looks_time(t) && t > origintime)
      origintime = t;
  }
  return origintime;
}

// The parameter columns must have names
void check_names(const TableFormatter::Names& theNames, const std::vector<std::size_t>& wcols)
{
  if (wcols.empty())
    return;
  const auto maxcol = *std::max_element(wcols.begin(), wcols.end());
  if (theNames.size() <= maxcol)
    throw Fmi::Exception(BCP,
                         "Table has " + std::to_string(maxcol + 1) + " parameter columns, but only " +
                             std::to_string(theNames.size()) + " column names are provided");
}

// Append the wxml 2.00 param elements of a row
void append_params_200(std::string& out,
                       const Table& theTable,
                       const TableFormatter::Names& theNames,
                       const std::vector<std::size_t>& wcols,
                       std::size_t j)
{
  for (std::size_t i : wcols)
  {
    const std::string& name = theNames[i];
    const auto& value = theTable.get(i, j);
    out += "<param name=\"";
    out += name;
    out += "\"";
    if (!value.empty())
    {
      if (!theTable.isTextColumn(i) && looks_number(value))
        out += " value=\"";
      else
        out += " text=\"";
      out += xmlescape(value);
      out += "\"";
    }
    out += "/>\n";
  }
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Format a 2D table in wxml 1.00
 *
 * Note: last 8 columns are always origintime, xmltime, weekday, timestring,
 * name, geoid, longitude and latitude
 */
// ----------------------------------------------------------------------

std::string WxmlFormatter::format_100(const Table& theTable,
                                      const TableFormatter::Names& theNames,
                                      const HTTP::Request& /* theReq */,
                                      const TableFormatterOptions& theConfig) const
{
  try
  {
    std::string out = R"(<?xml version="1.0" encoding="UTF-8" ?>)"
                      "\n";

    std::string schema = theConfig.wxmlSchema();

    boost::algorithm::replace_first(schema, "{version}", "1.00");

    if (schema.empty())
      out += "<pointweather>\n";
    else
    {
      out +=
          "<pointweather xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
          "xsi:schemaLocation=\"";
      out += schema;
      out += "\">\n";
    }

    const Table::Indexes cols = theTable.columns();
    const Table::Indexes rows = theTable.rows();

    if (rows.empty())
    {
      out += "</pointweather>";
      return out;
    }

    std::vector<std::size_t> wcols;
    std::copy(cols.begin(), cols.end(), std::back_inserter(wcols));
    // TODO(mheiskan): Why not just do wcols = cols ???

    if (wcols.size() < 8)
      throw Fmi::Exception(BCP, "The wxml format requires at least 8 columns")
          .addParameter("columns", std::to_string(wcols.size()));

    std::size_t col_latitude = wcols.back();
    wcols.pop_back();
    std::size_t col_longitude = wcols.back();
    wcols.pop_back();
    std::size_t col_geoid = wcols.back();
    wcols.pop_back();
    std::size_t col_name = wcols.back();
    wcols.pop_back();
    wcols.pop_back();  // timestring unused
    std::size_t col_weekday = wcols.back();
    wcols.pop_back();
    std::size_t col_xmltime = wcols.back();
    wcols.pop_back();
    std::size_t col_origintime = wcols.back();
    wcols.pop_back();
    check_names(theNames, wcols);

    // Establish latest origintime
    std::string origintime;
    for (std::size_t j : rows)
    {
      const auto& t = theTable.get(col_origintime, j);
      if (looks_time(t) && t > origintime)
        origintime = t;
    }
    out += "<meta>\n";
    out += "<updated>";
    out += origintime;
    out += "</updated>\n";
    out += "</meta>\n";

    std::string current_geoid = "ABCDEFGHIJKLMNOPQRSTUWXYZ";

    for (std::size_t j : rows)
    {
      if (theTable.get(col_geoid, j) != current_geoid)
      {
        if (j != *rows.begin())  // the first row is not row zero when paging is used
          out += "</location>\n";

        current_geoid = theTable.get(col_geoid, j);

        out += "<location name=\"";
        out += xmlescape(theTable.get(col_name, j));
        out += "\" id=\"";
        out += xmlescape(theTable.get(col_geoid, j));
        out += "\" lon=\"";
        out += xmlescape(theTable.get(col_longitude, j));
        out += "\" lat=\"";
        out += xmlescape(theTable.get(col_latitude, j));
        out += "\">\n";
      }

      out += "<forecast time=\"";
      out += xmlescape(theTable.get(col_xmltime, j));
      out += "\" day=\"";
      out += xmlescape(theTable.get(col_weekday, j));
      out += "\">\n";

      for (std::size_t i : wcols)
      {
        const std::string& name = theNames[i];
        const auto& value = theTable.get(i, j);
        out += "<param name=\"";
        out += name;
        out += "\"";
        if (!value.empty())
        {
          if (!theTable.isTextColumn(i) && looks_number(value))
            out += " value=\"";
          else
            out += " text=\"";
          out += xmlescape(value);
          out += "\"";
        }
        out += "/>\n";
      }
      out += "</forecast>\n";
    }
    out += "</location>\n";
    out += "</pointweather>\n";
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Format a 2D table in wxml 2.00
 *
 * Note: last 8 columns are always origintime, xmltime, weekday, timestring,
 * name, geoid, longitude and latitude
 */
// ----------------------------------------------------------------------

std::string WxmlFormatter::format_200(const Table& theTable,
                                      const TableFormatter::Names& theNames,
                                      const HTTP::Request& /* theReq */,
                                      const TableFormatterOptions& theConfig) const

{
  try
  {
    std::string out = R"(<?xml version="1.0" encoding="UTF-8" ?>)"
                      "\n";

    const auto& formatType = theConfig.formatType();
    std::string schema = theConfig.wxmlSchema();

    boost::algorithm::replace_first(schema, "{version}", "2.00");

    if (schema.empty())
      out += "<pointweather>\n";
    else
    {
      out +=
          "<pointweather xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
          "xsi:schemaLocation=\"";
      out += schema;
      out += "\">\n";
    }

    const Table::Indexes cols = theTable.columns();
    const Table::Indexes rows = theTable.rows();
    if (rows.empty())
    {
      out += "</pointweather>";
      return out;
    }
    std::vector<std::size_t> wcols;
    std::copy(cols.begin(), cols.end(), std::back_inserter(wcols));
    // TODO(mheiskan): Why not just do wcols = cols???

    if (wcols.size() < 8)
      throw Fmi::Exception(BCP, "The wxml format requires at least 8 columns")
          .addParameter("columns", std::to_string(wcols.size()));

    std::size_t col_latitude = wcols.back();
    wcols.pop_back();
    std::size_t col_longitude = wcols.back();
    wcols.pop_back();
    std::size_t col_geoid = wcols.back();
    wcols.pop_back();
    std::size_t col_name = wcols.back();
    wcols.pop_back();
    std::size_t col_timestring = wcols.back();
    wcols.pop_back();
    wcols.pop_back();  // weekday unused
    std::size_t col_xmltime = wcols.back();
    wcols.pop_back();
    std::size_t col_origintime = wcols.back();
    wcols.pop_back();
    check_names(theNames, wcols);
    // Establish latest origintime
    std::string origintime = latest_origintime(theTable, col_origintime, rows);
    out += "<meta>\n";
    out += "<updated>";
    out += origintime;
    out += "</updated>\n";
    out += "</meta>\n";
    std::string current_geoid = "ABCDEFGHIJKLMNOPQRSTUWXYZ";
    for (std::size_t j : rows)
    {
      if (theTable.get(col_geoid, j) != current_geoid)
      {
        if (j != *rows.begin())  // the first row is not row zero when paging is used
          out += "</location>\n";

        current_geoid = theTable.get(col_geoid, j);
        out += "<location name=\"";
        out += xmlescape(theTable.get(col_name, j));
        out += "\" id=\"";
        out += xmlescape(theTable.get(col_geoid, j));
        out += "\" lon=\"";
        out += xmlescape(theTable.get(col_longitude, j));
        out += "\" lat=\"";
        out += xmlescape(theTable.get(col_latitude, j));
        out += "\">\n";
      }
      if (formatType == "observation")
      {
        out += "<observation time=\"";
      }
      else
      {
        out += "<forecast time=\"";
      }

      out += xmlescape(theTable.get(col_xmltime, j));
      out += "\"";

      const auto& tstring = theTable.get(col_timestring, j);
      if (tstring != theTable.getMissingText() && !tstring.empty())
      {
        out += " timestring=\"";
        out += xmlescape(tstring);
        out += "\"";
      }

      out += ">\n";

      append_params_200(out, theTable, theNames, wcols, j);
      if (formatType == "observation")
      {
        out += "</observation>\n";
      }
      else
      {
        out += "</forecast>\n";
      }
    }
    out += "</location>\n";
    out += "</pointweather>\n";
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Format a 2D table
 *
 * Note: last 4 columns are always xmltime, weekday, name and geoid
 */
// ----------------------------------------------------------------------

std::string WxmlFormatter::format(const Table& theTable,
                                  const TableFormatter::Names& theNames,
                                  const HTTP::Request& theReq,
                                  const TableFormatterOptions& theConfig) const
{
  try
  {
    std::string version;
    auto givenversion = theReq.getParameter("version");
    const auto& names = theTable.getNames(theNames, false);

    if (!givenversion)
      version = theConfig.defaultWxmlVersion();
    else
      version = *givenversion;

    if (version == "1.00")
      return format_100(theTable, names, theReq, theConfig);
    if (version == "2.00")
      return format_200(theTable, names, theReq, theConfig);

    throw Fmi::Exception(BCP, "Unsupported wxml version: " + version);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Spine
}  // namespace SmartMet

// ======================================================================
