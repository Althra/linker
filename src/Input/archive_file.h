#pragma once
#include <string>
#include <vector>
#include <map>
#include <memory>
#include "object_file.h"

class ArchiveFile {
public:
    ArchiveFile(const std::string& path);
    ~ArchiveFile();

    void load();

    // Mapping from symbol name to Member Offset
    std::map<std::string, uint64_t> symbol_index;

    // Get an ObjectFile from a specific offset
    std::unique_ptr<ObjectFile> get_member(uint64_t offset);

    std::string filename;
private:
    int fd = -1;
    size_t file_size = 0;
    uint8_t* file_data = nullptr;

    struct ArHeader {
        char name[16];
        char date[12];
        char uid[6];
        char gid[6];
        char mode[8];
        char size[10];
        char fmag[2];
    };

    void parse_symbol_table(uint64_t offset);
    uint64_t get_number(const char* ptr, int size);
};
