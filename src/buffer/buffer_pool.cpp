#include "buffer/buffer_pool.h"

namespace minidb {

BufferPoolManager::BufferPoolManager(std::size_t pool_size, DiskManager* disk_manager)
    : pool_size_(pool_size), disk_manager_(disk_manager), pages_(pool_size), replacer_(pool_size) {
    for (std::size_t i = 0; i < pool_size_; ++i) {
        free_list_.push_back(static_cast<FrameId>(i));
    }
}

BufferPoolManager::~BufferPoolManager() {
    FlushAllPages();
}

bool BufferPoolManager::FindReplacementFrame(FrameId* frame_id) {
    if (!free_list_.empty()) {
        *frame_id = free_list_.front();
        free_list_.pop_front();
        return true;
    }
    if (!replacer_.Victim(frame_id)) {
        return false;
    }
    Page& victim = pages_[*frame_id];
    if (victim.is_dirty) {
        disk_manager_->WritePage(victim.page_id, victim.data);
        victim.is_dirty = false;
    }
    page_table_.erase(victim.page_id);
    victim.page_id = INVALID_PAGE_ID;
    victim.ResetMemory();
    ++evictions_;
    return true;
}

Page* BufferPoolManager::FetchPage(PageId page_id) {
    if (page_id == INVALID_PAGE_ID) {
        return nullptr;
    }

    auto it = page_table_.find(page_id);
    if (it != page_table_.end()) {
        FrameId frame_id = it->second;
        Page& page = pages_[frame_id];
        ++page.pin_count;
        replacer_.Pin(frame_id);
        ++hits_;
        return &page;
    }

    FrameId frame_id = -1;
    if (!FindReplacementFrame(&frame_id)) {
        return nullptr;
    }

    Page& page = pages_[frame_id];
    disk_manager_->ReadPage(page_id, page.data);
    page.page_id = page_id;
    page.pin_count = 1;
    page.is_dirty = false;
    page_table_[page_id] = frame_id;
    replacer_.Pin(frame_id);
    ++misses_;
    return &page;
}

Page* BufferPoolManager::NewPage(PageId* page_id) {
    FrameId frame_id = -1;
    if (!FindReplacementFrame(&frame_id)) {
        return nullptr;
    }

    PageId new_id = disk_manager_->AllocatePage();
    Page& page = pages_[frame_id];
    page.ResetMemory();
    page.page_id = new_id;
    page.pin_count = 1;
    page.is_dirty = true;
    page_table_[new_id] = frame_id;
    replacer_.Pin(frame_id);

    if (page_id != nullptr) {
        *page_id = new_id;
    }
    return &page;
}

bool BufferPoolManager::UnpinPage(PageId page_id, bool is_dirty) {
    auto it = page_table_.find(page_id);
    if (it == page_table_.end()) {
        return false;
    }
    FrameId frame_id = it->second;
    Page& page = pages_[frame_id];
    if (page.pin_count <= 0) {
        return false;
    }
    if (is_dirty) {
        page.is_dirty = true;
    }
    --page.pin_count;
    if (page.pin_count == 0) {
        replacer_.Unpin(frame_id);
    }
    return true;
}

bool BufferPoolManager::FlushPage(PageId page_id) {
    auto it = page_table_.find(page_id);
    if (it == page_table_.end()) {
        return false;
    }
    Page& page = pages_[it->second];
    if (page.page_id != INVALID_PAGE_ID) {
        disk_manager_->WritePage(page.page_id, page.data);
        page.is_dirty = false;
    }
    return true;
}

void BufferPoolManager::FlushAllPages() {
    for (auto& entry : page_table_) {
        Page& page = pages_[entry.second];
        if (page.is_dirty && page.page_id != INVALID_PAGE_ID) {
            disk_manager_->WritePage(page.page_id, page.data);
            page.is_dirty = false;
        }
    }
}

BufferPoolStats BufferPoolManager::GetStats() const {
    BufferPoolStats stats;
    stats.hits = hits_;
    stats.misses = misses_;
    stats.evictions = evictions_;
    stats.disk_reads = disk_manager_->GetNumReads();
    stats.disk_writes = disk_manager_->GetNumWrites();
    return stats;
}

void BufferPoolManager::ResetStats() {
    hits_ = 0;
    misses_ = 0;
    evictions_ = 0;
    disk_manager_->ResetStats();
}

}  // namespace minidb
