; instr_timing: one block of 8 bytes per instruction, so that cycles_harness.cpp can run exactly one instruction
; of each kind and read how many clock cycles simavr charges for it. The order of the blocks must match the table
; in cycles_harness.cpp, which also checks the first opcode word of every block.
;
; Where a block holds more than the instruction under test, the extra instruction is only a branch target or a
; skipped instruction.

#define __SFR_OFFSET 0
#include <avr/io.h>

        .macro  block
        .balign 8
        .endm

        .section .text

        block
        nop                                 ;  0 NOP
        block
        ldi     r16, 1                      ;  1 LDI
        block
        mov     r16, r17                    ;  2 MOV
        block
        movw    r24, r26                    ;  3 MOVW
        block
        add     r16, r17                    ;  4 ADD
        block
        eor     r16, r17                    ;  5 EOR
        block
        inc     r16                         ;  6 INC
        block
        lsr     r16                         ;  7 LSR
        block
        swap    r16                         ;  8 SWAP
        block
        cpi     r16, 5                      ;  9 CPI
        block
        adiw    r24, 1                      ; 10 ADIW
        block
        sbiw    r24, 1                      ; 11 SBIW
        block
        mul     r16, r17                    ; 12 MUL
        block
        lds     r16, 0x0100                 ; 13 LDS
        block
        sts     0x0100, r16                 ; 14 STS
        block
        ld      r16, X                      ; 15 LD from X
        block
        st      X, r16                      ; 16 ST to X
        block
        push    r16                         ; 17 PUSH
        block
        pop     r16                         ; 18 POP
        block
        in      r16, SREG                   ; 19 IN
        block
        out     PORTB, r16                  ; 20 OUT
        block
        sbi     PORTB, 0                    ; 21 SBI
        block
        cbi     PORTB, 0                    ; 22 CBI
        block
        lpm     r16, Z                      ; 23 LPM
        block
        rjmp    1f                          ; 24 RJMP
1:      nop
        block
        jmp     1f                          ; 25 JMP
1:      nop
        block
        rcall   1f                          ; 26 RCALL
1:      nop
        block
        call    1f                          ; 27 CALL
1:      nop
        block
        ret                                 ; 28 RET
        block
        reti                                ; 29 RETI
        block
        brne    1f                          ; 30 BRNE, branch taken (Z clear)
1:      nop
        block
        brne    1f                          ; 31 BRNE, branch not taken (Z set)
1:      nop
        block
        sbrc    r16, 0                      ; 32 SBRC, skips one word (bit clear)
        nop
        nop
        block
        sbrc    r16, 0                      ; 33 SBRC, does not skip (bit set)
        nop
        nop
        block
        sbrc    r16, 0                      ; 34 SBRC, skips a two-word instruction (bit clear)
        lds     r17, 0x0100
        block
        cli                                 ; 35 CLI
        block
        sei                                 ; 36 SEI
