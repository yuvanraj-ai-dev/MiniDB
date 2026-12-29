#include "index/bplus_tree.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace minidb {

BPlusTree::NodeHeader* BPlusTree::GetHeader(uint8_t* data) {
    return reinterpret_cast<NodeHeader*>(data);
}

const BPlusTree::NodeHeader* BPlusTree::GetHeader(const uint8_t* data) {
    return reinterpret_cast<const NodeHeader*>(data);
}

BPlusTree::LeafEntry* BPlusTree::GetLeafEntries(uint8_t* data) {
    return reinterpret_cast<LeafEntry*>(data + sizeof(NodeHeader));
}

const BPlusTree::LeafEntry* BPlusTree::GetLeafEntries(const uint8_t* data) {
    return reinterpret_cast<const LeafEntry*>(data + sizeof(NodeHeader));
}

BPlusTree::InternalEntry* BPlusTree::GetInternalEntries(uint8_t* data) {
    return reinterpret_cast<InternalEntry*>(data + sizeof(NodeHeader));
}

const BPlusTree::InternalEntry* BPlusTree::GetInternalEntries(const uint8_t* data) {
    return reinterpret_cast<const InternalEntry*>(data + sizeof(NodeHeader));
}

BPlusTree::BPlusTree(BufferPoolManager* bpm,
                     PageId root_page_id,
                     uint32_t leaf_max_size,
                     uint32_t internal_max_size)
    : bpm_(bpm),
      root_page_id_(root_page_id),
      leaf_max_size_(leaf_max_size),
      internal_max_size_(internal_max_size) {
    if (leaf_max_size_ < 3 || internal_max_size_ < 3) {
        throw std::invalid_argument("BPlusTree max sizes must be at least 3");
    }
    if (leaf_max_size_ > DEFAULT_LEAF_MAX_SIZE) {
        leaf_max_size_ = static_cast<uint32_t>(DEFAULT_LEAF_MAX_SIZE);
    }
    if (internal_max_size_ > DEFAULT_INTERNAL_MAX_SIZE) {
        internal_max_size_ = static_cast<uint32_t>(DEFAULT_INTERNAL_MAX_SIZE);
    }
}

void BPlusTree::InitLeaf(uint8_t* data) {
    std::memset(data, 0, PAGE_SIZE);
    NodeHeader* header = GetHeader(data);
    header->is_leaf = 1;
    header->size = 0;
    header->max_size = leaf_max_size_;
    header->next_page_id = INVALID_PAGE_ID;
}

void BPlusTree::InitInternal(uint8_t* data) {
    std::memset(data, 0, PAGE_SIZE);
    NodeHeader* header = GetHeader(data);
    header->is_leaf = 0;
    header->size = 0;
    header->max_size = internal_max_size_;
    header->next_page_id = INVALID_PAGE_ID;
}

PageId BPlusTree::FindLeafPage(int64_t key, std::vector<PageId>* path) const {
    if (root_page_id_ == INVALID_PAGE_ID) {
        return INVALID_PAGE_ID;
    }

    PageId curr_id = root_page_id_;
    while (true) {
        if (path != nullptr) {
            path->push_back(curr_id);
        }
        Page* page = bpm_->FetchPage(curr_id);
        if (page == nullptr) {
            throw std::runtime_error("BPlusTree: failed to fetch page " + std::to_string(curr_id));
        }
        const NodeHeader* header = GetHeader(page->data);
        if (header->is_leaf) {
            bpm_->UnpinPage(curr_id, false);
            return curr_id;
        }

        const InternalEntry* entries = GetInternalEntries(page->data);
        uint32_t size = header->size;
        // Binary search the last entry i in [1, size-1] with entries[i].key <= key.
        uint32_t lo = 1;
        uint32_t hi = size;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            if (entries[mid].key <= key) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        PageId next_id = entries[lo - 1].child_id;
        bpm_->UnpinPage(curr_id, false);
        curr_id = next_id;
    }
}

PageId BPlusTree::FindLeftmostLeaf() const {
    if (root_page_id_ == INVALID_PAGE_ID) {
        return INVALID_PAGE_ID;
    }
    PageId curr_id = root_page_id_;
    while (true) {
        Page* page = bpm_->FetchPage(curr_id);
        if (page == nullptr) {
            throw std::runtime_error("BPlusTree: failed to fetch page " + std::to_string(curr_id));
        }
        const NodeHeader* header = GetHeader(page->data);
        if (header->is_leaf) {
            bpm_->UnpinPage(curr_id, false);
            return curr_id;
        }
        PageId next_id = GetInternalEntries(page->data)[0].child_id;
        bpm_->UnpinPage(curr_id, false);
        curr_id = next_id;
    }
}

