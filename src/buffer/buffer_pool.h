#pragma once

#include "buffer/lru_replacer.h"
#include "common/types.h"
#include "storage/disk_manager.h"

#include <cstddef>
#include <list>
#include <unordered_map>
#include <vector>

namespace minidb {

struct BufferPoolStats {
    uint64_t hits{0};
    uint64_t misses{0};
    uint64_t evictions{0};
    uint64_t disk_reads{0};
    uint64_t disk_writes{0};

    double HitRate() const {
        uint64_t total = hits + misses;
        return total == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(total);
    }
};

class BufferPoolManager {
public:
    BufferPoolManager(std::size_t pool_size, DiskManager* disk_manager);
    ~BufferPoolManager();

    BufferPoolManager(const BufferPoolManager&) = delete;
    BufferPoolManager& operator=(const BufferPoolManager&) = delete;

    Page* FetchPage(PageId page_id);
    Page* NewPage(PageId* page_id);
    bool UnpinPage(PageId page_id, bool is_dirty);
    bool FlushPage(PageId page_id);
    void FlushAllPages();

    std::size_t GetPoolSize() const { return pool_size_; }
    BufferPoolStats GetStats() const;
    void ResetStats();

private:
    bool FindReplacementFrame(FrameId* frame_id);

    std::size_t pool_size_;
    DiskManager* disk_manager_;
    std::vector<Page> pages_;
    std::unordered_map<PageId, FrameId> page_table_;
    std::list<FrameId> free_list_;
    LRUReplacer replacer_;

    uint64_t hits_{0};
    uint64_t misses_{0};
    uint64_t evictions_{0};
};

}  // namespace minidb
