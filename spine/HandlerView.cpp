#include "HandlerView.h"
#include "AccessLogger.h"
#include "FmiApiKey.h"
#include "IPFilter.h"
#include "OTelLogger.h"
#include "OTelOptions.h"
#include "Reactor.h"
#include "RequestWatcher.h"
#include "SmartMetPlugin.h"
#include <boost/algorithm/string.hpp>
#include <boost/thread.hpp>
#include <macgyver/Cancellation.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/Join.h>
#include <macgyver/StringConversion.h>
#include <algorithm>
#include <cassert>
#include <ctime>
#include <exception>
#include <functional>
#include <iostream>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace std::literals;

namespace
{
bool isNotOld(const Fmi::DateTime& target, const SmartMet::Spine::LoggedRequest& compare)
{
  return compare.getRequestEndTime() > target;
}

// Returns the iterator of the first request that has not yet been
// flushed to disk. The marker convention is: ``end()`` means "no
// entry has been flushed yet" (std::list iterators have no
// "before-begin" position so we use end() as the sentinel).
SmartMet::Spine::LogListType::iterator firstUnflushed(
    SmartMet::Spine::LogListType& log,
    SmartMet::Spine::LogListType::iterator marker)
{
  if (marker == log.end())
    return log.begin();
  return std::next(marker);
}

// Request headers a browser may send to the server in addition to the CORS-safelisted ones
const std::set<std::string> cors_request_headers = {"authorization",
                                                    "cache-control",
                                                    "content-type",
                                                    "fmi-apikey",
                                                    "if-match",
                                                    "if-modified-since",
                                                    "if-none-match",
                                                    "if-unmodified-since",
                                                    "range",
                                                    "x-requested-with"};

// The supported ones of the headers listed in an Access-Control-Request-Headers header
std::string allowedCorsHeaders(const std::string& theRequestedHeaders)
{
  std::vector<std::string> names;
  boost::algorithm::split(names, theRequestedHeaders, boost::is_any_of(","));
  std::vector<std::string> allowed;
  for (auto& name : names)
  {
    boost::algorithm::trim(name);
    if (cors_request_headers.count(Fmi::ascii_tolower_copy(name)) > 0)
      allowed.push_back(name);
  }
  return boost::algorithm::join(allowed, ", ");
}

// Set the CORS headers of an OPTIONS response if the request is a CORS preflight request
void setCorsPreflightHeaders(const SmartMet::Spine::HTTP::Request& theRequest,
                             SmartMet::Spine::HTTP::Response& theResponse)
{
  // Checking for CORS preflight headers
  // https://developer.mozilla.org/en-US/docs/Glossary/Preflight_request
  if (theRequest.getHeader("Access-Control-Request-Method"))
  {
    // Clone header 'Allow' to 'Access-Control-Allow-Methods' for CORS
    auto h1 = theResponse.getHeader("Allow");
    assert(bool(h1));  // HTTP::Response::stockOptionsResponse should have set this header
    theResponse.setHeader("Access-Control-Allow-Methods", *h1);

    // Credentials are never allowed, so any origin may read the responses
    auto opt_origin = theRequest.getHeader("Origin");
    if (opt_origin)
    {
      theResponse.setHeader("Access-Control-Allow-Origin", *opt_origin);
      theResponse.setHeader("Vary", "Origin");
    }

    auto opt_req_headers = theRequest.getHeader("Access-Control-Request-Headers");
    if (opt_req_headers)
    {
      const auto allowed = allowedCorsHeaders(*opt_req_headers);
      if (!allowed.empty())
        theResponse.setHeader("Access-Control-Allow-Headers", allowed);
    }

    theResponse.setHeader("Access-Control-Max-Age", "86400");
  }
}

// The CPU time between two CLOCK_THREAD_CPUTIME_ID readings
Fmi::TimeDuration cpuDurationBetween(const struct timespec& cpu_before,
                                     const struct timespec& cpu_after)
{
  // Convert the timespec delta to a Fmi::TimeDuration. Carry the
  // nanosecond field if it went negative across a second
  // boundary; split into seconds + microseconds to avoid the
  // 32-bit overflow of Fmi::Microseconds(int) on long-running
  // requests.
  long cpu_secs = cpu_after.tv_sec - cpu_before.tv_sec;
  long cpu_nsec = cpu_after.tv_nsec - cpu_before.tv_nsec;
  if (cpu_nsec < 0)
  {
    --cpu_secs;
    cpu_nsec += 1'000'000'000L;
  }
  return Fmi::Seconds(static_cast<int>(cpu_secs)) +
         Fmi::Microseconds(static_cast<int>(cpu_nsec / 1000));
}

}  // namespace

