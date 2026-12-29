#include "buffer/buffer_pool.h"
#include "index/bplus_tree.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <numeric>
#include <random>
#include <vector>

namespace {

TEST(BPlusTreeTest, InsertSplitPointLookupAndRangeScan) {
    auto path = std::filesystem::temp_directory_path() / "minidb_bpt_test.db";
    std::filesystem::remove(path);

    constexpr int N = 250;
    minidb::PageId saved_root = minidb::INVALID_PAGE_ID;

    {
        minidb::DiskManager dm(path.string());
        minidb::BufferPoolManager bpm(32, &dm);
        // Small node fanout forces multi-level leaf and internal splits.
        minidb::BPlusTree tree(&bpm, minidb::INVALID_PAGE_ID, 4, 4);

        std::vector<int> keys(N);
        std::iota(keys.begin(), keys.end(), 1);
        std::mt19937 rng(42);
        std::shuffle(keys.begin(), keys.end(), rng);

        for (int k : keys) {
            minidb::RID rid{k, static_cast<minidb::SlotId>(k % 100)};
            ASSERT_TRUE(tree.Insert(k, rid));
        }
        // Duplicate insert must fail.
        EXPECT_FALSE(tree.Insert(42, minidb::RID{999, 0}));

        // Point lookups.
        for (int k = 1; k <= N; ++k) {
            minidb::RID out;
            ASSERT_TRUE(tree.Search(k, &out));
            EXPECT_EQ(out.page_id, k);
            EXPECT_EQ(out.slot_id, static_cast<minidb::SlotId>(k % 100));
        }
        minidb::RID missing;
        EXPECT_FALSE(tree.Search(0, &missing));
        EXPECT_FALSE(tree.Search(N + 1, &missing));

        // Range scans: inclusive, exclusive, open bounds.
        auto range = tree.RangeScan(50, true, 75, true);
        ASSERT_EQ(range.size(), 26u);
        EXPECT_EQ(range.front().first, 50);
        EXPECT_EQ(range.back().first, 75);

        auto excl = tree.RangeScan(50, false, 75, false);
        ASSERT_EQ(excl.size(), 24u);
        EXPECT_EQ(excl.front().first, 51);
        EXPECT_EQ(excl.back().first, 74);

        auto tail = tree.RangeScan(245, true, std::nullopt, false);
        ASSERT_EQ(tail.size(), 6u);
        EXPECT_EQ(tail.front().first, 245);
        EXPECT_EQ(tail.back().first, 250);

        saved_root = tree.GetRootPageId();
        bpm.FlushAllPages();
    }

    // Reopen from disk and confirm the persisted B+ tree works identically.
    {
        minidb::DiskManager dm(path.string());
        minidb::BufferPoolManager bpm(16, &dm);
        minidb::BPlusTree tree(&bpm, saved_root, 4, 4);

        minidb::RID out;
        ASSERT_TRUE(tree.Search(123, &out));
        EXPECT_EQ(out.page_id, 123);
        EXPECT_EQ(out.slot_id, 23);

        auto all = tree.RangeScan(std::nullopt, false, std::nullopt, false);
        EXPECT_EQ(all.size(), static_cast<std::size_t>(N));
    }

    std::filesystem::remove(path);
}

}  // namespace
