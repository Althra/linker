#pragma once
#include <elf.h>
#include <cstdint>
#include <vector>
#include <string>

// Ensure RISC-V constants are defined if the system elf.h is old
#ifndef EM_RISCV
#define EM_RISCV 243
#endif

#ifndef R_RISCV_BRANCH
#define R_RISCV_BRANCH 16
#endif
#ifndef R_RISCV_JAL
#define R_RISCV_JAL 17
#endif
#ifndef R_RISCV_CALL
#define R_RISCV_CALL 18
#endif
#ifndef R_RISCV_PCREL_HI20
#define R_RISCV_PCREL_HI20 23
#endif
#ifndef R_RISCV_PCREL_LO12_I
#define R_RISCV_PCREL_LO12_I 24
#endif
#ifndef R_RISCV_PCREL_LO12_S
#define R_RISCV_PCREL_LO12_S 25
#endif
#ifndef R_RISCV_CALL_PLT
#define R_RISCV_CALL_PLT 19
#endif

const uint64_t PAGE_SIZE = 0x1000;
const uint64_t DEFAULT_TEXT_ALIGN = 16;
const uint64_t DEFAULT_DATA_ALIGN = 4;

// Helper to align values
inline uint64_t align_to(uint64_t val, uint64_t align) {
    if (align == 0) return val;
    return (val + align - 1) & ~(align - 1);
}
