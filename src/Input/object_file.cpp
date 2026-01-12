#include "object_file.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <iostream>
#include <cstring>
#include <stdexcept>

ObjectFile::ObjectFile(const std::string& fname) : filename(fname), owns_data(true) {}

ObjectFile::ObjectFile(const std::string& fname, uint8_t* data, size_t size) 
    : filename(fname), file_size(size), file_data(data), owns_data(false) {}

ObjectFile::~ObjectFile() {
    if (owns_data && file_data && file_data != MAP_FAILED) {
        munmap(file_data, file_size);
    }
    if (owns_data && fd != -1) {
        close(fd);
    }
}

void ObjectFile::load() {
    if (owns_data) {
        fd = open(filename.c_str(), O_RDONLY);
        if (fd < 0) {
            throw std::runtime_error("Failed to open file: " + filename);
        }

        struct stat st;
        if (fstat(fd, &st) < 0) {
            throw std::runtime_error("Failed to stat file: " + filename);
        }
        file_size = st.st_size;

        file_data = (uint8_t*)mmap(nullptr, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (file_data == MAP_FAILED) {
            throw std::runtime_error("Failed to mmap file: " + filename);
        }
    }

    ehdr = (Elf64_Ehdr*)file_data;
    if (memcmp(ehdr->e_ident, ELFMAG, SELFMAG) != 0) {
        throw std::runtime_error("Not an ELF file: " + filename);
    }
    // Allow generic ELF for testing if needed, but warn or check for RISC-V
    if (ehdr->e_machine != EM_RISCV) {
        // throw std::runtime_error("Not a RISC-V file: " + filename);
        std::cerr << "Warning: " << filename << " is not marked as RISC-V (Machine: " << ehdr->e_machine << ")" << std::endl;
    }

    Elf64_Shdr* shdrs = (Elf64_Shdr*)(file_data + ehdr->e_shoff);
    
    // Get section header string table
    if (ehdr->e_shstrndx != SHN_UNDEF) {
        shstrtab = (const char*)(file_data + shdrs[ehdr->e_shstrndx].sh_offset);
    }

    // First pass: Identify sections
    sections.resize(ehdr->e_shnum);
    for (int i = 0; i < ehdr->e_shnum; ++i) {
        sections[i].shdr = shdrs[i];
        sections[i].data = file_data + shdrs[i].sh_offset;
        sections[i].size = shdrs[i].sh_size;
        if (shstrtab) {
            sections[i].name = shstrtab + shdrs[i].sh_name;
        }
    }

    // Second pass: Load symbols and relocations
    for (int i = 0; i < ehdr->e_shnum; ++i) {
        if (sections[i].shdr.sh_type == SHT_SYMTAB) {
            int num_syms = sections[i].size / sizeof(Elf64_Sym);
            Elf64_Sym* syms = (Elf64_Sym*)sections[i].data;
            symbols.assign(syms, syms + num_syms);
            
            // Get associated string table
            int strtab_ndx = sections[i].shdr.sh_link;
            if (strtab_ndx < ehdr->e_shnum) {
                strtab = (const char*)sections[strtab_ndx].data;
            }
            
            // Parse symbol names
            symbol_names.resize(num_syms);
            for (int j = 0; j < num_syms; ++j) {
                if (strtab) {
                    symbol_names[j] = strtab + symbols[j].st_name;
                }
            }
        } else if (sections[i].shdr.sh_type == SHT_RELA) {
            int num_relas = sections[i].size / sizeof(Elf64_Rela);
            Elf64_Rela* relas = (Elf64_Rela*)sections[i].data;
            // sh_info contains the section index this relocation applies to
            uint32_t target_section_idx = sections[i].shdr.sh_info;
            relocations[target_section_idx].assign(relas, relas + num_relas);
        }
    }
}

std::string ObjectFile::get_section_name(int shndx) {
    if (shndx >= 0 && static_cast<size_t>(shndx) < sections.size()) {
        return sections[shndx].name;
    }
    return "";
}
