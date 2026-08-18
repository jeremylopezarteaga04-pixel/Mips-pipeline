#include "mips.h"
#include <stdio.h>
#include <string.h>

static void set_error(MipsCPU *cpu, const char *msg) {
    cpu->error = true;
    snprintf(cpu->error_msg, sizeof(cpu->error_msg), "%s", msg);
}

const char *op_name(Operation op) {
    switch (op) {
        case OP_NOP: return "NOP"; case OP_ADD: return "ADD"; case OP_SUB: return "SUB";
        case OP_ADDI: return "ADDI"; case OP_AND: return "AND"; case OP_OR: return "OR";
        case OP_NOR: return "NOR"; case OP_XOR: return "XOR"; case OP_LW: return "LW";
        case OP_SW: return "SW"; case OP_BEQ: return "BEQ"; case OP_BNE: return "BNE";
        case OP_J: return "J"; case OP_JR: return "JR"; default: return "INVALID";
    }
}

void mips_init(MipsCPU *cpu) {
    memset(cpu, 0, sizeof(*cpu));
}

void mips_load_program(MipsCPU *cpu, const uint32_t *program, size_t words) {
    if (words > MIPS_INSTR_WORDS) words = MIPS_INSTR_WORDS;
    memset(cpu->instruction_memory, 0, sizeof(cpu->instruction_memory));
    memcpy(cpu->instruction_memory, program, words * sizeof(uint32_t));
    cpu->program_words = words;
    cpu->pc = 0;
    cpu->if_id.valid = cpu->id_ex.valid = cpu->ex_mem.valid = cpu->mem_wb.valid = false;
    cpu->cycles = cpu->retired = cpu->stalls = cpu->flushes = cpu->branches_taken = 0;
    cpu->error = false;
    cpu->error_msg[0] = '\0';
}

/* 1) IF + PC: PC [31:0] -> instruccion [31:0], PC+4 [31:0] */
IFID instruction_fetch(const MipsCPU *cpu, uint32_t pc) {
    IFID out = {0};
    if ((pc & 3u) != 0u) return out;
    size_t index = pc / 4u;
    if (index >= cpu->program_words || index >= MIPS_INSTR_WORDS) return out;
    out.valid = true;
    out.instr = cpu->instruction_memory[index];
    out.pc = pc;
    out.pc_plus4 = pc + 4u;
    return out;
}

static Operation decode_op(uint8_t opcode, uint8_t funct) {
    if (opcode == 0x00) {
        switch (funct) {
            case 0x20: return OP_ADD; case 0x22: return OP_SUB; case 0x24: return OP_AND;
            case 0x25: return OP_OR; case 0x27: return OP_NOR; case 0x26: return OP_XOR;
            case 0x08: return OP_JR; default: return OP_INVALID;
        }
    }
    switch (opcode) {
        case 0x08: return OP_ADDI; case 0x23: return OP_LW; case 0x2B: return OP_SW;
        case 0x04: return OP_BEQ; case 0x05: return OP_BNE; case 0x02: return OP_J;
        default: return OP_INVALID;
    }
}

/* 2) ID: instr [31:0] -> opcode[5:0], rs/rt/rd[4:0], imm[15:0] extendido a 32 */
IDEX instruction_decode(const MipsCPU *cpu, IFID in) {
    IDEX out = {0};
    if (!in.valid) return out;
    uint32_t x = in.instr;
    uint8_t opcode = (uint8_t)((x >> 26) & 0x3F);
    uint8_t funct = (uint8_t)(x & 0x3F);
    out.valid = true;
    out.op = decode_op(opcode, funct);
    out.pc = in.pc;
    out.pc_plus4 = in.pc_plus4;
    out.rs = (uint8_t)((x >> 21) & 0x1F);
    out.rt = (uint8_t)((x >> 16) & 0x1F);
    out.rd = (uint8_t)((x >> 11) & 0x1F);
    out.imm = (int32_t)(int16_t)(x & 0xFFFF);
    out.jump_index = x & 0x03FFFFFFu;
    out.rs_val = cpu->regs[out.rs];
    out.rt_val = cpu->regs[out.rt];
    return out;
}

static uint8_t destination_of(IDEX in) {
    switch (in.op) {
        case OP_ADD: case OP_SUB: case OP_AND: case OP_OR: case OP_NOR: case OP_XOR:
            return in.rd;
        case OP_ADDI: case OP_LW:
            return in.rt;
        default:
            return 0;
    }
}

