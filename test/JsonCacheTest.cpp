// ======================================================================
/*!
 * \file
 * \brief Regression tests for class JsonCache
 */
// ======================================================================

#include "JsonCache.h"
#include <regression/tframe.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

using SmartMet::Spine::JsonCache;

namespace
{
std::filesystem::path testdir()
{
  return std::filesystem::path("/tmp") / std::to_string(int(getuid())) / "bsjsoncachetest";
}

// Write content to a file, creating the directory if necessary
std::filesystem::path write_file(const std::string& name, const std::string& content)
{
  std::filesystem::create_directories(testdir());
  auto path = testdir() / name;
  std::ofstream out(path.c_str(), std::ios::trunc);
  out << content;
  out.close();
  return path;
}
}  // namespace

//! Protection against conflicts with global functions
namespace JsonCacheTest
{
// ----------------------------------------------------------------------

void basic()
{
  auto path = write_file("basic.json", R"({"a": 1})");

  JsonCache cache;
  if (cache.get(path)["a"].asInt() != 1)
    TEST_FAILED("Failed to read back the JSON contents");

  TEST_PASSED();
}

// ----------------------------------------------------------------------

void rewrite_within_same_second()
{
  auto path = write_file("rewrite.json", R"({"a": 1})");
  const auto mtime = std::filesystem::last_write_time(path);

  JsonCache cache;
  if (cache.get(path)["a"].asInt() != 1)
    TEST_FAILED("Failed to read the original JSON contents");

  // A rewrite with a different size within the same second
  write_file("rewrite.json", R"({"a": 12})");
  std::filesystem::last_write_time(path, mtime);

  const auto value = cache.get(path)["a"].asInt();
  if (value != 12)
    TEST_FAILED("Expected the rewritten value 12, got " + std::to_string(value));

  TEST_PASSED();
}

// ----------------------------------------------------------------------

class tests : public tframe::tests
{
  virtual const char* error_message_prefix() const { return "\n\t"; }
  void test(void)
  {
    TEST(basic);
    TEST(rewrite_within_same_second);
  }
};

}  // namespace JsonCacheTest

//! The main program
int main(void)
{
  using namespace std;
  cout << endl << "JsonCache tester" << endl << "================" << endl;
  JsonCacheTest::tests t;
  return t.run();
}

// ======================================================================
