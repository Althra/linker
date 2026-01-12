#pragma once
#include <map>
#include <unordered_map>
#include <vector>
#include <string>
#include "../Support/elf_common.h"
#include "../Input/object_file.h"

class SymbolTable {
public:
    // Name -> Address
    std::unordered_map<std::string, uint64_t> global_symbols;
    
    // Output tables
    std::vector<Elf64_Sym> output_symtab;
    std::vector<char> output_strtab;

    void add_global(const std::string& name, uint64_t addr);
    bool has_symbol(const std::string& name) const;
    uint64_t get_addr(const std::string& name) const;

    // Collect defined global symbols from object file
    void collect_from(ObjectFile* obj);
    
    // Check undefined symbols in object file
    void check_undefined(ObjectFile* obj);

    // Build the final .symtab and .strtab for output
    void build();
};
