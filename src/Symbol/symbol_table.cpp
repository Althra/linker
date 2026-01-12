#include "symbol_table.h"
#include <iostream>

void SymbolTable::add_global(const std::string& name, uint64_t addr) {
    global_symbols[name] = addr;
}

bool SymbolTable::has_symbol(const std::string& name) const {
    return global_symbols.count(name);
}

uint64_t SymbolTable::get_addr(const std::string& name) const {
    if (global_symbols.count(name)) return global_symbols.at(name);
    return 0;
}

void SymbolTable::collect_from(ObjectFile* obj) {
    for (size_t i = 0; i < obj->symbols.size(); ++i) {
        auto& sym = obj->symbols[i];
        if (sym.st_shndx != SHN_UNDEF) {
            std::string name = obj->symbol_names[i];
            if (name.empty()) continue;
            
            // Only GLOBAL symbols
            if (ELF64_ST_BIND(sym.st_info) != STB_GLOBAL) continue;

            // Calculate absolute address
            if (sym.st_shndx < obj->sections.size()) {
                auto& sec = obj->sections[sym.st_shndx];
                // Only if it's a section we merged
                if (sec.output_base_addr != 0) {
                    uint64_t addr = sec.output_base_addr + sym.st_value;
                    global_symbols[name] = addr;
                }
            }
        }
    }
}

void SymbolTable::check_undefined(ObjectFile* obj) {
    for (size_t i = 0; i < obj->symbols.size(); ++i) {
        auto& sym = obj->symbols[i];
        if (sym.st_shndx == SHN_UNDEF) {
            std::string name = obj->symbol_names[i];
            if (name.empty()) continue;
            if (global_symbols.find(name) == global_symbols.end()) {
                std::cerr << "Undefined symbol: " << name << " in " << obj->filename << std::endl;
            }
        }
    }
}

void SymbolTable::build() {
    output_symtab.clear();
    output_strtab.clear();

    // Add null symbol
    output_symtab.push_back({});
    output_strtab.push_back(0);

    // Add file symbols
    for (auto const& [name, addr] : global_symbols) {
        Elf64_Sym sym = {};
        sym.st_name = output_strtab.size();
        output_strtab.insert(output_strtab.end(), name.begin(), name.end());
        output_strtab.push_back(0);
        
        sym.st_value = addr;
        sym.st_info = ELF64_ST_INFO(STB_GLOBAL, STT_NOTYPE);
        sym.st_shndx = SHN_ABS; 
        
        output_symtab.push_back(sym);
    }
}
