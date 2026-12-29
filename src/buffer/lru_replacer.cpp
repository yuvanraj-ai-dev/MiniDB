#include "buffer/lru_replacer.h"

namespace minidb {

LRUReplacer::LRUReplacer(std::size_t capacity) : capacity_(capacity) {}

bool LRUReplacer::Victim(FrameId* frame_id) {
    if (lru_list_.empty()) {
        return false;
    }
    FrameId victim = lru_list_.back();
    lru_list_.pop_back();
    lru_map_.erase(victim);
    if (frame_id != nullptr) {
        *frame_id = victim;
    }
    return true;
}

void LRUReplacer::Pin(FrameId frame_id) {
    auto it = lru_map_.find(frame_id);
    if (it == lru_map_.end()) {
        return;
    }
    lru_list_.erase(it->second);
    lru_map_.erase(it);
}

void LRUReplacer::Unpin(FrameId frame_id) {
    auto it = lru_map_.find(frame_id);
    if (it != lru_map_.end()) {
        return;
    }
    if (lru_map_.size() >= capacity_) {
        return;
    }
    lru_list_.push_front(frame_id);
    lru_map_.emplace(frame_id, lru_list_.begin());
}

}  // namespace minidb
