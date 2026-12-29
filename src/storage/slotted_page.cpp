#include "storage/slotted_page.h"

#include <cstring>

namespace minidb {

SlottedPage::Header* SlottedPage::GetHeader() {
    return reinterpret_cast<Header*>(data_);
}

const SlottedPage::Header* SlottedPage::GetHeader() const {
    return reinterpret_cast<const Header*>(data_);
}

SlottedPage::Slot* SlottedPage::GetSlot(SlotId slot_id) {
    return reinterpret_cast<Slot*>(data_ + HEADER_SIZE + static_cast<std::size_t>(slot_id) * SLOT_SIZE);
}

const SlottedPage::Slot* SlottedPage::GetSlot(SlotId slot_id) const {
    return reinterpret_cast<const Slot*>(data_ + HEADER_SIZE + static_cast<std::size_t>(slot_id) * SLOT_SIZE);
}

void SlottedPage::Init(PageId page_id, PageId next_page_id) {
    std::memset(data_, 0, PAGE_SIZE);
    Header* header = GetHeader();
    header->page_id = page_id;
    header->next_page_id = next_page_id;
    header->slot_count = 0;
    header->free_space_ptr = static_cast<uint16_t>(PAGE_SIZE);
    header->reserved = 0;
}

PageId SlottedPage::GetPageId() const {
    return GetHeader()->page_id;
}

PageId SlottedPage::GetNextPageId() const {
    return GetHeader()->next_page_id;
}

void SlottedPage::SetNextPageId(PageId next_page_id) {
    GetHeader()->next_page_id = next_page_id;
}

uint16_t SlottedPage::GetSlotCount() const {
    return GetHeader()->slot_count;
}

std::size_t SlottedPage::GetFreeSpace() const {
    const Header* header = GetHeader();
    std::size_t used_end = HEADER_SIZE + static_cast<std::size_t>(header->slot_count) * SLOT_SIZE;
    if (header->free_space_ptr <= used_end) {
        return 0;
    }
    return static_cast<std::size_t>(header->free_space_ptr) - used_end;
}

bool SlottedPage::InsertRecord(const std::vector<uint8_t>& record, SlotId* out_slot_id) {
    return InsertRecord(record.data(), record.size(), out_slot_id);
}

bool SlottedPage::InsertRecord(const uint8_t* record, std::size_t length, SlotId* out_slot_id) {
    if (length == 0 || length > PAGE_SIZE - HEADER_SIZE - SLOT_SIZE) {
        return false;
    }
    Header* header = GetHeader();
    std::size_t required = length + SLOT_SIZE;
    if (GetFreeSpace() < required) {
        return false;
    }

    uint16_t new_offset = static_cast<uint16_t>(header->free_space_ptr - length);
    std::memcpy(data_ + new_offset, record, length);
    header->free_space_ptr = new_offset;

    SlotId slot_id = header->slot_count;
    Slot* slot = GetSlot(slot_id);
    slot->offset = new_offset;
    slot->length = static_cast<uint16_t>(length);
    header->slot_count = static_cast<uint16_t>(slot_id + 1);

    if (out_slot_id != nullptr) {
        *out_slot_id = slot_id;
    }
    return true;
}

bool SlottedPage::ReadRecord(SlotId slot_id, std::vector<uint8_t>* out_record) const {
    const Header* header = GetHeader();
    if (slot_id >= header->slot_count) {
        return false;
    }
    const Slot* slot = GetSlot(slot_id);
    if (slot->offset == 0 || slot->length == 0) {
        return false;
    }
    if (static_cast<std::size_t>(slot->offset) + slot->length > PAGE_SIZE) {
        return false;
    }
    if (out_record != nullptr) {
        out_record->assign(data_ + slot->offset, data_ + slot->offset + slot->length);
    }
    return true;
}

bool SlottedPage::DeleteRecord(SlotId slot_id) {
    Header* header = GetHeader();
    if (slot_id >= header->slot_count) {
        return false;
    }
    Slot* slot = GetSlot(slot_id);
    if (slot->offset == 0 && slot->length == 0) {
        return false;
    }
    slot->offset = 0;
    slot->length = 0;
    return true;
}

}  // namespace minidb
