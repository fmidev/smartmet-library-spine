#include "PluginTest.h"
#include "HTTP.h"
#include "ImageCompare.h"
#include "JsonCompare.h"
#include <boost/algorithm/string.hpp>
#include <boost/bind/bind.hpp>
#include <boost/range/iterator_range.hpp>
#include <fmt/format.h>
#include <dtl/dtl.hpp>
#include <macgyver/AnsiEscapeCodes.h>
#include <macgyver/FileSystem.h>
#include <macgyver/StringConversion.h>
#include <macgyver/WorkQueue.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <list>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

// Needed only for WGS84 branch tests
#include <newbase/NFmiGlobals.h>

namespace ba = boost::algorithm;
namespace fs = std::filesystem;

namespace
{

// ----------------------------------------------------------------------
// IMPLEMENTATION DETAILS
// ----------------------------------------------------------------------

// These are for debugging

void printRequest(const SmartMet::Spine::HTTP::Request& request)
{
  try
  {
    std::cout << request.getMethodString() << ' ' << request.getURI() << ' '
              << request.getClientIP() << std::endl;

    auto params = request.getParameterMap();

    for (const auto& value : params)
      std::cout << value.first << "=" << value.second << std::endl;

    auto headers = request.getHeaders();

    for (const auto& value : headers)
      std::cout << value.first << ":" << value.second << std::endl;

    std::cout << request.getContent() << std::endl;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ---------------------------------------------------------------------

std::vector<std::string> split_lines(const std::string& text)
{
  try
  {
    std::istringstream input(text);
    std::vector<std::string> result;
    std::string line;
    while (std::getline(input, line))
    {
      result.push_back(ba::trim_right_copy_if(line, ba::is_any_of("\r\n")));
    }
    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Unified diff of the expected and the actual result
std::string get_diff(const std::string& expected, const std::string& result)
{
  try
  {
    const auto f1 = split_lines(expected);
    const auto f2 = split_lines(result);
    dtl::Diff<std::string> d(f1, f2);
    d.compose();
    d.composeUnifiedHunks();

    std::ostringstream out;
    d.printUnifiedFormat(out);
    std::string ret = out.str();

    if (ret.size() > 5000)
      return "  Diff size " + std::to_string(ret.size()) + " is too big (>5000)";
    return "\n" + ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------

bool check_path(bool ok, const fs::path& p)
{
  try
  {
    const std::string& name = p.string();
    ok &= not ba::starts_with(name, ".") and not ba::starts_with(name, "#") and
          not ba::ends_with(name, "~");
    return ok;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void add_to_path_list(const fs::directory_entry& entry,
                      std::list<fs::path>* dest,
                      const std::list<fs::path>* top_parts,
                      unsigned max_files)
{
  try
  {
    std::vector<fs::path> curr_parts;
    const auto& item = entry.path();
    std::copy(item.begin(), item.end(), std::back_inserter(curr_parts));
    if ((top_parts->size() < curr_parts.size()) && fs::is_regular_file(item))
    {
      auto it1 = curr_parts.begin();
      it1 += top_parts->size();
      if (std::equal(curr_parts.begin(), it1, top_parts->begin()))
      {
        fs::path result;
        for (auto it = it1; it != curr_parts.cend(); ++it)
        {
          result /= *it;
        }

        if (dest->size() >= max_files)
        {
          throw Fmi::Exception(BCP, "Too many files!")
              .addParameter("Files", std::to_string(dest->size()))
              .addParameter("Max files", std::to_string(max_files));
        }

        if (std::accumulate(it1, curr_parts.end(), true, &check_path))
        {
          dest->push_back(result);
        }
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::list<fs::path> recursive_directory_contents(const fs::path& top, unsigned max_files = 1000)
{
  try
  {
    using boost::bind;

    if (!std::filesystem::exists(top) || !std::filesystem::is_directory(top))
      throw Fmi::Exception(BCP, "Could not open directory '" + top.string() + "' for reading!");

    std::list<fs::path> result;
    std::list<fs::path> top_parts;
    std::copy(top.begin(), top.end(), std::back_inserter(top_parts));
    std::for_each(fs::recursive_directory_iterator(top),
                  fs::recursive_directory_iterator(),
                  bind(&add_to_path_list, boost::placeholders::_1, &result, &top_parts, max_files));
    result.sort();
    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------

std::string get_file_contents(const std::filesystem::path& filename)
{
  try
  {
    std::string content;
    std::ifstream raw(filename.c_str());
    Fmi::IStream in(raw, filename.c_str());
    if (in)
      content.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());

    return content;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------

void put_file_contents(const std::filesystem::path& filename, const std::string& data)
{
  try
  {
    std::ofstream out(filename.c_str());
    if (out)
    {
      out << data;
      out.close();
    }
    else
      std::cerr << "Failed to open " << filename << " for writing" << std::endl;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------

std::string get_full_response(SmartMet::Spine::HTTP::Response& response)
{
  try
  {
    std::string result = response.getContent();

    if (result.empty())
      return result;

    if (response.hasStreamContent())
    {
      while (true)
      {
        std::string tmp = response.getContent();
        if (tmp.empty())
          break;
        result += tmp;
      }
    }

    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------

bool get_processed_response(const std::filesystem::path& scriptfile, std::string& result)
{
  try
  {
    using std::filesystem::path;

    bool ok = false;
    FILE* handle = nullptr;
    path temp_fn = path("tmp") / scriptfile.filename();

    try
    {
      put_file_contents(temp_fn, result);
      std::string cmd = scriptfile.string() + " " + temp_fn.string();

      handle = popen(cmd.c_str(), "r");  // NOLINT this is safe enough in tests

      if (!handle)
        throw Fmi::Exception(BCP, "The 'popen()' function call failed!");

      const int buflen = 1024;
      char buf[buflen];
      size_t nbytes = 0;

      std::ostringstream os;

      while ((nbytes = fread(buf, 1, sizeof(buf), handle)) > 0)
        os << std::string(buf, nbytes);

      result = os.str();

      ok = true;
    }
    catch (std::exception& e)
    {
      std::cout << "EXCEPTION: " << e.what() << std::endl;
    }
    catch (...)
    {
      std::cout << "UNKNOWN EXCEPTION" << std::endl;
    }

    if (handle)
      pclose(handle);

    // Keeping the failures helps debugging, do not delete:
    // std::filesystem::remove(temp_fn);

    return ok;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Normalize the newlines of GET and OPTIONS requests
std::string normalize_request_input(const std::filesystem::path& inputfile, std::string input)
{
  // emacs keeps messing up the newlines, easier to make sure
  // the ending is correct this way, but do NOT touch POST queries
  //
  // NOTE: content after headers is not supported for GET and OPTIONS methods
  //
  if (boost::algorithm::ends_with(inputfile.string(), ".get") or
      boost::algorithm::ends_with(inputfile.string(), ".options"))
  {
    std::vector<std::string> lines;
    ba::split(lines, input, ba::is_any_of("\r\n"), ba::token_compress_on);
    input = ba::trim_copy(ba::join(lines, "\r\n")) + "\r\n\r\n";
  }
  return input;
}

// The response as text for comparison with the expected result
std::string format_response(SmartMet::Spine::HTTP::Response& response,
                            SmartMet::Spine::HTTP::RequestMethod method)
{
  switch (method)
  {
    default:
      return get_full_response(response);

    case SmartMet::Spine::HTTP::RequestMethod::OPTIONS:
      response.removeHeader("Date");
      return response.toString();
  }
}

// The response status and the listed response headers
std::string test_headers_prefix(const std::string& test_headers,
                                const SmartMet::Spine::HTTP::Response& response)
{
  std::string prefix = fmt::format("Status: {}\n", response.getStatusString());
  std::vector<std::string> names;
  boost::algorithm::split(names, test_headers, boost::algorithm::is_any_of(","));
  for (auto name : names)
  {
    boost::algorithm::trim(name);
    if (name.empty())
      continue;
    const auto value = response.getHeader(name);
    prefix += fmt::format("{}: {}\n", name, value ? *value : std::string("(none)"));
  }
  return prefix;
}

// Number of passed tests which verified an error response. The handlers usually log a
// stack trace for such requests, see ThreadStreamBuf.
std::atomic<int> num_expected_errors{0};

// Number of passed tests whose image differs enough for a warning, see ImageCompare
std::atomic<int> num_image_warnings{0};

// ----------------------------------------------------------------------
// Capturing what a handler writes to std::cerr and std::clog
//
// The handlers log the exceptions of failed requests to std::cerr. For tests which
// expect an error response the stack traces are only noise that hides real problems,
// so the output of each request is captured and written to a file instead when the
// test passes. Since the tests run in parallel, the capture is per thread: a thread
// which is not capturing (the Reactor's own threads, tasks started by the handlers)
// writes to the original stream buffer as before.
//
// The buffer has no put area: every write goes directly to the capturing thread's
// string or to the original buffer, so the threads share no mutable state here.
// ----------------------------------------------------------------------

thread_local std::string* captured_output = nullptr;

class ThreadStreamBuf final : public std::streambuf
{
 public:
  explicit ThreadStreamBuf(std::streambuf* original) : mOriginal(original) {}

 protected:
  int_type overflow(int_type ch) override
  {
    if (traits_type::eq_int_type(ch, traits_type::eof()))
      return traits_type::not_eof(ch);
    if (captured_output)
    {
      captured_output->push_back(traits_type::to_char_type(ch));
      return ch;
    }
    return mOriginal->sputc(traits_type::to_char_type(ch));
  }

  std::streamsize xsputn(const char* s, std::streamsize n) override
  {
    if (captured_output)
    {
      captured_output->append(s, n);
      return n;
    }
    return mOriginal->sputn(s, n);
  }

  int sync() override { return captured_output ? 0 : mOriginal->pubsync(); }

 private:
  std::streambuf* mOriginal;
};

// Install the capturing buffers once, before the Reactor starts any threads. They are
// never removed nor destroyed, since threads still running at exit may write to the
// streams.
void install_output_capture()
{
  static const bool installed = []()
  {
    // NOLINTBEGIN(cppcoreguidelines-owning-memory): intentionally never destroyed
    std::cerr.rdbuf(new ThreadStreamBuf(std::cerr.rdbuf()));
    std::clog.rdbuf(new ThreadStreamBuf(std::clog.rdbuf()));
    // NOLINTEND(cppcoreguidelines-owning-memory)
    return true;
  }();
  (void)installed;
}

// Captures the output of the current thread for the lifetime of the object
class OutputCapture
{
 public:
  OutputCapture() : mPrevious(captured_output) { captured_output = &mText; }
  ~OutputCapture() { captured_output = mPrevious; }
  OutputCapture(const OutputCapture&) = delete;
  OutputCapture& operator=(const OutputCapture&) = delete;

  // Stop capturing and return the captured text
  std::string release()
  {
    captured_output = mPrevious;
    return std::move(mText);
  }

 private:
  std::string mText;
  std::string* mPrevious;
};

// Split an expected result to the status and headers requested with X-Test-Headers,
// including the empty line after them, and the body
std::pair<std::string, std::string> split_expected(const std::string& output, bool has_prefix)
{
  const auto pos = has_prefix ? output.find("\n\n") : std::string::npos;
  if (pos == std::string::npos)
    return {"", output};
  return {output.substr(0, pos + 2), output.substr(pos + 2)};
}

} // anonymous namespace

namespace SmartMet
{
namespace Spine
{

// Deprecated
int PluginTest::test(SmartMet::Spine::Options& options,
                     const PreludeFunction& prelude,
                     int num_threads)
{
  (void)printRequest; // Silence compiler warning

  PluginTest tests;
  tests.setNumberOfThreads(num_threads);
  return tests.run(options, prelude);
}

int PluginTest::run(SmartMet::Spine::Options& options, const PreludeFunction& prelude) const
{
  using std::filesystem::path;

  try
  {
    // Use any available port
    options.port = 0;

    std::atomic<int> num_failed{0};
    install_output_capture();
    options.parseConfig();
    SmartMet::Spine::Reactor reactor(options);
    reactor.init();
    if (Reactor::isShuttingDown())
      throw Fmi::Exception(BCP, "Reactor shutdown detected while init phase");

    prelude(reactor);

    const auto inputfiles = recursive_directory_contents(mInputDir);

    // Establish required padding
    std::size_t padding = 20;
    for (const auto& name : inputfiles)
      padding = std::max(padding, name.native().size() + mInputDir.size() + 1);
    padding += 5;

    IgnoreMap ignores;
    for (const auto& ignore : read_ignore_list(mInputDir))
    {
      std::size_t pos = ignore.find_first_of(" \t");
      if (pos == std::string::npos)
      {
        ignores.emplace(ignore, IgnoreInfo());
      }
      else
      {
        ignores.emplace(ignore.substr(0, pos),
                        IgnoreInfo(ba::trim_copy_if(ignore.substr(pos + 1), ba::is_any_of(" \t"))));
      }
    }

    // Run tests in parallel

    const auto executor = [this, &padding, &num_failed, &reactor, &ignores](const path& fn)
    {
      try
      {
        bool ok = process_query(fn, padding, reactor, ignores);
        if (not ok)
          ++num_failed;
      }
      catch (...)
      {
        ++num_failed;
        Fmi::Exception ex(BCP, "Test failed");
        ex.printError();
      }
    };

    Fmi::WorkQueue<path> workqueue(executor, mNumThreads);

    for (const path& fn : inputfiles)
      workqueue(fn);

    workqueue.join_all();

    for (const auto& item : ignores)
    {
      if (not item.second.found)
      {
        std::cout << "WARNING: test '" << item.first << "' specified in ignores is not found"
                  << std::endl;
      }
    }

    if (num_expected_errors > 0)
    {
      std::cout << "\n*** " << num_expected_errors << " passed test"
                << (num_expected_errors == 1 ? "" : "s")
                << " verified an error response. What the handlers logged for them is in\n"
                << "*** the files named on their lines, '" << mFailDir << "/<test>.stderr'\n";
    }

    if (num_image_warnings > 0)
    {
      std::cout << "\n*** " << num_image_warnings << " passed test"
                << (num_image_warnings == 1 ? "" : "s")
                << " marked with WARN returned an image whose PSNR is less than "
                << mImageLimits.warning << " dB.\n"
                << "*** See '" << mFailDir << "/<test>_overlay.png' and '" << mFailDir
                << "/<test>_error.webp'\n";
    }

    if (num_failed > 0)
    {
      std::cout << "\n";
      std::cout << "*** " << num_failed << " test" << (num_failed == 1 ? "" : "s") << " of "
                << inputfiles.size() << " failed\n";
      std::cout << std::endl;
    }

    reactor.shutdown();

    return num_failed > 0 ? 1 : 0;
  }
  catch (...)
  {
    Fmi::Exception e(BCP, "Plugin test failed!", nullptr);
    std::cout << e.getStackTrace() << std::endl;
    return 1;
  }
}

// ----------------------------------------------------------------------

bool PluginTest::process_query(const fs::path& fn,
                               std::size_t padding,
                               SmartMet::Spine::Reactor& reactor,
                               IgnoreMap& ignores) const
{
  using std::filesystem::path;

  const bool is_tty = isatty(fileno(stdout));
  OutputColors colors;
  colors.fg_fn = is_tty ? ANSI_FG_CYAN : "";
  colors.fg_red = is_tty ? ANSI_FG_RED : "";
  colors.fg_green = is_tty ? ANSI_FG_GREEN : "";
  colors.fg_yellow = is_tty ? ANSI_FG_YELLOW : "";
  colors.fg_default = is_tty ? ANSI_FG_DEFAULT : "";
  const std::string& fg_fn = colors.fg_fn;
  const std::string& fg_red = colors.fg_red;
  const std::string& fg_default = colors.fg_default;

  path inputfile(mInputDir);
  inputfile /= fn;

  const int dots = static_cast<int>(padding - inputfile.native().size());

  std::ostringstream out;

  out << fg_fn << fn.native() << fg_default << ' ' << std::setw(dots) << std::setfill('.') << ". ";

  std::string input = normalize_request_input(inputfile, get_file_contents(inputfile));

  auto query = SmartMet::Spine::HTTP::parseRequest(input);

  // The requests come from this local process. Without a client address the
  // IP filters of the handlers, such as the default filter of private
  // handlers, would reject them.
  if (query.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE && query.second &&
      query.second->getClientIP().empty())
    query.second->setClientIP("127.0.0.1");

  bool ok = true;

  if (query.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
  {
    try
    {
      ok = run_query(fn, reactor, ignores, *query.second, out, colors);
      std::cout << out.str() + "\n" << std::flush;
    }
    catch (std::exception& e)
    {
      ok = false;
      std::cout << out.str() + "\nEXCEPTION: " + e.what() + "\n" << std::flush;
    }
    catch (...)
    {
      ok = false;
      std::cout << out.str() + "\nUNKNOWN EXCEPTION\n" << std::flush;
    }
  }
  else if (query.first == SmartMet::Spine::HTTP::ParsingStatus::FAILED)
  {
    ok = false;
    std::cout << out.str() + fg_red + "\nFAILED TO PARSE REQUEST STRING\n" + fg_default << std::flush;
  }
  else
  {
    ok = false;
    std::cout << out.str() + fg_red + "PARSED REQUEST ONLY PARTIALLY\n" + fg_default << std::flush;
  }
  return ok;
}

// JSON (application/json, application/geo+json etc) and raster images have comparisons
// of their own, see validate_with_output
PluginTest::ResponseBody PluginTest::get_response_body(
    const SmartMet::Spine::HTTP::Request& request,
    const SmartMet::Spine::HTTP::Response& response,
    std::size_t body_pos)
{
  ResponseBody body;
  body.pos = body_pos;

  const auto content_type = response.getHeader("Content-Type");
  if (!content_type || request.getMethod() == SmartMet::Spine::HTTP::RequestMethod::OPTIONS)
    return body;

  const auto media_type = ba::trim_copy(content_type->substr(0, content_type->find(';')));
  if (ba::icontains(media_type, "json"))
    body.type = BodyType::Json;
  else if (ImageCompare::is_raster_image(media_type))
    body.type = BodyType::Image;
  return body;
}

// Run a parsed test query unless it is ignored, and validate the result
bool PluginTest::run_query(const fs::path& fn,
                           SmartMet::Spine::Reactor& reactor,
                           IgnoreMap& ignores,
                           SmartMet::Spine::HTTP::Request& request,
                           std::ostream& out,
                           const OutputColors& colors) const
{
  SmartMet::Spine::HTTP::Response response;

  const auto start_time = std::chrono::system_clock::now();

  auto* view = reactor.getHandlerView(request);
  if (!view)
  {
    out << colors.fg_red << "FAILED TO HANDLE REQUEST STRING" << colors.fg_default;
    return false;
  }

  auto ignores_it = ignores.find(fn.string());
  bool filter_ok = not filter or boost::regex_search(fn.string(), *filter);
  if (ignores_it != ignores.end())
  {
    ignores_it->second.found = true;
    out << "IGNORED IN THIS SETUP";
    if (!ignores_it->second.description.empty())
    {
      out << ": " << ignores_it->second.description;
    }
    return true;
  }

  if (not filter_ok)
  {
    out << "IGNORED BY FILTER";
    return true;
  }

  // Capture what the handler logs, including while streaming the content
  OutputCapture capture;
  std::string result;
  try
  {
    view->handle(reactor, request, response);
    result = format_response(response, request.getMethod());
  }
  catch (...)
  {
    out << '\n' << ba::trim_right_copy(capture.release());
    throw;
  }
  const std::string logged = capture.release();

  const auto done_time = std::chrono::system_clock::now();
  const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(done_time - start_time)
                            .count();
  const std::string time_str = fmt::format("{:6.3f}", 0.001*duration);

  // Optionally validate the status and selected headers too: a request header
  // "X-Test-Headers: Content-Type,Link" prepends the response status and the listed
  // response headers to the result. An empty list prepends the status only.
  //
  std::size_t body_pos = 0;
  if (const auto test_headers = request.getHeader("X-Test-Headers"))
  {
    const auto prefix = test_headers_prefix(*test_headers, response) + "\n";
    result = prefix + result;
    body_pos = prefix.size();
  }

  const auto body = get_response_body(request, response, body_pos);
  const bool ok = validate_result(fn, result, body, time_str, out, colors);

  // What the handler logged for an expected error response goes to a file, so that
  // the stack traces do not hide real problems. Otherwise the log is printed after
  // the result of the test.
  const fs::path log_fn = fs::path(mFailDir) / (fn.native() + ".stderr");
  const auto status = static_cast<int>(response.getStatus());
  if (ok && status >= 400)
  {
    ++num_expected_errors;
    out << "  (expected error response " << status;
    if (!logged.empty())
    {
      fs::create_directories(log_fn.parent_path());
      put_file_contents(log_fn, logged);
      out << ", log in '" << log_fn.string() << "'";
    }
    out << ")";
  }
  else
  {
    std::error_code ec;
    fs::remove(log_fn, ec);  // from an earlier run
    if (!logged.empty())
      out << '\n' << ba::trim_right_copy(logged);
  }

  return ok;
}

// Validate the result of a test query
bool PluginTest::validate_result(const fs::path& fn,
                                 std::string& result,
                                 ResponseBody body,
                                 const std::string& time_str,
                                 std::ostream& out,
                                 const OutputColors& colors) const
{
  using std::filesystem::path;

  const std::string& fg_red = colors.fg_red;
  const std::string& fg_default = colors.fg_default;

  bool ok = true;

  // Run script/executable to process the result (e.g. convert binary to ascii) for
  // validation
  //
  path scriptfile = path("scripts") / fn;

  if (exists(scriptfile))
  {
    ok = get_processed_response(scriptfile, result);
    body = ResponseBody();  // the script output is not the response

    if (!ok)
      out << fg_red << "FAIL" << fg_default << "  " << time_str << "s "
          << fg_red << "(result processing failed)" << fg_default;
  }

  // Responses which vary by environment (versions, paths, timestamps) can be
  // validated with a regular expression instead: output/<test>.regex must match
  // the full result. Perl syntax in free-spacing mode, so the pattern may span
  // several lines and contain # comments, and literal spaces must be escaped.
  //
  const path regexfile = path(mOutputDir) / (fn.native() + ".regex");

  if (ok && exists(regexfile))
    return validate_with_regex(fn, regexfile, result, time_str, out, colors);

  if (ok)
    return validate_with_output(fn, result, body, time_str, out, colors);

  return ok;
}

// Validate the result of a test query with a regular expression
bool PluginTest::validate_with_regex(const fs::path& fn,
                                     const fs::path& regexfile,
                                     const std::string& result,
                                     const std::string& time_str,
                                     std::ostream& out,
                                     const OutputColors& colors) const
{
  using std::filesystem::path;

  const std::string& fg_red = colors.fg_red;
  const std::string& fg_green = colors.fg_green;
  const std::string& fg_default = colors.fg_default;

  const path failure_fn = path(mFailDir) / fn;
  try
  {
    const boost::regex pattern(get_file_contents(regexfile),
                               boost::regex::perl | boost::regex::mod_x);
    if (boost::regex_match(result, pattern))
    {
      out << fg_green << "OK  " << fg_default << "  " << time_str << "s";
      return true;
    }

    std::filesystem::create_directories(failure_fn.parent_path());
    put_file_contents(failure_fn, result);
    out << fg_red << "FAIL" << fg_default << "  " << time_str
        << "s  (result does not match '" << regexfile.string() << "', see '"
        << failure_fn.string() << "')";
    return false;
  }
  catch (const boost::regex_error& e)
  {
    out << fg_red << "FAIL" << fg_default << "  " << time_str << "s  (invalid regex in '"
        << regexfile.string() << "': " << e.what() << ")";
    return false;
  }
}

// Validate the result of a test query against the expected output file
bool PluginTest::validate_with_output(const fs::path& fn,
                                      const std::string& result,
                                      ResponseBody body,
                                      const std::string& time_str,
                                      std::ostream& out,
                                      const OutputColors& colors) const
{
  using std::filesystem::path;

  const std::string& fg_red = colors.fg_red;
  const std::string& fg_green = colors.fg_green;
  const std::string& fg_default = colors.fg_default;

  path outputfile = path(mOutputDir) / fn;
  path failure_fn = path(mFailDir) / fn;

  if (!Fmi::LegacyMode())
  {
    path wgs84outputfile = path(mOutputDir) / (fn.native() + ".wgs84");
    if (exists(wgs84outputfile))
    {
      outputfile = wgs84outputfile;
      failure_fn = path(mFailDir) / (fn.native() + ".wgs84");
    }
  }

  const auto real_output_file = Fmi::lookup_file(outputfile.string());
  if (!real_output_file)
  {
    std::filesystem::create_directories(failure_fn.parent_path());
    put_file_contents(failure_fn, result);
    out << fg_red << "FAIL" << fg_default << "  " << time_str
        << "  (expected result file '" << fg_red << outputfile.string()
        << fg_default << "' missing)";
    return false;
  }

  std::string output = get_file_contents(*real_output_file);

  if (result == output)
  {
    if (body.type == BodyType::Image)
      ImageCompare::remove_files(failure_fn);  // from an earlier run
    out << fg_green << "OK  " << fg_default << "  " << time_str << "s";
    return true;
  }

  // Images are compared by their PSNR. The status and headers requested with
  // X-Test-Headers precede the image and must be equal. The failure file keeps the
  // response as is, so that it can be copied as the expected output. There is no diff,
  // since the content is binary.

  if (body.type == BodyType::Image)
  {
    const auto [output_prefix, expected_image] = split_expected(output, body.pos > 0);

    ImageCompare::Result comparison;
    if (output_prefix != result.substr(0, body.pos))
      comparison.message = "status or headers differ";
    else
      comparison =
          ImageCompare::compare(expected_image, result.substr(body.pos), mImageLimits, failure_fn);

    if (comparison.status != ImageCompare::Status::Error)
    {
      const bool warn = (comparison.status == ImageCompare::Status::Warning);
      out << (warn ? colors.fg_yellow + "WARN" : fg_green + "OK  ") << fg_default << "  "
          << time_str << "s  (" << comparison.message;
      if (warn)
      {
        ++num_image_warnings;
        out << ", " << comparison.description;
      }
      out << ")";
      return true;
    }

    std::filesystem::create_directories(failure_fn.parent_path());
    put_file_contents(failure_fn, result);
    out << fg_red << "FAIL" << fg_default << "  " << time_str << "s  (" << comparison.message
        << ")";
    if (!comparison.description.empty())
      out << "\n    " << comparison.description;
    for (const auto& file : comparison.files)
      out << "\n    see '" << file.string() << "'";
    return false;
  }

  // JSON is compared ignoring whitespace and with a tolerance for numbers. Strings
  // must be equal even if they contain numbers. The status and headers requested
  // with X-Test-Headers precede the JSON and must be equal too.
  //
  // The diff is made from pretty printed JSON, which is easier to read than a diff
  // of single line documents. The failure file keeps the response as is, so that
  // it can still be copied as the expected output.

  std::string expected_text = output;
  std::string result_text = result;
  std::string json_message;

  if (body.type == BodyType::Json)
  {
    const std::string result_prefix = result.substr(0, body.pos);
    const auto [output_prefix, output_body] = split_expected(output, body.pos > 0);

    const auto expected_json = JsonCompare::parse(output_body);
    const auto result_json = JsonCompare::parse(result.substr(body.pos));

    if (expected_json && result_json)
    {
      std::optional<std::string> difference;
      if (output_prefix != result_prefix)
        difference = "status or headers differ";
      else
        difference = JsonCompare::compare(*expected_json, *result_json, mTolerance);

      if (!difference)
      {
        out << fg_green << "OK  " << fg_default << "  " << time_str << "s  (equal as JSON)";
        return true;
      }

      json_message = "  (JSON " + *difference + ")";
      expected_text = output_prefix + JsonCompare::pretty(*expected_json);
      result_text = result_prefix + JsonCompare::pretty(*result_json);
    }
  }

  out << fg_red << "FAIL" << fg_default << "  " << time_str << "s" << json_message;
  std::filesystem::create_directories(failure_fn.parent_path());
  put_file_contents(failure_fn, result);
  out << get_diff(expected_text, result_text);
  return false;
}

std::vector<std::string> PluginTest::read_ignore_list(const std::string& dir) const
{
  auto files = ignore_lists;
  if (files.empty())
  {
    files.push_back(dir + "/" + ".testignore");
  }

  std::vector<std::string> result;
  for (const auto& fn : files)
  {
    std::vector<std::string> a2 = read_ignore_file(fn);
    std::copy(a2.begin(), a2.end(), std::back_inserter(result));
  }
  std::sort(result.begin(), result.end());
  return result;
}

std::vector<std::string> PluginTest::read_ignore_file(const std::string& fn)
{
  try
  {
    std::ifstream input(fn.c_str());
    std::vector<std::string> result;
    std::string line;
    bool input_ok = bool(input);
    if (input_ok)
    {
      std::cout << "### Reading test ignores from " << fn << std::endl;
    }
    while (std::getline(input, line))
    {
      ba::trim_if(line, ba::is_any_of(" \t\r\n"));
      std::string prefix = "      ";
      if (!line.empty())
      {
        if (line[0] != ';' and line[0] != '#')
        {
          result.push_back(line);
          prefix = "IGNORE";
        }
      }
      std::cout << prefix << " | " << line << std::endl;
    }
    if (input_ok)
    {
      std::cout << "### " << result.size() << " ignores read from " << fn << std::endl << std::endl;
    }
    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Spine
}  // namespace SmartMet
