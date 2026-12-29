#include "engine/database.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

void PrintTable(const minidb::QueryResult& result) {
    if (result.columns.empty()) {
        return;
    }
    std::vector<std::size_t> widths(result.columns.size(), 0);
    for (std::size_t i = 0; i < result.columns.size(); ++i) {
        widths[i] = result.columns[i].size();
    }
    for (const auto& row : result.rows) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            widths[i] = std::max(widths[i], row[i].ToString().size());
        }
    }

    auto print_sep = [&]() {
        std::cout << "+";
        for (std::size_t w : widths) {
            std::cout << std::string(w + 2, '-') << "+";
        }
        std::cout << "\n";
    };

    print_sep();
    std::cout << "|";
    for (std::size_t i = 0; i < result.columns.size(); ++i) {
        std::cout << " " << std::left << std::setw(static_cast<int>(widths[i])) << result.columns[i]
                  << " |";
    }
    std::cout << "\n";
    print_sep();
    for (const auto& row : result.rows) {
        std::cout << "|";
        for (std::size_t i = 0; i < row.size(); ++i) {
            std::cout << " " << std::left << std::setw(static_cast<int>(widths[i]))
                      << row[i].ToString() << " |";
        }
        std::cout << "\n";
    }
    print_sep();
}

std::string Trim(const std::string& s) {
    std::size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }
    std::size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string db_file = (argc >= 2) ? argv[1] : "minidb.db";
    minidb::Database db(db_file);

    std::cout << "MiniDB (C++17 disk-oriented relational engine)\n";
    std::cout << "Opened database: " << db_file << "\n";
    std::cout << "Commands: SQL ending with ';', .tables, .stats, .help, .exit\n\n";

    std::string buffer;
    std::string line;
    while (true) {
        std::cout << (buffer.empty() ? "minidb> " : "   ...> ") << std::flush;
        if (!std::getline(std::cin, line)) {
            std::cout << "\n";
            break;
        }
        std::string trimmed = Trim(line);
        if (buffer.empty()) {
            if (trimmed.empty()) {
                continue;
            }
            if (trimmed == ".exit" || trimmed == ".quit") {
                break;
            }
            if (trimmed == ".help") {
                std::cout << "  CREATE TABLE t (id INT PRIMARY KEY, name TEXT);\n"
                          << "  INSERT INTO t VALUES (1, 'Alice');\n"
                          << "  SELECT * FROM t WHERE id >= 1 AND id <= 10;\n"
                          << "  .tables   List tables\n"
                          << "  .stats    Show buffer pool hit/miss & disk I/O stats\n"
                          << "  .exit     Flush and exit\n";
                continue;
            }
            if (trimmed == ".tables") {
                auto tables = db.ListTables();
                if (tables.empty()) {
                    std::cout << "(no tables)\n";
                } else {
                    for (const auto& t : tables) {
                        std::cout << t << "\n";
                    }
                }
                continue;
            }
            if (trimmed == ".stats") {
                auto s = db.GetBufferPoolStats();
                std::cout << "Buffer Pool Stats:\n"
                          << "  Hits:       " << s.hits << "\n"
                          << "  Misses:     " << s.misses << "\n"
                          << "  Hit Rate:   " << std::fixed << std::setprecision(1)
                          << (s.HitRate() * 100.0) << "%\n"
                          << "  Evictions:  " << s.evictions << "\n"
                          << "  Disk Reads: " << s.disk_reads << "\n"
                          << "  Disk Writes:" << s.disk_writes << "\n";
                continue;
            }
        }

        buffer += line + " ";
        if (trimmed.find(';') != std::string::npos) {
            auto result = db.ExecuteSQL(buffer);
            buffer.clear();
            if (!result.success) {
                std::cout << "Error: " << result.message << "\n";
            } else {
                if (!result.columns.empty()) {
                    PrintTable(result);
                }
                std::cout << result.message << "\n";
            }
        }
    }

    return 0;
}
