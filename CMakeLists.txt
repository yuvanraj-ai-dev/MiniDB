cmake_minimum_required(VERSION 3.16)
project(MiniDB LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

add_library(minidb_core
    src/storage/disk_manager.cpp
    src/storage/slotted_page.cpp
    src/buffer/lru_replacer.cpp
    src/buffer/buffer_pool.cpp
    src/index/bplus_tree.cpp
    src/catalog/schema.cpp
    src/catalog/catalog.cpp
    src/sql/lexer.cpp
    src/sql/parser.cpp
    src/sql/executor.cpp
    src/engine/database.cpp
)

target_include_directories(minidb_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(minidb src/main.cpp)
target_link_libraries(minidb PRIVATE minidb_core)

enable_testing()
find_package(GTest REQUIRED)

add_executable(minidb_tests
    tests/storage_test.cpp
    tests/buffer_pool_test.cpp
    tests/bplus_tree_test.cpp
    tests/sql_parser_test.cpp
    tests/engine_test.cpp
)
target_link_libraries(minidb_tests PRIVATE minidb_core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(minidb_tests)
