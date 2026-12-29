#pragma once

#include "buffer/buffer_pool.h"
#include "catalog/catalog.h"
#include "sql/executor.h"
#include "storage/disk_manager.h"

#include <cstddef>
#include <string>
#include <vector>

namespace minidb {

class Database {
public:
    explicit Database(const std::string& db_file, std::size_t buffer_pool_size = 64);
    ~Database();

    QueryResult ExecuteSQL(const std::string& sql);
    std::vector<std::string> ListTables() const;
    BufferPoolStats GetBufferPoolStats() const;
    void ResetBufferPoolStats();
    void Flush();

private:
    DiskManager disk_manager_;
    BufferPoolManager buffer_pool_;
    Catalog catalog_;
    Executor executor_;
};

}  // namespace minidb
