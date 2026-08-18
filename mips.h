#ifndef MIPS_H
#define MIPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MIPS_REG_COUNT 32
#define MIPS_INSTR_WORDS 256
#define MIPS_DATA_WORDS 256

typedef enum {
    OP_NOP = 0,
    OP_ADD, OP_SUB, OP_ADDI,
    OP_AND, OP_OR, OP_NOR, OP_XOR,
    OP_LW, OP_SW,
    OP_BEQ, OP_BNE,
    OP_J, OP_JR,
    OP_INVALID
} Operation;

typedef struct {
    bool valid;
    uint32_t instr;
    uint32_t pc;
    uint32_t pc_plus4;
} IFID;

typedef struct {
    bool valid;
    Operation op;
    uint32_t pc;
    uint32_t pc_plus4;
    uint8_t rs, rt, rd;
    int32_t imm;
    uint32_t jump_index;
    int32_t rs_val, rt_val;
} IDEX;

typedef struct {
    bool valid;
    Operation op;
    uint8_t dest;
    int32_t alu_result;
    int32_t store_value;
    bool reg_write;
    bool mem_read;
    bool mem_write;
    bool mem_to_reg;
    bool control_taken;
    uint32_t control_target;
} EXMEM;

typedef struct {
    bool valid;
    Operation op;
    uint8_t dest;
    int32_t alu_result;
    int32_t mem_data;
    bool reg_write;
    bool mem_to_reg;
} MEMWB;

typedef struct {
    uint32_t instruction_memory[MIPS_INSTR_WORDS];
    int32_t data_memory[MIPS_DATA_WORDS];
    int32_t regs[MIPS_REG_COUNT];
    uint32_t pc;
    size_t program_words;

    IFID if_id;
    IDEX id_ex;
    EXMEM ex_mem;
    MEMWB mem_wb;

    uint64_t cycles;
    uint64_t retired;
    uint64_t stalls;
    uint64_t flushes;
    uint64_t branches_taken;

    bool error;
    char error_msg[128];
} MipsCPU;

/* Cinco funciones principales del pipeline */
IFID instruction_fetch(const MipsCPU *cpu, uint32_t pc);
IDEX instruction_decode(const MipsCPU *cpu, IFID in);
EXMEM alu_execute(IDEX in);
MEMWB memory_access(MipsCPU *cpu, EXMEM in);
void write_back(MipsCPU *cpu, MEMWB in);

/* Control del simulador */
void mips_init(MipsCPU *cpu);
void mips_load_program(MipsCPU *cpu, const uint32_t *program, size_t words);
void pipeline_cycle(MipsCPU *cpu);
void mips_run(MipsCPU *cpu, uint64_t max_cycles);
bool mips_done(const MipsCPU *cpu);
void print_registers(const MipsCPU *cpu);
void print_pipeline(const MipsCPU *cpu);
const char *op_name(Operation op);

/* Helpers de codificacion usados por demo/tests */
uint32_t enc_r(uint8_t rs, uint8_t rt, uint8_t rd, uint8_t funct);
uint32_t enc_i(uint8_t opcode, uint8_t rs, uint8_t rt, int16_t imm);
uint32_t enc_j(uint8_t opcode, uint32_t index26);

#endif
