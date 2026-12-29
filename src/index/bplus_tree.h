#pragma once

#include "buffer/buffer_pool.h"
#include "common/types.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace minidb {

// Page-backed B+ Tree mapping int64_t keys -> RID values.
// All nodes live inside BufferPoolManager pages (4 KB).
// Leaf nodes are singly linked via next_page_id for fast range scans.
class BPlusTree {
public:
    struct NodeHeader {
        uint8_t is_leaf;
        uint8_t reserved[3];
        uint32_t size;
        uint32_t max_size;
        PageId next_page_id;  // Used by leaf nodes; INVALID_PAGE_ID for internal nodes.
    };

    struct LeafEntry {
        int64_t key;
        PageId page_id;
        SlotId slot_id;
        uint16_t padding;
    };

    struct InternalEntry {
        int64_t key;       // key[0] is unused sentinel; key[i] is min key of child[i]
        PageId child_id;
        uint32_t padding;
    };

    static constexpr std::size_t DEFAULT_LEAF_MAX_SIZE =
        (PAGE_SIZE - sizeof(NodeHeader)) / sizeof(LeafEntry);
    static constexpr std::size_t DEFAULT_INTERNAL_MAX_SIZE =
        (PAGE_SIZE - sizeof(NodeHeader)) / sizeof(InternalEntry);

    BPlusTree(BufferPoolManager* bpm,
              PageId root_page_id = INVALID_PAGE_ID,
              uint32_t leaf_max_size = static_cast<uint32_t>(DEFAULT_LEAF_MAX_SIZE),
              uint32_t internal_max_size = static_cast<uint32_t>(DEFAULT_INTERNAL_MAX_SIZE));

    bool IsEmpty() const { return root_page_id_ == INVALID_PAGE_ID; }
    PageId GetRootPageId() const { return root_page_id_; }

    bool Insert(int64_t key, const RID& rid);
    bool Search(int64_t key, RID* out_rid) const;

    std::vector<std::pair<int64_t, RID>> RangeScan(
        std::optional<int64_t> lower,
        bool lower_inclusive,
        std::optional<int64_t> upper,
        bool upper_inclusive) const;

private:
    static NodeHeader* GetHeader(uint8_t* data);
    static const NodeHeader* GetHeader(const uint8_t* data);
    static LeafEntry* GetLeafEntries(uint8_t* data);
    static const LeafEntry* GetLeafEntries(const uint8_t* data);
    static InternalEntry* GetInternalEntries(uint8_t* data);
    static const InternalEntry* GetInternalEntries(const uint8_t* data);

    void InitLeaf(uint8_t* data);
    void InitInternal(uint8_t* data);

    PageId FindLeafPage(int64_t key, std::vector<PageId>* path = nullptr) const;
    PageId FindLeftmostLeaf() const;

    void InsertIntoParent(const std::vector<PageId>& path,
                          std::size_t parent_index,
                          int64_t key,
                          PageId right_child_id);

    BufferPoolManager* bpm_;
    PageId root_page_id_;
    uint32_t leaf_max_size_;
    uint32_t internal_max_size_;
};

}  // namespace minidb
