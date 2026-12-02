; timer_tick: Timer1 1 Hz tick versus millis() polling, ATmega328P at 16 MHz. A complete program with its own
; interrupt vector table, built to check test/simulations/sim_timer.cpp and sim_sampling.cpp on simulated hardware.
;
; Timer1 (CTC, prescaler 1024, OCR1A = 15624) matches every 1024 * 15625 = 16,000,000 CPU cycles = 1 s exactly.
; Mode is read once at start from the pins PD1:PD0 (a "jumper"; the harness drives them):
;
;   0  polling   Timer0 overflow interrupt keeps millis() the way the Arduino core does (1.024 ms per overflow,
;                with a fractional correction). Every pass the main loop asks `millis() - last >= 1000`.
;   1  interrupt The Timer1 compare interrupt sets a flag; every pass the main loop checks the flag.
;   2  sleep     Timer1 interrupt only; the main loop sleeps (idle). Nothing else runs, so the interrupt latency is
;                the same every time.
;
; The main loop mimics loop() of src/main.cpp: first check whether it is time to read (the "reading" toggles pin
; PB5), then spend a random 0.5 .. 9.9 ms of busy work (a pass), then repeat. The pass time is an assumption, as in
; sim_sampling.cpp. In modes 1 and 2 the Timer1 interrupt also toggles pin PB4 as its first instruction, so the
; harness can see exactly when the interrupt ran.
;
; Register use (main loop):  r12 = 148 (pass step), r13 = LFSR tap byte 0xB4, r14:r15 = LFSR state, r17 = mode.
; The LFSR is the 16-bit Galois LFSR of adc_oversample.S (taps 0xB400) and gives the random pass times.

#define __SFR_OFFSET 0                      /* register names are I/O addresses, as `in`, `out` and `sbi` need */
#include <avr/io.h>

        .equ    OCR1A_VALUE, 15624          ; 16 MHz / 1024 / (15624 + 1) = 1 Hz
        .equ    POLL_INTERVAL_MS, 1000
        .equ    PASS_BASE, 2000             ; busy-wait loop counts: 2000 * 4 cycles = 0.5 ms ...
        .equ    PASS_STEP, 148              ; ... plus up to 255 * 148 * 4 cycles = 9.4 ms more (total 0.5 .. 9.9 ms)

; ---- interrupt vector table: 26 vectors of 4 bytes (JMP). Unused vectors go to bad_irq. ----
        .section .vectors, "ax", @progbits
        jmp     main                        ;  0 RESET
        jmp     bad_irq                     ;  1 INT0
        jmp     bad_irq                     ;  2 INT1
        jmp     bad_irq                     ;  3 PCINT0
        jmp     bad_irq                     ;  4 PCINT1
        jmp     bad_irq                     ;  5 PCINT2
        jmp     bad_irq                     ;  6 WDT
        jmp     bad_irq                     ;  7 TIMER2_COMPA
        jmp     bad_irq                     ;  8 TIMER2_COMPB
        jmp     bad_irq                     ;  9 TIMER2_OVF
        jmp     bad_irq                     ; 10 TIMER1_CAPT
        jmp     tick_isr                    ; 11 TIMER1_COMPA
        jmp     bad_irq                     ; 12 TIMER1_COMPB
        jmp     bad_irq                     ; 13 TIMER1_OVF
        jmp     bad_irq                     ; 14 TIMER0_COMPA
        jmp     bad_irq                     ; 15 TIMER0_COMPB
        jmp     millis_isr                  ; 16 TIMER0_OVF
        jmp     bad_irq                     ; 17 SPI_STC
        jmp     bad_irq                     ; 18 USART_RX
        jmp     bad_irq                     ; 19 USART_UDRE
        jmp     bad_irq                     ; 20 USART_TX
        jmp     bad_irq                     ; 21 ADC
        jmp     bad_irq                     ; 22 EE_READY
        jmp     bad_irq                     ; 23 ANALOG_COMP
        jmp     bad_irq                     ; 24 TWI
        jmp     bad_irq                     ; 25 SPM_READY
bad_irq:                                    ; byte address 0x68: the harness fails if the program ever gets here
        rjmp    bad_irq

; ---- variables (SRAM) ----
        .section .bss
tick_flag:      .skip 1                     ; set by tick_isr, cleared by the main loop (mode 1)
last_ms:        .skip 4                     ; millis() at the last reading (mode 0)
millis_v:       .skip 4                     ; Arduino-style timer0_millis
fract_v:        .skip 1                     ; Arduino-style timer0_fract

        .section .text

; ---- Timer1 compare interrupt: marks itself on PB4, sets the flag ----
tick_isr:
        push    r16
        ldi     r16, 0x10
        out     PINB, r16                   ; writing 1 to a PIN bit toggles that PORT bit: the harness sees PB4
        in      r16, SREG
        push    r16
        ldi     r16, 1
        sts     tick_flag, r16
        pop     r16
        out     SREG, r16
        pop     r16
        reti

; ---- Timer0 overflow interrupt: millis() as in the Arduino core (wiring.c) ----
;   m += 1; f += 3; if (f >= 125) { f -= 125; m += 1; }    (1.024 ms per overflow, 3/125 ms fraction)
millis_isr:
        push    r16
        in      r16, SREG
        push    r16
        push    r22
        push    r23
        push    r24
        push    r25
        lds     r22, millis_v
        lds     r23, millis_v + 1
        lds     r24, millis_v + 2
        lds     r25, millis_v + 3
        lds     r16, fract_v
        subi    r22, 0xFF                   ; m += 1
        sbci    r23, 0xFF
        sbci    r24, 0xFF
        sbci    r25, 0xFF
        subi    r16, 0xFD                   ; f += 3
        cpi     r16, 125
        brlo    1f
        subi    r16, 125                    ; f -= 125
        subi    r22, 0xFF                   ; m += 1
        sbci    r23, 0xFF
        sbci    r24, 0xFF
        sbci    r25, 0xFF
