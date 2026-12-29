#pragma once

#include "common/types.h"

#include <cstddef>
#include <list>
#include <unordered_map>

namespace minidb {

// O(1) Least Recently Used replacer tracking unpinned buffer pool frames.
class LRUReplacer {
public:
    explicit LRUReplacer(std::size_t capacity);

    bool Victim(FrameId* frame_id);
    void Pin(FrameId frame_id);
    void Unpin(FrameId frame_id);
    std::size_t Size() const { return lru_map_.size(); }

private:
    std::size_t capacity_;
    // Most recently unpinned at front; least recently used (victim) at back.
    std::list<FrameId> lru_list_;
    std::unordered_map<FrameId, std::list<FrameId>::iterator> lru_map_;
};

}  // namespace minidb
