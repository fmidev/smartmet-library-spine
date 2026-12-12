#pragma once

#include "LoggedRequest.h"
#include <macgyver/DateTime.h>
#include <cstddef>
#include <iterator>
#include <list>
#include <map>
#include <string>
#include <tuple>

namespace SmartMet
{
namespace Spine
{
class HandlerView;

// A proxy object to pass a log range to users and then to release the range when done
// so that log cleaning can proceed.
//
// The range is the log as it was when the range was created under the logging mutex. Request
// threads keep appending to the list without waiting for the readers, so iteration stops at the
// last element of the snapshot instead of at the end of the list: the end of the list and the link
// out of its last element change whenever a request is logged.

class LogRange
{
 public:
  ~LogRange();
  LogRange(const LogListType& theLog, HandlerView* theHandler);

  LogRange(const LogRange& theOther);
  LogRange() = delete;
  LogRange& operator=(const LogRange&) = delete;

  class const_iterator
  {
   public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = LoggedRequest;
    using difference_type = std::ptrdiff_t;
    using pointer = const LoggedRequest*;
    using reference = const LoggedRequest&;

    const_iterator() = default;

    reference operator*() const { return *itsPos; }
    pointer operator->() const { return &*itsPos; }

    const_iterator& operator++()
    {
      if (itsPos == itsLast)
        itsAtEnd = true;
      else
        ++itsPos;
      return *this;
    }

    const_iterator operator++(int)
    {
      const_iterator tmp = *this;
      ++*this;
      return tmp;
    }

    bool operator==(const const_iterator& theOther) const
    {
      if (itsAtEnd || theOther.itsAtEnd)
        return itsAtEnd == theOther.itsAtEnd;
      return itsPos == theOther.itsPos;
    }

    bool operator!=(const const_iterator& theOther) const { return !(*this == theOther); }

   private:
    friend class LogRange;
    const_iterator(LogListType::const_iterator thePos,
                   LogListType::const_iterator theLast,
                   bool theAtEnd)
        : itsPos(thePos), itsLast(theLast), itsAtEnd(theAtEnd)
    {
    }

    LogListType::const_iterator itsPos;
    LogListType::const_iterator itsLast;
    bool itsAtEnd = true;
  };

  const_iterator begin() const;
  const_iterator end() const;

 private:
  LogListType::const_iterator itsBegin;
  LogListType::const_iterator itsLast;  // last element of the snapshot
  bool itsEmpty = true;
  HandlerView* itsHandlerView = nullptr;
};

// Logging-related typedefs
using LoggedRequests = std::map<std::string, LogRange>;

// Fields are: Logging enabled flag, the logged requests, last cleanup time
using AccessLogStruct = std::tuple<bool, LoggedRequests, Fmi::DateTime>;

}  // namespace Spine
}  // namespace SmartMet