namespace p = std::placeholders;

namespace SmartMet
{
namespace Spine
{
HandlerView::HandlerView(ContentHandler theHandler,
                         std::shared_ptr<IPFilter::IPFilter> theIpFilter,
                         SmartMetPlugin* thePlugin,
                         const std::string& theResource,
                         bool loggingStatus,
                         bool isprivate,
                         const std::set<std::string>& supportedPostContexts,
                         const std::string& accessLogDir,
                         const OTelOptions& otelOptions)
    : itsHandler(std::move(theHandler)),
      itsIpFilter(std::move(theIpFilter)),
      itsPlugin(thePlugin),
      itsResource(theResource),
      itsPrivate(isprivate),
      isLogging(loggingStatus),
      itsLastFlushedRequest(itsRequestLog.begin()),
      itsAccessLog(new AccessLogger(theResource, accessLogDir)),
      itsOTelLog(otelOptions.enabled && otelOptions.traces
                     ? std::make_unique<OTelLogger>(theResource, otelOptions)
                     : nullptr),
      checkPostContentType(true)
{
  try
  {
    if (isLogging)
      itsAccessLog->start();

    if (itsOTelLog)
      itsOTelLog->start();

    // Insert supported POST contexts
    itsSupportedPostContents.insert("application/x-www-form-urlencoded"s);
    for (const auto& content : supportedPostContexts)
      itsSupportedPostContents.insert(Fmi::ascii_tolower_copy(content));

    itsSupportedPostContentsString = Fmi::join(itsSupportedPostContents, ", ");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

HandlerView::HandlerView(
    ContentHandler theHandler,
    const std::string& accessLogDir,
    const std::optional<std::string>& name,
    const OTelOptions& otelOptions)

    : itsHandler(std::move(theHandler)),
      itsIsCatchNoMatch(true),
      isLogging(name.has_value()),
      itsLastFlushedRequest(itsRequestLog.begin()),
      itsOTelLog(otelOptions.enabled && otelOptions.traces
                     ? std::make_unique<OTelLogger>(name.value_or("default-handler"), otelOptions)
                     : nullptr),
      checkPostContentType(false)
{
  if (name)
  {
    itsAccessLog = std::make_unique<AccessLogger>(*name, accessLogDir);
    itsAccessLog->start();
  }
  if (itsOTelLog)
    itsOTelLog->start();
}

HandlerView::~HandlerView()
{
  try
  {
    flushLog();
  }
  catch (...)
  {
    // Throwing from a destructor would terminate the process
    Fmi::Exception::Trace(BCP, "Failed to flush the access log").printError();
  }
}

bool HandlerView::handle(Reactor& theReactor,
                         const HTTP::Request& theRequest,
                         HTTP::Response& theResponse)
{
  try
  {
    if (!itsIsCatchNoMatch)
    {
      if (itsIpFilter != nullptr)
      {
        if (!itsIpFilter->match(theRequest.getClientIP()))
        {
          // False means ip filter blocked this
          return false;
        }
      }
    }

    // Method handling (OPTIONS/CORS preflight, POST content type check,
    // unsupported method rejection) must not depend on whether logging is
    // enabled, so it is done before choosing the fast or logging path.
    if (answerMethod(theRequest, theResponse))
      return true;

    if ((!isLogging || !itsAccessLog) && !itsOTelLog)
    {
      // No logging of any kind — take the fast path
      auto key = theReactor.insertActiveRequest(theRequest);
      try
      {
        callHandler(theReactor, theRequest, theResponse);
        theReactor.removeActiveRequest(key, theResponse.getStatus());
      }
      catch (...)
      {
        theReactor.removeActiveRequest(key, theResponse.getStatus());
        throw;
      }
    }
    else
    {
      handleWithLogging(theReactor, theRequest, theResponse);
    }

    return true;
  }
  catch (...)
  {
    std::cerr << Fmi::Exception::Trace(BCP, "Operation failed! HandlerView::handle aborted") << std::endl;
    return true;
  }
}

// Call the handler. The response of a request cancelled while being handled (see
// Fmi::CancellationToken) is replaced, whatever the handler made of the cancellation: the
// handler may have answered with an error of its own or with partial results.
void HandlerView::callHandler(Reactor& theReactor,
                              const HTTP::Request& theRequest,
                              HTTP::Response& theResponse) const
{
  const auto token = Fmi::current_cancellation_token();

  // Interrupts the handler at a boost interruption point once the request is cancelled
  auto watch = theReactor.getRequestWatcher().watch(token);

  std::exception_ptr error;
  try
  {
    itsHandler(theReactor, theRequest, theResponse);
  }
  catch (...)
  {
    error = std::current_exception();
  }

  if (watch.stop())
  {
    // Interrupted, also if the handler caught the interruption. The cancelled token
    // throws, which marks the request interrupted.
    try
    {
      token->check();
    }
    catch (...)
    {
    }
  }

  // Other interruptions, for example by the shutdown of the thread pool, pass through
  if (!token || !token->interrupted())
  {
    if (error)
      std::rethrow_exception(error);
    return;
  }

  theResponse = HTTP::Response();
  theResponse.setStatus(HTTP::Status::service_unavailable);
  theResponse.setHeader("Content-Type", "text/plain; charset=UTF-8");
  theResponse.setHeader("Cache-Control", "no-cache, must-revalidate");
  theResponse.setContent(std::string(Fmi::to_string(token->reason())) + "\n");
}

// Answer OPTIONS requests, POST requests with an unsupported content type and requests with an
// unsupported method. Returns false if the request should be passed to the handler.
bool HandlerView::answerMethod(const HTTP::Request& theRequest, HTTP::Response& theResponse) const
{
  const auto method = theRequest.getMethod();
  if (method == HTTP::RequestMethod::OPTIONS)
  {
    theResponse = HTTP::Response::stockOptionsResponse({"GET", "HEAD", "POST", "OPTIONS"});
    setCorsPreflightHeaders(theRequest, theResponse);
    return true;
  }

  if (method == HTTP::RequestMethod::POST)
    return rejectPostContentType(theRequest, theResponse);

  if (method != HTTP::RequestMethod::GET)
  {
    // Unsupported method
    theResponse.setStatus(HTTP::method_not_allowed);
    theResponse.setHeader("Allow", "GET, HEAD, POST, OPTIONS");
    return true;
  }
  return false;
}

// Reject a POST request with a missing or an unsupported content type, false if accepted
bool HandlerView::rejectPostContentType(const HTTP::Request& theRequest,
                                        HTTP::Response& theResponse) const
{
  // Check that content type is supported
  auto opt_content_type = theRequest.getHeader("Content-Type");
  if (!opt_content_type)
  {
    // No content type, reject the request
    theResponse.setStatus(HTTP::bad_request);
    theResponse.setContent("Content-Type header is required for POST requests.\n"
      "Allowed: " + itsSupportedPostContentsString);
    return true;
  }

  // Normalize content type (remove parameters)
  std::string content_type = Fmi::ascii_tolower_copy(*opt_content_type);
  const std::size_t sep = content_type.find(';');
  if (sep != std::string::npos)
    content_type = content_type.substr(0, sep);
  // Optional whitespace is allowed around the media type
  boost::algorithm::trim(content_type);

  if (checkPostContentType
     && itsSupportedPostContents.find(content_type) == itsSupportedPostContents.end())
  {
    // Unsupported content type
    theResponse.setStatus(HTTP::not_implemented);
    theResponse.setContent("Unsupported Content-Type '" + content_type + "',\n"
      "Allowed: " + itsSupportedPostContentsString + "\n");
    return true;
  }
  return false;
}

// Run the handler measuring its duration and log the request
void HandlerView::handleWithLogging(Reactor& theReactor,
                                    const HTTP::Request& theRequest,
                                    HTTP::Response& theResponse)
{
  auto key = theReactor.insertActiveRequest(theRequest);
  // CPU-time bracketing via CLOCK_THREAD_CPUTIME_ID. The clock
  // advances only while THIS thread is on-CPU, so the resulting
  // duration measures actual compute time (user + kernel) and
  // excludes off-CPU stalls (lock waits, I/O, sleeps) that the
  // wall-clock difference would include. ?what=servicestats
  // surfaces the average as AverageCPUMs alongside the existing
  // wall-clock AverageDuration so operators can read CPU-bound
  // vs wait-bound handlers at a glance. The clock_gettime call
  // itself resolves through the vDSO on modern kernels (~10 ns)
  // so the per-request overhead is unmeasurable next to the
  // existing wall-clock bracketing.
  struct timespec cpu_before
  {
  };
  struct timespec cpu_after
  {
  };
  ::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &cpu_before);
  auto before = Fmi::MicrosecClock::universal_time();

  std::exception_ptr error;
  try
  {
    callHandler(theReactor, theRequest, theResponse);
  }
  catch (boost::thread_interrupted&)
  {
    // Let thread interruption exceptions pass through
    throw;
  }
  catch (...)
  {
    error = std::current_exception();
  }
  auto accessDuration = Fmi::MicrosecClock::universal_time() - before;
  ::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &cpu_after);
  theReactor.removeActiveRequest(key, theResponse.getStatus());

  const auto cpuDuration = cpuDurationBetween(cpu_before, cpu_after);

  // Reading the key throws if the parameter is repeated. The request has been handled by
  // now and must be logged regardless.
  std::optional<std::string> apikey;
  try
  {
    apikey = FmiApiKey::getFmiApiKey(theRequest);
  }
  catch (...)
  {
  }
  const std::string apikeyStr = (apikey ? *apikey : "-");

  // The server hands HEAD requests to the handlers as GET requests, and
  // records the original method in an internal header (it strips the
  // header from client requests).
  const auto originalMethod = theRequest.getHeader("X-SmartMet-Original-Method");
  const std::string logMethod =
      (originalMethod ? *originalMethod : theRequest.getMethodString());

  if (theResponse.hasStreamContent())
  {
    // Streamed response: the body size and the true wall-clock duration
    // are not known yet — the data is produced and sent chunk by chunk by
    // the connection layer after this returns. Defer the access-log write
    // to stream completion. Capture the request-derived fields and the
    // handler-start instant (before) by value; the connection invokes the
    // handler with the actual bytes streamed, and the total duration is
    // measured to that moment. cpuDuration is the handler-thread CPU time
    // as measured before — unchanged here, and not part of the file access
    // log in any case (it only feeds the admin servicestats metric).
    const std::string uri    = theRequest.getURI();
    const std::string ip     = theRequest.getClientIP();
    theResponse.setStreamCompletionHandler(
        [this, uri, ip, logMethod, apikeyStr, before, cpuDuration](const HTTP::Response& response,
                                                                std::size_t bytesSent)
        {
          const auto totalDuration = Fmi::MicrosecClock::universal_time() - before;
          auto etag = response.getHeader("ETag");
          appendLoggedRequest(uri,
                              totalDuration,
                              cpuDuration,
                              response.getStatusString(),
                              ip,
                              logMethod,
                              response.getVersion(),
                              bytesSent,
                              (etag ? *etag : "-"),
                              apikeyStr);
        });
  }
  else
  {
    auto etag = theResponse.getHeader("ETag");
    appendLoggedRequest(theRequest.getURI(),
                        accessDuration,
                        cpuDuration,
                        theResponse.getStatusString(),
                        theRequest.getClientIP(),
                        logMethod,
                        theResponse.getVersion(),
                        theResponse.getContentLength(),
                        (etag ? *etag : "-"),
                        apikeyStr);
  }

  if (error)
    std::rethrow_exception(error);
}

void HandlerView::setLogging(bool newStatus)
{
  try
  {
    // NoMatchHandler may be configured with both logging enabled and disabled.
    // Do nothing if access log pointer is empty. No need to lock mutex either
    // as logger pointer is not changed after construction.
    if (!itsAccessLog)
    {
      return;
    }

    // Snapshot of pending entries to flush, captured under the lock
    // and written to disk after we drop it. Same lock-vs-IO split
    // as cleanLog / flushLog: a high-traffic log queue can take
    // seconds to flush; holding the WriteLock for that long stalls
    // every concurrent request handler waiting to enqueue its own
    // log entry (HandlerView::handle, line 262).
    std::vector<LoggedRequest> to_flush;
    LogListType cleared_owner;  // takes ownership of the cleared queue
    bool transitioned_off = false;

    {
      WriteLock lock(itsLoggingMutex);

      const bool previousStatus = isLogging;
      isLogging = newStatus;

      if (isLogging == previousStatus)
      {
        // No change in status, simply return.
        return;
      }

      if (!isLogging)
      {
        // True -> false: snapshot pending entries for one final
        // flush, then move the in-memory queue into a local list
        // so its destructors run AFTER the lock is released.
        auto first = firstUnflushed(itsRequestLog, itsLastFlushedRequest);
        if (first != itsRequestLog.end())
          to_flush.assign(first, itsRequestLog.end());
        cleared_owner.splice(cleared_owner.end(), itsRequestLog);
        itsLastFlushedRequest = itsRequestLog.end();
        transitioned_off = true;
      }
      else
      {
        // False -> true: nothing to flush; reset the marker and
        // (re-)open the on-disk file. itsAccessLog->start() opens
        // an ofstream which is a quick syscall but does no I/O
        // beyond create-if-missing, so it stays under the lock.
        itsLastFlushedRequest = itsRequestLog.end();
        itsAccessLog->start();
      }
    }

    if (!to_flush.empty())
    {
      for (const auto& r : to_flush)
        itsAccessLog->log(r);
      itsAccessLog->flush();
      if (itsOTelLog)
        itsOTelLog->flush();
    }
    if (transitioned_off)
      itsAccessLog->stop();
    // cleared_owner destructs here, outside the lock.
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool HandlerView::isCatchNoMatch() const
{
  return itsIsCatchNoMatch;
}

bool HandlerView::queryIsFast(const HTTP::Request& theRequest) const
{
  try
  {
    // Assume that all requests with no plugin are fast queries
    // Otherwise ask the plugin
    return !itsPlugin || itsPlugin->queryIsFast(theRequest);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool HandlerView::isAdminQuery(const HTTP::Request& theRequest) const
{
  try
  {
    // Assume that all requests with no plugin are admin queries
    // Otherwise ask the plugin if it is an admin query
    return !itsPlugin || itsPlugin->isAdminQuery(theRequest);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string HandlerView::getPluginName() const
{
  try
  {
    return itsPlugin ? itsPlugin->getPluginName() : "<builtin>";
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool HandlerView::getLogging() const
{
  ReadLock lock(itsLoggingMutex);
  return isLogging;
}

// Periodic cleaner driven from ContentHandlerMap::cleanLog (every
// 5 s). The previous implementation held the WriteLock for the
// duration of (a) the disk flush — slow, sometimes seconds under
// concurrent reader load — and (b) the destruction of N
// LoggedRequest objects (each carrying ~10 std::string members).
// Both are now off the critical path.
//
// Phase A: under a brief WriteLock, copy entries pending flush into
//          a local vector and advance ``itsLastFlushedRequest``.
//          The lock is released immediately afterwards.
// Phase B: write the local vector to disk with NO LOCK HELD.
//          Concurrent request handlers can ``push_back`` freely.
// Phase C: under another brief WriteLock, splice the to-be-purged
//          prefix into a local list. Drop the lock. The local
//          list destructs outside the critical section so request
//          handlers don't queue behind N std::string frees.
void HandlerView::cleanLog(const Fmi::DateTime& minTime, bool flush)
{
  try
  {
    // ----- Phase A: snapshot entries pending flush -----
    std::vector<LoggedRequest> to_flush;
    if (flush && itsAccessLog)
    {
      WriteLock lock(itsLoggingMutex);
      auto first = firstUnflushed(itsRequestLog, itsLastFlushedRequest);
      if (first != itsRequestLog.end())
      {
        to_flush.assign(first, itsRequestLog.end());
        itsLastFlushedRequest = std::prev(itsRequestLog.end());
      }
    }

    // ----- Phase B: disk I/O outside the lock -----
    if (!to_flush.empty())
    {
      for (const auto& r : to_flush)
        itsAccessLog->log(r);
      itsAccessLog->flush();
      if (itsOTelLog)
        itsOTelLog->flush();
    }

    // ----- Phase C: purge old entries; destructors run unlocked -----
    LogListType erased_owner;
    {
      WriteLock lock(itsLoggingMutex);

      // Skip the purge if a LogRange (?what=lastrequests) is in
      // flight; it holds raw iterators we mustn't invalidate. The
      // entries will be picked up on the next cycle.
      if (itsLogReaderCount != 0)
        return;

      auto purge_end = std::find_if(itsRequestLog.begin(),
                                     itsRequestLog.end(),
                                     std::bind(isNotOld, minTime, p::_1));

      if (purge_end != itsRequestLog.begin())
      {
        // After Phase A, ``itsLastFlushedRequest`` points to the
        // most recent entry. If we are erasing every entry
        // (purge_end == end()), the marker becomes invalid; reset
        // to end(). Otherwise the most recent entry survives and
        // the iterator remains valid (std::list iterator stability).
        if (purge_end == itsRequestLog.end())
          itsLastFlushedRequest = itsRequestLog.end();

        // splice() transfers nodes between lists in O(N) (size
        // bookkeeping) without allocating, copying, or destructing.
        // The destructors then fire when ``erased_owner`` goes out
        // of scope below — outside the WriteLock.
        erased_owner.splice(erased_owner.end(),
                             itsRequestLog,
                             itsRequestLog.begin(),
                             purge_end);
      }
    }
    // erased_owner destructs here, outside the lock.
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void HandlerView::logRejectedRequest(const std::string& uri,
                                     const std::string& ip,
                                     const std::string& method,
                                     const std::string& version,
                                     HTTP::Status status,
                                     std::size_t contentLength)
{
  try
  {
    const Fmi::TimeDuration noDuration(0, 0, 0);
    appendLoggedRequest(uri,
                        noDuration,
                        noDuration,
                        Fmi::to_string(static_cast<int>(status)),
                        ip,
                        method,
                        version,
                        contentLength,
                        "-",
                        "-");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void HandlerView::appendLoggedRequest(const std::string& uri,
                                      const Fmi::TimeDuration& accessDuration,
                                      const Fmi::TimeDuration& cpuDuration,
                                      const std::string& status,
                                      const std::string& ip,
                                      const std::string& method,
                                      const std::string& version,
                                      std::size_t contentLength,
                                      const std::string& etag,
                                      const std::string& apikey)
{
  try
  {
    WriteLock lock(itsLoggingMutex);

    // Build the LoggedRequest used by both file access log and OTel.
    // requestEndTime is taken now, i.e. at handler return for normal
    // responses and at stream completion for deferred streamed ones.
    const LoggedRequest logged(uri,
                               Fmi::MicrosecClock::local_time(),
                               accessDuration,
                               cpuDuration,
                               status,
                               ip,
                               method,
                               version,
                               contentLength,
                               etag,
                               apikey);

    // isLogging may have changed since the request started.
    if (isLogging)
      itsRequestLog.push_back(logged);

    // OTel export is independent of file logging toggle.
    // BatchSpanProcessor queues the span internally and returns immediately.
    if (itsOTelLog)
      itsOTelLog->log(logged);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Operator-driven flush (e.g. handler destructor on shutdown). Same
// lock-vs-IO split as cleanLog's Phase A + B; no purge phase.
void HandlerView::flushLog()
{
  try
  {
    std::vector<LoggedRequest> to_flush;
    {
      WriteLock lock(itsLoggingMutex);
      if (itsAccessLog == nullptr)
        return;
      auto first = firstUnflushed(itsRequestLog, itsLastFlushedRequest);
      if (first != itsRequestLog.end())
      {
        to_flush.assign(first, itsRequestLog.end());
        itsLastFlushedRequest = std::prev(itsRequestLog.end());
      }
    }
    if (!to_flush.empty())
    {
      for (const auto& r : to_flush)
        itsAccessLog->log(r);
      itsAccessLog->flush();
      if (itsOTelLog)
        itsOTelLog->flush();
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

LogRange HandlerView::getLoggedRequests()
{
  ReadLock lock(itsLoggingMutex);
  lockLogRange();
  return {itsRequestLog, this};
}

void HandlerView::releaseLogRange()
{
  --itsLogReaderCount;
}

void HandlerView::lockLogRange()
{
  ++itsLogReaderCount;
}

bool HandlerView::usesPlugin(const SmartMetPlugin* plugin) const
{
  return plugin == itsPlugin;
}

const std::string& HandlerView::getResource() const
{
  return itsResource;
}

unsigned int HandlerView::getRequestTimeout() const
{
  return itsRequestTimeout.load();
}

void HandlerView::setRequestTimeout(unsigned int theSeconds)
{
  itsRequestTimeout = theSeconds;
}

bool HandlerView::getCancelOnDisconnect() const
{
  return itsCancelOnDisconnect.load();
}

void HandlerView::setCancelOnDisconnect(bool theFlag)
{
  itsCancelOnDisconnect = theFlag;
}

}  // namespace Spine
}  // namespace SmartMet
