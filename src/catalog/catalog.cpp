#include "catalog/catalog.h"
#include "storage/slotted_page.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <stdexcept>

namespace minidb {

namespace {
inline constexpr uint32_t CATALOG_MAGIC = 0x4D494E49;  // "MINI"
inline constexpr uint32_t CATALOG_VERSION = 1;

void WriteVal(uint8_t* buf, std::size_t& offset, const void* src, std::size_t len) {
    if (offset + len > PAGE_SIZE) {
        throw std::runtime_error("Catalog page capacity exceeded");
    }
    std::memcpy(buf + offset, src, len);
    offset += len;
}

void ReadVal(const uint8_t* buf, std::size_t& offset, void* dst, std::size_t len) {
    if (offset + len > PAGE_SIZE) {
        throw std::runtime_error("Corrupted catalog page");
    }
    std::memcpy(dst, buf + offset, len);
    offset += len;
}

void WriteString(uint8_t* buf, std::size_t& offset, const std::string& s) {
    uint16_t len = static_cast<uint16_t>(s.size());
    WriteVal(buf, offset, &len, sizeof(len));
    if (len > 0) {
        WriteVal(buf, offset, s.data(), len);
    }
}

std::string ReadString(const uint8_t* buf, std::size_t& offset) {
    uint16_t len = 0;
    ReadVal(buf, offset, &len, sizeof(len));
    std::string s(len, '\0');
    if (len > 0) {
        ReadVal(buf, offset, s.data(), len);
    }
    return s;
}
}  // namespace

std::string Catalog::Normalize(const std::string& name) {
    std::string out = name;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

Catalog::Catalog(BufferPoolManager* bpm, DiskManager* disk_manager)
    : bpm_(bpm), disk_manager_(disk_manager) {
    if (disk_manager_->GetNumPages() == 0) {
        PageId id = INVALID_PAGE_ID;
        Page* page = bpm_->NewPage(&id);
        if (page == nullptr || id != CATALOG_PAGE_ID) {
            throw std::runtime_error("Failed to initialize catalog page 0");
        }
        bpm_->UnpinPage(CATALOG_PAGE_ID, true);
        Save();
    } else {
        Load();
    }
}

void Catalog::Save() {
    Page* page = bpm_->FetchPage(CATALOG_PAGE_ID);
    if (page == nullptr) {
        throw std::runtime_error("Catalog::Save failed to fetch page 0");
    }
    std::memset(page->data, 0, PAGE_SIZE);
    std::size_t offset = 0;

    uint32_t magic = CATALOG_MAGIC;
    uint32_t version = CATALOG_VERSION;
    uint32_t count = static_cast<uint32_t>(tables_.size());
    WriteVal(page->data, offset, &magic, sizeof(magic));
    WriteVal(page->data, offset, &version, sizeof(version));
    WriteVal(page->data, offset, &count, sizeof(count));

    for (const auto& entry : tables_) {
        const TableInfo& table = *entry.second;
        WriteString(page->data, offset, table.name);
        WriteVal(page->data, offset, &table.first_page_id, sizeof(PageId));
        WriteVal(page->data, offset, &table.last_page_id, sizeof(PageId));
        PageId root_id = table.index ? table.index->GetRootPageId() : INVALID_PAGE_ID;
        WriteVal(page->data, offset, &root_id, sizeof(PageId));

        const auto& cols = table.schema.GetColumns();
        uint16_t col_count = static_cast<uint16_t>(cols.size());
        WriteVal(page->data, offset, &col_count, sizeof(col_count));
        for (const auto& col : cols) {
            WriteString(page->data, offset, col.name);
            uint8_t type = static_cast<uint8_t>(col.type);
            uint8_t is_pk = col.is_primary_key ? 1 : 0;
            WriteVal(page->data, offset, &type, sizeof(type));
            WriteVal(page->data, offset, &is_pk, sizeof(is_pk));
        }
    }

    bpm_->UnpinPage(CATALOG_PAGE_ID, true);
    bpm_->FlushPage(CATALOG_PAGE_ID);
}

void Catalog::Load() {
    Page* page = bpm_->FetchPage(CATALOG_PAGE_ID);
    if (page == nullptr) {
        throw std::runtime_error("Catalog::Load failed to fetch page 0");
    }

    std::size_t offset = 0;
    uint32_t magic = 0;
    uint32_t version = 0;
    uint32_t count = 0;
    ReadVal(page->data, offset, &magic, sizeof(magic));
    if (magic != CATALOG_MAGIC) {
        bpm_->UnpinPage(CATALOG_PAGE_ID, false);
        throw std::runtime_error("Invalid MiniDB file format (bad catalog magic)");
    }
    ReadVal(page->data, offset, &version, sizeof(version));
    ReadVal(page->data, offset, &count, sizeof(count));

    for (uint32_t t = 0; t < count; ++t) {
        auto info = std::make_unique<TableInfo>();
        info->name = ReadString(page->data, offset);
        ReadVal(page->data, offset, &info->first_page_id, sizeof(PageId));
        ReadVal(page->data, offset, &info->last_page_id, sizeof(PageId));
        ReadVal(page->data, offset, &info->index_root_page_id, sizeof(PageId));

        uint16_t col_count = 0;
        ReadVal(page->data, offset, &col_count, sizeof(col_count));
        std::vector<ColumnDef> cols;
        cols.reserve(col_count);
        for (uint16_t c = 0; c < col_count; ++c) {
            ColumnDef col;
            col.name = ReadString(page->data, offset);
            uint8_t type = 0;
            uint8_t is_pk = 0;
            ReadVal(page->data, offset, &type, sizeof(type));
            ReadVal(page->data, offset, &is_pk, sizeof(is_pk));
            col.type = static_cast<ColumnType>(type);
            col.is_primary_key = (is_pk != 0);
            cols.push_back(std::move(col));
        }
        info->schema = Schema(std::move(cols));
        if (info->schema.GetPrimaryKeyIndex() != -1) {
            info->index = std::make_unique<BPlusTree>(bpm_, info->index_root_page_id);
        }
        std::string key = Normalize(info->name);
        tables_[key] = std::move(info);
    }

    bpm_->UnpinPage(CATALOG_PAGE_ID, false);
}

TableInfo* Catalog::CreateTable(const std::string& name, const Schema& schema) {
    std::string key = Normalize(name);
    if (tables_.count(key) > 0) {
        throw std::runtime_error("Table '" + name + "' already exists");
    }

    PageId first_page_id = INVALID_PAGE_ID;
    Page* first_page = bpm_->NewPage(&first_page_id);
    if (first_page == nullptr) {
        throw std::runtime_error("Failed to allocate initial heap page for table '" + name + "'");
    }
    SlottedPage sp(first_page->data);
    sp.Init(first_page_id, INVALID_PAGE_ID);
    bpm_->UnpinPage(first_page_id, true);

    auto info = std::make_unique<TableInfo>();
    info->name = name;
    info->schema = schema;
    info->first_page_id = first_page_id;
    info->last_page_id = first_page_id;
    info->index_root_page_id = INVALID_PAGE_ID;
    if (info->schema.GetPrimaryKeyIndex() != -1) {
        info->index = std::make_unique<BPlusTree>(bpm_, INVALID_PAGE_ID);
    }

    TableInfo* ptr = info.get();
    tables_[key] = std::move(info);
    Save();
    return ptr;
}

TableInfo* Catalog::GetTable(const std::string& name) {
    auto it = tables_.find(Normalize(name));
    return it == tables_.end() ? nullptr : it->second.get();
}

const TableInfo* Catalog::GetTable(const std::string& name) const {
    auto it = tables_.find(Normalize(name));
    return it == tables_.end() ? nullptr : it->second.get();
}

std::vector<std::string> Catalog::ListTables() const {
    std::vector<std::string> names;
    names.reserve(tables_.size());
    for (const auto& entry : tables_) {
        names.push_back(entry.second->name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

RID Catalog::InsertTuple(TableInfo* table, const std::vector<Value>& values) {
    if (table == nullptr) {
        throw std::runtime_error("Table not found");
    }

    int pk_idx = table->schema.GetPrimaryKeyIndex();
    int64_t pk_key = 0;
    if (pk_idx != -1) {
        pk_key = values[pk_idx].int_val;
        RID existing;
        if (table->index->Search(pk_key, &existing)) {
            throw std::runtime_error("Duplicate primary key value: " + std::to_string(pk_key));
        }
    }

    std::vector<uint8_t> bytes = table->schema.SerializeTuple(values);
    PageId page_id = table->last_page_id;
    Page* page = bpm_->FetchPage(page_id);
    if (page == nullptr) {
        throw std::runtime_error("Failed to fetch table heap page");
    }

    SlottedPage sp(page->data);
    SlotId slot_id = 0;
    if (!sp.InsertRecord(bytes, &slot_id)) {
        // Allocate a new heap page and link it to the tail.
        PageId new_page_id = INVALID_PAGE_ID;
        Page* new_page = bpm_->NewPage(&new_page_id);
        if (new_page == nullptr) {
            bpm_->UnpinPage(page_id, false);
            throw std::runtime_error("Buffer pool full while extending table heap");
        }
        SlottedPage new_sp(new_page->data);
        new_sp.Init(new_page_id, INVALID_PAGE_ID);
        sp.SetNextPageId(new_page_id);
        bpm_->UnpinPage(page_id, true);

        if (!new_sp.InsertRecord(bytes, &slot_id)) {
            bpm_->UnpinPage(new_page_id, true);
            throw std::runtime_error("Tuple exceeds maximum slotted page record size");
        }
        bpm_->UnpinPage(new_page_id, true);
        table->last_page_id = new_page_id;
        page_id = new_page_id;
        Save();
    } else {
        bpm_->UnpinPage(page_id, true);
    }

    RID rid{page_id, slot_id};
    if (pk_idx != -1) {
        PageId old_root = table->index->GetRootPageId();
        table->index->Insert(pk_key, rid);
        PageId new_root = table->index->GetRootPageId();
        if (new_root != old_root) {
            table->index_root_page_id = new_root;
            Save();
        }
    }
    return rid;
}

bool Catalog::ReadTuple(const TableInfo* table, const RID& rid, std::vector<Value>* out_values) const {
    if (table == nullptr || !rid.IsValid()) {
        return false;
    }
    Page* page = bpm_->FetchPage(rid.page_id);
    if (page == nullptr) {
        return false;
    }
    SlottedPage sp(page->data);
    std::vector<uint8_t> bytes;
    bool ok = sp.ReadRecord(rid.slot_id, &bytes);
    bpm_->UnpinPage(rid.page_id, false);
    if (!ok) {
        return false;
    }
    if (out_values != nullptr) {
        *out_values = table->schema.DeserializeTuple(bytes);
    }
    return true;
}

std::vector<std::vector<Value>> Catalog::SeqScan(const TableInfo* table) const {
    std::vector<std::vector<Value>> rows;
    if (table == nullptr) {
        return rows;
    }
    PageId curr_id = table->first_page_id;
    while (curr_id != INVALID_PAGE_ID) {
        Page* page = bpm_->FetchPage(curr_id);
        if (page == nullptr) {
            throw std::runtime_error("Failed to fetch table heap page during scan");
        }
        SlottedPage sp(page->data);
        uint16_t slot_count = sp.GetSlotCount();
        for (SlotId slot = 0; slot < slot_count; ++slot) {
            std::vector<uint8_t> bytes;
            if (sp.ReadRecord(slot, &bytes)) {
                rows.push_back(table->schema.DeserializeTuple(bytes));
            }
        }
        PageId next_id = sp.GetNextPageId();
        bpm_->UnpinPage(curr_id, false);
        curr_id = next_id;
    }
    return rows;
}

}  // namespace minidb
