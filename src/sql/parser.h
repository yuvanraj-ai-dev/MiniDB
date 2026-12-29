#pragma once

#include "catalog/schema.h"
#include "common/types.h"
#include "sql/lexer.h"

#include <memory>
#include <string>
#include <vector>

namespace minidb {

struct Predicate {
    std::string column;
    CompareOp op{CompareOp::EQ};
    Value value;
};

struct Statement {
    enum class Kind {
        CREATE_TABLE,
        INSERT,
        SELECT,
    };
    Kind kind;
    virtual ~Statement() = default;
};

struct CreateTableStmt : Statement {
    std::string table_name;
    std::vector<ColumnDef> columns;

    CreateTableStmt() { kind = Kind::CREATE_TABLE; }
};

struct InsertStmt : Statement {
    std::string table_name;
    std::vector<std::string> column_names;  // Optional; empty means positional.
    std::vector<Value> values;

    InsertStmt() { kind = Kind::INSERT; }
};

struct SelectStmt : Statement {
    std::string table_name;
    bool select_all{false};
    std::vector<std::string> columns;
    std::vector<Predicate> where_clauses;  // Conjunctive (AND).

    SelectStmt() { kind = Kind::SELECT; }
};

// Recursive-descent SQL parser producing AST statements.
class Parser {
public:
    explicit Parser(const std::string& sql);
    std::unique_ptr<Statement> Parse();

private:
    const Token& Peek() const;
    const Token& Advance();
    bool Match(TokenType type);
    const Token& Expect(TokenType type, const std::string& message);

    std::unique_ptr<CreateTableStmt> ParseCreateTable();
    std::unique_ptr<InsertStmt> ParseInsert();
    std::unique_ptr<SelectStmt> ParseSelect();
    ColumnDef ParseColumnDef();
    Value ParseLiteral();
    Predicate ParsePredicate();
    CompareOp ParseCompareOp();

    std::vector<Token> tokens_;
    std::size_t current_{0};
};

}  // namespace minidb
