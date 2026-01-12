#pragma once
#include <vector>
#include <elf.h>
#include "../Section/section_manager.h"
#include "../Symbol/symbol_table.h"

struct ELFLayout {
    Elf64_Ehdr ehdr;
    std::vector<Elf64_Phdr> phdrs;
    std::vector<Elf64_Shdr> shdrs;
    std::vector<char> shstrtab; // Output section header string table
    
    // Calculated padding to file alignment
    uint64_t padding_text = 0;
    
    void calculate(const SectionManager& sections, const SymbolTable& symbols, uint64_t entry_point);
};
