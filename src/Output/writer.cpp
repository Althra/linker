#include "writer.h"
#include <fstream>
#include <vector>
#include <filesystem>
#include "elf_layout.h"

void Writer::write(const std::string& output_file, 
                   const SectionManager& sections, 
                   const SymbolTable& symbols, 
                   uint64_t entry_point) {
    
    ELFLayout layout;
    layout.calculate(sections, symbols, entry_point);

    std::ofstream out(output_file, std::ios::binary);
    
    out.write((char*)&layout.ehdr, sizeof(layout.ehdr));
    out.write((char*)layout.phdrs.data(), layout.phdrs.size() * sizeof(Elf64_Phdr));
    
    std::vector<uint8_t> pad(layout.padding_text, 0);
    out.write((char*)pad.data(), layout.padding_text);
    out.write((char*)sections.merged_text.data(), sections.merged_text.size());
    
    int rodata_idx = -1;
    for(size_t i=0; i<layout.phdrs.size(); ++i) {
        if (layout.phdrs[i].p_flags == PF_R && layout.phdrs[i].p_vaddr == sections.rodata_start_addr) rodata_idx = i;
    }

    if (rodata_idx != -1) {
         uint64_t current_pos = out.tellp();
         uint64_t expected = layout.phdrs[rodata_idx].p_offset;
         if (expected > current_pos) {
             pad.assign(expected - current_pos, 0);
             out.write((char*)pad.data(), pad.size());
         }
         out.write((char*)sections.merged_rodata.data(), sections.merged_rodata.size());
    }

    int data_idx = -1;
    for(size_t i=0; i<layout.phdrs.size(); ++i) {
        if ((layout.phdrs[i].p_flags & PF_W) && layout.phdrs[i].p_vaddr == sections.data_start_addr) data_idx = i;
    }

    if (data_idx != -1) {
         uint64_t current_pos = out.tellp();
         uint64_t expected = layout.phdrs[data_idx].p_offset;
         if (expected > current_pos) {
             pad.assign(expected - current_pos, 0);
             out.write((char*)pad.data(), pad.size());
         }
         out.write((char*)sections.merged_data.data(), sections.merged_data.size());
    }

    uint64_t current_pos = out.tellp();
    if (layout.ehdr.e_shoff > current_pos) {
        pad.assign(layout.ehdr.e_shoff - current_pos, 0);
        out.write((char*)pad.data(), pad.size());
    }
    
    out.write((char*)layout.shdrs.data(), sizeof(Elf64_Shdr) * 8);
    out.write((char*)symbols.output_symtab.data(), layout.shdrs[5].sh_size);
    out.write((char*)symbols.output_strtab.data(), layout.shdrs[6].sh_size);
    out.write((char*)layout.shstrtab.data(), layout.shdrs[7].sh_size);
    
    out.close();
    std::filesystem::permissions(output_file,
        std::filesystem::perms::owner_all |
        std::filesystem::perms::group_read | std::filesystem::perms::group_exec |
        std::filesystem::perms::others_read | std::filesystem::perms::others_exec,
        std::filesystem::perm_options::add);
}
