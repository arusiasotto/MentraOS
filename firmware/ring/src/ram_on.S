/* nRF52805 powers only RAM[0] (0x20000000–0x20001FFF) after reset.
 * SoftDevice loads MSP from this table before it branches here, so the
 * initial SP must sit in that powered window. Enable RAM[1..2], then
 * switch to __StackTop and run Nordic C startup. */
    .syntax unified
    .arch armv7e-m
    .thumb

    .section .isr_vector, "ax"
    .align 2
    .global __isr_vector
__isr_vector:
    .long   0x20001FE0
    .long   Reset_Handler
    .long   NMI_Handler
    .long   HardFault_Handler
    .long   MemoryManagement_Handler
    .long   BusFault_Handler
    .long   UsageFault_Handler
    .long   0
    .long   0
    .long   0
    .long   0
    .long   SVC_Handler
    .long   DebugMon_Handler
    .long   0
    .long   PendSV_Handler
    .long   SysTick_Handler
    .long   POWER_CLOCK_IRQHandler
    .long   RADIO_IRQHandler
    .long   UARTE0_UART0_IRQHandler
    .long   TWIM0_TWIS0_TWI0_IRQHandler
    .long   SPIM0_SPIS0_SPI0_IRQHandler
    .long   0
    .long   GPIOTE_IRQHandler
    .long   SAADC_IRQHandler
    .long   TIMER0_IRQHandler
    .long   TIMER1_IRQHandler
    .long   TIMER2_IRQHandler
    .long   RTC0_IRQHandler
    .long   TEMP_IRQHandler
    .long   RNG_IRQHandler
    .long   ECB_IRQHandler
    .long   CCM_AAR_IRQHandler
    .long   WDT_IRQHandler
    .long   RTC1_IRQHandler
    .long   QDEC_IRQHandler
    .long   0
    .long   SWI0_EGU0_IRQHandler
    .long   SWI1_EGU1_IRQHandler
    .long   SWI2_IRQHandler
    .long   SWI3_IRQHandler
    .long   SWI4_IRQHandler
    .long   SWI5_IRQHandler
    .size __isr_vector, . - __isr_vector

    .text
    .thumb_func
    .align 1
    .global Reset_Handler
    .type Reset_Handler, %function
Reset_Handler:
    /* App table + sd_fwd trampolines: SD-owned IRQs still reach 0x1000,
     * RTC1/GPIOTE reach the firmware so light sleep can wake. */
    ldr r0, =0xE000ED08
    ldr r1, =__isr_vector
    str r1, [r0]
    ldr r0, =0x40000904
    movs r1, #0
    mvns r1, r1
    movs r2, #8
1:
    str r1, [r0]
    adds r0, #16
    subs r2, #1
    bne 1b
    ldr r0, =__StackTop
    mov sp, r0
    b NordicReset_Handler
    .pool
    .size Reset_Handler, . - Reset_Handler

    /* If VTOR is the app table, SoftDevice-owned IRQs must still reach 0x1000.
     * Spinning here misses the TIMER0 radio deadline and S112 asserts. */
    .macro sd_fwd irqn
    ldr r0, =0x00001000
    ldr r0, [r0, #(0x40 + (\irqn) * 4)]
    bx r0
    .endm

    .macro sd_vec off
    ldr r0, =0x00001000
    ldr r0, [r0, #(\off)]
    bx r0
    .endm

    .thumb_func
    .global NMI_Handler
NMI_Handler:
    sd_vec 0x08
    .thumb_func
    .global SVC_Handler
SVC_Handler:
    sd_vec 0x2C
    .thumb_func
    .global PendSV_Handler
PendSV_Handler:
    sd_vec 0x38

    .thumb_func
    .global POWER_CLOCK_IRQHandler
POWER_CLOCK_IRQHandler:
    sd_fwd 0
    .thumb_func
    .global RADIO_IRQHandler
RADIO_IRQHandler:
    sd_fwd 1
    .thumb_func
    .global TIMER0_IRQHandler
TIMER0_IRQHandler:
    sd_fwd 8
    .thumb_func
    .global RTC0_IRQHandler
RTC0_IRQHandler:
    sd_fwd 11
    .thumb_func
    .global RNG_IRQHandler
RNG_IRQHandler:
    sd_fwd 13
    .thumb_func
    .global ECB_IRQHandler
ECB_IRQHandler:
    sd_fwd 14
    .thumb_func
    .global CCM_AAR_IRQHandler
CCM_AAR_IRQHandler:
    sd_fwd 15
    .thumb_func
    .global SWI4_IRQHandler
SWI4_IRQHandler:
    sd_fwd 24
    .thumb_func
    .global SWI5_IRQHandler
SWI5_IRQHandler:
    sd_fwd 25
