; adc_oversample: 64-sample ADC oversampling with triangular dither, ATmega328P.
;
; Hardware assumed (not built, see test/assembly/README.md):
;   - The sensor voltage divider is read on ADC0 (PC0) against AVCC.
;   - The dither is the Timer0 PWM output OC0A (PD6) through an RC filter and a resistor into the ADC0 node,
;     scaled so that OCR0A = 128 adds 0 and a swing of 128 counts adds 1 LSB (4.88 mV) at the ADC input.
;
; The dither for each sample is the sum of two uniform values, each spanning 1 LSB, so it is triangular with
; a peak of +-1 LSB. The uniform values come from a 16-bit Galois LFSR (taps 0xB400), advanced 8 steps per
; value. The C++ reference test/assembly/adc_oversample_ref.h gives exactly the same OCR0A sequence.
;
;   void     adc_init(void)             Timer0 fast PWM on OC0A, ADC on (AVCC reference, channel 0, clock /128 =
;                                       125 kHz at 16 MHz), LFSR seeded with 0xACE1. Uses r18.
;   uint16_t adc_oversample64(uint8_t dither)
;                                       r24 = 0: no dither (OCR0A fixed at 128), otherwise dither on.
;                                       Returns r25:r24 = sum of 64 ADC codes, which is the average times 64.
;                                       The largest possible sum is 64 * 1023 = 65472, so 16 bits are enough.
;                                       Uses r18..r27. The LFSR state is kept in SRAM between calls.
;
;   OCR0A for one dithered sample = b1 + b2 + 1, where b1 and b2 are uniform 7-bit values (0..127).
;   That is 1..255 with mean 128.

#define __SFR_OFFSET 0                      /* register names are I/O addresses, as `out` and `sbi` need */
#include <avr/io.h>

        .equ    LFSR_SEED, 0xACE1
        .equ    LFSR_TAPS_HI, 0xB4          ; taps 0xB400: only the high byte changes
        .equ    N_SAMPLES, 64
        .equ    OCR_CENTER, 128
        .equ    ADC_START, (1 << ADEN) | (1 << ADSC) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0)

        .section .bss
        .global lfsr_state
lfsr_state:
        .skip   2                           ; LFSR state, little endian

        .section .text

        .global adc_init
        .type   adc_init, @function
adc_init:
        ldi     r18, (1 << COM0A1) | (1 << WGM01) | (1 << WGM00)
        out     TCCR0A, r18                 ; fast PWM, non-inverting on OC0A
        ldi     r18, (1 << CS00)
        out     TCCR0B, r18                 ; no prescaler: 62.5 kHz PWM
        ldi     r18, OCR_CENTER
        out     OCR0A, r18                  ; zero dither
        sbi     DDRD, DDD6                  ; PD6 (OC0A) is an output
        ldi     r18, (1 << REFS0)
        sts     ADMUX, r18                  ; AVCC reference, channel ADC0, right adjusted
        ldi     r18, (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0)
        sts     ADCSRA, r18                 ; ADC on, clock /128
        ldi     r18, lo8(LFSR_SEED)
        sts     lfsr_state, r18
        ldi     r18, hi8(LFSR_SEED)
        sts     lfsr_state + 1, r18
        ret
        .size   adc_init, . - adc_init

        .global adc_oversample64
        .type   adc_oversample64, @function
adc_oversample64:
        mov     r23, r24                    ; r23 = dither flag
        lds     r20, lfsr_state
        lds     r21, lfsr_state + 1         ; LFSR state in r21:r20
        ldi     r27, LFSR_TAPS_HI
        clr     r24
        clr     r25                         ; sum in r25:r24
        ldi     r22, N_SAMPLES              ; sample counter

.Lsample:
        ldi     r19, OCR_CENTER             ; no dither: OCR0A = 128
        tst     r23
        breq    .Lset_ocr
        rcall   .Lstep8
        mov     r19, r20
        andi    r19, 0x7F                  ; b1 = low byte & 0x7F, 0..127
        rcall   .Lstep8
        mov     r26, r20
        andi    r26, 0x7F                  ; b2, 0..127
        add     r19, r26
        inc     r19                         ; OCR0A = b1 + b2 + 1

.Lset_ocr:
        out     OCR0A, r19
        ldi     r18, ADC_START
        sts     ADCSRA, r18                 ; start a conversion
.Lwait:
        lds     r18, ADCSRA
        sbrc    r18, ADSC
        rjmp    .Lwait                      ; ADSC clears when the conversion is done
        lds     r18, ADCL                   ; read ADCL first, then ADCH
        lds     r19, ADCH
        add     r24, r18
        adc     r25, r19
        dec     r22
        brne    .Lsample

        sts     lfsr_state, r20
        sts     lfsr_state + 1, r21
        ret

; Advance the LFSR 8 steps: state = (state >> 1) ^ (taps if the bit shifted out was 1). Uses r18.
.Lstep8:
        ldi     r18, 8
.Lbit:
        lsr     r21
        ror     r20
        brcc    .Lno_taps
        eor     r21, r27
.Lno_taps:
        dec     r18
        brne    .Lbit
        ret
        .size   adc_oversample64, . - adc_oversample64
