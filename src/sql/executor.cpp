#include "sql/executor.h"

#include <optional>
#include <stdexcept>

namespace minidb {

Executor::Executor(Catalog* catalog) : catalog_(catalog) {}

QueryResult Executor::Execute(const Statement& stmt) {
    switch (stmt.kind) {
        case Statement::Kind::CREATE_TABLE:
            return ExecuteCreateTable(static_cast<const CreateTableStmt&>(stmt));
        case Statement::Kind::INSERT:
            return ExecuteInsert(static_cast<const InsertStmt&>(stmt));
        case Statement::Kind::SELECT:
            return ExecuteSelect(static_cast<const SelectStmt&>(stmt));
    }
    throw std::runtime_error("Unsupported SQL statement");
}

QueryResult Executor::ExecuteCreateTable(const CreateTableStmt& stmt) {
    Schema schema(stmt.columns);
    catalog_->CreateTable(stmt.table_name, schema);
    QueryResult result;
    result.plan = "DDL";
    result.message = "Table '" + stmt.table_name + "' created.";
    return result;
}

QueryResult Executor::ExecuteInsert(const InsertStmt& stmt) {
    TableInfo* table = catalog_->GetTable(stmt.table_name);
    if (table == nullptr) {
        throw std::runtime_error("Table '" + stmt.table_name + "' does not exist");
    }

    std::vector<Value> ordered_values;
    if (stmt.column_names.empty()) {
        if (stmt.values.size() != table->schema.GetColumnCount()) {
            throw std::runtime_error("INSERT column count mismatch for table '" + stmt.table_name + "'");
        }
        ordered_values = stmt.values;
    } else {
        if (stmt.column_names.size() != stmt.values.size()) {
            throw std::runtime_error("INSERT column list and VALUES count do not match");
        }
        if (stmt.column_names.size() != table->schema.GetColumnCount()) {
            throw std::runtime_error("INSERT must specify all table columns");
        }
        ordered_values.resize(table->schema.GetColumnCount());
        std::vector<bool> filled(table->schema.GetColumnCount(), false);
        for (std::size_t i = 0; i < stmt.column_names.size(); ++i) {
            int idx = table->schema.GetColumnIndex(stmt.column_names[i]);
            if (idx == -1) {
                throw std::runtime_error("Unknown column '" + stmt.column_names[i] + "'");
            }
            if (filled[idx]) {
                throw std::runtime_error("Duplicate column '" + stmt.column_names[i] + "' in INSERT");
            }
            ordered_values[idx] = stmt.values[i];
            filled[idx] = true;
        }
    }

    catalog_->InsertTuple(table, ordered_values);
    QueryResult result;
    result.plan = "INSERT";
    result.message = "1 row inserted.";
    return result;
}

bool Executor::MatchesAllPredicates(
    const std::vector<Value>& row,
    const std::vector<std::pair<int, const Predicate*>>& bound_preds) {
    for (const auto& [col_idx, pred] : bound_preds) {
        if (!EvaluateCompare(row[col_idx], pred->op, pred->value)) {
            return false;
        }
    }
    return true;
}

QueryResult Executor::ExecuteSelect(const SelectStmt& stmt) {
    const TableInfo* table = catalog_->GetTable(stmt.table_name);
    if (table == nullptr) {
        throw std::runtime_error("Table '" + stmt.table_name + "' does not exist");
    }

    // Resolve projection columns.
    std::vector<int> proj_indices;
    QueryResult result;
    if (stmt.select_all) {
        for (std::size_t i = 0; i < table->schema.GetColumnCount(); ++i) {
            proj_indices.push_back(static_cast<int>(i));
            result.columns.push_back(table->schema.GetColumns()[i].name);
        }
    } else {
        for (const auto& col_name : stmt.columns) {
            int idx = table->schema.GetColumnIndex(col_name);
            if (idx == -1) {
                throw std::runtime_error("Unknown column '" + col_name + "' in SELECT");
            }
            proj_indices.push_back(idx);
            result.columns.push_back(table->schema.GetColumns()[idx].name);
        }
    }

    // Resolve WHERE predicates and validate types.
    std::vector<std::pair<int, const Predicate*>> bound_preds;
    for (const auto& pred : stmt.where_clauses) {
        int idx = table->schema.GetColumnIndex(pred.column);
        if (idx == -1) {
            throw std::runtime_error("Unknown column '" + pred.column + "' in WHERE clause");
        }
        ColumnType expected = table->schema.GetColumns()[idx].type;
        if (pred.value.type != expected) {
            throw std::runtime_error("Type mismatch in WHERE clause for column '" + pred.column + "'");
        }
        bound_preds.emplace_back(idx, &pred);
    }

    // Plan selection: use B+ tree index if predicate hits PRIMARY KEY.
    int pk_idx = table->schema.GetPrimaryKeyIndex();
    std::optional<int64_t> eq_key;
    std::optional<int64_t> lower;
    bool lower_inclusive = false;
    std::optional<int64_t> upper;
    bool upper_inclusive = false;

    if (table->HasPrimaryKeyIndex()) {
        for (const auto& [col_idx, pred] : bound_preds) {
            if (col_idx != pk_idx) {
                continue;
            }
            int64_t v = pred->value.int_val;
            switch (pred->op) {
                case CompareOp::EQ:
                    eq_key = v;
                    break;
                case CompareOp::GT:
                    if (!lower.has_value() || v > *lower || (v == *lower && lower_inclusive)) {
                        lower = v;
                        lower_inclusive = false;
                    }
                    break;
                case CompareOp::GTE:
                    if (!lower.has_value() || v > *lower) {
                        lower = v;
                        lower_inclusive = true;
                    }
                    break;
                case CompareOp::LT:
                    if (!upper.has_value() || v < *upper || (v == *upper && upper_inclusive)) {
                        upper = v;
                        upper_inclusive = false;
                    }
                    break;
                case CompareOp::LTE:
                    if (!upper.has_value() || v < *upper) {
                        upper = v;
                        upper_inclusive = true;
                    }
                    break;
                case CompareOp::NEQ:
                    break;
            }
        }
    }

    std::vector<std::vector<Value>> matched_rows;
    if (eq_key.has_value()) {
        result.plan = "INDEX_LOOKUP";
        RID rid;
        if (table->index->Search(*eq_key, &rid)) {
            std::vector<Value> row;
            if (catalog_->ReadTuple(table, rid, &row) && MatchesAllPredicates(row, bound_preds)) {
                matched_rows.push_back(std::move(row));
            }
        }
    } else if (lower.has_value() || upper.has_value()) {
        result.plan = "INDEX_RANGE_SCAN";
        auto entries = table->index->RangeScan(lower, lower_inclusive, upper, upper_inclusive);
        for (const auto& entry : entries) {
            std::vector<Value> row;
            if (catalog_->ReadTuple(table, entry.second, &row) &&
                MatchesAllPredicates(row, bound_preds)) {
                matched_rows.push_back(std::move(row));
            }
        }
    } else {
        result.plan = "SEQ_SCAN";
        auto all_rows = catalog_->SeqScan(table);
        for (auto& row : all_rows) {
            if (MatchesAllPredicates(row, bound_preds)) {
                matched_rows.push_back(std::move(row));
            }
        }
    }

    // Apply projection.
    result.rows.reserve(matched_rows.size());
    for (const auto& row : matched_rows) {
        std::vector<Value> projected;
        projected.reserve(proj_indices.size());
        for (int idx : proj_indices) {
            projected.push_back(row[idx]);
        }
        result.rows.push_back(std::move(projected));
    }

    result.message = std::to_string(result.rows.size()) + " row(s) returned [" + result.plan + "].";
    return result;
}

}  // namespace minidb
