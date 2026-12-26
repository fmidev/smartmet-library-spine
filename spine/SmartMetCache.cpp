#include "SmartMetCache.h"
#include <macgyver/Exception.h>
#include <iostream>
#include <list>
#include <optional>
#include <vector>

namespace SmartMet
{
namespace Spine
{
SmartMetCache::SmartMetCache(std::size_t memoryCacheSize,
                             std::size_t fileCacheSize,
                             const fs::path& cacheDirectory)
    : itsMemoryCache(memoryCacheSize), itsShutdownRequested(false)
{
  try
  {
    if (fileCacheSize > 0)
    {
      itsFileCache.reset(new Fmi::Cache::FileCache(cacheDirectory, fileCacheSize));
      itsFileThread = std::make_unique<std::thread>(&SmartMetCache::operateFileCache, this);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

SmartMetCache::~SmartMetCache()
{
  try
  {
    {
      std::unique_lock<std::mutex> theLock(itsMutex);
      itsShutdownRequested = true;
      itsCondition.notify_one();
    }

    if (itsFileThread && itsFileThread->joinable())
      itsFileThread->join();
  }
  catch (...)
  {
    std::cout << Fmi::Exception::Trace(BCP, "Operation failed!") << std::endl;
  }
}

SmartMetCache::ValueType SmartMetCache::find(KeyType hash)
{
  try
  {
    // First search the in-memory cache
    auto memresult = itsMemoryCache.find(hash);

    if (memresult)
      return *memresult;

    // Next try the file cache

    if (!itsFileCache)
      return {};

    auto fileresult = itsFileCache->find(hash);

    if (!fileresult)
      return {};

    // Promote result to memcache and return
    auto entry = std::make_shared<std::string>(std::move(*fileresult));

    std::vector<std::pair<KeyType, ValueType>> evictedItems;
    itsMemoryCache.insert(hash, entry, evictedItems);

    if (!evictedItems.empty())
      queueFileWrites(evictedItems);

    return entry;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void SmartMetCache::insert(KeyType hash, const ValueType& data)
{
  try
  {
    // Insert into in-memory cache
    std::vector<std::pair<KeyType, ValueType>> evictedItems;

    itsMemoryCache.insert(hash, data, evictedItems);

    if (!evictedItems.empty() && itsFileCache)
      queueFileWrites(evictedItems);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::vector<std::pair<SmartMetCache::KeyType, SmartMetCache::ValueType>> SmartMetCache::getContent()
{
  try
  {
    std::vector<std::pair<KeyType, ValueType>> results;

    auto content = itsMemoryCache.getContent();

    for (const auto& item : content)
      results.emplace_back(item.itsKey, item.itsValue);

    if (itsFileCache)
      for (const auto& item : itsFileCache->getContent())
        results.emplace_back(item, nullptr);

    return results;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void SmartMetCache::operateFileCache()
{
  try
  {
    std::unique_lock<std::mutex> theLock(itsMutex);

    while (true)
    {
      // Wait for something to write. The shutdown flag must be tested with the mutex held:
      // it is set and notified with the mutex held, hence a test made before locking the
      // mutex could miss the notification and leave this thread waiting forever. The
      // predicate also covers spurious wakeups.
      itsCondition.wait(theLock,
                        [this]() { return itsShutdownRequested || !itsPendingWrites.empty(); });

      if (itsShutdownRequested)
        return;

      std::pair<KeyType, ValueType> back(
          itsPendingWrites.back());  // We need local copy here to increase locking granularity
      itsPendingWrites.pop_back();

      theLock.unlock();  // No longer operating on the stack.

      // This also performs filecache cleanup if needed. A failure must not end the thread,
      // since nothing would then empty the queue.
      try
      {
        itsFileCache->insert(back.first, *back.second);
      }
      catch (...)
      {
        Fmi::Exception exception(BCP, "Writing to the file cache failed!", nullptr);
        std::cerr << exception.getStackTrace();
      }

      theLock.lock();
    }
  }
  catch (...)
  {
    Fmi::Exception exception(BCP, "Operation failed!", nullptr);
    std::cerr << exception.getStackTrace();
  }
}

void SmartMetCache::queueFileWrites(const std::vector<std::pair<KeyType, ValueType>>& items)
{
  // never called if there is no file cache and thus no update thread
  try
  {
    std::unique_lock<std::mutex> theLock(itsMutex);
    for (const auto& entry_pair : items)
    {
      // Insert this entry into the pending writes queue
      itsPendingWrites.emplace_front(entry_pair.first, entry_pair.second);
    }

    // Notify disk flusher
    itsCondition.notify_one();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void SmartMetCache::shutdown()
{
  std::unique_lock<std::mutex> theLock(itsMutex);
  itsShutdownRequested = true;
  if (itsFileThread)
    itsCondition.notify_one();
}

}  // namespace Spine
}  // namespace SmartMet
