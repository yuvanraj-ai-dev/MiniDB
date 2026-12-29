# MiniDB — Disk-Oriented Relational Database Engine

A lightweight, local, terminal-based relational database engine written in **C++17** with fixed-size slotted page storage, an LRU buffer pool manager, a page-backed B+ tree index, and a recursive-descent SQL parser/executor.

## Features

- **Disk-Oriented Storage Engine (`src/storage/`)**
  - File-backed `DiskManager` managing fixed 4 KB (`4096`-byte) pages.
  - `SlottedPage` layout (header + forward-growing slot array + backward-growing record payloads) addressed by `RID{page_id, slot_id}`.
- **LRU Buffer Pool Manager (`src/buffer/`)**
  - O(1) `LRUReplacer` using a doubly linked list and hash map.
  - Frame management with page table, pin counts, dirty flags, LRU eviction with automatic dirty-page flush, and hit/miss/I/O statistics.
- **Page-Backed B+ Tree Index (`src/index/`)**
  - All leaf and internal nodes live directly in `BufferPoolManager` pages (not in-memory maps).
  - Supports inserts with recursive leaf/internal splits, point lookups, and linked-leaf range scans (`<`, `<=`, `>`, `>=`).
- **Persistent Catalog & TableHeap (`src/catalog/`)**
  - Schema metadata (`INT`, `TEXT`, `PRIMARY KEY`), table heap page chaining, and B+ tree root page IDs persisted in page `0`.
- **Recursive-Descent SQL Engine & CLI (`src/sql/`, `src/engine/`, `src/main.cpp`)**
  - Lexer, recursive-descent parser (AST), and query executor for `CREATE TABLE`, `INSERT`, and `SELECT ... WHERE ... [AND ...]`.
  - Automatically routes primary-key queries to `INDEX_LOOKUP` or `INDEX_RANGE_SCAN`, falling back to `SEQ_SCAN` for non-indexed filters.
  - Interactive terminal REPL with `.tables`, `.stats`, `.help`, and `.exit`.

## Architecture

```text
CLI REPL (src/main.cpp)
   └── Database Facade (src/engine/)
          ├── Lexer -> Recursive-Descent Parser -> AST (src/sql/)
          ├── Query Executor (INDEX_LOOKUP / INDEX_RANGE_SCAN / SEQ_SCAN)
          └── Catalog & TableHeap (src/catalog/)
                 ├── B+ Tree Index (src/index/)
                 └── BufferPoolManager + LRUReplacer (src/buffer/)
                        └── SlottedPage + DiskManager (src/storage/) -> .db file
```

## Build & Run (Linux / WSL / macOS)

### Prerequisites
- C++17 compiler (`g++` or `clang++`)
- CMake >= 3.16
- GoogleTest (`libgtest-dev` on Ubuntu/Debian)

```bash
# Ubuntu / Debian
sudo apt-get update && sudo apt-get install -y build-essential cmake libgtest-dev
```

### Build & Test

```bash
git clone https://github.com/yuvanraj-ai-dev/MiniDB.git
cd MiniDB
cmake -B build && cmake --build build -j
ctest --test-dir build --output-on-failure
```

### Launch Terminal REPL

```bash
./build/minidb mydata.db
```

Example session:

```sql
minidb> CREATE TABLE users (id INT PRIMARY KEY, name TEXT, age INT);
Table 'users' created.
minidb> INSERT INTO users VALUES (1, 'Alice', 22);
1 row inserted.
minidb> INSERT INTO users VALUES (2, 'Bob', 25);
1 row inserted.
minidb> SELECT name, age FROM users WHERE id = 2;
+------+-----+
| name | age |
+------+-----+
| Bob  | 25  |
+------+-----+
1 row(s) returned [INDEX_LOOKUP].
minidb> SELECT * FROM users WHERE id >= 1 AND id <= 2;
+----+-------+-----+
| id | name  | age |
+----+-------+-----+
| 1  | Alice | 22  |
| 2  | Bob   | 25  |
+----+-------+-----+
2 row(s) returned [INDEX_RANGE_SCAN].
minidb> .stats
minidb> .exit
```

## Project Structure

```text
MiniDB/
├── CMakeLists.txt
├── src/
│   ├── common/types.h
│   ├── storage/{disk_manager,slotted_page}.{h,cpp}
│   ├── buffer/{lru_replacer,buffer_pool}.{h,cpp}
│   ├── index/bplus_tree.{h,cpp}
│   ├── catalog/{schema,catalog}.{h,cpp}
│   ├── sql/{lexer,parser,executor}.{h,cpp}
│   ├── engine/database.{h,cpp}
│   └── main.cpp
└── tests/
    ├── storage_test.cpp
    ├── buffer_pool_test.cpp
    ├── bplus_tree_test.cpp
    ├── sql_parser_test.cpp
    └── engine_test.cpp
```

## Tech Stack
C++17, STL, CMake, GoogleTest, Git, Linux