/* 3) EX/ALU: operandos [31:0] + operacion -> resultado [31:0], branch/jump target [31:0] */
EXMEM alu_execute(IDEX in) {
    EXMEM out = {0};
    if (!in.valid) return out;
    out.valid = true;
    out.op = in.op;
    out.dest = destination_of(in);
    out.store_value = in.rt_val;

    switch (in.op) {
        case OP_ADD: out.alu_result = in.rs_val + in.rt_val; out.reg_write = true; break;
        case OP_SUB: out.alu_result = in.rs_val - in.rt_val; out.reg_write = true; break;
        case OP_ADDI: out.alu_result = in.rs_val + in.imm; out.reg_write = true; break;
        case OP_AND: out.alu_result = in.rs_val & in.rt_val; out.reg_write = true; break;
        case OP_OR: out.alu_result = in.rs_val | in.rt_val; out.reg_write = true; break;
        case OP_NOR: out.alu_result = ~(in.rs_val | in.rt_val); out.reg_write = true; break;
        case OP_XOR: out.alu_result = in.rs_val ^ in.rt_val; out.reg_write = true; break;
        case OP_LW:
            out.alu_result = in.rs_val + in.imm; out.reg_write = true; out.mem_read = true; out.mem_to_reg = true; break;
        case OP_SW:
            out.alu_result = in.rs_val + in.imm; out.mem_write = true; break;
        case OP_BEQ:
            out.control_taken = (in.rs_val == in.rt_val);
            out.control_target = in.pc_plus4 + ((uint32_t)(in.imm << 2));
            break;
        case OP_BNE:
            out.control_taken = (in.rs_val != in.rt_val);
            out.control_target = in.pc_plus4 + ((uint32_t)(in.imm << 2));
            break;
        case OP_J:
            out.control_taken = true;
            out.control_target = (in.pc_plus4 & 0xF0000000u) | (in.jump_index << 2);
            break;
        case OP_JR:
            out.control_taken = true;
            out.control_target = (uint32_t)in.rs_val;
            break;
        default:
            out.valid = false;
            break;
    }
    return out;
}

/* 4) MEM: direccion [31:0], dato SW [31:0] -> dato LW [31:0] */
MEMWB memory_access(MipsCPU *cpu, EXMEM in) {
    MEMWB out = {0};
    if (!in.valid) return out;
    out.valid = true;
    out.op = in.op;
    out.dest = in.dest;
    out.alu_result = in.alu_result;
    out.reg_write = in.reg_write;
    out.mem_to_reg = in.mem_to_reg;

    if (in.mem_read || in.mem_write) {
        if ((in.alu_result & 3) != 0) {
            set_error(cpu, "Acceso a memoria no alineado (se requieren palabras de 32 bits)");
            out.valid = false;
            return out;
        }
        int32_t word = in.alu_result / 4;
        if (word < 0 || word >= MIPS_DATA_WORDS) {
            set_error(cpu, "Direccion de memoria de datos fuera de rango");
            out.valid = false;
            return out;
        }
        if (in.mem_read) out.mem_data = cpu->data_memory[word];
        if (in.mem_write) cpu->data_memory[word] = in.store_value;
    }
    return out;
}

/* 5) WB: valor ALU/MEM [31:0] + indice destino [4:0] -> Register File */
void write_back(MipsCPU *cpu, MEMWB in) {
    if (!in.valid) return;
    if (in.reg_write && in.dest != 0) {
        cpu->regs[in.dest] = in.mem_to_reg ? in.mem_data : in.alu_result;
    }
    cpu->regs[0] = 0;
    cpu->retired++;
}

static bool uses_rs(Operation op) {
    return op != OP_J && op != OP_NOP && op != OP_INVALID;
}

static bool uses_rt(Operation op) {
    switch (op) {
        case OP_ADD: case OP_SUB: case OP_AND: case OP_OR: case OP_NOR: case OP_XOR:
        case OP_SW: case OP_BEQ: case OP_BNE: return true;
        default: return false;
    }
}

static uint8_t idex_dest(const IDEX *x) { return destination_of(*x); }

static bool load_use_hazard(const IDEX *older, const IDEX *younger) {
    if (!older->valid || older->op != OP_LW || !younger->valid) return false;
    uint8_t d = idex_dest(older);
    if (d == 0) return false;
    return (uses_rs(younger->op) && younger->rs == d) || (uses_rt(younger->op) && younger->rt == d);
}

