#include "archive_file.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>
#include <iostream>
#include <arpa/inet.h> // for ntohl

ArchiveFile::ArchiveFile(const std::string& path) : filename(path) {}

ArchiveFile::~ArchiveFile() {
    if (file_data && file_data != MAP_FAILED) {
        munmap(file_data, file_size);
    }
    if (fd != -1) {
        close(fd);
    }
}

uint64_t ArchiveFile::get_number(const char* ptr, int size) {
    std::string s(ptr, size);
    try {
        return std::stoull(s);
    } catch (...) {
        return 0;
    }
}

void ArchiveFile::load() {
    fd = open(filename.c_str(), O_RDONLY);
    if (fd < 0) {
        throw std::runtime_error("Failed to open archive: " + filename);
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        throw std::runtime_error("Failed to stat archive: " + filename);
    }
    file_size = st.st_size;

    file_data = (uint8_t*)mmap(nullptr, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (file_data == MAP_FAILED) {
        throw std::runtime_error("Failed to mmap archive: " + filename);
    }

    if (file_size < 8 || memcmp(file_data, "!<arch>\n", 8) != 0) {
        throw std::runtime_error("Not an archive file: " + filename);
    }

    uint64_t offset = 8;
    // Check first member
    if (offset + sizeof(ArHeader) > file_size) return;

    ArHeader* hdr = (ArHeader*)(file_data + offset);
    if (strncmp(hdr->name, "/               ", 16) == 0) {
        parse_symbol_table(offset + sizeof(ArHeader));
    } else {

         std::cerr << "Warning: Archive " << filename << " has no symbol index at the beginning." << std::endl;
    }
}

void ArchiveFile::parse_symbol_table(uint64_t offset) {
    if (offset >= file_size) return;

    // Read number of symbols
    uint32_t num_symbols = 0;
    
    // Check if enough space
    if (offset + 4 > file_size) return;
    
    uint32_t* num_ptr = (uint32_t*)(file_data + offset);
    num_symbols = ntohl(*num_ptr);
    
    uint64_t current = offset + 4;
    
    // Offsets array
    if (current + num_symbols * 4 > file_size) return;
    const uint32_t* offsets = (const uint32_t*)(file_data + current);
    
    current += num_symbols * 4;
    
    // Strings
    const char* str_base = (const char*)(file_data + current);
    
    for (uint32_t i = 0; i < num_symbols; ++i) {
        // Read string
        std::string name(str_base);
        str_base += name.length() + 1; // null terminated
        
        uint32_t mem_offset = ntohl(offsets[i]);
        symbol_index[name] = mem_offset;
    }
}

std::unique_ptr<ObjectFile> ArchiveFile::get_member(uint64_t offset) {
    if (offset + sizeof(ArHeader) >= file_size) {
        return nullptr;
    }

    ArHeader* hdr = (ArHeader*)(file_data + offset);
    uint64_t size = get_number(hdr->size, 10);
    
    uint8_t* content = file_data + offset + sizeof(ArHeader);
    if (offset + sizeof(ArHeader) + size > file_size) {
        throw std::runtime_error("Member extends past end of file");
    }

    std::string member_name = filename + "(" + std::to_string(offset) + ")";
    
    // Create object
    auto obj = std::make_unique<ObjectFile>(member_name, content, size);
    try {
        obj->load();
    } catch (std::exception& e) {
        throw std::runtime_error("Failed to load archive member: " + std::string(e.what()));
    }
    return obj;
}
