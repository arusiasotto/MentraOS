/* S112 handoff probe. Stack stays in RAM[0] (powered after reset).
 * If SoftDevice reaches us:
 *   0x20001F00 = 0x4C4F5731  LOW1
 *   0x20002400 = 0x48494731  HIG1  (after RAM[1..2] on)
 * HardFault writes 0x464C5431 FLT1 at 0x20001F04. */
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
    .long   HardFault_Handler
    .long   HardFault_Handler
    .long   HardFault_Handler
    .long   0
    .long   0
    .long   0
    .long   0
    .long   Spin_Handler
    .long   Spin_Handler
    .long   0
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   0
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   0
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .long   Spin_Handler
    .rept 80
    .long   0
    .endr
    .size __isr_vector, . - __isr_vector

    .text
    .thumb_func
    .align 1
    .global Reset_Handler
    .type Reset_Handler, %function
Reset_Handler:
    cpsid i
    ldr r0, =0x20001F00
    ldr r1, =0x4C4F5731
    str r1, [r0]
    ldr r0, =0x40000904
    movs r1, #0
    mvns r1, r1
    str r1, [r0]
    str r1, [r0, #16]
    str r1, [r0, #32]
    ldr r0, =0x20002400
    ldr r1, =0x48494731
    str r1, [r0]
1:
    b 1b
    .pool
    .size Reset_Handler, . - Reset_Handler

    .thumb_func
    .global HardFault_Handler
HardFault_Handler:
    ldr r0, =0x20001F00
    ldr r1, =0x464C5431
    str r1, [r0, #4]
2:
    b 2b

    .thumb_func
    .global NMI_Handler
    .global Spin_Handler
NMI_Handler:
Spin_Handler:
    b .
