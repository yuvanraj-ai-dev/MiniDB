#include "engine/database.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace {

TEST(EngineTest, EndToEndCreateInsertSelectAndPersistence) {
    auto path = std::filesystem::temp_directory_path() / "minidb_engine_test.db";
    std::filesystem::remove(path);

    {
        minidb::Database db(path.string(), 16);
        auto r1 = db.ExecuteSQL("CREATE TABLE students (id INT PRIMARY KEY, name TEXT, score INT);");
        ASSERT_TRUE(r1.success) << r1.message;

        for (int i = 1; i <= 150; ++i) {
            std::string sql = "INSERT INTO students VALUES (" + std::to_string(i) + ", 'Student_" +
                              std::to_string(i) + "', " + std::to_string((i * 7) % 100) + ");";
            auto res = db.ExecuteSQL(sql);
            ASSERT_TRUE(res.success) << res.message;
        }

        // Duplicate PK rejected.
        auto dup = db.ExecuteSQL("INSERT INTO students VALUES (10, 'Dup', 50);");
        EXPECT_FALSE(dup.success);

        // Point lookup should use B+ tree index.
        auto pt = db.ExecuteSQL("SELECT name, score FROM students WHERE id = 77;");
        ASSERT_TRUE(pt.success) << pt.message;
        EXPECT_EQ(pt.plan, "INDEX_LOOKUP");
        ASSERT_EQ(pt.rows.size(), 1u);
        EXPECT_EQ(pt.rows[0][0].text_val, "Student_77");
        EXPECT_EQ(pt.rows[0][1].int_val, (77 * 7) % 100);

        // Range scan on PK should use B+ tree range scan.
        auto rng = db.ExecuteSQL("SELECT id FROM students WHERE id >= 20 AND id <= 30;");
        ASSERT_TRUE(rng.success) << rng.message;
        EXPECT_EQ(rng.plan, "INDEX_RANGE_SCAN");
        ASSERT_EQ(rng.rows.size(), 11u);
        EXPECT_EQ(rng.rows.front()[0].int_val, 20);
        EXPECT_EQ(rng.rows.back()[0].int_val, 30);

        // Non-PK filter falls back to sequential scan.
        auto seq = db.ExecuteSQL("SELECT id, name FROM students WHERE name = 'Student_5';");
        ASSERT_TRUE(seq.success) << seq.message;
        EXPECT_EQ(seq.plan, "SEQ_SCAN");
        ASSERT_EQ(seq.rows.size(), 1u);
        EXPECT_EQ(seq.rows[0][0].int_val, 5);

        // Column-reordered INSERT.
        auto ins = db.ExecuteSQL("INSERT INTO students (score, name, id) VALUES (99, 'Alice', 200);");
        ASSERT_TRUE(ins.success) << ins.message;
    }

    // Reopen database and verify persistence of catalog, heap pages, and B+ tree index.
    {
        minidb::Database db(path.string(), 8);
        auto tables = db.ListTables();
        ASSERT_EQ(tables.size(), 1u);
        EXPECT_EQ(tables[0], "students");

        auto pt = db.ExecuteSQL("SELECT * FROM students WHERE id = 200;");
        ASSERT_TRUE(pt.success) << pt.message;
        EXPECT_EQ(pt.plan, "INDEX_LOOKUP");
        ASSERT_EQ(pt.rows.size(), 1u);
        EXPECT_EQ(pt.rows[0][1].text_val, "Alice");
        EXPECT_EQ(pt.rows[0][2].int_val, 99);

        auto all = db.ExecuteSQL("SELECT * FROM students;");
        ASSERT_TRUE(all.success) << all.message;
        EXPECT_EQ(all.rows.size(), 151u);

        EXPECT_GT(db.GetBufferPoolStats().hits, 0u);
    }

    std::filesystem::remove(path);
}

}  // namespace
