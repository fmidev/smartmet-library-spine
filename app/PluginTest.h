// ======================================================================
/*!
 * \brief Standard way of testing plugins with text output
 *
 * The code is in smartmet-plugin-test, not in the library, since we do not
 * want to increase the size of the dynamic library with test code.
 *
 * What a handler writes to std::cerr or std::clog while handling a test request
 * is captured. If the test passes with an error response (status >= 400) the
 * captured text is written to <failures>/<test>.stderr, otherwise it is printed
 * after the result of the test.
 */
// ======================================================================

#pragma once

#include "Options.h"
#include "Reactor.h"
#include <filesystem>
#include <functional>
#include <optional>
#include <boost/regex.hpp>

namespace SmartMet
{
namespace Spine
{

using PreludeFunction = std::function<void(SmartMet::Spine::Reactor& reactor)>;

class PluginTest
{
 public:
  // Run tests with give server options and header printer
  int run(SmartMet::Spine::Options& options, const PreludeFunction& prelude) const;

  // Deprecated function, switched from using a namespace to a class
  static int test(SmartMet::Spine::Options& options,
                  const PreludeFunction& prelude,
                  int num_threads = 1);

  // Run tests in parallel?
  void setNumberOfThreads(int num_threads) { mNumThreads = num_threads; }

  // Input, expected output, and erroneous output directories
  void setInputDir(const std::string& dir) { mInputDir = dir; }
  void setOutputDir(const std::string& dir) { mOutputDir = dir; }
  void setFailDir(const std::string& dir) { mFailDir = dir; }
  void addIgnoreList(const std::string& fileName) { ignore_lists.push_back(fileName); }
  void setFilter(const std::string& filter) { this->filter.reset(new boost::regex(filter)); }

  // Tolerance of numbers in JSON responses, see JsonCompare::numbers_equal
  void setTolerance(double tolerance) { mTolerance = tolerance; }

 private:
  struct IgnoreInfo
  {
    std::string description;
    bool found = false;

    explicit IgnoreInfo(std::string description = "") : description(std::move(description)) {}
  };

  using IgnoreMap = std::map<std::string, IgnoreInfo>;

  int mNumThreads = 1;
  double mTolerance = 1e-9;

  std::string mInputDir{"input"};
  std::string mOutputDir{"output"};
  std::string mFailDir{"failures"};
  std::vector<std::string> ignore_lists;

  bool process_query(const std::filesystem::path& fn,
                     std::size_t padding,
                     SmartMet::Spine::Reactor& reactor,
                     IgnoreMap& ignores) const;

  // Terminal colors of the test output
  struct OutputColors
  {
    std::string fg_fn;
    std::string fg_red;
    std::string fg_green;
    std::string fg_default;
  };

  bool run_query(const std::filesystem::path& fn,
                 SmartMet::Spine::Reactor& reactor,
                 IgnoreMap& ignores,
                 SmartMet::Spine::HTTP::Request& request,
                 std::ostream& out,
                 const OutputColors& colors) const;

  // json_pos: the position of the JSON body in the result if the response is JSON
  bool validate_result(const std::filesystem::path& fn,
                       std::string& result,
                       std::optional<std::size_t> json_pos,
                       const std::string& time_str,
                       std::ostream& out,
                       const OutputColors& colors) const;

  bool validate_with_regex(const std::filesystem::path& fn,
                           const std::filesystem::path& regexfile,
                           const std::string& result,
                           const std::string& time_str,
                           std::ostream& out,
                           const OutputColors& colors) const;

  bool validate_with_output(const std::filesystem::path& fn,
                            const std::string& result,
                            std::optional<std::size_t> json_pos,
                            const std::string& time_str,
                            std::ostream& out,
                            const OutputColors& colors) const;

  std::unique_ptr<boost::regex> filter;
  std::vector<std::string> read_ignore_list(const std::string& dir) const;
  static std::vector<std::string> read_ignore_file(const std::string& fn);
};  // class PluginTest

}  // namespace Spine
}  // namespace SmartMet
