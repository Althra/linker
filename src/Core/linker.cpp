#include "linker.h"
#include <iostream>
#include <map>
#include <cstring>
#include <set>
#include "../Support/elf_common.h"

const uint64_t GP_OFFSET = 0x800; // 2KB

void Linker::add_object(ObjectFile* obj) {
    objects.push_back(obj);
}

void Linker::add_archive(ArchiveFile* ar) {
    archives.push_back(ar);
}

void Linker::resolve_symbols() {
    bool progress = true;
    while (progress) {
        progress = false;
        
        std::set<std::string> defined;
        std::set<std::string> undefined;

        // Start with entry point
        undefined.insert("_start");

        // Scan all current objects
        for (auto obj : objects) {
            for (size_t i = 0; i < obj->symbols.size(); ++i) {
                const auto& sym = obj->symbols[i];
                const auto& name = obj->symbol_names[i];
                if (name.empty()) continue;

                if (sym.st_shndx != SHN_UNDEF) {
                    if (ELF64_ST_BIND(sym.st_info) != STB_LOCAL) // Only global/weak definitions count
                        defined.insert(name);
                } else {
                    if (ELF64_ST_BIND(sym.st_info) != STB_LOCAL) 
                        undefined.insert(name);
                }
            }
        }
        
        // Remove satisfied
        for (const auto& def : defined) {
            undefined.erase(def);
        }

        if (undefined.empty()) break;

        // Search archives
        for (auto ar : archives) {
            for (const auto& undef_sym : undefined) {
                if (ar->symbol_index.count(undef_sym)) {
                    uint64_t offset = ar->symbol_index[undef_sym];
                    
                    // Check if we already loaded this member to avoid duplicates
                    // For now, rely on 'defined' check.
                    // If the object was loaded, it should have provided a definition.
                    // If it is in 'undefined' set, it means it is NOT defined yet.
                    
                    auto member = ar->get_member(offset);
                    if (member) {
                        // std::cout << "Extracting " << member->filename << " for symbol " << undef_sym << std::endl;
                        add_object(member.get());
                        library_members.push_back(std::move(member));
                        progress = true;
                        goto next_pass;
                    }
                }
            }
        }
        next_pass:;
    }
}

void Linker::link(const std::string& output_file) {
    // Phase 0: Resolve archive members
    resolve_symbols();

    section_manager.merge(objects);
    
    // Define __global_pointer$ symbol
    // Typically .sdata + 0x800.
    uint64_t gp_val = section_manager.data_start_addr + GP_OFFSET;
    symbol_table.add_global("__global_pointer$", gp_val);

    // Collect symbols
    for (auto obj : objects) {
        symbol_table.collect_from(obj);
    }
    
    // Resolve (Check undefined)
    for (auto obj : objects) {
        symbol_table.check_undefined(obj);
    }
    
    Relocator relocator(section_manager, symbol_table);
    relocator.apply(objects);
    
    symbol_table.build();
    
    uint64_t entry = 0;
    if (symbol_table.has_symbol("_start")) {
        entry = symbol_table.get_addr("_start");
    } else {
        entry = section_manager.text_start_addr;
        std::cerr << "Warning: _start not found, defaulting to " << std::hex << entry << std::endl;
    }

    writer.write(output_file, section_manager, symbol_table, entry);
}
