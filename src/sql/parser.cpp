#include "sql/parser.h"

#include <stdexcept>

namespace minidb {

Parser::Parser(const std::string& sql) {
    Lexer lexer(sql);
    tokens_ = lexer.Tokenize();
}

const Token& Parser::Peek() const {
    return tokens_[current_];
}

const Token& Parser::Advance() {
    const Token& tok = tokens_[current_];
    if (current_ + 1 < tokens_.size()) {
        ++current_;
    }
    return tok;
}

bool Parser::Match(TokenType type) {
    if (Peek().type == type) {
        Advance();
        return true;
    }
    return false;
}

const Token& Parser::Expect(TokenType type, const std::string& message) {
    if (Peek().type != type) {
        throw std::runtime_error("Parse error at position " + std::to_string(Peek().pos) + ": " +
                                 message + " (got '" + Peek().lexeme + "')");
    }
    return Advance();
}

std::unique_ptr<Statement> Parser::Parse() {
    std::unique_ptr<Statement> stmt;
    switch (Peek().type) {
        case TokenType::CREATE:
            stmt = ParseCreateTable();
            break;
        case TokenType::INSERT:
            stmt = ParseInsert();
            break;
        case TokenType::SELECT:
            stmt = ParseSelect();
            break;
        default:
            throw std::runtime_error("Parse error at position " + std::to_string(Peek().pos) +
                                     ": expected CREATE, INSERT, or SELECT");
    }

    Match(TokenType::SEMICOLON);
    if (Peek().type != TokenType::END_OF_INPUT) {
        throw std::runtime_error("Parse error at position " + std::to_string(Peek().pos) +
                                 ": unexpected trailing token '" + Peek().lexeme + "'");
    }
    return stmt;
}

std::unique_ptr<CreateTableStmt> Parser::ParseCreateTable() {
    auto stmt = std::make_unique<CreateTableStmt>();
    Expect(TokenType::CREATE, "expected CREATE");
    Expect(TokenType::TABLE, "expected TABLE");
    stmt->table_name = Expect(TokenType::IDENTIFIER, "expected table name").lexeme;
    Expect(TokenType::LPAREN, "expected '('");

    stmt->columns.push_back(ParseColumnDef());
    while (Match(TokenType::COMMA)) {
        stmt->columns.push_back(ParseColumnDef());
    }

    Expect(TokenType::RPAREN, "expected ')'");
    return stmt;
}

ColumnDef Parser::ParseColumnDef() {
    ColumnDef col;
    col.name = Expect(TokenType::IDENTIFIER, "expected column name").lexeme;
    if (Match(TokenType::INT)) {
        col.type = ColumnType::INT;
    } else if (Match(TokenType::TEXT)) {
        col.type = ColumnType::TEXT;
    } else {
        throw std::runtime_error("Parse error at position " + std::to_string(Peek().pos) +
                                 ": expected column type INT or TEXT");
    }

    if (Match(TokenType::PRIMARY)) {
        Expect(TokenType::KEY, "expected KEY after PRIMARY");
        col.is_primary_key = true;
    }
    return col;
}

std::unique_ptr<InsertStmt> Parser::ParseInsert() {
    auto stmt = std::make_unique<InsertStmt>();
    Expect(TokenType::INSERT, "expected INSERT");
    Expect(TokenType::INTO, "expected INTO");
    stmt->table_name = Expect(TokenType::IDENTIFIER, "expected table name").lexeme;

    if (Match(TokenType::LPAREN)) {
        stmt->column_names.push_back(Expect(TokenType::IDENTIFIER, "expected column name").lexeme);
        while (Match(TokenType::COMMA)) {
            stmt->column_names.push_back(Expect(TokenType::IDENTIFIER, "expected column name").lexeme);
        }
        Expect(TokenType::RPAREN, "expected ')'");
    }

    Expect(TokenType::VALUES, "expected VALUES");
    Expect(TokenType::LPAREN, "expected '('");
    stmt->values.push_back(ParseLiteral());
    while (Match(TokenType::COMMA)) {
        stmt->values.push_back(ParseLiteral());
    }
    Expect(TokenType::RPAREN, "expected ')'");
    return stmt;
}

std::unique_ptr<SelectStmt> Parser::ParseSelect() {
    auto stmt = std::make_unique<SelectStmt>();
    Expect(TokenType::SELECT, "expected SELECT");

    if (Match(TokenType::STAR)) {
        stmt->select_all = true;
    } else {
        stmt->columns.push_back(Expect(TokenType::IDENTIFIER, "expected column name or '*'").lexeme);
        while (Match(TokenType::COMMA)) {
            stmt->columns.push_back(Expect(TokenType::IDENTIFIER, "expected column name").lexeme);
        }
    }

    Expect(TokenType::FROM, "expected FROM");
    stmt->table_name = Expect(TokenType::IDENTIFIER, "expected table name").lexeme;

    if (Match(TokenType::WHERE)) {
        stmt->where_clauses.push_back(ParsePredicate());
        while (Match(TokenType::AND)) {
            stmt->where_clauses.push_back(ParsePredicate());
        }
    }
    return stmt;
}

Value Parser::ParseLiteral() {
    if (Peek().type == TokenType::INT_LITERAL) {
        std::string lex = Advance().lexeme;
        return Value::MakeInt(std::stoll(lex));
    }
    if (Peek().type == TokenType::STRING_LITERAL) {
        return Value::MakeText(Advance().lexeme);
    }
    throw std::runtime_error("Parse error at position " + std::to_string(Peek().pos) +
                             ": expected integer or string literal");
}

CompareOp Parser::ParseCompareOp() {
    switch (Peek().type) {
        case TokenType::EQ:
            Advance();
            return CompareOp::EQ;
        case TokenType::NEQ:
            Advance();
            return CompareOp::NEQ;
        case TokenType::LT:
            Advance();
            return CompareOp::LT;
        case TokenType::LTE:
            Advance();
            return CompareOp::LTE;
        case TokenType::GT:
            Advance();
            return CompareOp::GT;
        case TokenType::GTE:
            Advance();
            return CompareOp::GTE;
        default:
            throw std::runtime_error("Parse error at position " + std::to_string(Peek().pos) +
                                     ": expected comparison operator (=, !=, <, <=, >, >=)");
    }
}

Predicate Parser::ParsePredicate() {
    Predicate pred;
    pred.column = Expect(TokenType::IDENTIFIER, "expected column name in WHERE clause").lexeme;
    pred.op = ParseCompareOp();
    pred.value = ParseLiteral();
    return pred;
}

}  // namespace minidb