bool BPlusTree::Search(int64_t key, RID* out_rid) const {
    PageId leaf_id = FindLeafPage(key, nullptr);
    if (leaf_id == INVALID_PAGE_ID) {
        return false;
    }
    Page* page = bpm_->FetchPage(leaf_id);
    if (page == nullptr) {
        return false;
    }
    const NodeHeader* header = GetHeader(page->data);
    const LeafEntry* entries = GetLeafEntries(page->data);

    uint32_t lo = 0;
    uint32_t hi = header->size;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (entries[mid].key < key) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }

    bool found = (lo < header->size && entries[lo].key == key);
    if (found && out_rid != nullptr) {
        *out_rid = RID{entries[lo].page_id, entries[lo].slot_id};
    }
    bpm_->UnpinPage(leaf_id, false);
    return found;
}

bool BPlusTree::Insert(int64_t key, const RID& rid) {
    if (root_page_id_ == INVALID_PAGE_ID) {
        PageId new_root_id = INVALID_PAGE_ID;
        Page* root = bpm_->NewPage(&new_root_id);
        if (root == nullptr) {
            throw std::runtime_error("BPlusTree: buffer pool full while creating root");
        }
        InitLeaf(root->data);
        NodeHeader* header = GetHeader(root->data);
        LeafEntry* entries = GetLeafEntries(root->data);
        entries[0] = LeafEntry{key, rid.page_id, rid.slot_id, 0};
        header->size = 1;
        root_page_id_ = new_root_id;
        bpm_->UnpinPage(new_root_id, true);
        return true;
    }

    std::vector<PageId> path;
    PageId leaf_id = FindLeafPage(key, &path);
    Page* leaf_page = bpm_->FetchPage(leaf_id);
    if (leaf_page == nullptr) {
        throw std::runtime_error("BPlusTree: failed to fetch leaf page");
    }

    NodeHeader* header = GetHeader(leaf_page->data);
    LeafEntry* entries = GetLeafEntries(leaf_page->data);

    uint32_t pos = 0;
    while (pos < header->size && entries[pos].key < key) {
        ++pos;
    }
    if (pos < header->size && entries[pos].key == key) {
        bpm_->UnpinPage(leaf_id, false);
        return false;  // Duplicate key.
    }

    // Fast path: room available in this leaf.
    if (header->size < header->max_size) {
        for (uint32_t i = header->size; i > pos; --i) {
            entries[i] = entries[i - 1];
        }
        entries[pos] = LeafEntry{key, rid.page_id, rid.slot_id, 0};
        ++header->size;
        bpm_->UnpinPage(leaf_id, true);
        return true;
    }

    // Split path: build sorted combined array, split cleanly in half.
    std::vector<LeafEntry> combined(header->size + 1);
    for (uint32_t i = 0; i < pos; ++i) {
        combined[i] = entries[i];
    }
    combined[pos] = LeafEntry{key, rid.page_id, rid.slot_id, 0};
    for (uint32_t i = pos; i < header->size; ++i) {
        combined[i + 1] = entries[i];
    }

    uint32_t total = static_cast<uint32_t>(combined.size());
    uint32_t left_count = total / 2;
    uint32_t right_count = total - left_count;

    PageId new_leaf_id = INVALID_PAGE_ID;
    Page* new_leaf_page = bpm_->NewPage(&new_leaf_id);
    if (new_leaf_page == nullptr) {
        bpm_->UnpinPage(leaf_id, false);
        throw std::runtime_error("BPlusTree: buffer pool full while splitting leaf");
    }
    InitLeaf(new_leaf_page->data);
    NodeHeader* new_header = GetHeader(new_leaf_page->data);
    LeafEntry* new_entries = GetLeafEntries(new_leaf_page->data);

    for (uint32_t i = 0; i < left_count; ++i) {
        entries[i] = combined[i];
    }
    header->size = left_count;

    for (uint32_t i = 0; i < right_count; ++i) {
        new_entries[i] = combined[left_count + i];
    }
    new_header->size = right_count;
    new_header->next_page_id = header->next_page_id;
    header->next_page_id = new_leaf_id;

    int64_t split_key = new_entries[0].key;
    bpm_->UnpinPage(leaf_id, true);
    bpm_->UnpinPage(new_leaf_id, true);

    if (path.size() == 1) {
        // Create a new internal root.
        PageId new_root_id = INVALID_PAGE_ID;
        Page* new_root = bpm_->NewPage(&new_root_id);
        if (new_root == nullptr) {
            throw std::runtime_error("BPlusTree: buffer pool full while growing root");
        }
        InitInternal(new_root->data);
        NodeHeader* root_header = GetHeader(new_root->data);
        InternalEntry* root_entries = GetInternalEntries(new_root->data);
        root_entries[0] = InternalEntry{0, leaf_id, 0};
        root_entries[1] = InternalEntry{split_key, new_leaf_id, 0};
        root_header->size = 2;
        root_page_id_ = new_root_id;
        bpm_->UnpinPage(new_root_id, true);
    } else {
        InsertIntoParent(path, path.size() - 2, split_key, new_leaf_id);
    }
    return true;
}

