#include "mips.h"
#include <stdio.h>

int main(void) {
    MipsCPU cpu;
    mips_init(&cpu);

    /* Programa demo:
       addi $t0,$zero,5
       addi $t1,$zero,10
       add  $t2,$t0,$t1
       sw   $t2,0($zero)
       lw   $t3,0($zero)
       beq  $t2,$t3,1   ; salta SUB
       sub  $t4,$t1,$t0
       xor  $t5,$t2,$t3
    */
    uint32_t program[] = {
        enc_i(0x08, 0, 8, 5),
        enc_i(0x08, 0, 9, 10),
        enc_r(8, 9, 10, 0x20),
        enc_i(0x2B, 0, 10, 0),
        enc_i(0x23, 0, 11, 0),
        enc_i(0x04, 10, 11, 1),
        enc_r(9, 8, 12, 0x22),
        enc_r(10, 11, 13, 0x26)
    };

    mips_load_program(&cpu, program, sizeof(program)/sizeof(program[0]));
    printf("Simulador MIPS 32 bits - Harvard - Pipeline 5 etapas\n\n");

    while (!mips_done(&cpu) && cpu.cycles < 100) {
        pipeline_cycle(&cpu);
        print_pipeline(&cpu);
    }

    if (cpu.error) {
        printf("ERROR: %s\n", cpu.error_msg);
        return 1;
    }

    printf("\nRegistros finales:\n");
    print_registers(&cpu);
    printf("\nMem[0] = %d\n", cpu.data_memory[0]);
    printf("Ciclos=%llu, retiradas=%llu, stalls=%llu, flushes=%llu\n",
           (unsigned long long)cpu.cycles,
           (unsigned long long)cpu.retired,
           (unsigned long long)cpu.stalls,
           (unsigned long long)cpu.flushes);
    return 0;
}
