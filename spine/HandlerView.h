#pragma once

#include "HTTP.h"
#include "LogRange.h"
#include "LoggedRequest.h"
#include "Thread.h"
#include <macgyver/DateTime.h>
#include <atomic>
#include <cstddef>
#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <string>

class SmartMetPlugin;
namespace SmartMet::Spine::IPFilter
{
class IPFilter;
}  // namespace SmartMet::Spine::IPFilter
namespace SmartMet::Spine
{
class OTelLogger;
struct OTelOptions;
}  // namespace SmartMet::Spine

namespace SmartMet
{
namespace Spine
{
// Content handling typedefs

class AccessLogger;
class Reactor;

using ContentHandler = std::function<void(Reactor&, const HTTP::Request&, HTTP::Response&)>;

class HandlerView
{
 public:
  // Regular plugin
  HandlerView(ContentHandler theHandler,
              std::shared_ptr<IPFilter::IPFilter> theIpFilter,
              SmartMetPlugin* thePlugin,
              const std::string& theResource,
              bool loggingStatus,
              bool isprivate,
              const std::set<std::string>& supportedPostContexts,
              const std::string& accessLogDir,
              const OTelOptions& otelOptions);

  // CatchNoMatch handler
  explicit HandlerView(ContentHandler theHandler,
              const std::string& accessLogDir,
              const std::optional<std::string>& accessLogName,
              const OTelOptions& otelOptions);

  // Destructor
  ~HandlerView();

  HandlerView(const HandlerView& other) = delete;
  HandlerView(HandlerView&& other) = delete;
  HandlerView& operator=(const HandlerView& other) = delete;
  HandlerView& operator=(HandlerView&& other) = delete;

  // Handle a request
  bool handle(Reactor& theReactor, const HTTP::Request& theRequest, HTTP::Response& theResponse);

  // Log a request the server rejected before it reached the handler, for
  // example one whose header section was too large (431). Such a request never
  // passes through handle(), so without this it would be answered without
  // leaving a trace in the access log. The request is logged like any other,
  // subject to the logging status of the handler, with a zero duration.
  void logRejectedRequest(const std::string& uri,
                          const std::string& ip,
                          const std::string& method,
                          const std::string& version,
                          HTTP::Status status,
                          std::size_t contentLength);

  // See if this View is that of a CatchNoMatch
  bool isCatchNoMatch() const;

  // See if handler is private
  bool isPrivate() const { return itsPrivate; }

  // See if querying this plugin is fast
  bool queryIsFast(const HTTP::Request& theRequest) const;

  // See if making an admin query
  bool isAdminQuery(const HTTP::Request& theRequest) const;

  // Get the name of the associated plugin
  std::string getPluginName() const;

  // Set logging status for this handler
  void setLogging(bool newStatus);

  // Get logging status
  bool getLogging() const;

  // Clean too old entries from the log list and optionally flush the log after cleaning
  void cleanLog(const Fmi::DateTime& minTime, bool flush);

  // Flush pending requests to disk
  void flushLog();

  // Get logged requests
  LogRange getLoggedRequests();

  // Release a log range
  void releaseLogRange();

  // Lock a log range
  void lockLogRange();

  // Check whether handler uses specified plugin
  bool usesPlugin(const SmartMetPlugin* plugin) const;

  const SmartMetPlugin* getPlugin() const { return itsPlugin; }

  // Get URI
  const std::string& getResource() const;

  // Seconds a request may take, including streaming its response (0 = unlimited). The server
  // cancels a request which takes longer (Fmi::CancellationToken). Set when the handler is
  // registered from plugins.<name>.request_timeout or from the handler options, and changed
  // with the settimeout admin request.
  unsigned int getRequestTimeout() const;
  void setRequestTimeout(unsigned int theSeconds);

  // Whether the server cancels a request whose client has closed the connection, from
  // plugins.<name>.cancel_on_disconnect or the server wide cancel_on_disconnect
  bool getCancelOnDisconnect() const;
  void setCancelOnDisconnect(bool theFlag);

 private:
  void callHandler(Reactor& theReactor,
                   const HTTP::Request& theRequest,
                   HTTP::Response& theResponse) const;
  bool answerMethod(const HTTP::Request& theRequest, HTTP::Response& theResponse) const;
  bool rejectPostContentType(const HTTP::Request& theRequest, HTTP::Response& theResponse) const;
  void handleWithLogging(Reactor& theReactor,
                         const HTTP::Request& theRequest,
                         HTTP::Response& theResponse);

  // Assemble a LoggedRequest from its fields and append it to the in-memory
  // request log (when logging is enabled) and the OTel trace export. Takes
  // itsLoggingMutex internally. Used both for the immediate (non-streamed)
  // logging path and, deferred, for streamed responses once the connection
  // layer reports the actual number of body bytes streamed.
  void appendLoggedRequest(const std::string& uri,
                           const Fmi::TimeDuration& accessDuration,
                           const Fmi::TimeDuration& cpuDuration,
                           const std::string& status,
                           const std::string& ip,
                           const std::string& method,
                           const std::string& version,
                           std::size_t contentLength,
                           const std::string& etag,
                           const std::string& apikey);

  // The actual handler functor
  const ContentHandler itsHandler;

  // Any registered IP Filters
  std::shared_ptr<IPFilter::IPFilter> itsIpFilter;

  // Non-owning pointer to the plugin
  const SmartMetPlugin* itsPlugin = nullptr;

  // The base uri registered for this handler
  const std::string itsResource;

  // Flag to see if this is the fallthrough-handler
  const bool itsIsCatchNoMatch = false;

  // Flag to specify that handler is private
  const bool itsPrivate = false;

  // The request log for this handler
  LogListType itsRequestLog;

  // Mutex for logging operations
  mutable MutexType itsLoggingMutex;

  // Flag to see if logging is on
  std::atomic<bool> isLogging{false};  // read without the logging mutex by handle()

  // How many LogRanges are in use
  std::atomic<int> itsLogReaderCount{0};

  // Iterator to point to the last request flushed to disk
  LogListType::iterator itsLastFlushedRequest;

  // Handle for access log file
  std::unique_ptr<AccessLogger> itsAccessLog;

  // Handle for OpenTelemetry trace export (null when OTel is disabled)
  std::unique_ptr<OTelLogger> itsOTelLog;

  // Supported POST content types
  // application/x-www-form-urlencoded is always supported
  std::set<std::string> itsSupportedPostContents;

  // Supported POST content types as a comma-separated string for error responses
  std::string itsSupportedPostContentsString;

  bool checkPostContentType;

  // Cancellation of the requests, see getRequestTimeout(). Last so that the offsets of the
  // members above do not change.
  std::atomic<unsigned int> itsRequestTimeout{0};
  std::atomic<bool> itsCancelOnDisconnect{false};
};

}  // namespace Spine
}  // namespace SmartMet
