#include "LogRange.h"
#include "HandlerView.h"

namespace SmartMet
{
namespace Spine
{
LogRange::~LogRange()
{
  itsHandlerView->releaseLogRange();  // decrements reader count
}

// Must be called with the logging mutex of the handler locked
LogRange::LogRange(const LogListType& theLog, HandlerView* theHandler)
    : itsBegin(theLog.begin()),
      itsLast(theLog.empty() ? theLog.begin() : std::prev(theLog.end())),
      itsEmpty(theLog.empty()),
      itsHandlerView(theHandler)
{
}

LogRange::LogRange(const LogRange& theOther)
    : itsBegin(theOther.itsBegin),
      itsLast(theOther.itsLast),
      itsEmpty(theOther.itsEmpty),
      itsHandlerView(theOther.itsHandlerView)
{
  itsHandlerView->lockLogRange();
}

LogRange::const_iterator LogRange::begin() const
{
  return {itsBegin, itsLast, itsEmpty};
}
LogRange::const_iterator LogRange::end() const
{
  return {itsLast, itsLast, true};
}

}  // namespace Spine
}  // namespace SmartMet
