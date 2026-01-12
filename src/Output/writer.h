#pragma once
#include <string>
#include "../Section/section_manager.h"
#include "../Symbol/symbol_table.h"

class Writer {
public:
    void write(const std::string& output_file, 
               const SectionManager& sections, 
               const SymbolTable& symbols, 
               uint64_t entry_point);
};
