; Test entry points for the simavr harness. Linked first so that the layout below is fixed:
;
;   byte address  0: call adc_init            (4 bytes)
;   byte address  4: rjmp .                   stop point after adc_init
;   byte address  6: call adc_oversample64    (4 bytes)
;   byte address 10: rjmp .                   stop point after adc_oversample64
;
; The harness sets the program counter to 0 or 6, puts the dither flag in r24, and runs until the program counter
; reaches the stop address. The result of adc_oversample64 is then in r25:r24. The harness checks this layout.

        .section .text

        .global adc_test_init
adc_test_init:
        call    adc_init
adc_test_init_done:
        rjmp    adc_test_init_done

        .global adc_test_run
adc_test_run:
        call    adc_oversample64
adc_test_run_done:
        rjmp    adc_test_run_done
