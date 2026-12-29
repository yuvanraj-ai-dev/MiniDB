#pragma once

#include "catalog/catalog.h"
#include "sql/parser.h"

#include <string>
#include <vector>

namespace minidb {

struct QueryResult {
    bool success{true};
    std::string message;
    std::string plan;  // e.g., "INDEX_LOOKUP", "INDEX_RANGE_SCAN", "SEQ_SCAN"
    std::vector<std::string> columns;
    std::vector<std::vector<Value>> rows;
};

class Executor {
public:
    explicit Executor(Catalog* catalog);
    QueryResult Execute(const Statement& stmt);

private:
    QueryResult ExecuteCreateTable(const CreateTableStmt& stmt);
    QueryResult ExecuteInsert(const InsertStmt& stmt);
    QueryResult ExecuteSelect(const SelectStmt& stmt);

    static bool MatchesAllPredicates(const std::vector<Value>& row,
                                     const std::vector<std::pair<int, const Predicate*>>& bound_preds);

    Catalog* catalog_;
};

}  // namespace minidb
