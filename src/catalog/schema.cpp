#include "catalog/schema.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <stdexcept>

namespace minidb {

namespace {
std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void AppendBytes(std::vector<uint8_t>& out, const void* ptr, std::size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(ptr);
    out.insert(out.end(), p, p + len);
}

void ReadBytes(const std::vector<uint8_t>& in, std::size_t& offset, void* out, std::size_t len) {
    if (offset + len > in.size()) {
        throw std::runtime_error("Corrupted tuple payload while deserializing");
    }
    std::memcpy(out, in.data() + offset, len);
    offset += len;
}
}  // namespace

Schema::Schema(std::vector<ColumnDef> columns) : columns_(std::move(columns)) {
    for (std::size_t i = 0; i < columns_.size(); ++i) {
        if (columns_[i].is_primary_key) {
            if (primary_key_index_ != -1) {
                throw std::invalid_argument("Only one PRIMARY KEY column is supported");
            }
            if (columns_[i].type != ColumnType::INT) {
                throw std::invalid_argument("PRIMARY KEY column must be of type INT");
            }
            primary_key_index_ = static_cast<int>(i);
        }
    }
}

int Schema::GetColumnIndex(const std::string& name) const {
    std::string target = ToLower(name);
    for (std::size_t i = 0; i < columns_.size(); ++i) {
        if (ToLower(columns_[i].name) == target) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::vector<uint8_t> Schema::SerializeTuple(const std::vector<Value>& values) const {
    if (values.size() != columns_.size()) {
        throw std::invalid_argument("Column count mismatch during tuple serialization");
    }
    std::vector<uint8_t> out;
    for (std::size_t i = 0; i < columns_.size(); ++i) {
        if (values[i].type != columns_[i].type) {
            throw std::invalid_argument("Type mismatch for column '" + columns_[i].name + "'");
        }
        if (columns_[i].type == ColumnType::INT) {
            int64_t v = values[i].int_val;
            AppendBytes(out, &v, sizeof(v));
        } else {
            uint16_t len = static_cast<uint16_t>(values[i].text_val.size());
            AppendBytes(out, &len, sizeof(len));
            if (len > 0) {
                AppendBytes(out, values[i].text_val.data(), len);
            }
        }
    }
    return out;
}

std::vector<Value> Schema::DeserializeTuple(const std::vector<uint8_t>& bytes) const {
    std::vector<Value> values;
    values.reserve(columns_.size());
    std::size_t offset = 0;
    for (const auto& col : columns_) {
        if (col.type == ColumnType::INT) {
            int64_t v = 0;
            ReadBytes(bytes, offset, &v, sizeof(v));
            values.push_back(Value::MakeInt(v));
        } else {
            uint16_t len = 0;
            ReadBytes(bytes, offset, &len, sizeof(len));
            std::string s(len, '\0');
            if (len > 0) {
                ReadBytes(bytes, offset, s.data(), len);
            }
            values.push_back(Value::MakeText(std::move(s)));
        }
    }
    return values;
}

}  // namespace minidb
