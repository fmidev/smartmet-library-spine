// ======================================================================
/*!
 * \file
 * \brief Regression tests for class Table
 */
// ======================================================================

#include "SmartMetCache.h"
#include <macgyver/AsyncTask.h>
#include <regression/tframe.h>
#include <sys/types.h>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

template <typename T>
std::string tostr(const T& theValue)
{
  std::ostringstream out;
  out << theValue;
  return out.str();
}

//! Protection against conflicts with global functions
namespace CacheTest
{
// ----------------------------------------------------------------------

void basic()
{
  uid_t uid = getuid();

  SmartMet::Spine::SmartMetCache cache(16, 11, "/tmp/" + std::to_string(int(uid)) + "/bscachetest");

  std::vector<std::size_t> keys = {1, 2, 3, 4, 5};

  std::vector<std::string> values = {"first", "second", "third", "fourth", "fifth"};

  std::vector<std::size_t> correct_order = {3, 4, 5, 1, 2};

  for (int i = 0; i < 5; ++i)
  {
    cache.insert(keys[i], std::make_shared<std::string>(values[i]));
  }

  std::this_thread::sleep_for(std::chrono::seconds(2));

  auto content = cache.getContent();

  if (content.size() != 5)
  {
    auto size = tostr(content.size());
    TEST_FAILED("Incorrect content size '" + size + "', should be 5");
  }

  for (unsigned int i = 0; i < content.size(); ++i)
  {
    auto key = content[i].first;
    if (key != correct_order[i])
    {
      auto keystr = tostr(key);
      auto correctstr = tostr(correct_order[i]);
      auto index = tostr(i);
      TEST_FAILED("Incorrect content at index '" + index + "', expected '" + correctstr +
                  "', got '" + keystr + "'");
    }
  }

  TEST_PASSED();
}

void find()
{
  uid_t uid = getuid();

  SmartMet::Spine::SmartMetCache cache(3, 2, "/tmp/" + std::to_string(int(uid)) + "/bscachetest2");

  std::vector<std::size_t> keys = {1, 2, 3, 4, 5, 6, 7};

  std::vector<std::string> values = {"1", "2", "3", "4", "5", "6", "7"};

  std::vector<std::size_t> correct_order = {6, 5, 4, 4, 7};

  for (int i = 0; i < 7; ++i)
  {
    cache.insert(keys[i], std::make_shared<std::string>(values[i]));
  }

  std::this_thread::sleep_for(std::chrono::seconds(1));

  std::vector<std::size_t> search = {7, 6, 5, 4};

  for (auto number : search)
  {
    auto res = cache.find(number);
    std::string s = tostr(number);
    if (*res != s)
    {
      TEST_FAILED("Incorrect result on key '" + s + "' should be '" + values[number - 1] +
                  "', got '" + *res + "'");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
  }

  auto content = cache.getContent();

  // The memory cache uses CLOCK eviction, which reports its entries in ring order,
  // not in recency order. Compare the cached keys regardless of their order.
  std::vector<std::size_t> found;
  for (const auto& item : content)
    found.push_back(item.first);
  std::sort(found.begin(), found.end());
  std::sort(correct_order.begin(), correct_order.end());

  if (found != correct_order)
  {
    std::string got;
    for (auto key : found)
      got += tostr(key) + " ";
    TEST_FAILED("Incorrect cache content, got " + got);
  }

  TEST_PASSED();
}

void promote()
{
  uid_t uid = getuid();

  SmartMet::Spine::SmartMetCache cache(
      10, 10, "/tmp/" + std::to_string(int(uid)) + "/bscachetest3");

  std::vector<std::size_t> keys1 = {1, 2, 3, 4, 5};

  std::vector<std::string> values1 = {"1", "2", "3", "4", "5"};

  std::vector<std::size_t> keys2 = {10, 20, 30, 40, 50};

  std::vector<std::string> values2 = {"10", "20", "30", "40", "50"};

  std::vector<std::size_t> correct_order = {4, 5, 10, 20, 30, 40, 50, 30, 1, 40, 2, 3};

  for (int i = 0; i < 5; ++i)
  {
    cache.insert(keys2[i], std::make_shared<std::string>(values2[i]));
  }

  for (int i = 0; i < 5; ++i)
  {
    cache.insert(keys1[i], std::make_shared<std::string>(values1[i]));
  }

  // Wait for disk flush
  std::this_thread::sleep_for(std::chrono::seconds(1));

  for (int i = 0; i < 4; ++i)
  {
    auto res = cache.find((unsigned)keys2[i]);
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  }

  auto content = cache.getContent();

  for (unsigned int i = 0; i < content.size(); ++i)
  {
    auto key = content[i].first;
    if (key != correct_order[i])
    {
      auto keystr = tostr(key);
      auto correctstr = tostr(correct_order[i]);
      auto index = tostr(i);
      TEST_FAILED("Incorrect content at index '" + index + "', expected '" + correctstr +
                  "', got '" + keystr + "'");
    }
  }

  TEST_PASSED();

  // auto ignored = cache.find(5);
  // ignored = cache.find(4);
  // ignored = cache.find(3);
  // ignored = cache.find(2);
  // ignored = cache.find(1);

  // std::this_thread::sleep_for(std::chrono::seconds(1));

  // auto content = cache.getContent();

  // for (unsigned int i = 0; i<content.size(); ++i)
  //   {
  // 	auto key = content[i].first;
  // 	if (key != correct_order[i])
  // 	  {
  // 		auto keystr = tostr(key);
  // 		auto correctstr = tostr(correct_order[i]);
  // 		auto index = tostr(i);
  // 		TEST_FAILED("Incorrect content at index '" + index + "', expected '" + correctstr +
  // "',
  // got '" + keystr + "'");
  // 	  }

  //   }

  // TEST_PASSED();
}

// Verify that creating/destroying SmartMetCache works when the task is cancelled
// while SmartMetCache destructor runs in the cancelled thread
void cache_in_async_task()
{
  uid_t uid = getuid();

  Fmi::AsyncTask task("test",
                      [&uid]()
                      {
                        SmartMet::Spine::SmartMetCache cache(
                            10, 10, "/tmp/" + std::to_string(int(uid)) + "/bscachetest4");
                        cache.shutdown();
                      });
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  task.cancel();
  task.wait();
  TEST_PASSED();
}

// A failing write must not end the thread which writes evicted entries to the file cache
void failing_write()
{
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / ("spine_failing_write_" + std::to_string(getpid()));
  fs::create_directories(dir);

  bool written = false;
  {
    SmartMet::Spine::SmartMetCache cache(8, 100000, dir);

    // Entries cannot be written when the cache directory is missing
    fs::remove_all(dir);
    for (std::size_t key = 1; key <= 4; key++)
      cache.insert(key, std::make_shared<std::string>("12345678"));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    // Works again
    fs::create_directories(dir);
    for (std::size_t key = 11; key <= 14; key++)
      cache.insert(key, std::make_shared<std::string>("12345678"));

    for (int i = 0; i < 50 && !written; i++)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      written = (fs::exists(dir) && !fs::is_empty(dir));
    }
    cache.shutdown();
  }
  fs::remove_all(dir);

  if (!written)
    TEST_FAILED("Nothing is written to the file cache after a failed write");
  TEST_PASSED();
}

// ----------------------------------------------------------------------

class tests : public tframe::tests
{
  virtual const char* error_message_prefix() const { return "\n\t"; }
  void test(void)
  {
    TEST(basic);
    TEST(find);
    TEST(promote);
    TEST(cache_in_async_task);
    TEST(failing_write);
  }
};

}  // namespace CacheTest

//! The main program
int main(void)
{
  using namespace std;
  cout << endl << "Cache tester" << endl << "============" << endl;
  CacheTest::tests t;
  return t.run();
}

// ======================================================================
