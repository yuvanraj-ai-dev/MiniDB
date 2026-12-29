#include "engine/database.h"
#include "sql/parser.h"

#include <exception>

namespace minidb {

Database::Database(const std::string& db_file, std::size_t buffer_pool_size)
    : disk_manager_(db_file),
      buffer_pool_(buffer_pool_size, &disk_manager_),
      catalog_(&buffer_pool_, &disk_manager_),
      executor_(&catalog_) {}

Database::~Database() {
    Flush();
}

QueryResult Database::ExecuteSQL(const std::string& sql) {
    try {
        Parser parser(sql);
        auto stmt = parser.Parse();
        return executor_.Execute(*stmt);
    } catch (const std::exception& ex) {
        QueryResult err;
        err.success = false;
        err.message = ex.what();
        return err;
    }
}

std::vector<std::string> Database::ListTables() const {
    return catalog_.ListTables();
}

BufferPoolStats Database::GetBufferPoolStats() const {
    return buffer_pool_.GetStats();
}

void Database::ResetBufferPoolStats() {
    buffer_pool_.ResetStats();
}

void Database::Flush() {
    catalog_.Save();
    buffer_pool_.FlushAllPages();
}

}  // namespace minidb
