#pragma once

#include "buffer/buffer_pool.h"
#include "catalog/schema.h"
#include "common/types.h"
#include "index/bplus_tree.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace minidb {

struct TableInfo {
    std::string name;
    Schema schema;
    PageId first_page_id{INVALID_PAGE_ID};
    PageId last_page_id{INVALID_PAGE_ID};
    PageId index_root_page_id{INVALID_PAGE_ID};
    std::unique_ptr<BPlusTree> index;

    bool HasPrimaryKeyIndex() const { return schema.GetPrimaryKeyIndex() != -1 && index != nullptr; }
};

// Manages table metadata, TableHeap slotted pages, and B+ tree indexes.
// Persists the catalog in page 0 (CATALOG_PAGE_ID).
class Catalog {
public:
    explicit Catalog(BufferPoolManager* bpm, DiskManager* disk_manager);

    TableInfo* CreateTable(const std::string& name, const Schema& schema);
    TableInfo* GetTable(const std::string& name);
    const TableInfo* GetTable(const std::string& name) const;
    std::vector<std::string> ListTables() const;

    RID InsertTuple(TableInfo* table, const std::vector<Value>& values);
    bool ReadTuple(const TableInfo* table, const RID& rid, std::vector<Value>* out_values) const;
    std::vector<std::vector<Value>> SeqScan(const TableInfo* table) const;

    void Save();

private:
    void Load();
    static std::string Normalize(const std::string& name);

    BufferPoolManager* bpm_;
    DiskManager* disk_manager_;
    std::unordered_map<std::string, std::unique_ptr<TableInfo>> tables_;
};

}  // namespace minidb
