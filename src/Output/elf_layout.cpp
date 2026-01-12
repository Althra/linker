#include "elf_layout.h"
#include <cstring>
#include "../Support/elf_common.h"

void ELFLayout::calculate(const SectionManager& sections, const SymbolTable& symbols, uint64_t entry_point) {
    memset(&ehdr, 0, sizeof(ehdr));
    memcpy(ehdr.e_ident, ELFMAG, SELFMAG);
    ehdr.e_ident[EI_CLASS] = ELFCLASS64;
    ehdr.e_ident[EI_DATA] = ELFDATA2LSB;
    ehdr.e_ident[EI_VERSION] = EV_CURRENT;
    ehdr.e_ident[EI_OSABI] = ELFOSABI_SYSV;
    ehdr.e_type = ET_EXEC;
    ehdr.e_machine = EM_RISCV;
    ehdr.e_version = EV_CURRENT;
    ehdr.e_entry = entry_point;
    
    ehdr.e_phoff = sizeof(Elf64_Ehdr);
    ehdr.e_ehsize = sizeof(Elf64_Ehdr);
    ehdr.e_phentsize = sizeof(Elf64_Phdr);
    ehdr.e_shnum = 8;
    ehdr.e_shentsize = sizeof(Elf64_Shdr);
    ehdr.e_shstrndx = 7;

    // Calculate Phdrs
    // Text Phdr
    Elf64_Phdr phdr_text;
    memset(&phdr_text, 0, sizeof(phdr_text));
    phdr_text.p_type = PT_LOAD;
    phdr_text.p_flags = PF_R | PF_X;
    phdr_text.p_vaddr = sections.base_address; 
    phdr_text.p_paddr = sections.base_address;
    phdr_text.p_align = PAGE_SIZE;
    
    // Rodata Phdr
    Elf64_Phdr phdr_rodata;
    memset(&phdr_rodata, 0, sizeof(phdr_rodata));
    phdr_rodata.p_type = PT_LOAD;
    phdr_rodata.p_flags = PF_R;
    phdr_rodata.p_vaddr = sections.rodata_start_addr;
    phdr_rodata.p_paddr = sections.rodata_start_addr;
    phdr_rodata.p_align = PAGE_SIZE;
    
    // Data Phdr
    Elf64_Phdr phdr_data;
    memset(&phdr_data, 0, sizeof(phdr_data));
    phdr_data.p_type = PT_LOAD;
    phdr_data.p_flags = PF_R | PF_W;
    phdr_data.p_vaddr = sections.data_start_addr;
    phdr_data.p_paddr = sections.data_start_addr;
    phdr_data.p_align = PAGE_SIZE;

    phdrs.push_back(phdr_text);
    if (sections.merged_rodata.size() > 0) phdrs.push_back(phdr_rodata);
    if (sections.merged_data.size() > 0 || sections.bss_size > 0) phdrs.push_back(phdr_data);

    ehdr.e_phnum = phdrs.size();

    // Calculate file offsets
    uint64_t offset = sizeof(Elf64_Ehdr) + phdrs.size() * sizeof(Elf64_Phdr);
    
    uint64_t text_file_offset = offset;
    padding_text = (sections.text_start_addr % PAGE_SIZE) - (text_file_offset % PAGE_SIZE);
    if ((int64_t)padding_text < 0) padding_text += PAGE_SIZE;
    text_file_offset += padding_text;
    
    // Update Text Phdr
    phdrs[0].p_offset = 0;
    phdrs[0].p_filesz = text_file_offset + sections.merged_text.size();
    phdrs[0].p_memsz = text_file_offset + sections.merged_text.size();
    
    uint64_t rodata_file_offset = text_file_offset + sections.merged_text.size();
    
    // Update Rodata Phdr
    int rodata_idx = -1;
    for(size_t i=0; i<phdrs.size(); ++i) {
        if (phdrs[i].p_flags == PF_R && phdrs[i].p_vaddr == sections.rodata_start_addr) rodata_idx = i;
    }

    if (rodata_idx != -1) {
        uint64_t padding_rodata = (sections.rodata_start_addr % PAGE_SIZE) - (rodata_file_offset % PAGE_SIZE);
        if ((int64_t)padding_rodata < 0) padding_rodata += PAGE_SIZE;
        rodata_file_offset += padding_rodata;
        
        phdrs[rodata_idx].p_offset = rodata_file_offset;
        phdrs[rodata_idx].p_filesz = sections.merged_rodata.size();
        phdrs[rodata_idx].p_memsz = sections.merged_rodata.size();
    }
    
    uint64_t data_file_offset = rodata_file_offset + (rodata_idx != -1 ? sections.merged_rodata.size() : 0);
    
    // Update Data Phdr
    int data_idx = -1;
    for(size_t i=0; i<phdrs.size(); ++i) {
        if ((phdrs[i].p_flags & PF_W) && phdrs[i].p_vaddr == sections.data_start_addr) data_idx = i;
    }

     if (data_idx != -1) {
        uint64_t padding_data = (sections.data_start_addr % PAGE_SIZE) - (data_file_offset % PAGE_SIZE);
        if ((int64_t)padding_data < 0) padding_data += PAGE_SIZE;
        data_file_offset += padding_data;
        
        phdrs[data_idx].p_offset = data_file_offset;
        phdrs[data_idx].p_filesz = sections.merged_data.size();
        phdrs[data_idx].p_memsz = sections.merged_data.size() + sections.bss_size;
    }
    
    // Section Headers
    uint64_t shoff = data_file_offset + (data_idx != -1 ? sections.merged_data.size() : 0);
    if (shoff % 8 != 0) shoff += 8 - (shoff % 8);
    
    ehdr.e_shoff = shoff;
    
    shdrs.resize(8);
    memset(shdrs.data(), 0, sizeof(Elf64_Shdr) * 8);
    
    // 1: .text
    shdrs[1].sh_name = 1; 
    shdrs[1].sh_type = SHT_PROGBITS;
    shdrs[1].sh_flags = SHF_ALLOC | SHF_EXECINSTR;
    shdrs[1].sh_addr = sections.text_start_addr;
    shdrs[1].sh_offset = text_file_offset;
    shdrs[1].sh_size = sections.merged_text.size();
    shdrs[1].sh_addralign = DEFAULT_TEXT_ALIGN;
    
    // 2: .rodata
    shdrs[2].sh_name = 7;
    shdrs[2].sh_type = SHT_PROGBITS;
    shdrs[2].sh_flags = SHF_ALLOC;
    shdrs[2].sh_addr = sections.rodata_start_addr;
    shdrs[2].sh_offset = rodata_file_offset;
    shdrs[2].sh_size = sections.merged_rodata.size();
    shdrs[2].sh_addralign = DEFAULT_DATA_ALIGN;
    
    // 3: .data
    shdrs[3].sh_name = 15;
    shdrs[3].sh_type = SHT_PROGBITS;
    shdrs[3].sh_flags = SHF_ALLOC | SHF_WRITE;
    shdrs[3].sh_addr = sections.data_start_addr;
    shdrs[3].sh_offset = data_file_offset;
    shdrs[3].sh_size = sections.merged_data.size();
    shdrs[3].sh_addralign = DEFAULT_DATA_ALIGN;
    
    // 4: .bss
    shdrs[4].sh_name = 21;
    shdrs[4].sh_type = SHT_NOBITS;
    shdrs[4].sh_flags = SHF_ALLOC | SHF_WRITE;
    shdrs[4].sh_addr = sections.bss_start_addr;
    shdrs[4].sh_offset = data_file_offset + sections.merged_data.size();
    shdrs[4].sh_size = sections.bss_size;
    shdrs[4].sh_addralign = DEFAULT_DATA_ALIGN;
    
    // 5: .symtab
    uint64_t symtab_offset = shoff + sizeof(Elf64_Shdr) * 8;
    shdrs[5].sh_name = 26;
    shdrs[5].sh_type = SHT_SYMTAB;
    shdrs[5].sh_link = 6; 
    shdrs[5].sh_info = 1; 
    shdrs[5].sh_entsize = sizeof(Elf64_Sym);
    shdrs[5].sh_offset = symtab_offset;
    shdrs[5].sh_size = symbols.output_symtab.size() * sizeof(Elf64_Sym);
    shdrs[5].sh_addralign = 8;
    
    // 6: .strtab
    uint64_t strtab_offset = symtab_offset + shdrs[5].sh_size;
    shdrs[6].sh_name = 34;
    shdrs[6].sh_type = SHT_STRTAB;
    shdrs[6].sh_offset = strtab_offset;
    shdrs[6].sh_size = symbols.output_strtab.size();
    shdrs[6].sh_addralign = 1;
    
    // 7: .shstrtab
    uint64_t shstrtab_offset = strtab_offset + shdrs[6].sh_size;
    shdrs[7].sh_name = 42;
    shdrs[7].sh_type = SHT_STRTAB;
    shdrs[7].sh_offset = shstrtab_offset;
    shdrs[7].sh_size = 0; // Will be set after generation
    shdrs[7].sh_addralign = 1;

    // Generate .shstrtab and update sh_name indices
    shstrtab.clear();
    shstrtab.push_back(0);

    auto add_string = [&](const std::string& s) -> uint32_t {
         uint32_t idx = shstrtab.size();
         shstrtab.insert(shstrtab.end(), s.begin(), s.end());
         shstrtab.push_back(0);
         return idx;
    };

    shdrs[1].sh_name = add_string(".text");
    shdrs[2].sh_name = add_string(".rodata");
    shdrs[3].sh_name = add_string(".data");
    shdrs[4].sh_name = add_string(".bss");
    shdrs[5].sh_name = add_string(".symtab");
    shdrs[6].sh_name = add_string(".strtab");
    shdrs[7].sh_name = add_string(".shstrtab");

    shdrs[7].sh_size = shstrtab.size();
}
