#include "sql/parser.h"

#include <gtest/gtest.h>

namespace {

TEST(SQLParserTest, ParseCreateTable) {
    minidb::Parser parser("CREATE TABLE users (id INT PRIMARY KEY, name TEXT, age INT);");
    auto stmt = parser.Parse();
    ASSERT_EQ(stmt->kind, minidb::Statement::Kind::CREATE_TABLE);
    const auto& create = static_cast<const minidb::CreateTableStmt&>(*stmt);
    EXPECT_EQ(create.table_name, "users");
    ASSERT_EQ(create.columns.size(), 3u);
    EXPECT_EQ(create.columns[0].name, "id");
    EXPECT_EQ(create.columns[0].type, minidb::ColumnType::INT);
    EXPECT_TRUE(create.columns[0].is_primary_key);
    EXPECT_EQ(create.columns[1].name, "name");
    EXPECT_EQ(create.columns[1].type, minidb::ColumnType::TEXT);
    EXPECT_FALSE(create.columns[1].is_primary_key);
}

TEST(SQLParserTest, ParseInsertWithColumnsAndEscapedString) {
    minidb::Parser parser("insert into users (id, name, age) values (-5, 'O''Brien', 30);");
    auto stmt = parser.Parse();
    ASSERT_EQ(stmt->kind, minidb::Statement::Kind::INSERT);
    const auto& ins = static_cast<const minidb::InsertStmt&>(*stmt);
    EXPECT_EQ(ins.table_name, "users");
    ASSERT_EQ(ins.column_names.size(), 3u);
    ASSERT_EQ(ins.values.size(), 3u);
    EXPECT_EQ(ins.values[0].int_val, -5);
    EXPECT_EQ(ins.values[1].text_val, "O'Brien");
    EXPECT_EQ(ins.values[2].int_val, 30);
}

TEST(SQLParserTest, ParseSelectWithWhereAnd) {
    minidb::Parser parser("SELECT name, age FROM users WHERE id >= 10 AND id < 20 AND age != 25;");
    auto stmt = parser.Parse();
    ASSERT_EQ(stmt->kind, minidb::Statement::Kind::SELECT);
    const auto& sel = static_cast<const minidb::SelectStmt&>(*stmt);
    EXPECT_FALSE(sel.select_all);
    EXPECT_EQ(sel.table_name, "users");
    ASSERT_EQ(sel.columns.size(), 2u);
    ASSERT_EQ(sel.where_clauses.size(), 3u);
    EXPECT_EQ(sel.where_clauses[0].op, minidb::CompareOp::GTE);
    EXPECT_EQ(sel.where_clauses[1].op, minidb::CompareOp::LT);
    EXPECT_EQ(sel.where_clauses[2].op, minidb::CompareOp::NEQ);
}

TEST(SQLParserTest, InvalidSyntaxThrows) {
    EXPECT_THROW(minidb::Parser("SELEC * FROM users;").Parse(), std::runtime_error);
    EXPECT_THROW(minidb::Parser("CREATE TABLE t ();").Parse(), std::runtime_error);
    EXPECT_THROW(minidb::Parser("SELECT * FROM users WHERE id = 'unterminated").Parse(),
                 std::runtime_error);
    EXPECT_THROW(minidb::Parser("SELECT * FROM users EXTRA;").Parse(), std::runtime_error);
}

}  // namespace
