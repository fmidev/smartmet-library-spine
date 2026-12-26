#include "HTTP.h"
#include "HTTPParsers.h"
#include <boost/algorithm/string.hpp>
#include <boost/iostreams/copy.hpp>
#include <boost/iostreams/filter/gzip.hpp>
#include <boost/iostreams/filter/lzma.hpp>
#include <boost/iostreams/filter/zstd.hpp>
#include <boost/iostreams/filtering_streambuf.hpp>
#include <boost/regex.hpp>
#include <boost/spirit/include/qi.hpp>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <list>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

// Code from http://www.boost.org/doc/libs/1_52_0/tools/inspect/link_check.cpp
// Boost inspect tools parse URIs etc to validate documentation

namespace
{
int getStatusCodeForStatusLine(SmartMet::Spine::HTTP::Status status)
{
  if (status == SmartMet::Spine::HTTP::Status::high_load ||
      status == SmartMet::Spine::HTTP::Status::shutdown)
  {
    return static_cast<int>(SmartMet::Spine::HTTP::Status::service_unavailable);
  }

  return static_cast<int>(status);
}

std::optional<SmartMet::Spine::HTTP::Status> getCustomStatusForHeaderValue(
    const std::string& headerValue)
{
  const auto value = boost::algorithm::to_lower_copy(boost::algorithm::trim_copy(headerValue));

  if (value == "1234" || value == "high_load")
    return SmartMet::Spine::HTTP::Status::high_load;

  if (value == "3210" || value == "shutdown")
    return SmartMet::Spine::HTTP::Status::shutdown;

  return {};
}

SmartMet::Spine::HTTP::Status recoverCustomStatusCode(
    SmartMet::Spine::HTTP::Status responseStatus,
    const SmartMet::Spine::HTTP::HeaderMap& headers)
{
  if (responseStatus != SmartMet::Spine::HTTP::Status::service_unavailable)
  {
    return responseStatus;
  }

  using SmartMet::Spine::HTTP::smartmet_error_header;
  const auto iter = headers.find(std::string(smartmet_error_header));
  if (iter == headers.end())
  {
    return responseStatus;
  }

  const auto customStatus = getCustomStatusForHeaderValue(iter->second);
  if (customStatus)
  {
    return *customStatus;
  }

  std::cerr << "Warning: Ignoring unknown " << smartmet_error_header << " value '" << iter->second
            << "' in HTTP 503 response" << std::endl;

  return responseStatus;
}

void parseTokens(SmartMet::Spine::HTTP::ParamMap& outputMap,
                 const std::string& inputString,
                 const std::string& delimiter)
{
  try
  {
    std::list<boost::iterator_range<std::string::const_iterator>> getTokens;
    auto get_range = boost::make_iterator_range(inputString.begin(), inputString.end());
    boost::algorithm::split(getTokens, get_range, boost::is_any_of(delimiter));
    for (const auto& token : getTokens)
    {
      auto delimiter_range = boost::algorithm::find_first(token, "=");
      auto first = SmartMet::Spine::HTTP::urldecode(
          std::string(token.begin(), delimiter_range.begin()));
      if (first.empty())  // Ignore any empty parameters
        continue;
      auto second = std::string(delimiter_range.end(), token.end());

      boost::algorithm::replace_all(second, "+", " ");  // replace plusses with spaces
      second = SmartMet::Spine::HTTP::urldecode(second);

      outputMap.insert(std::make_pair(first, second));
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // anonymous namespace

namespace SmartMet
{
namespace Spine
{
namespace HTTP
{
namespace StatusStrings
{
const std::string ok = "OK";
const std::string created = "Created";
const std::string accepted = "Accepted";
const std::string no_content = "No Content";
const std::string multiple_choices = "Multiple Choices";
const std::string moved_permanently = "Moved Permanently";
const std::string moved_temporarily = "Moved Temporarily";
const std::string not_modified = "Not Modified";
const std::string bad_request = "Bad Request";
const std::string unauthorized = "Unauthorized";
const std::string forbidden = "Forbidden";
const std::string not_found = "Not Found";
const std::string method_not_allowed = "Method Not Allowed";
const std::string not_acceptable = "Not Acceptable";
const std::string internal_server_error = "Internal Server Error";
const std::string not_implemented = "Not Implemented";
const std::string bad_gateway = "Bad Gateway";
const std::string service_unavailable = "Service Unavailable";
const std::string length_required = "Length Required";
const std::string precondition_failed = "Precondition Failed";
const std::string request_entity_too_large = "Request Entity Too Large";
const std::string request_header_fields_too_large = "Request Header Fields Too Large";
const std::string request_timeout = "Request Timeout";
const std::string expectation_failed = "Expectation Failed";
const std::string high_load = "High Load in Backend Server";
const std::string shutdown = "Shutdown in progress";

namespace
{
std::string statusCodeToString(Status theStatus)
{
  try
  {
    switch (theStatus)
    {
      case Status::ok:
        return ok;
      case Status::created:
        return created;
      case Status::accepted:
        return accepted;
      case Status::no_content:
        return no_content;
      case Status::multiple_choices:
        return multiple_choices;
      case Status::moved_permanently:
        return moved_permanently;
      case Status::moved_temporarily:
        return moved_temporarily;
      case Status::not_modified:
        return not_modified;
      case Status::bad_request:
        return bad_request;
      case Status::unauthorized:
        return unauthorized;
      case Status::forbidden:
        return forbidden;
      case Status::not_found:
        return not_found;
      case Status::method_not_allowed:
        return method_not_allowed;
      case Status::not_acceptable:
        return not_acceptable;
      case Status::internal_server_error:
        return internal_server_error;
      case Status::not_implemented:
        return not_implemented;
      case Status::bad_gateway:
        return bad_gateway;
      case Status::service_unavailable:
        return service_unavailable;
      case Status::length_required:
        return length_required;
      case Status::precondition_failed:
        return precondition_failed;
      case Status::request_entity_too_large:
        return request_entity_too_large;
      case Status::request_header_fields_too_large:
        return request_header_fields_too_large;
      case Status::request_timeout:
        return request_timeout;
      case Status::expectation_failed:
        return expectation_failed;
      case Status::not_a_status:
        return internal_server_error;
      case Status::high_load:
        return high_load;
      case Status::shutdown:
        return shutdown;
#ifndef UNREACHABLE
      default:
        return internal_server_error;
#endif
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}
}  // namespace
}  // namespace StatusStrings

namespace StockReplies
{
const std::string ok;

const std::string created =
    "<html>"
    "<head><title>Created</title></head>"
    "<body><h1>201 Created</h1></body>"
    "</html>";

const std::string accepted =
    "<html>"
    "<head><title>Accepted</title></head>"
    "<body><h1>202 Accepted</h1></body>"
    "</html>";

const std::string no_content;

const std::string multiple_choices =
    "<html>"
    "<head><title>Multiple Choices</title></head>"
    "<body><h1>300 Multiple Choices</h1></body>"
    "</html>";

const std::string moved_permanently =
    "<html>"
    "<head><title>Moved Permanently</title></head>"
    "<body><h1>301 Moved Permanently</h1></body>"
    "</html>";

const std::string moved_temporarily =
    "<html>"
    "<head><title>Moved Temporarily</title></head>"
    "<body><h1>302 Moved Temporarily</h1></body>"
    "</html>";

const std::string not_modified =
    "<html>"
    "<head><title>Not Modified</title></head>"
    "<body><h1>304 Not Modified</h1></body>"
    "</html>";

const std::string bad_request =
    "<html>"
    "<head><title>Bad Request</title></head>"
    "<body><h1>400 Bad Request</h1></body>"
    "</html>";

const std::string unauthorized =
    "<html>"
    "<head><title>Unauthorized</title></head>"
    "<body><h1>401 Unauthorized</h1></body>"
    "</html>";

const std::string forbidden =
    "<html>"
    "<head><title>Forbidden</title></head>"
    "<body><h1>403 Forbidden</h1></body>"
    "</html>";

const std::string not_found =
    "<html>"
    "<head><title>Not Found</title></head>"
    "<body><h1>404 Not Found</h1></body>"
    "</html>";
const std::string method_not_allowed =
    "<html>"
    "<head><title>Method Not Allowed</title></head>"
    "<body><h1>405 Method Not Allowed</h1></body>"
    "</html>";
const std::string not_acceptable =
    "<html>"
    "<head><title>Not Acceptable</title></head>"
    "<body><h1>406 Not Acceptable</h1></body>"
    "</html>";

const std::string internal_server_error =
    "<html>"
    "<head><title>Internal Server Error</title></head>"
    "<body><h1>500 Internal Server Error</h1></body>"
    "</html>";

const std::string not_implemented =
    "<html>"
    "<head><title>Not Implemented</title></head>"
    "<body><h1>501 Not Implemented</h1></body>"
    "</html>";

const std::string bad_gateway =
    "<html>"
    "<head><title>Bad Gateway</title></head>"
    "<body><h1>502 Bad Gateway</h1></body>"
    "</html>";

const std::string service_unavailable =
    "<html>"
    "<head><title>Service Unavailable</title></head>"
    "<body><h1>503 Service Unavailable</h1></body>"
    "</html>";

const std::string length_required =
    "<html>"
    "<head><title>Length Required</title></head>"
    "<body><h1>411 Length Required</h1></body>"
    "</html>";

const std::string precondition_failed =
    "<html>"
    "<head><title>Precondition Failed</title></head>"
    "<body><h1>412 Precondition Failed</h1></body>"
    "</html>";

const std::string request_entity_too_large =
    "<html>"
    "<head><title>Request Entity Too Large</title></head>"
    "<body><h1>413 Request Entity Too Large</h1></body>"
    "</html>";

const std::string request_header_fields_too_large =
    "<html>"
    "<head><title>Request Header Fields Too Large</title></head>"
    "<body><h1>431 Request Header Fields Too Large</h1></body>"
    "</html>";

const std::string request_timeout =
    "<html>"
    "<head><title>Request Timeout</title></head>"
    "<body><h1>408 Request Timeout</h1></body>"
    "</html>";

const std::string expectation_failed =
    "<html>"
    "<head><title>Expectation Failed</title></head>"
    "<body><h1>417 Expectation Failed</h1></body>"
    "</html>";

const std::string high_load =
    "<html>"
    "<head><title>High Load</title></head>"
    "<body><h1>1234 High Load</h1></body>"
    "</html>";

const std::string shutdown =
    "<html>"
    "<head><title>Shutdown In Progress</title></head>"
    "<body><h1>3210 Shutdown In Progress</h1></body>"
    "</html>";

namespace
{
std::string getStockReply(Status theStatus)
{
  try
  {
    switch (theStatus)
    {
      case Status::ok:
        return ok;
      case Status::created:
        return created;
      case Status::accepted:
        return accepted;
      case Status::no_content:
        return no_content;
      case Status::multiple_choices:
        return multiple_choices;
      case Status::moved_permanently:
        return moved_permanently;
      case Status::moved_temporarily:
        return moved_temporarily;
      case Status::not_modified:
        return not_modified;
      case Status::bad_request:
        return bad_request;
      case Status::unauthorized:
        return unauthorized;
      case Status::forbidden:
        return forbidden;
      case Status::not_found:
        return not_found;
      case Status::method_not_allowed:
        return method_not_allowed;
      case Status::not_acceptable:
        return not_acceptable;
      case Status::internal_server_error:
        return internal_server_error;
      case Status::not_implemented:
        return not_implemented;
      case Status::bad_gateway:
        return bad_gateway;
      case Status::service_unavailable:
        return service_unavailable;
      case Status::length_required:
        return length_required;
      case Status::precondition_failed:
        return precondition_failed;
      case Status::request_entity_too_large:
        return request_entity_too_large;
      case Status::request_header_fields_too_large:
        return request_header_fields_too_large;
      case Status::request_timeout:
        return request_timeout;
      case Status::expectation_failed:
        return expectation_failed;
      case Status::not_a_status:
        return internal_server_error;
      case Status::high_load:
        return high_load;
      case Status::shutdown:
        return shutdown;
#ifndef UNREACHABLE
      default:
        return internal_server_error;
#endif
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}
}  // namespace
}  // namespace StockReplies

namespace
{
Status stringToStatusCode(const std::string& theCode)
{
  if (theCode == "200")
    return Status::ok;
  if (theCode == "201")
    return Status::created;
  if (theCode == "202")
    return Status::accepted;
  if (theCode == "204")
    return Status::no_content;
  if (theCode == "300")
    return Status::multiple_choices;
  if (theCode == "301")
    return Status::moved_permanently;
  if (theCode == "302")
    return Status::moved_temporarily;
  if (theCode == "304")
    return Status::not_modified;
  if (theCode == "400")
    return Status::bad_request;
  if (theCode == "401")
    return Status::unauthorized;
  if (theCode == "403")
    return Status::forbidden;
  if (theCode == "404")
    return Status::not_found;
  if (theCode == "405")
    return Status::method_not_allowed;
  if (theCode == "406")
    return Status::not_acceptable;
  if (theCode == "408")
    return Status::request_timeout;
  if (theCode == "411")
    return Status::length_required;
  if (theCode == "417")
    return Status::expectation_failed;
  if (theCode == "412")
    return Status::precondition_failed;
  if (theCode == "413")
    return Status::request_entity_too_large;
  if (theCode == "431")
    return Status::request_header_fields_too_large;
  if (theCode == "500")
    return Status::internal_server_error;
  if (theCode == "501")
    return Status::not_implemented;
  if (theCode == "502")
    return Status::bad_gateway;
  if (theCode == "503")
    return Status::service_unavailable;
  if (theCode == "1234")
    return Status::high_load;
  if (theCode == "3210")
    return Status::shutdown;

  // Unrecognized throws
  throw Fmi::Exception(BCP, "Attempting to set Unsupported status code: " + theCode);
}

// Append the parameters URL encoded as name=value pairs separated by '&'
void appendUrlEncodedParameters(std::string& out, const ParamMap& theParameters)
{
  auto nextToLast = theParameters.end();
  std::advance(nextToLast, -1);

  std::string paramValue;
  for (auto it = theParameters.begin(); it != nextToLast; ++it)
  {
    paramValue = it->second;
    paramValue = urlencode(paramValue);
    out += urlencode(it->first);
    out += '=';
    out += paramValue;
    out += '&';
  }

  paramValue = nextToLast->second;
  paramValue = urlencode(paramValue);
  out += urlencode(nextToLast->first);
  out += '=';
  out += paramValue;
}

// True if the Content-Type header is application/x-www-form-urlencoded
bool isFormUrlEncodedContent(const HeaderMap& theHeaders)
{
  auto contentTypeIt = theHeaders.find("Content-Type");
  if (contentTypeIt == theHeaders.end())
    return false;

  static const boost::regex formHeaderRegex("application/x-www-form-urlencoded[ \\t]*(;.*)?",
                                            boost::regex::icase);
  return boost::regex_match(contentTypeIt->second, formHeaderRegex);
}

// URL decode the query parameters, ignoring parameters with an empty name
ParamMap decodeQueryParameters(const std::vector<StringPair>& theParams)
{
  ParamMap theParameters;
  for (const auto& pair : theParams)
  {
    std::string first = urldecode(pair.first);
    if (!first.empty())  // Ignore any empty parameters
    {
      std::string second = pair.second;
      boost::algorithm::replace_all(second, "+", " ");  // replace plusses with spaces
      second = urldecode(second);
      theParameters.insert(std::make_pair(first, second));
    }
  }
  return theParameters;
}

// Request method of the method name, or nothing if the method is not supported
std::optional<RequestMethod> requestMethod(const std::string& theType, bool theHeadAllowed)
{
  if (theType == "GET")
    return RequestMethod::GET;
  if (theType == "POST")
    return RequestMethod::POST;
  if (theType == "OPTIONS")
    return RequestMethod::OPTIONS;
  if (theHeadAllowed && theType == "HEAD")
    return RequestMethod::HEAD;
  if (theType == "PUT")
    return RequestMethod::PUT;
  if (theType == "DELETE")
    return RequestMethod::DELETE;
  if (theType == "PATCH")
    return RequestMethod::PATCH;
  return {};
}

// Check the received body length against a declared Content-Length, COMPLETE if they match
ParsingStatus checkDeclaredContentLength(const HeaderMap& headerMap, std::size_t theBodySize)
{
  // If content is declared, see that length matches the received length
  auto contentHeader = headerMap.find("Content-Length");
  if (contentHeader == headerMap.end())
    return ParsingStatus::COMPLETE;

  unsigned long decLen = 0;
  std::string declaredLength = contentHeader->second;
  try
  {
    decLen = Fmi::stoul(declaredLength);
  }
  catch (...)
  {
    // Garbled content length, return fail
    return ParsingStatus::FAILED;
  }

  if (theBodySize < decLen)
  {
    // Message is incomplete, return unfinished status
    return ParsingStatus::INCOMPLETE;
  }
  if (theBodySize > decLen)
  {
    // More data than declared, return fail
    return ParsingStatus::FAILED;
  }
  return ParsingStatus::COMPLETE;
}
}  // namespace

Message::Message(HeaderMap headerMap, std::string version, bool isChunked)
    : itsHeaders(std::move(headerMap)), itsVersion(std::move(version)), itsIsChunked(isChunked)
{
}

Message::Message() : itsVersion("1.0") {}

std::optional<std::string> Message::getHeader(const std::string& headerName) const
{
  try
  {
    auto iterator = itsHeaders.find(headerName);
    if (iterator == itsHeaders.end())
      return {};

    return iterator->second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::optional<std::string> Message::getProtocol() const
{
  return getHeader("X-Forwarded-Proto");
}

HeaderMap Message::getHeaders() const
{
  return itsHeaders;
}

void Message::setHeader(const std::string& headerName, const std::string& headerValue)
{
  try
  {
    // RFC 9110: field names are tokens, field values may not contain control characters
    // other than horizontal tab. Values often contain parts of the request (e.g. error
    // messages), hence control characters are replaced by spaces so that a value can never
    // terminate the header line.

    const auto is_tchar = [](unsigned char c)
    { return (std::isalnum(c) != 0) || (std::strchr("!#$%&'*+-.^_`|~", c) != nullptr); };

    if (headerName.empty() || !std::all_of(headerName.begin(),
                                           headerName.end(),
                                           [&](char c) { return c != '\0' && is_tchar(c); }))
      throw Fmi::Exception(BCP, "Invalid HTTP header name").addParameter("Name", headerName);

    std::string value = headerValue;
    for (auto& c : value)
    {
      const auto uc = static_cast<unsigned char>(c);
      if ((uc < 0x20 && uc != '\t') || uc == 0x7f)
        c = ' ';
    }

    auto it = itsHeaders.find(headerName);
    if (it == itsHeaders.end())
    {
      // Not in headers, insert
      itsHeaders.insert(std::make_pair(headerName, std::move(value)));
    }
    else
    {
      // Already exists, overwrite
      it->second = std::move(value);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Message::removeHeader(const std::string& headerName)
{
  try
  {
    itsHeaders.erase(headerName);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Message::setVersion(const std::string& version)
{
  itsVersion = version;
}

std::string Message::getVersion() const
{
  return itsVersion;
}

Message::~Message() = default;

Request::Request(HeaderMap headerMap,
                 std::string body,
                 std::string version,
                 ParamMap theParameters,
                 std::string resource,
                 RequestMethod method,
                 bool hasParsedPostData)
    : Message(std::move(headerMap), std::move(version), false),  // Now only unchunked requests
      itsContent(std::move(body)),
      itsParameters(std::move(theParameters)),
      itsMethod(method),
      itsResource(std::move(resource)),
      itsHasParsedPostData(hasParsedPostData)
{
}

std::string Request::getContent() const
{
  return itsContent;
}

void Request::setContent(const std::string& theContent)
{
  itsContent = theContent;
}

void Request::setContent(std::string&& theContent)
{
  itsContent = std::move(theContent);
}

std::size_t Request::getContentLength() const
{
  return itsContent.size();
}

std::string Request::toString() const
{
  try
  {
    std::string ret;
    ret.reserve(200);  // a reasonable guess for max size to avoid reallocations

    std::string body;

    ret += getMethodString();
    ret += ' ';
    ret += itsResource;

    if (!itsParameters.empty())
    {
      switch (itsMethod)
      {
        case RequestMethod::HEAD:  // HEAD is a GET that asks for the headers only
        case RequestMethod::GET:
        {
          // In GET-requests parameters go to URL
          ret += '?';
          appendUrlEncodedParameters(ret, itsParameters);
          break;
        }

        case RequestMethod::PUT:
        case RequestMethod::DELETE:
        case RequestMethod::PATCH:
        case RequestMethod::POST:
        {
          // Check if Content-Type is application/x-www-form-urlencoded
          bool isFormUrlEncoded = isFormUrlEncodedContent(itsHeaders);

          // Generate body content if form encoded and content not explicitly given
          if (isFormUrlEncoded && !itsContent.empty())
          {
            // Serialize parameters as URL-encoded form data
            appendUrlEncodedParameters(body, itsParameters);
          }
          else
          {
            // The body has been given explicitly, hence the parameters are from the URL
            ret += '?';
            appendUrlEncodedParameters(ret, itsParameters);
            body = itsContent;
          }

          break;
        }

        case RequestMethod::OPTIONS:
        {
          // In case OPTIONS-message, parameters and body are ignored
          break;
        }
      }
    }
    else
    {
      // No parameters added, this means any body content has been given explicitly
      switch (itsMethod)
      {
        case RequestMethod::HEAD:  // HEAD is a GET that asks for the headers only
        case RequestMethod::GET:
        {
          if (!itsContent.empty())
            // Body is not meaningful in GET-Requests. Reject it also for OPTIONS request
            throw Fmi::Exception(
                BCP, "HTTP::Request: Attempting to serialize GET Request with body content");
        }
        [[fallthrough]];
        case RequestMethod::PUT:
        case RequestMethod::DELETE:
        case RequestMethod::PATCH:
        case RequestMethod::POST:
          body = itsContent;
          break;

        case RequestMethod::OPTIONS:
          break;
      }
    }

    ret += " HTTP/";
    ret += itsVersion;
    ret += "\r\n";

    for (const auto& header : itsHeaders)
    {
      ret += header.first;
      ret += ": ";
      ret += header.second;
      ret += "\r\n";
    }

    // Header-body delimiter
    ret += "\r\n";

    ret += body;  // Body is empty in case of GET - requests

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

boost::asio::const_buffer Request::contentToBuffer()
{
  // TODO(mheiskan)
  throw Fmi::Exception(BCP, "Request::contentToBuffer not implemented");
  // return boost::asio::const_buffer("moi",3);
}

boost::asio::const_buffer Request::headersToBuffer()
{
  // TODO(mheiskan)
  throw Fmi::Exception(BCP, "Request::headersToBuffer not implemented");
  // return boost::asio::const_buffer("moi",3);
}

std::string Request::headersToString() const
{
  try
  {
    // Use a string instead of a stringstream to avoid global locale locks!
    std::string out;
    for (const auto& name_value : itsHeaders)
    {
      out += name_value.first;
      out += ": ";
      out += name_value.second;
      out += "\r\n";
    }
    // Header-body delimiter
    out += "\r\n";
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string Request::getClientIP() const
{
  return itsClientIP;
}

void Request::setClientIP(const std::string& ip)
{
  itsClientIP = ip;
}

RequestMethod Request::getMethod() const
{
  return itsMethod;
}

std::string Request::getMethodString() const
{
  try
  {
    std::string ret;
    switch (itsMethod)
    {
      case RequestMethod::GET:
        ret = "GET";
        break;
      case RequestMethod::POST:
        ret = "POST";
        break;
      case RequestMethod::OPTIONS:
        ret = "OPTIONS";
        break;
      case RequestMethod::HEAD:
        ret = "HEAD";
        break;
      case RequestMethod::PUT:
        ret = "PUT";
        break;
      case RequestMethod::DELETE:
        ret = "DELETE";
        break;
      case RequestMethod::PATCH:
        ret = "PATCH";
        break;
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string Request::getURI() const
{
  try
  {
    // Allocate enough memory straight away to avoid smaller allocations while appending parts
    std::string ret;
    ret.reserve(200);  // 200 is a reasonable guess for most queries

    ret += itsResource;

    if (!itsParameters.empty())
    {
      ret += '?';

      for (const auto& key_value : itsParameters)
      {
        ret += urlencode(key_value.first);
        ret += '=';
        ret += urlencode(key_value.second);
        ret += '&';
      }
      ret.pop_back();  // remove extra '&' from the end
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string Request::getQueryString() const
{
  try
  {
    std::string ret;

    if (!itsParameters.empty())
    {
      auto nextToLast = itsParameters.end();
      std::advance(nextToLast, -1);

      ret += '?';

      std::string paramValue;
      for (auto it = itsParameters.begin(); it != nextToLast; ++it)
      {
        paramValue = it->second;
        paramValue = urlencode(paramValue);
        ret += urlencode(it->first);
        ret += '=';
        ret += paramValue;
        ret += '&';
      }

      paramValue = nextToLast->second;
      paramValue = urlencode(paramValue);
      ret += urlencode(nextToLast->first);
      ret += '=';
      ret += paramValue;
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string Request::getResource() const
{
  return itsResource;
}

void Request::setResource(const std::string& newResource)
{
  itsResource = newResource;
}

bool Request::hasParsedPostData() const
{
  return itsHasParsedPostData;
}

void Request::setMethod(const RequestMethod& method)
{
  itsMethod = method;
}

ParamMap Request::getParameterMap() const
{
  return itsParameters;
}

std::optional<std::string> Request::getParameter(const std::string& paramName) const
{
  try
  {
    auto params = itsParameters.equal_range(paramName);
    std::size_t numParams = std::distance(params.first, params.second);
    if (numParams > 1)
      throw Fmi::Exception(BCP,
                           "More than one parameter value for parameter \"" + paramName + "\"");

    if (numParams == 0)
      return {};

    return params.first->second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Request::setParameter(const std::string& paramName, const std::string& paramValue)
{
  try
  {
    itsParameters.erase(paramName);

    itsParameters.insert(std::make_pair(paramName, paramValue));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Request::addParameter(const std::string& paramName, const std::string& paramValue)
{
  try
  {
    itsParameters.insert(std::make_pair(paramName, paramValue));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Request::removeParameter(const std::string& paramName)
{
  try
  {
    itsParameters.erase(paramName);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::vector<std::string> Request::getParameterList(const std::string& paramName) const
{
  try
  {
    auto pair = itsParameters.equal_range(paramName);

    std::vector<std::string> ret;
    ret.reserve(std::distance(pair.first, pair.second));

    for (auto it = pair.first; it != pair.second; ++it)
    {
      ret.push_back(it->second);
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t Request::getParameterCount() const
{
  return itsParameters.size();
}

Request::~Request() = default;

Response::Response(HeaderMap headerMap,
                   std::string body,
                   std::string version,
                   Status status,
                   std::string reason,
                   bool hasStream,
                   bool isChunked)
    : Message(std::move(headerMap), std::move(version), isChunked),
      itsContent(std::move(body)),
      itsStatus(status),
      itsReasonPhrase(std::move(reason)),
      itsHasStreamContent(hasStream)
{
}

std::string Response::getContent()
{
  return itsContent.getString();
}

std::string Response::getDecodedContent()
{
  try
  {
    // Get the raw content
    std::string rawContent = itsContent.getString();

    // Check for Content-Encoding header
    auto encodingHeader = getHeader("Content-Encoding");
    if (!encodingHeader || encodingHeader->empty())
    {
      // No encoding, return as is
      return rawContent;
    }

    std::string encoding = *encodingHeader;
    boost::algorithm::to_lower(encoding);
    boost::algorithm::trim(encoding);

    // Handle identity encoding (no compression)
    if (encoding == "identity")
    {
      return rawContent;
    }

    // Decompress based on encoding type
    std::istringstream input(rawContent);
    boost::iostreams::filtering_streambuf<boost::iostreams::input> filterBuf;

    if (encoding == "gzip")
    {
      filterBuf.push(boost::iostreams::gzip_decompressor());
    }
    else if (encoding == "deflate" || encoding == "compress")
    {
      filterBuf.push(boost::iostreams::zlib_decompressor());
    }
    else if (encoding == "zstd")
    {
      filterBuf.push(boost::iostreams::zstd_decompressor());
    }
    else if (encoding == "xz" || encoding == "lzma")
    {
      filterBuf.push(boost::iostreams::lzma_decompressor());
    }
    else
    {
      // Unsupported encoding, return raw content
      return rawContent;
    }
    
    filterBuf.push(input);
    
    std::ostringstream output;
    boost::iostreams::copy(filterBuf, output);
    
    return output.str();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to decode response content!");
  }
}

std::size_t Response::getContentLength() const
{
  // A streamed response with no declared length (the chunked-send path,
  // setContent(streamer)) stores size_t(-1) as an "unknown size" sentinel.
  // That value must never escape as a real byte count: it would corrupt the
  // access log (and anything else summing content lengths) with a ~16 EB
  // figure. The true streamed size is not known until the connection layer
  // finishes sending the chunks, long after this is read, so report 0
  // ("unknown") rather than the sentinel. Responses streamed with a known
  // size, and all non-streamed responses, are unaffected.
  const auto length = itsContent.size();
  if (length == std::numeric_limits<std::size_t>::max())
    return 0;
  return length;
}

void Response::setStreamCompletionHandler(StreamCompletionHandler handler)
{
  itsStreamCompletionHandler = std::move(handler);
}

bool Response::hasStreamCompletionHandler() const
{
  return static_cast<bool>(itsStreamCompletionHandler);
}

void Response::runStreamCompletionHandler(std::size_t bytesSent)
{
  // Run at most once: move the handler out before calling so any extra
  // invocations from the connection's terminal paths (success, error,
  // teardown) become no-ops. Safe to call on responses without a handler.
  if (!itsStreamCompletionHandler)
    return;
  auto handler = std::move(itsStreamCompletionHandler);
  itsStreamCompletionHandler = nullptr;
  handler(*this, bytesSent);
}

void Response::appendContent(const std::string& bodyPart)
{
  try
  {
    itsContent = itsContent + bodyPart;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setContent(const std::string& theContent)
{
  try
  {
    itsContent = MessageContent(theContent);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setContent(std::string&& theContent)
{
  try
  {
    itsContent = MessageContent(std::move(theContent));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setContent(const std::shared_ptr<std::string>& theContent)
{
  try
  {
    itsContent = MessageContent(theContent);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setContent(const std::shared_ptr<std::vector<char>>& theContent)
{
  try
  {
    itsContent = MessageContent(theContent);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setContent(const boost::shared_array<char>& theContent, std::size_t contentSize)
{
  try
  {
    itsContent = MessageContent(theContent, contentSize);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setContent(const std::shared_ptr<ContentStreamer>& theContent)
{
  try
  {
    // Unknown content length implies chunked send
    itsContent = MessageContent(theContent);
    itsVersion = "1.1";  // Chunked transfer encoding only available in 1.1
    itsIsChunked = true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setContent(const std::shared_ptr<ContentStreamer>& theContent,
                          std::size_t contentSize)
{
  try
  {
    itsContent = MessageContent(theContent, contentSize);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setStatus(Status newStatus)
{
  try
  {
    itsStatus = newStatus;
    itsReasonPhrase = StatusStrings::statusCodeToString(newStatus);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setStatus(Status newStatus, bool defaultContent)
{
  try
  {
    setStatus(newStatus);

    if (defaultContent)
    {
      itsContent = StockReplies::getStockReply(itsStatus);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setStatus(const std::string& statusString)
{
  try
  {
    itsStatus = stringToStatusCode(statusString);
    itsReasonPhrase = StatusStrings::statusCodeToString(itsStatus);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setStatus(const std::string& statusString, bool defaultContent)
{
  try
  {
    setStatus(statusString);

    if (defaultContent)
    {
      itsContent = StockReplies::getStockReply(itsStatus);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setStatus(int statusNumber)
{
  try
  {
    std::string statusString = Fmi::to_string(statusNumber);
    itsStatus = stringToStatusCode(statusString);
    itsReasonPhrase = StatusStrings::statusCodeToString(itsStatus);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Response::setStatus(int statusNumber, bool defaultContent)
{
  try
  {
    setStatus(statusNumber);

    if (defaultContent)
    {
      itsContent = StockReplies::getStockReply(itsStatus);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Status Response::getStatus() const
{
  return itsStatus;
}

std::string Response::getStatusString() const
{
  try
  {
    return Fmi::to_string(static_cast<int>(itsStatus));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string Response::getReasonPhrase() const
{
  return itsReasonPhrase;
}

bool Response::getChunked() const
{
  return itsIsChunked;
}

std::string Response::toString()
{
  try
  {
    return this->headersToString() + itsContent.getString();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string Response::headersToString() const
{
  try
  {
    // Response status must be explicitly given!
    if (itsStatus == Status::not_a_status)
    {
      throw Fmi::Exception(BCP, "HTTP Response status not set.");
    }

    // Use a string instead of a stringstream to avoid global locale locks!
    std::string out = "HTTP/" + itsVersion + " " + Fmi::to_string(getStatusCodeForStatusLine(itsStatus)) +
                      " " + itsReasonPhrase + "\r\n";

    if (itsStatus == Status::high_load || itsStatus == Status::shutdown)
    {
      out += smartmet_error_header;
      out += ": ";
      out += Fmi::to_string(static_cast<int>(itsStatus));
      out += "\r\n";
    }

    for (const auto& name_value : itsHeaders)
    {
      out += name_value.first;
      out += ": ";
      out += name_value.second;
      out += "\r\n";
    }
    // Header-body delimiter
    out += "\r\n";
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

boost::asio::const_buffer Response::headersToBuffer()
{
  try
  {
    // Buffers don't own their memory, so they must point to member variables
    itsHeaderString = this->headersToString();
    return boost::asio::buffer(itsHeaderString);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

boost::asio::const_buffer Response::contentToBuffer()
{
  try
  {
    return itsContent.getBuffer();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool Response::hasStreamContent() const
{
  try
  {
    return itsContent.getType() == MessageContent::content_type::streamType;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

ContentStreamer::StreamerStatus Response::getStreamingStatus() const
{
  return itsContent.getStreamingStatus();
}

Response Response::stockOptionsResponse(const std::vector<std::string>& methods)
{
  try
  {
    Response response;
    const std::string now = Fmi::to_http_string(Fmi::SecondClock::universal_time());
    response.setStatus(Status::no_content);
    response.setHeader("Allow", boost::algorithm::join(methods, ", "));
    response.setHeader("Cache-Control", "max-age=86400");
    response.setHeader("Date", now);
    response.setHeader("Server", "SmartMet Server");
   return response;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Response::~Response() = default;

std::pair<ParsingStatus, std::unique_ptr<Request>> parseRequest(const std::string& message)
{
  try
  {
    HeaderMap headerMap;
    ParamMap theParameters;
    RequestMethod enumMethod;
    bool hasParsedPostData = false;

    RequestParser<std::string::const_iterator> parser;
    RawRequest target;

    auto startIt = message.begin();
    auto stopIt = message.end();

    bool success = qi::parse(startIt, stopIt, parser, target);

    if (success && (startIt == stopIt))  // Parse was successful and entire input was consumed
    {
      // Build header and param maps
      theParameters = decodeQueryParameters(target.params);

      // Build header and param maps
      for (const auto& pair : target.headers)
      {
        headerMap.insert(pair);
      }

      auto method = requestMethod(target.type, false);
      if (!method)
      {
        // Unknown request type
        // Message is not GET or POST, return failed status
        return std::make_pair(ParsingStatus::FAILED, std::unique_ptr<Request>());
      }
      enumMethod = *method;

      const auto lengthStatus = checkDeclaredContentLength(headerMap, target.body.size());
      if (lengthStatus != ParsingStatus::COMPLETE)
        return std::make_pair(lengthStatus, std::unique_ptr<Request>());

      // Parse known entity content if applicable
      // x-www-form-urlencoded
      if (isFormUrlEncodedContent(headerMap))
      {
        // Content is x-www-form-urlencoded
        ::parseTokens(theParameters, target.body, "&");

        hasParsedPostData = true;
      }

      // Make version string
      std::string os =
          Fmi::to_string(target.version.first) + "." + Fmi::to_string(target.version.second);

      // Successfully parsed message, return true
      return std::make_pair(ParsingStatus::COMPLETE,
                            std::unique_ptr<Request>(new Request(headerMap,
                                                                 target.body,
                                                                 os,
                                                                 theParameters,
                                                                 target.resource,
                                                                 enumMethod,
                                                                 hasParsedPostData)));
    }

    // Incomplete parse
    // See if the \r\n\r\n token has been received. It is mandatory
    auto iterRange = boost::make_iterator_range(startIt, stopIt);
    auto result = boost::algorithm::find_first(iterRange, "\r\n\r\n");

    if (!result)
      // Token is still underway, wait for it
      return std::make_pair(ParsingStatus::INCOMPLETE, std::unique_ptr<Request>());

    // Token has arrived, so the message is garbled
    return std::make_pair(ParsingStatus::FAILED, std::unique_ptr<Request>());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

namespace
{
// Longest chunk size we are willing to believe, so that a hostile chunk header
// cannot overflow the accumulator or make us reserve absurd amounts. The server
// bounds the total request size anyway; this only guards the arithmetic.
constexpr std::size_t max_chunk_size = std::size_t(1) << 40;

// Trim the optional whitespace RFC 9112 allows around a field value
std::string trim_ows(const std::string& value)
{
  const std::size_t first = value.find_first_not_of(" \t");
  if (first == std::string::npos)
    return {};
  const std::size_t last = value.find_last_not_of(" \t");
  return value.substr(first, last - first + 1);
}

// Strict decimal, as required for Content-Length: no sign, no whitespace, no
// hex, nothing a proxy and this server could read differently.
bool parseContentLength(const std::string& value, std::size_t& result)
{
  if (value.empty() || value.size() > 19)
    return false;

  std::size_t length = 0;
  for (const char c : value)
  {
    if (c < '0' || c > '9')
      return false;
    length = length * 10 + static_cast<std::size_t>(c - '0');
  }

  result = length;
  return true;
}

// Parse a hexadecimal chunk size, false if it is not a valid size
bool parseChunkSize(const std::string& field, std::size_t& chunkSize)
{
  chunkSize = 0;
  for (const char c : field)
  {
    int digit = 0;
    if (c >= '0' && c <= '9')
      digit = c - '0';
    else if (c >= 'a' && c <= 'f')
      digit = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F')
      digit = c - 'A' + 10;
    else
      return false;

    if (chunkSize > max_chunk_size)
      return false;
    chunkSize = chunkSize * 16 + static_cast<std::size_t>(digit);
  }

  return chunkSize <= max_chunk_size;
}

// Find the end of a line starting at `pos`. If it has not arrived yet, `scanned` remembers how
// far the buffer has been searched, so that the next call does not start over.
std::size_t findLineEnd(const std::string& buffer, std::size_t pos, std::size_t& scanned)
{
  const std::size_t eol = buffer.find("\r\n", std::max(pos, scanned));
  if (eol == std::string::npos && !buffer.empty())
    scanned = buffer.size() - 1;  // the last byte may be the CR
  return eol;
}

// Progress of decoding a chunked message body. Everything before `pos` has been handled, so the
// decoding continues from there when more data has arrived.
struct ChunkedBody
{
  std::size_t pos = 0;      // next chunk header, or trailer line after the last chunk
  std::size_t scanned = 0;  // see findLineEnd
  bool trailer = false;     // last chunk seen
  std::string body;         // concatenated chunk data
};

// Decode a chunked message body.
//
// On COMPLETE, `body` holds the concatenated chunk data with the framing
// removed and `pos` points just past the trailer section, i.e. at the
// first byte of the next message.
ParsingStatus decodeChunkedBody(const std::string& buffer, ChunkedBody& state)
{
  // Chunks, until the zero-sized one
  while (!state.trailer)
  {
    const std::size_t eol = findLineEnd(buffer, state.pos, state.scanned);
    if (eol == std::string::npos)
      return ParsingStatus::INCOMPLETE;

    // chunk-size [ ";" chunk-ext ]
    std::string field = buffer.substr(state.pos, eol - state.pos);
    const std::size_t ext = field.find(';');
    if (ext != std::string::npos)
      field.resize(ext);
    field = trim_ows(field);

    if (field.empty())
      return ParsingStatus::FAILED;

    std::size_t chunkSize = 0;
    if (!parseChunkSize(field, chunkSize))
      return ParsingStatus::FAILED;

    const std::size_t data = eol + 2;

    if (chunkSize == 0)
    {
      // Last chunk; the trailer section follows
      state.trailer = true;
      state.pos = data;
      break;
    }

    // chunk-data CRLF
    if (buffer.size() < data + chunkSize + 2)
    {
      state.scanned = eol;  // the chunk header is read again, but not searched for
      return ParsingStatus::INCOMPLETE;
    }
    if (buffer.compare(data + chunkSize, 2, "\r\n") != 0)
      return ParsingStatus::FAILED;

    state.body.append(buffer, data, chunkSize);
    state.pos = data + chunkSize + 2;
  }

  // Trailer section: field lines up to the blank line that ends the message.
  // The fields themselves are dropped - nothing downstream reads trailers, and
  // silently merging them into the header map would let a sender append headers
  // that the framing checks above have already been made on.
  while (true)
  {
    const std::size_t eol = findLineEnd(buffer, state.pos, state.scanned);
    if (eol == std::string::npos)
      return ParsingStatus::INCOMPLETE;

    const bool blank = (eol == state.pos);
    state.pos = eol + 2;
    if (blank)
      return ParsingStatus::COMPLETE;
  }
}

// Find the framing headers, false if they are repeated with conflicting values
bool findFramingHeaders(const std::vector<StringPair>& theHeaders,
                        std::optional<std::string>& contentLengthField,
                        std::optional<std::string>& transferEncodingField)
{
  for (const auto& field : theHeaders)
  {
    const std::string value = trim_ows(field.second);

    if (boost::algorithm::iequals(field.first, "Content-Length"))
    {
      if (contentLengthField && *contentLengthField != value)
        return false;  // conflicting lengths
      contentLengthField = value;
    }
    else if (boost::algorithm::iequals(field.first, "Transfer-Encoding"))
    {
      if (transferEncodingField && *transferEncodingField != value)
        return false;  // conflicting transfer codings
      transferEncodingField = value;
    }
  }
  return true;
}

}  // namespace

// Progress of reading one request
struct RequestReader::State
{
  std::size_t scanned = 0;    // no end of the header section starts before this
  bool headComplete = false;  // the members below are set
  RawRequestHead head;
  std::size_t headEnd = 0;
  std::optional<std::string> contentLengthField;
  std::optional<std::string> transferEncodingField;
  std::size_t contentLength = 0;
  ChunkedBody chunked;

  ParsingStatus readHead(const std::string& buffer);
  ParsingStatus readBody(const std::string& buffer, std::string& body, std::size_t& consumed);
};

// Read the header section and decide the framing of the body. Any status but COMPLETE and
// INCOMPLETE is a framing problem: the end of the message cannot be determined, so the caller
// must answer 400 and close rather than guess.
ParsingStatus RequestReader::State::readHead(const std::string& buffer)
{
  if (buffer.find("\r\n\r\n", scanned) == std::string::npos)
  {
    // The terminating CRLFCRLF has not arrived yet, but its beginning may have
    scanned = buffer.size() - std::min<std::size_t>(buffer.size(), 3);
    return ParsingStatus::INCOMPLETE;
  }

  RequestHeadParser<std::string::const_iterator> parser;
  auto startIt = buffer.begin();
  if (!qi::parse(startIt, buffer.end(), parser, head))
    return ParsingStatus::FAILED;  // genuinely garbled

  headEnd = static_cast<std::size_t>(std::distance(buffer.begin(), startIt));

  // Repeated Content-Length or Transfer-Encoding fields, and the two of them
  // together, are the classic ways of getting a proxy and an origin server to
  // disagree on where one request ends and the next begins. Rather than
  // applying the precedence rules and hoping the proxy applies the same ones,
  // every such message is rejected (RFC 9112 6.3).
  if (!findFramingHeaders(head.headers, contentLengthField, transferEncodingField))
    return ParsingStatus::FAILED;  // conflicting lengths or transfer codings

  if (contentLengthField && transferEncodingField)
    return ParsingStatus::FAILED;  // both framings present

  if (transferEncodingField)
  {
    // Only the chunked coding can be decoded here. Anything else (gzip, or a
    // coding list ending in something other than chunked) would leave a body
    // this parser cannot delimit, so the message is rejected rather than
    // guessed at.
    if (!boost::algorithm::iequals(*transferEncodingField, "chunked"))
      return ParsingStatus::FAILED;
    chunked.pos = headEnd;
  }

  if (contentLengthField && !parseContentLength(*contentLengthField, contentLength))
    return ParsingStatus::FAILED;  // not a plain decimal number

  headComplete = true;
  return ParsingStatus::COMPLETE;
}

// Read the body. On COMPLETE `body` holds it and `consumed` points just past it.
ParsingStatus RequestReader::State::readBody(const std::string& buffer,
                                             std::string& body,
                                             std::size_t& consumed)
{
  if (transferEncodingField)
  {
    const auto status = decodeChunkedBody(buffer, chunked);
    if (status == ParsingStatus::COMPLETE)
    {
      body = std::move(chunked.body);
      consumed = chunked.pos;
    }
    return status;
  }

  // With no framing header the request has no body (RFC 9112 6). Note
  // that this is where parseRequest() would have taken the whole rest of the
  // buffer instead, swallowing any pipelined request that followed.
  if (buffer.size() - headEnd < contentLength)
    return ParsingStatus::INCOMPLETE;

  body = buffer.substr(headEnd, contentLength);
  consumed = headEnd + contentLength;
  return ParsingStatus::COMPLETE;
}

RequestReader::RequestReader() : itsState(std::make_unique<State>()) {}
RequestReader::~RequestReader() = default;

bool RequestReader::headComplete() const
{
  return itsState->headComplete;
}

RequestParseResult RequestReader::read(const std::string& buffer)
{
  try
  {
    RequestParseResult result;

    // Start from FAILED so no rejection path can fall through as a short
    // read, and set the other two outcomes explicitly.
    result.status = ParsingStatus::FAILED;

    std::string body;
    std::size_t consumed = 0;

    auto status = (itsState->headComplete ? ParsingStatus::COMPLETE : itsState->readHead(buffer));
    if (status == ParsingStatus::COMPLETE)
      status = itsState->readBody(buffer, body, consumed);

    if (status == ParsingStatus::INCOMPLETE)
    {
      result.status = status;
      return result;
    }

    // The message ends here one way or the other, the next call starts a new one
    const auto state = std::exchange(itsState, std::make_unique<State>());
    if (status != ParsingStatus::COMPLETE)
      return result;

    const auto& target = state->head;

    // ---- Method ----------------------------------------------------------
    auto requested_method = requestMethod(target.type, true);
    if (!requested_method)
      return result;  // FAILED: method not supported
    RequestMethod method = *requested_method;

    // ---- Parameters and headers ------------------------------------------
    ParamMap theParameters = decodeQueryParameters(target.params);

    HeaderMap headerMap;
    for (const auto& pair : target.headers)
    {
      // Repeated field lines are combined into one comma-separated value (RFC 9110
      // 5.3). Keeping only the first line let a client place its own
      // X-Forwarded-For ahead of the one a proxy appends and win the client-IP
      // resolution; combining makes the proxy-appended (right-most) hop decisive.
      auto value = trim_ows(pair.second);
      auto pos = headerMap.find(pair.first);
      if (pos == headerMap.end())
        headerMap.insert(std::make_pair(pair.first, value));
      else if (!value.empty())
        pos->second += pos->second.empty() ? value : (", " + value);
    }

    bool hasParsedPostData = false;
    if (isFormUrlEncodedContent(headerMap))
    {
      ::parseTokens(theParameters, body, "&");
      hasParsedPostData = true;
    }

    // A decoded chunked body is delivered as an ordinary one, so the handler
    // never sees chunk framing and the length now matches what it was given.
    if (state->transferEncodingField)
    {
      headerMap.erase("Transfer-Encoding");
      headerMap.insert(std::make_pair("Content-Length", Fmi::to_string(body.size())));
    }

    const std::string version =
        Fmi::to_string(target.version.first) + "." + Fmi::to_string(target.version.second);

    result.status = ParsingStatus::COMPLETE;
    result.consumed = consumed;
    result.request = std::unique_ptr<Request>(new Request(
        headerMap, body, version, theParameters, target.resource, method, hasParsedPostData));

    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

RequestParseResult parseOneRequest(const std::string& buffer)
{
  return RequestReader().read(buffer);
}

// The following does not parse response body, since it can be arbitrarily large

std::tuple<ParsingStatus, std::unique_ptr<Response>, std::string::const_iterator> parseResponse(
    const std::string& message)
{
  try
  {
    HeaderMap headerMap;

    ResponseParser<std::string::const_iterator> parser;
    RawResponse target;

    auto startIt = message.begin();
    auto stopIt = message.end();

    bool success = qi::parse(startIt, stopIt, parser, target);

    if (success)  // Parse was successful
    {
      // Build header map
      for (const auto& pair : target.headers)
      {
        headerMap.insert(pair);
      }

      Status responseStatus;
      try
      {
        responseStatus =
            stringToStatusCode(std::to_string(static_cast<unsigned long long>(target.code)));
      }
      catch (...)
      {
        // Unrecognized status code
        // Lets not crash here, default to 502 Bad Gateway
        responseStatus = Status::bad_gateway;
      }

      responseStatus = recoverCustomStatusCode(responseStatus, headerMap);

      // Make version string
      std::string os =
          Fmi::to_string(target.version.first) + "." + Fmi::to_string(target.version.second);

      // Successfully parsed message, return true
      return std::make_tuple(ParsingStatus::COMPLETE,
                             std::unique_ptr<Response>(new Response(
                                 headerMap, "", os, responseStatus, target.reason, false, false)),
                             startIt);
    }

    // Failed or incomplete parse
    // See if header-body delimiter has come through
    auto iterRange = boost::make_iterator_range(startIt, stopIt);
    auto result = boost::algorithm::find_first(iterRange, "\r\n\r\n");

    if (!result)
    {
      // Delimiter not found, headers are still on the way
      return std::make_tuple(ParsingStatus::INCOMPLETE, std::unique_ptr<Response>(), message.end());
    }

    // Delimiter is found but failed parse. Message is garbled.
    return std::make_tuple(ParsingStatus::FAILED, std::unique_ptr<Response>(), message.end());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::pair<ParsingStatus, std::unique_ptr<Response>> parseResponseFull(
    const std::string& message)
{
  try
  {
    HeaderMap headerMap;

    ResponseParser<std::string::const_iterator> parser;
    RawResponse target;

    auto startIt = message.begin();
    auto stopIt = message.end();

    bool success = qi::parse(startIt, stopIt, parser, target);

    if (success)  // Parse was successful
    {
      // Build header map
      for (const auto& pair : target.headers)
      {
        headerMap.insert(pair);
      }

      Status responseStatus;
      try
      {
        responseStatus =
            stringToStatusCode(std::to_string(static_cast<unsigned long long>(target.code)));
      }
      catch (...)
      {
        // Unrecognized status code
        // Default to 502 Bad Gateway
        responseStatus = Status::bad_gateway;
      }

      responseStatus = recoverCustomStatusCode(responseStatus, headerMap);

      // Make version string
      std::string os =
          Fmi::to_string(target.version.first) + "." + Fmi::to_string(target.version.second);

      // Extract body content after headers
      // Calculate body size from remaining bytes (handles binary data with null bytes)
      std::size_t bodySize = std::distance(startIt, stopIt);
      
      // Create Response object
      auto response = std::unique_ptr<Response>(new Response(
          headerMap, "", os, responseStatus, target.reason, false, false));
      
      // Store body content if present, using vector to handle binary data with null bytes
      if (bodySize > 0)
      {
        auto bodyContent = std::make_shared<std::vector<char>>(startIt, stopIt);
        response->setContent(bodyContent);
      }

      return std::make_pair(ParsingStatus::COMPLETE, std::move(response));
    }

    // Failed or incomplete parse
    // See if header-body delimiter has come through
    auto iterRange = boost::make_iterator_range(startIt, stopIt);
    auto result = boost::algorithm::find_first(iterRange, "\r\n\r\n");

    if (!result)
    {
      // Delimiter not found, headers are still on the way
      return std::make_pair(ParsingStatus::INCOMPLETE, std::unique_ptr<Response>());
    }

    // Delimiter is found but failed parse. Message is garbled.
    return std::make_pair(ParsingStatus::FAILED, std::unique_ptr<Response>());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Empty constructor means empty string content
MessageContent::MessageContent() : contentSize(0), itsType(content_type::stringType) {}

MessageContent::MessageContent(const std::string& theContent)
    : stringContent(theContent), contentSize(theContent.size()), itsType(content_type::stringType)
{
}

MessageContent::MessageContent(std::string&& theContent)
    : stringContent(std::move(theContent)),
      contentSize(stringContent.size()),
      itsType(content_type::stringType)
{
}

MessageContent::MessageContent(const std::shared_ptr<std::string>& theContent)
    : stringPtrContent(theContent),
      contentSize(theContent->size()),
      itsType(content_type::stringPtrType)
{
}

MessageContent::MessageContent(const std::shared_ptr<std::vector<char>>& theContent)
    : vectorContent(theContent), contentSize(theContent->size()), itsType(content_type::vectorType)
{
}

MessageContent::MessageContent(boost::shared_array<char> theContent, std::size_t theSize)
    : arrayContent(std::move(theContent)), contentSize(theSize), itsType(content_type::arrayType)

{
}

MessageContent::MessageContent(std::shared_ptr<ContentStreamer> theContent)
    : streamContent(std::move(theContent)),
      contentSize(std::numeric_limits<std::size_t>::max()),
      itsType(content_type::streamType)
{
}

MessageContent::MessageContent(std::shared_ptr<ContentStreamer> theContent, std::size_t contentSize)
    : streamContent(std::move(theContent)),
      contentSize(contentSize),
      itsType(content_type::streamType)
{
}

boost::asio::const_buffer MessageContent::getBuffer()
{
  try
  {
    switch (itsType)
    {
      case content_type::stringType:
        return boost::asio::buffer(stringContent);

      case content_type::streamType:
        stringContent =
            streamContent->getChunk();  // Get new chunk from the stream. Zero length signifies EOI
        return boost::asio::buffer(stringContent);

      case content_type::vectorType:
        return {vectorContent->data(), vectorContent->size()};

      case content_type::stringPtrType:
        return {stringPtrContent->data(), stringPtrContent->size()};

      case content_type::arrayType:
        return {arrayContent.get(), contentSize};

#ifndef UNREACHABLE
      default:
        return boost::asio::buffer(stringContent);
#endif
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string MessageContent::getString()
{
  try
  {
    switch (itsType)
    {
      case content_type::stringType:
        return stringContent;

      case content_type::streamType:
        stringContent =
            streamContent->getChunk();  // Get new chunk from the stream. Zero length signifies EOI
        return stringContent;           // Return the currently available chunk

      case content_type::vectorType:
        return {vectorContent->begin(), vectorContent->end()};

      case content_type::arrayType:
        return {arrayContent.get(), arrayContent.get() + contentSize};

      case content_type::stringPtrType:
        return *stringPtrContent;

#ifndef UNREACHABLE
      default:
        return stringContent;
#endif
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::stringstream& MessageContent::operator<<(std::stringstream& ss)
{
  try
  {
    ss << this->getString();
    return ss;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

MessageContent& MessageContent::operator+(const std::string& moreContent)
{
  try
  {
    if (itsType == content_type::stringType)
    {
      stringContent += moreContent;
      contentSize += moreContent.size();
    }
    else
    {
      throw Fmi::Exception(BCP, "Can't add string non-string message content");
    }

    return *this;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t MessageContent::size() const
{
  return contentSize;
}

bool MessageContent::empty() const
{
  return contentSize == 0;
}

MessageContent::content_type MessageContent::getType() const
{
  return itsType;
}

ContentStreamer::StreamerStatus MessageContent::getStreamingStatus() const
{
  try
  {
    if (itsType == content_type::streamType)
      return streamContent->getStatus();

    // This may be stupid, but you shouldn't ask for that which does not exist
    return ContentStreamer::StreamerStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

ContentStreamer::~ContentStreamer() = default;

/**
 * Base64 decoder copied from here with some typecasting to c++11 upgrade
 * https://stackoverflow.com/questions/342409/how-do-i-base64-encode-decode-in-c
 *
 * Boost-version does not seem to work
 */
static const int B64index[256] = {
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  62, 63, 62, 62, 63, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 0,  0,  0,  0,  0,
    0,  0,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18,
    19, 20, 21, 22, 23, 24, 25, 0,  0,  0,  0,  63, 0,  26, 27, 28, 29, 30, 31, 32, 33,
    34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51};

namespace
{
std::string base64decode(const std::string& input)
{
  const auto* p = reinterpret_cast<const unsigned char*>(input.c_str());
  std::size_t len = input.size();

  int pad = static_cast<int>(len > 0 && ((len % 4 != 0) || p[len - 1] == '='));
  const std::size_t L = ((len + 3) / 4 - pad) * 4;
  std::string str(L / 4 * 3 + pad, '\0');

  for (std::size_t i = 0, j = 0; i < L; i += 4)
  {
    int n = B64index[static_cast<int>(p[i])] << 18 | B64index[static_cast<int>(p[i + 1])] << 12 |
            B64index[static_cast<int>(p[i + 2])] << 6 | B64index[static_cast<int>(p[i + 3])];
    str[j++] = static_cast<unsigned char>(n >> 16);
    str[j++] = static_cast<unsigned char>(n >> 8 & 0xFF);
    str[j++] = static_cast<unsigned char>(n & 0xFF);
  }
  if (pad != 0)
  {
    int n = B64index[static_cast<unsigned char>(p[L])] << 18 |
            B64index[static_cast<unsigned char>(p[L + 1])] << 12;
    str[str.size() - 1] = static_cast<unsigned char>(n >> 16);

    if (len > L + 2 && p[L + 2] != '=')
    {
      n |= B64index[static_cast<unsigned char>(p[L + 2])] << 6;
      str.push_back(static_cast<unsigned char>(n >> 8 & 0xFF));
    }
  }
  return str;
}
}  // namespace

// Decode percent encoded characters. Ignores failed conversions so control characters
// can be sent onwards.

std::string urldecode(std::string const& url)
{
  try
  {
    std::string::size_type pos = 0;
    std::string::size_type next = 0;
    std::string result;
    result.reserve(url.length());
    bool is_base64 = false;

    // Special handling for data: urls
    if (url.substr(0, 5) == "data:")
    {
      // Reference: https://tools.ietf.org/html/rfc2397
      pos = url.find(',', pos);  // Start decoding only after ,
      // There might be mediatype we don't care about that right now, it is just copied
      // verbatim. URL decoding would mangle it.
      if (pos == std::string::npos)
        // Having no , is not according to RFC but we ignore that and start decoding after data:
        pos = 5;
      else
        ++pos;

      // Strip away media-type ignoring it
      result.append("data:,");  // Add , regardless to make it easier to others parsing our data

      // Pos should now have the position of first character after ,
      // Check whether data is base64 encoded or not
      // Less than 11 in pos could not possibly have base64 string
      if (pos >= 11)
      {
        std::string is64 = url.substr(pos - 7, 6);
        if (is64 == "base64")
        {
          // Test for incorrect URL which seem to crop up in reference Jira issue examples
          if (url.substr(pos - 8, 7) != ";base64")
            throw Fmi::Exception(BCP, "Incorrect data-url " + url);

          // The payload may be percent-encoded too, it is base64 decoded after the loop below
          is_base64 = true;
        }
      }
      // Non-base64 data is decoded as a normal URL after ,
    }

    while ((next = url.find('%', pos)) != std::string::npos)
    {
      result.append(url, pos, next - pos);
      pos = next;
      switch (url[pos])
      {
        case '%':
        {
          if (url.length() - next < 3)
          {
            result.append(url, pos, url.length() - next);
            pos = url.length();
            break;
          }
          char hex[3] = {url[next + 1], url[next + 2], '\0'};
          char* end_ptr = nullptr;
          char res = static_cast<char>(std::strtol(hex, &end_ptr, 16));
          // strtol would accept leading white space and a sign
          if (*end_ptr != 0 || std::isxdigit(static_cast<unsigned char>(hex[0])) == 0)
          {
            result += "%";
            pos = next + 1;
            break;
          }
          result += res;
          pos = next + 3;
          break;
        }
        default:
          break;
      }
    }

    result.append(url, pos, url.length());

    if (is_base64)
    {
      // A plus sign of a query string has been changed to a space before we get here
      std::string todecode = result.substr(6);  // skip "data:,"
      boost::algorithm::replace_all(todecode, " ", "+");
      result.resize(6);
      result.append(base64decode(todecode));
    }

    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

#if 0
  inline long int hex2dec(const std::string& hexString)
  {
	return std::strtol(hexString.c_str(), nullptr, 16);
  }
#endif

namespace
{
std::string char2hex(int dec)
{
  try
  {
    const char* hd = "0123456789ABCDEF";
    char dig[2] = {hd[(dec & 0xF0) >> 4], hd[dec & 0x0F]};

    return {dig, dig + 2};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}
}  // namespace

std::string urlencode(const std::string& url)
{
  try
  {
    std::string escaped;
    std::size_t max = url.length();
    for (std::size_t i = 0; i < max; i++)
    {
      if ((48 <= url[i] && url[i] <= 57) ||   // 0-9
          (65 <= url[i] && url[i] <= 90) ||   // ABC...XYZ
          (97 <= url[i] && url[i] <= 122) ||  // abc...xyz
          (url[i] == '~' || url[i] == '-' || url[i] == '_' || url[i] == '.'))
      {
        escaped.append(&url[i], 1);
      }
      else
      {
        escaped.append("%");
        escaped.append(char2hex(static_cast<int>(url[i])));  // converts char 255 to string "FF"
      }
    }
    return escaped;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief ETagFilter implementation
 */
// ----------------------------------------------------------------------

namespace
{
// Split a comma separated list of entity-tags, honouring quoted strings so
// that a comma inside an opaque-tag does not split the list (RFC 7232 allows
// commas inside the quoted opaque-tag).
std::vector<std::string> split_tag_list(const std::string& value)
{
  std::vector<std::string> result;
  std::string current;
  bool in_quotes = false;
  for (char c : value)
  {
    if (c == '"')
    {
      in_quotes = !in_quotes;
      current += c;
    }
    else if (c == ',' && !in_quotes)
    {
      result.push_back(current);
      current.clear();
    }
    else
    {
      current += c;
    }
  }
  result.push_back(current);
  return result;
}

// Separator between the coding independent part of an entity-tag and the name
// of the content coding of the variant it identifies. Valid inside a quoted
// opaque-tag, and not produced by the hexadecimal hash values the plugins use.
const char coding_suffix_separator = '+';

// The content codings that may appear as an entity-tag suffix. Only these are
// stripped again, so that an opaque-tag which happens to contain a '+' of its
// own survives untouched. Any coding a response body may be encoded with has
// to be listed here, or the entity-tag of the encoded variant no longer maps
// back to the entity-tag of the data itself.
bool is_known_content_coding(const std::string& coding)
{
  for (const char* known : {"gzip", "x-gzip", "zstd", "deflate", "br", "compress", "xz", "lzma"})
    if (coding == known)
      return true;
  return false;
}

// Strip the content coding from an unquoted opaque-tag, see baseETag()
std::string strip_coding_suffix(const std::string& opaque)
{
  const auto pos = opaque.rfind(coding_suffix_separator);
  if (pos == std::string::npos)
    return opaque;

  if (!is_known_content_coding(Fmi::ascii_tolower_copy(opaque.substr(pos + 1))))
    return opaque;

  return opaque.substr(0, pos);
}

// Parse a single entity-tag such as "abc" or W/"abc" into its weak flag and
// opaque value (with the surrounding quotes removed if present). Returns
// {weak, opaque}.
std::pair<bool, std::string> parse_entity_tag(const std::string& theTag)
{
  std::string tag = theTag;
  boost::algorithm::trim(tag);

  bool weak = false;
  if (tag.size() >= 2 && (tag[0] == 'W' || tag[0] == 'w') && tag[1] == '/')
  {
    weak = true;
    tag.erase(0, 2);
    boost::algorithm::trim(tag);
  }

  if (tag.size() >= 2 && tag.front() == '"' && tag.back() == '"')
    tag = tag.substr(1, tag.size() - 2);

  return {weak, tag};
}

// The content coding named by an unquoted opaque-tag, lower case, or an empty
// string for the identity representation
std::string coding_of(const std::string& opaque, const std::string& base)
{
  if (base.size() == opaque.size())
    return {};
  return Fmi::ascii_tolower_copy(opaque.substr(base.size() + 1));
}

// True if the request accepts a response with the given content coding, an
// empty coding meaning the identity representation. Defined with the content
// coding negotiation below.
bool content_coding_acceptable(const std::optional<std::string>& acceptEncoding,
                               const std::string& coding);
}  // namespace

ETagFilter::EntityTag ETagFilter::EntityTag::parse(const std::string& text)
{
  auto parsed = parse_entity_tag(text);
  EntityTag tag;
  tag.weak = parsed.first;
  tag.opaque = parsed.second;
  tag.base = strip_coding_suffix(tag.opaque);
  tag.coding = coding_of(tag.opaque, tag.base);
  return tag;
}

ETagFilter::ETagFilter(const Request& request)
    : itsAcceptEncoding(request.getHeader("Accept-Encoding"))
{
  const auto ifMatch = request.getHeader("If-Match");
  if (ifMatch)
  {
    itsHasIfMatch = true;
    for (const auto& token : split_tag_list(*ifMatch))
    {
      std::string trimmed = token;
      boost::algorithm::trim(trimmed);
      if (trimmed.empty())
        continue;
      if (trimmed == "*")
      {
        itsIfMatchAny = true;
        continue;
      }
      itsIfMatch.push_back(EntityTag::parse(trimmed));
    }
  }

  const auto ifNoneMatch = request.getHeader("If-None-Match");
  if (ifNoneMatch)
  {
    itsHasIfNoneMatch = true;
    for (const auto& token : split_tag_list(*ifNoneMatch))
    {
      std::string trimmed = token;
      boost::algorithm::trim(trimmed);
      if (trimmed.empty())
        continue;
      if (trimmed == "*")
      {
        itsIfNoneMatchAny = true;
        continue;
      }
      itsIfNoneMatch.push_back(EntityTag::parse(trimmed));
    }
  }
}

const ETagFilter::EntityTag* ETagFilter::matchingIfNoneMatch(const EntityTag& resource) const
{
  // Weak comparison (RFC 9110 8.8.3.2): the weakness of either tag is
  // ignored. The data must be the same, and the client must accept the
  // content coding of the variant it holds: every coding of the same data is
  // a current representation of it, but only one the request accepts can
  // answer the request. Taking the coding into account is what keeps a shared
  // cache, which revalidates with the entity-tags of all the variants it
  // holds, from being told to answer a request with a variant the client
  // cannot decode.
  //
  // Of several matches the variant the server would itself choose wins, and
  // the identity representation, being acceptable almost always, comes last.

  const auto ranked = rankContentEncodings(
      itsAcceptEncoding, supportedContentEncodings(), wildcardContentEncoding());

  const auto rank = [&ranked](const EntityTag& tag)
  {
    if (tag.coding.empty())
      return ranked.size() + 1;
    auto pos = std::find(ranked.begin(), ranked.end(), tag.coding);
    return static_cast<std::size_t>(pos - ranked.begin());  // ranked.size() if unranked
  };

  const EntityTag* best = nullptr;
  for (const auto& tag : itsIfNoneMatch)
  {
    if (tag.base != resource.base || !content_coding_acceptable(itsAcceptEncoding, tag.coding))
      continue;
    if (best == nullptr || rank(tag) < rank(*best))
      best = &tag;
  }
  return best;
}

std::pair<bool, Status> ETagFilter::evaluate(const std::string& etag) const
{
  try
  {
    // No conditional headers -> the full response is always required
    if (!itsHasIfMatch && !itsHasIfNoneMatch)
      return {true, Status::ok};

    const auto resource = EntityTag::parse(etag);

    // If-Match is evaluated first (RFC 7232). It uses strong comparison:
    // both tags must be strong and their data must be the same. The content
    // coding is not part of the comparison, since If-Match asks about the
    // state of the resource, not about the variant the client holds.
    if (itsHasIfMatch)
    {
      bool matched = itsIfMatchAny;
      if (!matched)
      {
        for (const auto& tag : itsIfMatch)
        {
          if (!tag.weak && !resource.weak && tag.base == resource.base)
          {
            matched = true;
            break;
          }
        }
      }
      // Failed If-Match precondition -> 412 Precondition Failed, no body needed
      if (!matched)
        return {false, Status::precondition_failed};
    }

    // If-None-Match: the client already holds a current representation it
    // can use -> 304 Not Modified
    if (itsHasIfNoneMatch && (itsIfNoneMatchAny || matchingIfNoneMatch(resource) != nullptr))
      return {false, Status::not_modified};

    return {true, Status::ok};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::optional<std::string> ETagFilter::matchingETag(const std::string& etag) const
{
  try
  {
    if (!itsHasIfNoneMatch)
      return std::nullopt;

    const auto resource = EntityTag::parse(etag);
    const auto* tag = matchingIfNoneMatch(resource);
    if (tag == nullptr)
      return std::nullopt;

    // Written in the form of the server's own entity-tag: the weakness and the
    // quoting are those of the resource, whatever the client sent
    const std::string trimmed = boost::algorithm::trim_copy(etag);
    const bool quoted = (trimmed.size() >= 2 && trimmed.back() == '"');
    std::string result = resource.weak ? "W/" : "";
    if (quoted)
      result += '"' + tag->opaque + '"';
    else
      result += tag->opaque;
    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool ETagFilter::full_response_required(const std::string& etag) const
{
  try
  {
    return evaluate(etag).first;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::optional<Status> conditionalResponseStatus(const Request& request, const std::string& etag)
{
  try
  {
    // While the frontend is probing for the ETag it performs the conditional
    // evaluation itself, so the backend must not short-circuit to 304/412.
    if (request.getHeader(std::string{request_etag_header}))
      return std::nullopt;

    const auto result = ETagFilter(request).evaluate(etag);
    if (result.first)
      return std::nullopt;  // full response required

    return result.second;  // not_modified or precondition_failed
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string notModifiedETag(const Request& request, const std::string& etag)
{
  try
  {
    auto matched = ETagFilter(request).matchingETag(etag);
    if (matched)
      return *matched;
    return etag;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Content coding negotiation
 */
// ----------------------------------------------------------------------

namespace
{
// Quality value of an Accept-Encoding element. A malformed value is ignored
// rather than taken to mean "unacceptable": clients whose parameters we fail
// to understand are better served the coding they asked for than none of them.
double parse_qvalue(const std::string& text)
{
  try
  {
    const double q = std::stod(text);
    if (q < 0)
      return 0;
    if (q > 1)
      return 1;
    return q;
  }
  catch (...)
  {
    return 1.0;
  }
}

struct AcceptedCodings
{
  std::map<std::string, double> qvalues;  // lower case coding name -> quality value
  double wildcard = 0;                    // quality value given for "*"
  bool has_wildcard = false;

  // Quality value given for the coding itself, if any
  std::optional<double> named(const std::string& coding) const
  {
    auto pos = qvalues.find(coding);
    if (pos == qvalues.end())
      return std::nullopt;
    return pos->second;
  }
};

// Parse an Accept-Encoding field value into its codings and quality values
AcceptedCodings parse_accept_encoding(const std::string& value)
{
  AcceptedCodings result;

  std::vector<std::string> elements;
  boost::algorithm::split(elements, value, boost::algorithm::is_any_of(","));

  for (const auto& element : elements)
  {
    std::vector<std::string> parts;
    boost::algorithm::split(parts, element, boost::algorithm::is_any_of(";"));

    std::string coding = Fmi::ascii_tolower_copy(boost::algorithm::trim_copy(parts.front()));
    if (coding.empty())
      continue;

    double q = 1.0;
    for (std::size_t i = 1; i < parts.size(); i++)
    {
      std::string parameter = boost::algorithm::trim_copy(parts[i]);
      if (parameter.size() > 2 && (parameter[0] == 'q' || parameter[0] == 'Q') &&
          parameter.find('=') == 1)
        q = parse_qvalue(parameter.substr(2));
    }

    if (coding == "*")
    {
      result.has_wildcard = true;
      result.wildcard = q;
    }
    else
      result.qvalues[coding] = q;
  }

  return result;
}

bool content_coding_acceptable(const std::optional<std::string>& acceptEncoding,
                               const std::string& coding)
{
  // Without an Accept-Encoding header, or with an empty one, only the identity
  // representation is acceptable. RFC 9110 12.5.3 would allow any coding, but
  // the server never encodes a response unsolicited, and a cache must not be
  // told to answer such a request with an encoded variant it happens to hold.
  const std::string value =
      acceptEncoding ? boost::algorithm::trim_copy(*acceptEncoding) : std::string();
  if (value.empty())
    return coding.empty();

  const auto accepted = parse_accept_encoding(value);

  // The identity representation is acceptable unless refused by name, or
  // through "*" when not named
  const std::string name = coding.empty() ? std::string("identity") : coding;
  if (auto q = accepted.named(name))
    return *q > 0;
  if (accepted.has_wildcard)
    return accepted.wildcard > 0;
  return coding.empty();
}
}  // namespace

std::vector<std::string> rankContentEncodings(const std::optional<std::string>& acceptEncoding,
                                              const std::vector<std::string>& supportedCodings,
                                              const std::string& wildcardCoding)
{
  try
  {
    // No header, or an empty value: the client asked for no content coding
    if (!acceptEncoding)
      return {};

    const std::string value = boost::algorithm::trim_copy(*acceptEncoding);
    if (value.empty())
      return {};

    const auto accepted = parse_accept_encoding(value);

    // The identity representation is acceptable unless refused, but being
    // acceptable is not a preference: a client sending "gzip;q=0.9" wants gzip,
    // not the unencoded response. It therefore only outranks a coding when it
    // was given a quality value of its own, by name or through "*".
    double identity_q = 0;
    if (auto named = accepted.named("identity"))
      identity_q = *named;
    else if (accepted.has_wildcard)
      identity_q = accepted.wildcard;

    // The codings the client named itself, dropping the ones it refused and the
    // ones it likes less than the unencoded response
    std::vector<std::pair<double, std::string>> named_codings;

    for (const auto& coding : supportedCodings)
    {
      auto q = accepted.named(Fmi::ascii_tolower_copy(coding));
      if (q && *q > 0 && *q >= identity_q)
        named_codings.emplace_back(*q, coding);
    }

    // Highest quality value first. A stable sort leaves codings of equal
    // quality in the caller's preference order, which is where the choice
    // belongs when the client stated no preference between them.
    std::stable_sort(named_codings.begin(),
                     named_codings.end(),
                     [](const auto& lhs, const auto& rhs) { return lhs.first > rhs.first; });

    std::vector<std::string> result;
    result.reserve(supportedCodings.size());

    for (const auto& coding : named_codings)
      result.push_back(coding.second);

    // "*" makes every coding the client did not name acceptable, but expresses
    // no preference between them, so the caller's compatibility choice leads.
    if (accepted.has_wildcard && accepted.wildcard > 0 && accepted.wildcard >= identity_q &&
        !wildcardCoding.empty())
    {
      const std::string wildcard = Fmi::ascii_tolower_copy(wildcardCoding);

      for (const auto& coding : supportedCodings)
        if (Fmi::ascii_tolower_copy(coding) == wildcard && !accepted.named(wildcard))
          result.push_back(coding);

      for (const auto& coding : supportedCodings)
      {
        const std::string name = Fmi::ascii_tolower_copy(coding);
        if (name != wildcard && !accepted.named(name))
          result.push_back(coding);
      }
    }

    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::vector<std::string> rankContentEncodings(const Request& request,
                                              const std::vector<std::string>& supportedCodings,
                                              const std::string& wildcardCoding)
{
  try
  {
    return rankContentEncodings(
        request.getHeader("Accept-Encoding"), supportedCodings, wildcardCoding);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string selectContentEncoding(const std::optional<std::string>& acceptEncoding,
                                  const std::vector<std::string>& supportedCodings,
                                  const std::string& wildcardCoding)
{
  try
  {
    const auto ranked = rankContentEncodings(acceptEncoding, supportedCodings, wildcardCoding);
    if (ranked.empty())
      return {};
    return ranked.front();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string selectContentEncoding(const Request& request,
                                  const std::vector<std::string>& supportedCodings,
                                  const std::string& wildcardCoding)
{
  try
  {
    return selectContentEncoding(
        request.getHeader("Accept-Encoding"), supportedCodings, wildcardCoding);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

const std::vector<std::string>& supportedContentEncodings()
{
  static const std::vector<std::string> codings{"zstd", "gzip"};
  return codings;
}

const std::string& wildcardContentEncoding()
{
  static const std::string coding{"gzip"};
  return coding;
}

// ----------------------------------------------------------------------
/*!
 * \brief Entity-tags of content coded variants
 */
// ----------------------------------------------------------------------

std::string contentCodedETag(const std::string& etag, const std::string& coding)
{
  try
  {
    const std::string base = baseETag(etag);

    if (base.empty())
      return base;

    const std::string name = Fmi::ascii_tolower_copy(boost::algorithm::trim_copy(coding));
    if (name.empty() || name == "identity")
      return base;

    // Append inside the quotes of the opaque-tag when the tag is quoted
    if (base.size() >= 2 && base.back() == '"')
      return base.substr(0, base.size() - 1) + coding_suffix_separator + name + '"';

    return base + coding_suffix_separator + name;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string baseETag(const std::string& etag)
{
  try
  {
    const bool quoted = (etag.size() >= 2 && etag.back() == '"');

    const std::string opaque = quoted ? etag.substr(0, etag.size() - 1) : etag;
    const std::string stripped = strip_coding_suffix(opaque);

    if (stripped == opaque)
      return etag;  // no coding to strip, keep the tag as it is

    return quoted ? stripped + '"' : stripped;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace HTTP
}  // namespace Spine
}  // namespace SmartMet
