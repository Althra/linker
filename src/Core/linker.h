#pragma once
#include <vector>
#include <map>
#include <string>
#include <memory>
#include "../Input/object_file.h"
#include "../Input/archive_file.h"
#include "../Section/section_manager.h"
#include "../Symbol/symbol_table.h"
#include "../Output/writer.h"
#include "relocation.h"

class Linker {
public:
    std::vector<ObjectFile*> objects;
    std::vector<ArchiveFile*> archives;
    std::vector<std::unique_ptr<ObjectFile>> library_members;
    
    SectionManager section_manager;
    SymbolTable symbol_table;
    Writer writer;
    
    void add_object(ObjectFile* obj);
    void add_archive(ArchiveFile* ar);
    void link(const std::string& output_file);
    
private:
    void resolve_symbols();
};
