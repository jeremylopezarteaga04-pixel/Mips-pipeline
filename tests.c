#include "mips.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c,msg) do { if (!(c)) { printf("FAIL: %s\n", msg); exit(1); } } while (0)

static void test_fetch(void){
    MipsCPU c; mips_init(&c); uint32_t p[]={0x12345678,0xABCDEF01}; mips_load_program(&c,p,2);
    IFID a=instruction_fetch(&c,0); CHECK(a.valid,"IF valido"); CHECK(a.instr==0x12345678u,"IF instruccion"); CHECK(a.pc_plus4==4,"PC+4");
    CHECK(!instruction_fetch(&c,8).valid,"IF fuera de programa");
    printf("PASS: Instruction Fetch + PC\n");
}

static void test_decode(void){
    MipsCPU c; mips_init(&c); c.regs[8]=7; c.regs[9]=3;
    IFID in={true,enc_r(8,9,10,0x20),0,4}; IDEX d=instruction_decode(&c,in);
    CHECK(d.op==OP_ADD && d.rs==8 && d.rt==9 && d.rd==10,"Decode tipo R");
    in.instr=enc_i(0x08,8,9,-5); d=instruction_decode(&c,in); CHECK(d.op==OP_ADDI && d.imm==-5,"Decode tipo I/sign extension");
    in.instr=enc_j(0x02,25); d=instruction_decode(&c,in); CHECK(d.op==OP_J && d.jump_index==25,"Decode tipo J");
    printf("PASS: Instruction Decode\n");
}

static void test_alu(void){
    IDEX x={0}; x.valid=true; x.rs=8; x.rt=9; x.rd=10; x.rs_val=10; x.rt_val=3; x.pc_plus4=100;
    x.op=OP_ADD; CHECK(alu_execute(x).alu_result==13,"ADD");
    x.op=OP_SUB; CHECK(alu_execute(x).alu_result==7,"SUB");
    x.op=OP_AND; CHECK(alu_execute(x).alu_result==(10&3),"AND");
    x.op=OP_OR; CHECK(alu_execute(x).alu_result==(10|3),"OR");
    x.op=OP_NOR; CHECK(alu_execute(x).alu_result==~(10|3),"NOR");
    x.op=OP_XOR; CHECK(alu_execute(x).alu_result==(10^3),"XOR");
    x.op=OP_ADDI; x.imm=-4; CHECK(alu_execute(x).alu_result==6,"ADDI");
    x.op=OP_BEQ; x.rs_val=5; x.rt_val=5; x.imm=2; EXMEM y=alu_execute(x); CHECK(y.control_taken && y.control_target==108,"BEQ");
    x.op=OP_BNE; x.rt_val=7; CHECK(alu_execute(x).control_taken,"BNE");
    x.op=OP_JR; x.rs_val=64; y=alu_execute(x); CHECK(y.control_taken && y.control_target==64,"JR");
    printf("PASS: ALU / Execute\n");
}

static void test_memory(void){
    MipsCPU c; mips_init(&c); EXMEM x={0}; x.valid=true; x.op=OP_SW; x.mem_write=true; x.alu_result=8; x.store_value=99;
    memory_access(&c,x); CHECK(c.data_memory[2]==99 && !c.error,"SW");
    x.op=OP_LW; x.mem_write=false; x.mem_read=true; x.mem_to_reg=true; x.reg_write=true; x.dest=8; MEMWB y=memory_access(&c,x); CHECK(y.mem_data==99,"LW");
    printf("PASS: Memory\n");
}

static void test_writeback(void){
    MipsCPU c; mips_init(&c); MEMWB x={0}; x.valid=true; x.reg_write=true; x.dest=8; x.alu_result=15;
    write_back(&c,x); CHECK(c.regs[8]==15,"WB ALU");
    x.dest=9; x.mem_to_reg=true; x.mem_data=77; write_back(&c,x); CHECK(c.regs[9]==77,"WB LW");
    x.dest=0; x.mem_data=123; write_back(&c,x); CHECK(c.regs[0]==0,"Proteccion $zero");
    printf("PASS: Write Back\n");
}

static void test_system(void){
    MipsCPU c; mips_init(&c);
    uint32_t p[]={
        enc_i(0x08,0,8,5), enc_i(0x08,0,9,10), enc_r(8,9,10,0x20),
        enc_i(0x2B,0,10,0), enc_i(0x23,0,11,0), enc_i(0x04,10,11,1),
        enc_r(9,8,12,0x22), enc_r(10,11,13,0x26)
    };
    mips_load_program(&c,p,sizeof(p)/sizeof(p[0])); mips_run(&c,100);
    CHECK(!c.error,"Sistema sin error"); CHECK(c.regs[8]==5,"t0=5"); CHECK(c.regs[9]==10,"t1=10"); CHECK(c.regs[10]==15,"t2=15");
    CHECK(c.data_memory[0]==15,"Mem[0]=15"); CHECK(c.regs[11]==15,"t3=15"); CHECK(c.regs[12]==0,"SUB fue saltado");
    CHECK(c.stalls>=1,"stall load-use"); CHECK(c.flushes>=1,"flush branch");
    printf("PASS: Test integral con vectores de prueba\n");
}

int main(void){
    test_fetch(); test_decode(); test_alu(); test_memory(); test_writeback(); test_system();
    printf("\nTODOS LOS TESTS PASARON.\n");
    return 0;
}