1:      sts     fract_v, r16
        sts     millis_v, r22
        sts     millis_v + 1, r23
        sts     millis_v + 2, r24
        sts     millis_v + 3, r25
        pop     r25
        pop     r24
        pop     r23
        pop     r22
        pop     r16
        out     SREG, r16
        pop     r16
        reti

; ---- main ----
main:
        clr     r1
        ldi     r16, lo8(RAMEND)
        out     SPL, r16
        ldi     r16, hi8(RAMEND)
        out     SPH, r16
        sbi     DDRB, DDB5                  ; PB5: reading marker (output)
        sbi     DDRB, DDB4                  ; PB4: Timer1 interrupt marker (output)

        in      r17, PIND
        andi    r17, 3                      ; mode from PD1:PD0

        ldi     r16, 148
        mov     r12, r16                    ; pass step
        ldi     r16, 0xB4
        mov     r13, r16                    ; LFSR taps (high byte)
        ldi     r16, 0xE1
        mov     r14, r16
        ldi     r16, 0xAC
        mov     r15, r16                    ; LFSR seed 0xACE1

        ; Timer1: CTC (WGM12), prescaler 1024 (CS12 | CS10), TOP = OCR1A
        clr     r16
        sts     TCCR1A, r16
        ldi     r16, hi8(OCR1A_VALUE)
        sts     OCR1AH, r16
        ldi     r16, lo8(OCR1A_VALUE)
        sts     OCR1AL, r16
        ldi     r16, (1 << WGM12) | (1 << CS12) | (1 << CS10)
        sts     TCCR1B, r16                 ; counting starts here

        cpi     r17, 0
        breq    .Lmode_poll
        cpi     r17, 1
        breq    .Lmode_int
        cpi     r17, 2
        breq    .Lmode_sleep
        rjmp    bad_irq                     ; mode 3 is not defined

.Lmode_poll:
        ldi     r16, (1 << WGM01) | (1 << WGM00)
        out     TCCR0A, r16                 ; Timer0 fast PWM, as the Arduino core sets it up
        ldi     r16, (1 << CS01) | (1 << CS00)
        out     TCCR0B, r16                 ; prescaler 64: overflow every 256 * 64 = 16384 cycles = 1.024 ms
        ldi     r16, (1 << TOIE0)
        sts     TIMSK0, r16
        sei
.Lpoll_loop:
        rcall   millis32                    ; now -> r25:r22
        lds     r18, last_ms
        lds     r19, last_ms + 1
        lds     r20, last_ms + 2
        lds     r21, last_ms + 3
        subi    r18, 0x18                   ; + 1000 (subtract -1000 = 0xFFFFFC18)
        sbci    r19, 0xFC
        sbci    r20, 0xFF
        sbci    r21, 0xFF                   ; r21:r18 = last + 1000
        cp      r22, r18
        cpc     r23, r19
        cpc     r24, r20
        cpc     r25, r21
        brlo    .Lpoll_pass                 ; now < last + 1000: not yet
        sts     last_ms, r22
        sts     last_ms + 1, r23
        sts     last_ms + 2, r24
        sts     last_ms + 3, r25            ; last = now
        rcall   do_reading
.Lpoll_pass:
        rcall   pass
        rjmp    .Lpoll_loop

.Lmode_int:
        ldi     r16, (1 << OCIE1A)
        sts     TIMSK1, r16
        sei
.Lint_loop:
        lds     r16, tick_flag
        tst     r16
        breq    .Lint_pass
        clr     r16
        sts     tick_flag, r16
        rcall   do_reading
.Lint_pass:
        rcall   pass
        rjmp    .Lint_loop

.Lmode_sleep:
        ldi     r16, (1 << OCIE1A)
        sts     TIMSK1, r16
        ldi     r16, (1 << SE)
        out     SMCR, r16                   ; sleep enabled, idle mode
        sei
.Lsleep_loop:
        sleep
        rjmp    .Lsleep_loop

; ---- helpers ----

; The "reading": toggle PB5. The harness timestamps every toggle. (`out PINB, r16` rather than `sbi PINB, 5`:
; simavr's `sbi` on a PIN register also toggles other pins that are high, which real hardware does not do.)
do_reading:
        ldi     r16, 0x20
        out     PINB, r16                   ; toggle PB5
        ret

; millis() with interrupts blocked while the 4 bytes are read. Returns r25:r22 (r22 = low byte).
millis32:
        in      r16, SREG
        cli
        lds     r22, millis_v
        lds     r23, millis_v + 1
        lds     r24, millis_v + 2
        lds     r25, millis_v + 3
        out     SREG, r16
        ret

; One pass of "loop()" work: a busy wait of 0.5 .. 9.9 ms, chosen at random.
;   count = PASS_BASE + random_byte * PASS_STEP loop iterations of 4 cycles each.
pass:
        ldi     r18, 8                      ; advance the LFSR 8 steps
.Lbit:
        lsr     r15
        ror     r14
        brcc    .Lno_taps
        eor     r15, r13
.Lno_taps:
        dec     r18
        brne    .Lbit
        mul     r14, r12                    ; random byte * 148, 16 bit
        movw    r24, r0
        clr     r1
        ldi     r18, lo8(PASS_BASE)
        ldi     r19, hi8(PASS_BASE)
        add     r24, r18
        adc     r25, r19
.Lbusy:
        sbiw    r24, 1                      ; 2 cycles
        brne    .Lbusy                      ; 2 cycles when taken
        ret
