; blink: the smallest complete AVR assembly program for the ATmega328P, and a worked example of counting clock cycles.
;
; It toggles pin PB5 (Uno pin D13, which has the on-board LED) every 500.008 ms at 16 MHz, using only a counted
; delay loop. No timer, no interrupt, no vector table: the CPU starts at flash address 0 after reset, so the
; first instruction is the program.
;
; Cycle count between two toggles (ATmega328P: ldi 1, out 1, sbiw 2, dec 1, rjmp 2, brne 2 taken / 1 not taken):
;
;   inner loop   N times (sbiw 2 + brne 2), the last brne not taken            = 4N - 1
;   one pass     ldi r24 (1) + ldi r25 (1) + inner (4N - 1) + dec r22 (1) + brne (2, or 1 on the last pass)
;                = 4N + 4 on passes 1 to 31, and 4N + 3 on pass 32
;   32 passes    31 x (4N + 4) + (4N + 3) = 128N + 127
;   per toggle   ldi r22 (1) + 32 passes (128N + 127) + rjmp (2) + ldi r16 (1) + out (1) = 128N + 132
;
; With N = 62500 that is 8,000,132 cycles = 500.00825 ms. The harness test/assembly/cycles_harness.cpp measures it.

#define __SFR_OFFSET 0                      /* register names are I/O addresses, as `out` and `sbi` need */
#include <avr/io.h>

        .equ    N_INNER, 62500
        .equ    PASSES, 32

        .section .text

start:                                      ; flash address 0: where the CPU starts after reset
        sbi     DDRB, DDB5                  ; PB5 is an output (2 cycles)
loop:
        ldi     r16, 0x20                   ; bit 5 (1 cycle)
        out     PINB, r16                   ; writing 1 to a PINx bit toggles that PORTx bit (1 cycle): the LED flips
        ldi     r22, PASSES                 ; outer counter (1 cycle)
.Louter:
        ldi     r24, lo8(N_INNER)           ; 16-bit inner counter in r25:r24 (1 cycle)
        ldi     r25, hi8(N_INNER)           ; (1 cycle)
.Linner:
        sbiw    r24, 1                      ; count down (2 cycles)
        brne    .Linner                     ; loop until zero (2 cycles taken, 1 not taken)
        dec     r22                         ; (1 cycle)
        brne    .Louter                     ; (2 cycles taken, 1 not taken)
        rjmp    loop                        ; (2 cycles)
