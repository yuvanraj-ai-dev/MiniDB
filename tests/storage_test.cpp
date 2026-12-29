#include "storage/disk_manager.h"
#include "storage/slotted_page.h"

#include <gtest/gtest.h>

#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

std::filesystem::path TempDbPath(const std::string& name) {
    return std::filesystem::temp_directory_path() / ("minidb_storage_" + name + ".db");
}

TEST(DiskManagerTest, AllocateWriteReadPersist) {
    auto path = TempDbPath("rw");
    std::filesystem::remove(path);

    {
        minidb::DiskManager dm(path.string());
        EXPECT_EQ(dm.GetNumPages(), 0);
        minidb::PageId p0 = dm.AllocatePage();
        minidb::PageId p1 = dm.AllocatePage();
        EXPECT_EQ(p0, 0);
        EXPECT_EQ(p1, 1);

        uint8_t buf[minidb::PAGE_SIZE]{};
        const char* msg = "Hello MiniDB disk page!";
        std::memcpy(buf, msg, std::strlen(msg) + 1);
        dm.WritePage(p1, buf);
        EXPECT_EQ(dm.GetNumPages(), 2);
    }

    {
        minidb::DiskManager dm(path.string());
        EXPECT_EQ(dm.GetNumPages(), 2);
        uint8_t buf[minidb::PAGE_SIZE]{};
        dm.ReadPage(1, buf);
        EXPECT_STREQ(reinterpret_cast<const char*>(buf), "Hello MiniDB disk page!");
    }

    std::filesystem::remove(path);
}

TEST(SlottedPageTest, InsertReadDeleteAndFill) {
    uint8_t raw[minidb::PAGE_SIZE]{};
    minidb::SlottedPage page(raw);
    page.Init(7, 8);

    EXPECT_EQ(page.GetPageId(), 7);
    EXPECT_EQ(page.GetNextPageId(), 8);
    EXPECT_EQ(page.GetSlotCount(), 0);

    std::vector<uint8_t> r1 = {1, 2, 3, 4};
    std::vector<uint8_t> r2(100, 0xAB);
    minidb::SlotId s1 = 0;
    minidb::SlotId s2 = 0;

    ASSERT_TRUE(page.InsertRecord(r1, &s1));
    ASSERT_TRUE(page.InsertRecord(r2, &s2));
    EXPECT_EQ(s1, 0);
    EXPECT_EQ(s2, 1);
    EXPECT_EQ(page.GetSlotCount(), 2);

    std::vector<uint8_t> out;
    ASSERT_TRUE(page.ReadRecord(s1, &out));
    EXPECT_EQ(out, r1);
    ASSERT_TRUE(page.ReadRecord(s2, &out));
    EXPECT_EQ(out, r2);

    ASSERT_TRUE(page.DeleteRecord(s1));
    EXPECT_FALSE(page.ReadRecord(s1, &out));
    EXPECT_FALSE(page.DeleteRecord(s1));

    // Fill the rest until full.
    std::vector<uint8_t> chunk(512, 0x42);
    int inserted = 0;
    while (page.InsertRecord(chunk, nullptr)) {
        ++inserted;
    }
    EXPECT_GT(inserted, 0);
    EXPECT_LT(page.GetFreeSpace(), chunk.size() + minidb::SlottedPage::SLOT_SIZE);
}

}  // namespace
