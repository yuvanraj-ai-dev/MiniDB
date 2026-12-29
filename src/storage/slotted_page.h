#pragma once

#include "common/types.h"

#include <cstdint>
#include <vector>

namespace minidb {

// Binary layout inside a 4 KB page:
//   [Header: 16 bytes]
//     page_id        (int32_t)
//     next_page_id   (int32_t)
//     slot_count     (uint16_t)
//     free_space_ptr (uint16_t) - offset to start of packed tuple region (grows downward)
//     reserved       (uint32_t)
//   [Slot array growing upward: slot_count * 4 bytes]
//     offset         (uint16_t) - 0 means deleted/empty slot
//     length         (uint16_t)
//   [Free space]
//   [Record payloads growing downward from PAGE_SIZE]
class SlottedPage {
public:
    struct Header {
        PageId page_id;
        PageId next_page_id;
        uint16_t slot_count;
        uint16_t free_space_ptr;
        uint32_t reserved;
    };

    struct Slot {
        uint16_t offset;
        uint16_t length;
    };

    static constexpr std::size_t HEADER_SIZE = sizeof(Header);
    static constexpr std::size_t SLOT_SIZE = sizeof(Slot);

    explicit SlottedPage(uint8_t* raw_data) : data_(raw_data) {}

    void Init(PageId page_id, PageId next_page_id = INVALID_PAGE_ID);

    PageId GetPageId() const;
    PageId GetNextPageId() const;
    void SetNextPageId(PageId next_page_id);
    uint16_t GetSlotCount() const;
    std::size_t GetFreeSpace() const;

    bool InsertRecord(const std::vector<uint8_t>& record, SlotId* out_slot_id);
    bool InsertRecord(const uint8_t* record, std::size_t length, SlotId* out_slot_id);
    bool ReadRecord(SlotId slot_id, std::vector<uint8_t>* out_record) const;
    bool DeleteRecord(SlotId slot_id);

private:
    Header* GetHeader();
    const Header* GetHeader() const;
    Slot* GetSlot(SlotId slot_id);
    const Slot* GetSlot(SlotId slot_id) const;

    uint8_t* data_;
};

}  // namespace minidb