static int32_t forwarded_value(int32_t original, uint8_t reg, const EXMEM *ex, const MEMWB *wb) {
    if (reg == 0) return 0;
    /* EX/MEM puede reenviar ALU, pero no un LW antes de MEM. */
    if (ex->valid && ex->reg_write && !ex->mem_to_reg && ex->dest == reg && ex->dest != 0)
        return ex->alu_result;
    if (wb->valid && wb->reg_write && wb->dest == reg && wb->dest != 0)
        return wb->mem_to_reg ? wb->mem_data : wb->alu_result;
    return original;
}

static void apply_forwarding(IDEX *x, const EXMEM *ex, const MEMWB *wb) {
    if (!x->valid) return;
    if (uses_rs(x->op)) x->rs_val = forwarded_value(x->rs_val, x->rs, ex, wb);
    if (uses_rt(x->op)) x->rt_val = forwarded_value(x->rt_val, x->rt, ex, wb);
}

bool mips_done(const MipsCPU *cpu) {
    bool no_more_fetch = (cpu->pc / 4u) >= cpu->program_words;
    bool empty = !cpu->if_id.valid && !cpu->id_ex.valid && !cpu->ex_mem.valid && !cpu->mem_wb.valid;
    return (no_more_fetch && empty) || cpu->error;
}

void pipeline_cycle(MipsCPU *cpu) {
    if (cpu->error) return;
    cpu->cycles++;

    IFID old_if = cpu->if_id;
    IDEX old_id = cpu->id_ex;
    EXMEM old_ex = cpu->ex_mem;
    MEMWB old_mem = cpu->mem_wb;

    /* WB y MEM de instrucciones mas antiguas */
    write_back(cpu, old_mem);
    MEMWB next_mem = memory_access(cpu, old_ex);
    if (cpu->error) { cpu->mem_wb = next_mem; return; }

    /* EX con forwarding */
    IDEX ex_input = old_id;
    apply_forwarding(&ex_input, &old_ex, &old_mem);
    EXMEM next_ex = alu_execute(ex_input);

    /* Decode preliminar para detectar load-use */
    IDEX decoded = instruction_decode(cpu, old_if);
    bool stall = load_use_hazard(&old_id, &decoded);

    IFID next_if = {0};
    IDEX next_id = {0};
    uint32_t next_pc = cpu->pc;

    if (next_ex.valid && next_ex.control_taken) {
        next_pc = next_ex.control_target;
        next_if.valid = false;
        next_id.valid = false;
        cpu->flushes++;
        cpu->branches_taken++;
    } else if (stall) {
        next_if = old_if;       /* congelar IF/ID */
        next_id.valid = false;  /* insertar bubble */
        next_pc = cpu->pc;      /* congelar PC */
        cpu->stalls++;
    } else {
        next_id = decoded;
        next_if = instruction_fetch(cpu, cpu->pc);
        if (next_if.valid) next_pc = cpu->pc + 4u;
    }

    cpu->mem_wb = next_mem;
    cpu->ex_mem = next_ex;
    cpu->id_ex = next_id;
    cpu->if_id = next_if;
    cpu->pc = next_pc;
    cpu->regs[0] = 0;
}

void mips_run(MipsCPU *cpu, uint64_t max_cycles) {
    while (!mips_done(cpu) && cpu->cycles < max_cycles) pipeline_cycle(cpu);
    if (!mips_done(cpu) && cpu->cycles >= max_cycles)
        set_error(cpu, "Se alcanzo el limite maximo de ciclos");
}

void print_registers(const MipsCPU *cpu) {
    for (int i = 0; i < MIPS_REG_COUNT; ++i) {
        printf("$%02d = %11d%s", i, cpu->regs[i], (i % 4 == 3) ? "\n" : "   ");
    }
}

void print_pipeline(const MipsCPU *cpu) {
    printf("Ciclo %-4llu | PC=%-4u | IF:%s | ID:%s | EX:%s | MEM:%s\n",
           (unsigned long long)cpu->cycles, cpu->pc,
           cpu->if_id.valid ? "INST" : "-",
           cpu->id_ex.valid ? op_name(cpu->id_ex.op) : "-",
           cpu->ex_mem.valid ? op_name(cpu->ex_mem.op) : "-",
           cpu->mem_wb.valid ? op_name(cpu->mem_wb.op) : "-");
}

uint32_t enc_r(uint8_t rs, uint8_t rt, uint8_t rd, uint8_t funct) {
    return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | funct;
}
uint32_t enc_i(uint8_t opcode, uint8_t rs, uint8_t rt, int16_t imm) {
    return ((uint32_t)opcode << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint16_t)imm;
}
uint32_t enc_j(uint8_t opcode, uint32_t index26) {
    return ((uint32_t)opcode << 26) | (index26 & 0x03FFFFFFu);
}
