#include "relocation.h"
#include <iostream>
#include <cstring>
#include "../Support/elf_common.h"

Relocator::Relocator(SectionManager& sec_mgr, SymbolTable& sym_tab) 
    : section_manager(sec_mgr), symbol_table(sym_tab) {}

uint64_t Relocator::get_symbol_value(const ObjectFile* obj, int sym_idx) {
    if (sym_idx < 0 || (size_t)sym_idx >= obj->symbols.size()) return 0;
    const auto& sym = obj->symbols[sym_idx];
    std::string name = obj->symbol_names[sym_idx];
    
    if (sym.st_shndx != SHN_UNDEF) {
        // Local or defined symbol
        if (ELF64_ST_BIND(sym.st_info) == STB_GLOBAL) {
             if (symbol_table.has_symbol(name)) return symbol_table.get_addr(name);
        }
        
        // Local symbol
        if (sym.st_shndx < obj->sections.size()) {
             auto& sec = obj->sections[sym.st_shndx];
             return sec.output_base_addr + sym.st_value;
        }
    } else {
        // Undefined, look in global
        if (symbol_table.has_symbol(name)) return symbol_table.get_addr(name);
    }
    return 0;
}

void Relocator::apply(const std::vector<ObjectFile*>& objects) {
    // Map: Address -> Value (S + A - P) of the HI20 reloc
    std::map<uint64_t, uint64_t> hi20_values;

    // First pass: Calculate HI20 values
    for (auto obj : objects) {
        for (auto const& [shndx, relas] : obj->relocations) {
            auto& sec = obj->sections[shndx];
            // Skip sections not mapped to output
            if (sec.output_section_id == OutputSectionId::None) continue;

            for (const auto& rela : relas) {
                uint32_t type = ELF64_R_TYPE(rela.r_info);
                if (type == R_RISCV_PCREL_HI20) {
                    uint32_t sym_idx = ELF64_R_SYM(rela.r_info);
                    uint64_t S = get_symbol_value(obj, sym_idx);
                    uint64_t P = sec.output_base_addr + rela.r_offset;
                    uint64_t A = rela.r_addend;
                    hi20_values[P] = S + A - P;
                }
            }
        }
    }

    // Apply relocations
    for (auto obj : objects) {
        for (auto const& [shndx, relas] : obj->relocations) {
            auto& sec = obj->sections[shndx];
            
            // Skip sections not mapped to output
            if (sec.output_section_id == OutputSectionId::None) continue;

            std::vector<uint8_t>* target_buf = nullptr;
            
            switch (sec.output_section_id) {
                case OutputSectionId::Text: target_buf = &section_manager.merged_text; break;
                case OutputSectionId::Data: target_buf = &section_manager.merged_data; break;
                case OutputSectionId::Rodata: target_buf = &section_manager.merged_rodata; break;
                default: continue;
            }
            
            uint64_t buf_offset = sec.output_offset;

            for (const auto& rela : relas) {
                uint32_t type = ELF64_R_TYPE(rela.r_info);
                uint32_t sym_idx = ELF64_R_SYM(rela.r_info);
                uint64_t S = get_symbol_value(obj, sym_idx);
                
                uint64_t P = sec.output_base_addr + rela.r_offset;
                uint64_t A = rela.r_addend;
                
                uint32_t* instr_ptr = (uint32_t*)(target_buf->data() + buf_offset + rela.r_offset);
                uint32_t instr = *instr_ptr;

                switch (type) {
                    case R_RISCV_CALL:
                    case R_RISCV_CALL_PLT: {
                        int64_t offset = S + A - P;
                        uint32_t hi20 = (offset + 0x800) >> 12;
                        uint32_t lo12 = offset & 0xFFF;
                        *instr_ptr = (hi20 << 12) | (1 << 7) | 0x17;
                        uint32_t* next_instr = instr_ptr + 1;
                        *next_instr = (lo12 << 20) | (1 << 15) | (0 << 12) | (1 << 7) | 0x67;
                        break;
                    }
                    case R_RISCV_BRANCH: {
                        int64_t offset = S + A - P;
                        if (offset < -4096 || offset > 4094) {
                            std::cerr << "Branch out of range" << std::endl;
                        }
                        uint32_t imm12 = (offset >> 12) & 1;
                        uint32_t imm11 = (offset >> 11) & 1;
                        uint32_t imm10_5 = (offset >> 5) & 0x3F;
                        uint32_t imm4_1 = (offset >> 1) & 0xF;
                        instr &= 0x1FFF07F;
                        instr |= (imm12 << 31) | (imm10_5 << 25) | (imm4_1 << 8) | (imm11 << 7);
                        *instr_ptr = instr;
                        break;
                    }
                    case R_RISCV_JAL: {
                        int64_t offset = S + A - P;
                        uint32_t imm20 = (offset >> 20) & 1;
                        uint32_t imm10_1 = (offset >> 1) & 0x3FF;
                        uint32_t imm11 = (offset >> 11) & 1;
                        uint32_t imm19_12 = (offset >> 12) & 0xFF;
                        instr &= 0xFFF; 
                        instr |= (imm20 << 31) | (imm10_1 << 21) | (imm11 << 20) | (imm19_12 << 12);
                        *instr_ptr = instr;
                        break;
                    }
                    case R_RISCV_PCREL_HI20: {
                        int64_t offset = S + A - P;
                        uint32_t hi20 = (offset + 0x800) >> 12;
                        instr &= 0xFFF;
                        instr |= (hi20 << 12);
                        *instr_ptr = instr;
                        break;
                    }
                    case R_RISCV_PCREL_LO12_I: {
                        uint64_t auipc_addr = S + A; 
                        if (hi20_values.find(auipc_addr) != hi20_values.end()) {
                            int64_t offset = hi20_values[auipc_addr];
                            uint32_t lo12 = offset & 0xFFF;
                            instr &= 0xFFFFF; 
                            instr |= (lo12 << 20);
                            *instr_ptr = instr;
                        }
                        break;
                    }
                }
            }
        }
    }
}
