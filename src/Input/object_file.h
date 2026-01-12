#pragma once
#include "../Support/elf_common.h"
#include <map>
#include <memory>
#include <vector>
#include <string>

enum class OutputSectionId {
    None,
    Text,
    Rodata,
    Data,
    Bss
};

struct SectionInfo {
    std::string name;
    Elf64_Shdr shdr;
    const uint8_t* data; // Pointer into mmapped file
    uint64_t size;
    uint64_t output_offset = 0; // Offset in the merged output section
    uint64_t output_base_addr = 0; // Virtual address in output
    OutputSectionId output_section_id = OutputSectionId::None;
};

class ObjectFile {
public:
    std::string filename;
    int fd = -1;
    size_t file_size = 0;
    uint8_t* file_data = nullptr; // mmap base
    bool owns_data = true;

    Elf64_Ehdr* ehdr = nullptr;
    std::vector<SectionInfo> sections; // Index matches section header index
    std::vector<Elf64_Sym> symbols;
    std::vector<std::string> symbol_names;
    const char* strtab = nullptr;
    const char* shstrtab = nullptr;

    // Map section index -> list of relocations
    std::map<uint32_t, std::vector<Elf64_Rela>> relocations;

    ObjectFile(const std::string& fname);
    ObjectFile(const std::string& fname, uint8_t* data, size_t size);
    ~ObjectFile();
    void load();
    
    std::string get_section_name(int shndx);
};