void BPlusTree::InsertIntoParent(const std::vector<PageId>& path,
                                 std::size_t parent_index,
                                 int64_t key,
                                 PageId right_child_id) {
    PageId parent_id = path[parent_index];
    Page* parent_page = bpm_->FetchPage(parent_id);
    if (parent_page == nullptr) {
        throw std::runtime_error("BPlusTree: failed to fetch internal page");
    }
    NodeHeader* header = GetHeader(parent_page->data);
    InternalEntry* entries = GetInternalEntries(parent_page->data);

    // Find insertion position among keys [1, size-1].
    uint32_t pos = 1;
    while (pos < header->size && entries[pos].key < key) {
        ++pos;
    }

    // Fast path: room available in internal node.
    if (header->size < header->max_size) {
        for (uint32_t i = header->size; i > pos; --i) {
            entries[i] = entries[i - 1];
        }
        entries[pos] = InternalEntry{key, right_child_id, 0};
        ++header->size;
        bpm_->UnpinPage(parent_id, true);
        return;
    }

    // Split internal node.
    std::vector<InternalEntry> combined(header->size + 1);
    for (uint32_t i = 0; i < pos; ++i) {
        combined[i] = entries[i];
    }
    combined[pos] = InternalEntry{key, right_child_id, 0};
    for (uint32_t i = pos; i < header->size; ++i) {
        combined[i + 1] = entries[i];
    }

    uint32_t total = static_cast<uint32_t>(combined.size());
    uint32_t left_count = total / 2;
    uint32_t right_count = total - left_count;
    int64_t push_up_key = combined[left_count].key;

    PageId new_internal_id = INVALID_PAGE_ID;
    Page* new_internal_page = bpm_->NewPage(&new_internal_id);
    if (new_internal_page == nullptr) {
        bpm_->UnpinPage(parent_id, false);
        throw std::runtime_error("BPlusTree: buffer pool full while splitting internal node");
    }
    InitInternal(new_internal_page->data);
    NodeHeader* new_header = GetHeader(new_internal_page->data);
    InternalEntry* new_entries = GetInternalEntries(new_internal_page->data);

    for (uint32_t i = 0; i < left_count; ++i) {
        entries[i] = combined[i];
    }
    header->size = left_count;

    // Right internal node starts with child_id of combined[left_count]; its key[0] is sentinel.
    new_entries[0] = InternalEntry{0, combined[left_count].child_id, 0};
    for (uint32_t i = 1; i < right_count; ++i) {
        new_entries[i] = combined[left_count + i];
    }
    new_header->size = right_count;

    bpm_->UnpinPage(parent_id, true);
    bpm_->UnpinPage(new_internal_id, true);

    if (parent_index == 0) {
        PageId new_root_id = INVALID_PAGE_ID;
        Page* new_root = bpm_->NewPage(&new_root_id);
        if (new_root == nullptr) {
            throw std::runtime_error("BPlusTree: buffer pool full while creating new root");
        }
        InitInternal(new_root->data);
        NodeHeader* root_header = GetHeader(new_root->data);
        InternalEntry* root_entries = GetInternalEntries(new_root->data);
        root_entries[0] = InternalEntry{0, parent_id, 0};
        root_entries[1] = InternalEntry{push_up_key, new_internal_id, 0};
        root_header->size = 2;
        root_page_id_ = new_root_id;
        bpm_->UnpinPage(new_root_id, true);
    } else {
        InsertIntoParent(path, parent_index - 1, push_up_key, new_internal_id);
    }
}

std::vector<std::pair<int64_t, RID>> BPlusTree::RangeScan(
    std::optional<int64_t> lower,
    bool lower_inclusive,
    std::optional<int64_t> upper,
    bool upper_inclusive) const {
    std::vector<std::pair<int64_t, RID>> results;
    if (root_page_id_ == INVALID_PAGE_ID) {
        return results;
    }

    PageId curr_leaf_id = lower.has_value() ? FindLeafPage(*lower, nullptr) : FindLeftmostLeaf();
    while (curr_leaf_id != INVALID_PAGE_ID) {
        Page* page = bpm_->FetchPage(curr_leaf_id);
        if (page == nullptr) {
            throw std::runtime_error("BPlusTree: failed to fetch leaf during range scan");
        }
        const NodeHeader* header = GetHeader(page->data);
        const LeafEntry* entries = GetLeafEntries(page->data);

        bool done = false;
        for (uint32_t i = 0; i < header->size; ++i) {
            int64_t k = entries[i].key;
            if (lower.has_value()) {
                if (lower_inclusive ? (k < *lower) : (k <= *lower)) {
                    continue;
                }
            }
            if (upper.has_value()) {
                if (upper_inclusive ? (k > *upper) : (k >= *upper)) {
                    done = true;
                    break;
                }
            }
            results.emplace_back(k, RID{entries[i].page_id, entries[i].slot_id});
        }

        PageId next_id = header->next_page_id;
        bpm_->UnpinPage(curr_leaf_id, false);
        if (done) {
            break;
        }
        curr_leaf_id = next_id;
    }
    return results;
}

}  // namespace minidb
