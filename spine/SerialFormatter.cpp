// ======================================================================
/*!
 * \brief Implementation of class SerialFormatter
 */
// ======================================================================

#include "SerialFormatter.h"
#include "HTTP.h"
#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/split.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <list>
#include <optional>
#include <set>
#include <vector>

namespace SmartMet
{
namespace Spine
{
namespace
{
// ----------------------------------------------------------------------
/*!
 * \brief Find ordinal of the given attribute name
 */
// ----------------------------------------------------------------------

unsigned int find_name(const std::string& theName, const TableFormatter::Names& theNames)
{
  try
  {
    unsigned int nam = 0;
    for (; nam < theNames.size(); ++nam)
    {
      if (theNames[nam] == theName)
        break;
    }

    if (nam >= theNames.size())
      throw Fmi::Exception(BCP, "Invalid attribute name '" + theName + "'");

    return nam;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Convert a comma separated string into a list of strings
 */
// ----------------------------------------------------------------------

std::list<std::string> parse_attributes(const std::string& theStr)
{
  try
  {
    std::list<std::string> ret;
    if (!theStr.empty())
      boost::algorithm::split(ret, theStr, boost::algorithm::is_any_of(","));
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Unique non-empty values in the column. Rows with an empty (unset) value in an attribute
// column are intentionally left out of the attributes= output, they have no group to go to.
std::set<std::string> unique_values(const Table& theTable,
                                    std::size_t theColumn,
                                    const Table::Indexes& theRows)
{
  std::set<std::string> values;
  for (std::size_t j : theRows)
  {
    const std::string& value = theTable.get(theColumn, j);
    if (!value.empty())
      values.insert(value);
  }
  return values;
}

// The rows with the given value in the column
Table::Indexes rows_with_value(const Table& theTable,
                               std::size_t theColumn,
                               const Table::Indexes& theRows,
                               const std::string& theValue)
{
  Table::Indexes rows;
  for (std::size_t j : theRows)
  {
    if (theTable.get(theColumn, j) == theValue)
      rows.insert(j);
  }
  return rows;
}

// The missingtext option, "nan" by default
std::string missing_text(const HTTP::Request& theReq)
{
  auto missing = theReq.getParameter("missingtext");
  if (!missing)
    return "nan";
  return *missing;
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Format without attributes
 */
// ----------------------------------------------------------------------

std::string SerialFormatter::format_plain(const Table& theTable,
                                          const TableFormatter::Names& theNames,
                                          const HTTP::Request& theReq,
                                          const Table::Indexes& theCols,
                                          const Table::Indexes& theRows) const
{
  try
  {
    std::string out;
    out.reserve(TableFormatter::default_minimum_size);

    std::string miss = missing_text(theReq);

    const auto& names = theTable.getNames(theNames, true);

    out += "a:";
    appendNumber(out, theRows.size());
    out += ":{";

    std::size_t row = 0;
    for (std::size_t j : theRows)
    {
      out += "i:";
      appendNumber(out, row++);
      out += ";a:";
      appendNumber(out, theCols.size());
      out += ":{";

      for (std::size_t i : theCols)
      {
        const std::string& name = names[i];
        const std::string& value = theTable.get(i, j);

        out += "s:";
        appendNumber(out, name.size());
        out += ":\"";
        out += name;
        out += "\";";

        out += "s:";
        appendNumber(out, value.empty() ? miss.size() : value.size());
        out += ":\"";
        if (value.empty())
          out += miss;
        else
          out += value;
        out += "\";";
      }
      out += "}";
    }

    out += "}";
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Format the rows as serialized PHP arrays
std::string SerialFormatter::format_rows(const Table& theTable,
                                         const TableFormatter::Names& theNames,
                                         const Table::Indexes& theCols,
                                         const Table::Indexes& theRows,
                                         const std::string& miss) const
{
  std::string out;
  if (theRows.size() > 1)
  {
    out += "a:";
    appendNumber(out, theRows.size());
    out += ":{";
  }

  std::size_t row = 0;
  for (std::size_t j : theRows)
  {
    if (theRows.size() > 1)
    {
      out += "i:";
      appendNumber(out, row++);
      out += ';';
    }

    out += "a:";
    appendNumber(out, theCols.size());
    out += ":{";

    for (std::size_t i : theCols)
    {
      const std::string& name = theNames[i];
      out += "s:";
      appendNumber(out, name.size());
      out += ":\"";
      out += name;
      out += "\";";

      const std::string& value = theTable.get(i, j);
      out += "s:";
      appendNumber(out, value.empty() ? miss.size() : value.size());
      out += ":\"";
      if (value.empty())
        out += miss;
      else
        out += value;
      out += "\";";
    }
    out += "}";
  }
  if (theRows.size() > 1)
    out += "}";
  return out;
}

// ----------------------------------------------------------------------
/*!
 * \brief Format recursion
 */
// ----------------------------------------------------------------------

std::string SerialFormatter::format_attributes(const Table& theTable,
                                               const TableFormatter::Names& theNames,
                                               const HTTP::Request& theReq,
                                               Table::Indexes& theCols,
                                               const Table::Indexes& theRows,
                                               std::list<std::string>& theAttributes) const
{
  try
  {
    std::string out;
    out.reserve(TableFormatter::default_minimum_size);

    std::string miss = missing_text(theReq);

    if (theAttributes.empty())
    {
      out += format_rows(theTable, theNames, theCols, theRows, miss);
    }
    else
    {
      // Find the ordinal of the attribute
      std::string attribute = theAttributes.front();
      theAttributes.pop_front();
      std::size_t nam = find_name(attribute, theNames);

      // Collect unique values in the attribute column

      std::set<std::string> values = unique_values(theTable, nam, theRows);

      // Remove the attribute column temporarily

      theCols.erase(nam);
      theAttributes.remove(attribute);

      // Process unique attribute values one at a time

      out += "a:";
      appendNumber(out, values.size());
      out += ":{";

      for (const std::string& value : values)
      {
        Table::Indexes rows = rows_with_value(theTable, nam, theRows, value);
        out += "s:";
        appendNumber(out, value.size());
        out += ":\"";
        out += value;
        out += "\";";

        out += format_attributes(theTable, theNames, theReq, theCols, rows, theAttributes);
      }
      out += "}";

      // Restore the attribute column

      theCols.insert(nam);
      theAttributes.push_front(attribute);
    }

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
 */
// ----------------------------------------------------------------------

std::string SerialFormatter::format(const Table& theTable,
                                    const TableFormatter::Names& theNames,
                                    const HTTP::Request& theReq,
                                    const TableFormatterOptions& /*theConfig*/) const
{
  try
  {
    std::string givenatts;
    auto attribs = theReq.getParameter("attributes");
    if (!attribs)
      givenatts = "";
    else
      givenatts = *attribs;

    std::list<std::string> atts = parse_attributes(givenatts);

    Table::Indexes cols = theTable.columns();
    Table::Indexes rows = theTable.rows();

    if (atts.empty())
      return format_plain(theTable, theNames, theReq, cols, rows);

    // Use the names stored in the table if none are given, like format_plain does
    return format_attributes(theTable, theTable.getNames(theNames, true), theReq, cols, rows, atts);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Avoid std::string allocations by appending via a buffer
void SerialFormatter::appendNumber(std::string& theOutput, std::size_t theNumber) const
{
  fmt::format_int f(theNumber);
  theOutput.append(f.data(), f.size());
}

}  // namespace Spine
}  // namespace SmartMet

// ======================================================================
