#include "storage/disk_manager.h"

#include <cstring>
#include <filesystem>
#include <stdexcept>

namespace minidb {

void Page::ResetMemory() {
    std::memset(data, 0, PAGE_SIZE);
}

DiskManager::DiskManager(const std::string& db_file) : db_file_(db_file) {
    io_.open(db_file_, std::ios::binary | std::ios::in | std::ios::out);
    if (!io_.is_open()) {
        // Create the file if it does not exist yet.
        std::ofstream create(db_file_, std::ios::binary | std::ios::trunc);
        if (!create.is_open()) {
            throw std::runtime_error("Failed to create database file: " + db_file_);
        }
        create.close();
        io_.open(db_file_, std::ios::binary | std::ios::in | std::ios::out);
        if (!io_.is_open()) {
            throw std::runtime_error("Failed to open database file: " + db_file_);
        }
    }

    auto size = std::filesystem::file_size(db_file_);
    num_pages_ = static_cast<PageId>(size / PAGE_SIZE);
}

DiskManager::~DiskManager() {
    if (io_.is_open()) {
        io_.flush();
        io_.close();
    }
}

void DiskManager::ReadPage(PageId page_id, uint8_t* page_data) {
    if (page_id < 0 || page_id >= num_pages_) {
        throw std::out_of_range("ReadPage: invalid page_id " + std::to_string(page_id));
    }
    std::streamoff offset = static_cast<std::streamoff>(page_id) * static_cast<std::streamoff>(PAGE_SIZE);
    io_.clear();
    io_.seekg(offset, std::ios::beg);
    io_.read(reinterpret_cast<char*>(page_data), static_cast<std::streamsize>(PAGE_SIZE));
    if (io_.gcount() != static_cast<std::streamsize>(PAGE_SIZE)) {
        std::memset(page_data, 0, PAGE_SIZE);
    }
    ++num_reads_;
}

void DiskManager::WritePage(PageId page_id, const uint8_t* page_data) {
    if (page_id < 0) {
        throw std::out_of_range("WritePage: negative page_id " + std::to_string(page_id));
    }
    std::streamoff offset = static_cast<std::streamoff>(page_id) * static_cast<std::streamoff>(PAGE_SIZE);
    io_.clear();
    io_.seekp(offset, std::ios::beg);
    io_.write(reinterpret_cast<const char*>(page_data), static_cast<std::streamsize>(PAGE_SIZE));
    if (!io_.good()) {
        throw std::runtime_error("WritePage failed for page_id " + std::to_string(page_id));
    }
    io_.flush();
    if (page_id >= num_pages_) {
        num_pages_ = page_id + 1;
    }
    ++num_writes_;
}

PageId DiskManager::AllocatePage() {
    PageId new_id = num_pages_;
    uint8_t zeros[PAGE_SIZE]{};
    WritePage(new_id, zeros);
    return new_id;
}

}  // namespace minidb
