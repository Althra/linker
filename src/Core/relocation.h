#pragma once
#include <vector>
#include <map>
#include "../Input/object_file.h"
#include "../Section/section_manager.h"
#include "../Symbol/symbol_table.h"

class Relocator {
public:
    Relocator(SectionManager& sec_mgr, SymbolTable& sym_tab);
    void apply(const std::vector<ObjectFile*>& objects);

private:
    SectionManager& section_manager;
    SymbolTable& symbol_table;

    uint64_t get_symbol_value(const ObjectFile* obj, int sym_idx);
};
