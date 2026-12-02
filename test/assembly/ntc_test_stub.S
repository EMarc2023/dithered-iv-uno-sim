; Test entry point for the simavr harness. Linked first so that it sits at flash address 0.
; The harness puts the ADC code in r25:r24, sets the program counter to 0 and runs until the program counter
; reaches ntc_test_done (byte address 4, right after the 4-byte CALL). The result is then in r25:r24.

        .section .text

        .global ntc_test_entry
ntc_test_entry:
        call    ntc_lookup              ; 4 bytes at addresses 0..3

        .global ntc_test_done
ntc_test_done:
        rjmp    ntc_test_done           ; address 4: the harness stops here
