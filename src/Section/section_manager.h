#pragma once
#include <vector>
#include <cstdint>
#include "../Support/elf_common.h"
#include "../Input/object_file.h"

class SectionManager {
public:
    std::vector<uint8_t> merged_text;
    std::vector<uint8_t> merged_data;
    std::vector<uint8_t> merged_rodata;
    uint64_t bss_size = 0;

    uint64_t base_address = 0x10000;
    uint64_t text_start_addr = 0;
    uint64_t rodata_start_addr = 0;
    uint64_t data_start_addr = 0;
    uint64_t bss_start_addr = 0;

    void set_base_address(uint64_t addr) { base_address = addr; }
    void merge(const std::vector<ObjectFile*>& objects);
};
