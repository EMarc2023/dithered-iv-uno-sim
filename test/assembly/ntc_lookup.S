; ntc_lookup: NTC thermistor temperature from a 10-bit ADC code, ATmega328P, integers only.
;
; The NTC sits in the divider VREF -- NTC -- A0 -- 10k -- GND (see test/simulations/analog_models.h).
; A table with one node every 16 ADC codes and linear interpolation gives the temperature.
; The table (ntc_table.inc) is generated from the floating point model by gen_ntc_table.cpp.
; The C++ reference test/assembly/ntc_fixed.h returns exactly the same value for every code.
;
;   Input   r25:r24  ADC code, 0..1023 (unsigned)
;   Output  r25:r24  temperature in 1/16 C (signed, the DS18B20 12-bit format),
;                    or 0x8000 if the code is outside NTC_CODE_MIN..NTC_CODE_MAX
;
;   avr-gcc ABI: int16_t ntc_lookup(uint16_t code). Uses r0, r1, r18..r25, r30, r31. r1 is zero on return.
;
;   node  = code >> 4, frac = code & 15
;   delta = table[node + 1] - table[node]                 (>= 0: the NTC table rises with the code, the
;                                                           generator rejects anything else, so unsigned maths is exact)
;   T     = table[node] + ((delta * frac + 8) >> 4)       (rounds half up)

        .section .text

#include "ntc_table.inc"

        .global ntc_lookup
        .type   ntc_lookup, @function
ntc_lookup:
        ; ---- range check: NTC_CODE_MIN <= code <= NTC_CODE_MAX ----
        cpi     r24, lo8(NTC_CODE_MIN)
        ldi     r18, hi8(NTC_CODE_MIN)
        cpc     r25, r18
        brlo    .Lout_of_range              ; code < NTC_CODE_MIN (unsigned)
        ldi     r18, lo8(NTC_CODE_MAX + 1)
        ldi     r19, hi8(NTC_CODE_MAX + 1)
        cp      r24, r18
        cpc     r25, r19
        brsh    .Lout_of_range              ; code >= NTC_CODE_MAX + 1

        ; ---- frac = code & 15, index = (code >> 4) - NTC_FIRST_NODE ----
        mov     r18, r24
        andi    r18, 0x0F                   ; r18 = frac
        mov     r19, r24
        swap    r19
        andi    r19, 0x0F                   ; r19 = bits 7..4 of the low byte
        mov     r20, r25
        swap    r20
        andi    r20, 0xF0                   ; r20 = high byte << 4 (code bits 9..8)
        or      r19, r20                    ; r19 = code >> 4
        subi    r19, NTC_FIRST_NODE         ; r19 = table index
        lsl     r19                         ; byte offset: two bytes per entry

        ; ---- load t0 (r21:r20) and t1 (r23:r22) from flash ----
        ldi     r30, lo8(ntc_table)
        ldi     r31, hi8(ntc_table)
        add     r30, r19
        adc     r31, r1                     ; r1 = 0 (avr-gcc zero register)
        lpm     r20, Z+
        lpm     r21, Z+
        lpm     r22, Z+
        lpm     r23, Z

        ; ---- delta = t1 - t0 (r23:r22), never negative ----
        sub     r22, r20
        sbc     r23, r21

        ; ---- r25:r24 = delta * frac, 16 bit (the generator checks that it fits) ----
        mul     r23, r18                    ; delta high * frac (fits in a byte)
        mov     r25, r0                     ; becomes the high byte of the result
        mul     r22, r18                    ; delta low * frac, 16 bit in r1:r0
        mov     r24, r0
        add     r25, r1                     ; add the high byte of the low product

        ; ---- round and scale: (product + 8) >> 4 ----
        adiw    r24, NTC_SPACING / 2
        lsr     r25
        ror     r24
        lsr     r25
        ror     r24
        lsr     r25
        ror     r24
        lsr     r25
        ror     r24

        ; ---- add t0 ----
        add     r24, r20
        adc     r25, r21
        clr     r1                          ; the multiplies left a product byte in r1; the ABI wants zero
        ret

.Lout_of_range:
        ldi     r24, 0x00
        ldi     r25, 0x80                   ; 0x8000 = INT16_MIN
        ret

        .size   ntc_lookup, . - ntc_lookup
