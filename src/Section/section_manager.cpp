#include "section_manager.h"
#include <iostream>

void SectionManager::merge(const std::vector<ObjectFile*>& objects) {
    // We need 3 segments based on permissions:
    // 1. PT_LOAD [RX] : .text
    // 2. PT_LOAD [R]  : .rodata
    // 3. PT_LOAD [RW] : .data + .bss
    const uint64_t HEADER_SIZE = sizeof(Elf64_Ehdr) + 3 * sizeof(Elf64_Phdr);
    
    uint64_t current_addr = base_address + HEADER_SIZE;
    
    // Helper lambda for merging
    auto merge_helper = [&](std::vector<uint8_t>& dest_buf, 
                           uint64_t& section_start_addr,
                           const std::vector<std::string>& prefixes,
                           uint64_t section_align,
                           uint64_t internal_align,
                           OutputSectionId section_id) {
        
        section_start_addr = align_to(current_addr, section_align);
        current_addr = section_start_addr;

        for (auto obj : objects) {
            for (auto& sec : obj->sections) {
                bool match = false;
                for (const auto& prefix : prefixes) {
                    if (sec.name.rfind(prefix, 0) == 0) {
                        match = true;
                        break;
                    }
                }

                if (match) {
                    uint64_t aligned_offset = align_to(dest_buf.size(), internal_align);
                    uint64_t padding = aligned_offset - dest_buf.size();
                    if (padding > 0) dest_buf.insert(dest_buf.end(), padding, 0);

                    sec.output_offset = dest_buf.size();
                    sec.output_base_addr = current_addr + sec.output_offset;
                    sec.output_section_id = section_id;
                    dest_buf.insert(dest_buf.end(), sec.data, sec.data + sec.size);
                }
            }
        }
        current_addr += dest_buf.size();
    };

    // .text
    merge_helper(merged_text, text_start_addr, {".text"}, DEFAULT_TEXT_ALIGN, DEFAULT_TEXT_ALIGN, OutputSectionId::Text);

    // .rodata
    merge_helper(merged_rodata, rodata_start_addr, {".rodata", ".srodata"}, PAGE_SIZE, DEFAULT_DATA_ALIGN, OutputSectionId::Rodata);

    // .data
    merge_helper(merged_data, data_start_addr, {".data", ".sdata"}, PAGE_SIZE, DEFAULT_DATA_ALIGN, OutputSectionId::Data);

    // .bss (Special case as it has no buffer)
    bss_start_addr = align_to(current_addr, PAGE_SIZE);
    
    
    bss_start_addr = align_to(current_addr, DEFAULT_DATA_ALIGN);
    uint64_t bss_offset = 0;

    for (auto obj : objects) {
        for (auto& sec : obj->sections) {
            if (sec.name.rfind(".bss", 0) == 0 || sec.name.rfind(".sbss", 0) == 0) {
                uint64_t aligned_offset = align_to(bss_offset, DEFAULT_DATA_ALIGN);
                bss_offset = aligned_offset;

                sec.output_offset = bss_offset;
                sec.output_base_addr = bss_start_addr + bss_offset;
                sec.output_section_id = OutputSectionId::Bss;
                bss_offset += sec.size;
            }
        }
    }
    bss_size = bss_offset;
}
