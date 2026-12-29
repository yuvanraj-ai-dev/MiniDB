#pragma once

#include "common/types.h"

#include <cstdint>
#include <fstream>
#include <string>

namespace minidb {

class DiskManager {
public:
    explicit DiskManager(const std::string& db_file);
    ~DiskManager();

    DiskManager(const DiskManager&) = delete;
    DiskManager& operator=(const DiskManager&) = delete;

    void ReadPage(PageId page_id, uint8_t* page_data);
    void WritePage(PageId page_id, const uint8_t* page_data);
    PageId AllocatePage();

    PageId GetNumPages() const { return num_pages_; }
    uint64_t GetNumReads() const { return num_reads_; }
    uint64_t GetNumWrites() const { return num_writes_; }
    const std::string& GetFilePath() const { return db_file_; }

    void ResetStats() {
        num_reads_ = 0;
        num_writes_ = 0;
    }

private:
    std::string db_file_;
    std::fstream io_;
    PageId num_pages_{0};
    uint64_t num_reads_{0};
    uint64_t num_writes_{0};
};

}  // namespace minidb
