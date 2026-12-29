#include "buffer/buffer_pool.h"
#include "buffer/lru_replacer.h"

#include <gtest/gtest.h>

#include <cstring>
#include <filesystem>
#include <string>

namespace {

TEST(LRUReplacerTest, EvictsLeastRecentlyUnpinned) {
    minidb::LRUReplacer lru(3);
    lru.Unpin(0);
    lru.Unpin(1);
    lru.Unpin(2);
    EXPECT_EQ(lru.Size(), 3u);

    // Pin frame 1 and unpin it again so it becomes most recently used.
    lru.Pin(1);
    EXPECT_EQ(lru.Size(), 2u);
    lru.Unpin(1);
    EXPECT_EQ(lru.Size(), 3u);

    minidb::FrameId v = -1;
    ASSERT_TRUE(lru.Victim(&v));
    EXPECT_EQ(v, 0);
    ASSERT_TRUE(lru.Victim(&v));
    EXPECT_EQ(v, 2);
    ASSERT_TRUE(lru.Victim(&v));
    EXPECT_EQ(v, 1);
    EXPECT_FALSE(lru.Victim(&v));
}

TEST(BufferPoolTest, EvictionDirtyFlushAndCacheHits) {
    auto path = std::filesystem::temp_directory_path() / "minidb_bpm_test.db";
    std::filesystem::remove(path);

    {
        minidb::DiskManager dm(path.string());
        minidb::BufferPoolManager bpm(2, &dm);

        minidb::PageId id0 = -1, id1 = -1, id2 = -1;
        minidb::Page* p0 = bpm.NewPage(&id0);
        ASSERT_NE(p0, nullptr);
        std::memcpy(p0->data, "page0", 6);
        ASSERT_TRUE(bpm.UnpinPage(id0, true));

        minidb::Page* p1 = bpm.NewPage(&id1);
        ASSERT_NE(p1, nullptr);
        std::memcpy(p1->data, "page1", 6);
        ASSERT_TRUE(bpm.UnpinPage(id1, true));

        // Cache hit on page 0 makes page 1 the LRU victim.
        p0 = bpm.FetchPage(id0);
        ASSERT_NE(p0, nullptr);
        EXPECT_STREQ(reinterpret_cast<const char*>(p0->data), "page0");
        ASSERT_TRUE(bpm.UnpinPage(id0, false));
        EXPECT_EQ(bpm.GetStats().hits, 1u);

        // Creating page 2 must evict page 1 and flush its dirty data to disk.
        minidb::Page* p2 = bpm.NewPage(&id2);
        ASSERT_NE(p2, nullptr);
        std::memcpy(p2->data, "page2", 6);
        ASSERT_TRUE(bpm.UnpinPage(id2, true));
        EXPECT_EQ(bpm.GetStats().evictions, 1u);

        // Fetch page 1 back from disk and verify dirty write survived eviction.
        p1 = bpm.FetchPage(id1);
        ASSERT_NE(p1, nullptr);
        EXPECT_STREQ(reinterpret_cast<const char*>(p1->data), "page1");
        ASSERT_TRUE(bpm.UnpinPage(id1, false));
    }

    std::filesystem::remove(path);
}

TEST(BufferPoolTest, ReturnsNullWhenAllFramesPinned) {
    auto path = std::filesystem::temp_directory_path() / "minidb_bpm_pin_test.db";
    std::filesystem::remove(path);

    {
        minidb::DiskManager dm(path.string());
        minidb::BufferPoolManager bpm(2, &dm);

        minidb::PageId id0 = -1, id1 = -1, id2 = -1;
        ASSERT_NE(bpm.NewPage(&id0), nullptr);
        ASSERT_NE(bpm.NewPage(&id1), nullptr);
        EXPECT_EQ(bpm.NewPage(&id2), nullptr);

        ASSERT_TRUE(bpm.UnpinPage(id0, false));
        ASSERT_TRUE(bpm.UnpinPage(id1, false));
    }

    std::filesystem::remove(path);
}

}  // namespace
