#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace minidb {

struct ColumnDef {
    std::string name;
    ColumnType type{ColumnType::INT};
    bool is_primary_key{false};
};

class Schema {
public:
    Schema() = default;
    explicit Schema(std::vector<ColumnDef> columns);

    const std::vector<ColumnDef>& GetColumns() const { return columns_; }
    std::size_t GetColumnCount() const { return columns_.size(); }
    int GetColumnIndex(const std::string& name) const;
    int GetPrimaryKeyIndex() const { return primary_key_index_; }

    std::vector<uint8_t> SerializeTuple(const std::vector<Value>& values) const;
    std::vector<Value> DeserializeTuple(const std::vector<uint8_t>& bytes) const;

private:
    std::vector<ColumnDef> columns_;
    int primary_key_index_{-1};
};

}  // namespace minidb
