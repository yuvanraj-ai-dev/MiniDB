#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace minidb {

using PageId = int32_t;
using FrameId = int32_t;
using SlotId = uint16_t;

inline constexpr std::size_t PAGE_SIZE = 4096;
inline constexpr PageId INVALID_PAGE_ID = -1;
inline constexpr PageId CATALOG_PAGE_ID = 0;

struct RID {
    PageId page_id{INVALID_PAGE_ID};
    SlotId slot_id{0};

    bool IsValid() const { return page_id != INVALID_PAGE_ID; }
    bool operator==(const RID& other) const {
        return page_id == other.page_id && slot_id == other.slot_id;
    }
    bool operator!=(const RID& other) const { return !(*this == other); }
};

struct Page {
    PageId page_id{INVALID_PAGE_ID};
    int pin_count{0};
    bool is_dirty{false};
    uint8_t data[PAGE_SIZE]{};

    void ResetMemory();
};

enum class ColumnType : uint8_t {
    INT = 1,
    TEXT = 2,
};

inline std::string ColumnTypeToString(ColumnType type) {
    switch (type) {
        case ColumnType::INT:
            return "INT";
        case ColumnType::TEXT:
            return "TEXT";
    }
    return "UNKNOWN";
}

struct Value {
    ColumnType type{ColumnType::INT};
    int64_t int_val{0};
    std::string text_val;

    static Value MakeInt(int64_t v) {
        Value val;
        val.type = ColumnType::INT;
        val.int_val = v;
        return val;
    }

    static Value MakeText(std::string v) {
        Value val;
        val.type = ColumnType::TEXT;
        val.text_val = std::move(v);
        return val;
    }

    std::string ToString() const {
        if (type == ColumnType::INT) {
            return std::to_string(int_val);
        }
        return text_val;
    }

    bool operator==(const Value& other) const {
        if (type != other.type) {
            return false;
        }
        return type == ColumnType::INT ? int_val == other.int_val : text_val == other.text_val;
    }
};

enum class CompareOp : uint8_t {
    EQ,
    NEQ,
    LT,
    LTE,
    GT,
    GTE,
};

inline bool EvaluateCompare(const Value& lhs, CompareOp op, const Value& rhs) {
    if (lhs.type != rhs.type) {
        return false;
    }
    int cmp = 0;
    if (lhs.type == ColumnType::INT) {
        cmp = (lhs.int_val < rhs.int_val) ? -1 : (lhs.int_val > rhs.int_val ? 1 : 0);
    } else {
        cmp = lhs.text_val.compare(rhs.text_val);
    }
    switch (op) {
        case CompareOp::EQ:
            return cmp == 0;
        case CompareOp::NEQ:
            return cmp != 0;
        case CompareOp::LT:
            return cmp < 0;
        case CompareOp::LTE:
            return cmp <= 0;
        case CompareOp::GT:
            return cmp > 0;
        case CompareOp::GTE:
            return cmp >= 0;
    }
    return false;
}

}  // namespace minidb
