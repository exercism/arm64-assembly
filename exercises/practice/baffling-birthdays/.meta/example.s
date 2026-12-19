.equ TRIAL_COUNT, 13001
.equ MULTIPLIER, 442381
.equ INCREMENT, 7
.equ MODULUS, 54750 << 16               /* 150 * 365 days * (2**16) */

.section .rodata
table:
        .hword 0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334

.text
.globl shared_birthday
.globl random_birthdates
.globl estimated_probability_of_shared_birthday


/* extern bool shared_birthday(const birthdate_t *birthdates, size_t count); */
shared_birthday:
        subs    x1, x1, #1
        bls     .no_match

        add     x1, x0, x1, lsl #2

.do_outer:
        ldrh    w11, [x1]
        mov     x9, x0

.inner:
        ldrh    w10, [x9]
        cmp     w10, w11
        beq     .match

        add     x9, x9, #4
        cmp     x9, x1
        bne     .inner

        sub     x1, x1, #4
        cmp     x1, x0
        bne     .do_outer

.no_match:
        mov     w0, wzr
        ret

.match:
        mov     w0, #1
        ret


/* extern void random_birthdates(birthdate_t *dest, size_t count, uint32_t seed); */
random_birthdates:
        mov     w9, w2
        adrp    x2, table
        add     x2, x2, :lo12:table
        mov     x10, #MODULUS
        mov     w11, #(MULTIPLIER & 0xffff)
        movk    w11, #(MULTIPLIER >> 16), lsl #16
        mov     x12, #INCREMENT
        mov     x13, #365
        mov     x14, #3
        add     x1, x0, x1, lsl #2
        b       .generate_while

.generate_do:
        mul     x9, x9, x11
        add     x9, x9, x12
        udiv    x6, x9, x10
        msub    x9, x6, x10, x9

        lsr     x3, x9, #16
        udiv    x4, x3, x13
        msub    x5, x4, x13, x3
        add     x5, x5, #1

        udiv    x6, x4, x14
        add     x4, x4, x6
        add     x4, x4, #1901
        mov     x6, 13

.month:
        sub     x6, x6, #1
        ldrh    w7, [x2, x6, lsl #1]
        cmp     w7, w5
        bge     .month

        sub     w5, w5, w7

        lsl     x6, x6, #8
        lsl     x4, x4, #16
        orr     x5, x5, x6
        orr     x5, x5, x4
        str     w5, [x0], #4

.generate_while:
        cmp     x0, x1
        bne     .generate_do

        ret


/* extern double estimated_probability_of_shared_birthday(size_t group_size, uint32_t seed); */
estimated_probability_of_shared_birthday:
        orr     x9, x0, #3
        add     x9, x9, #13
        mov     x10, sp
        mov     w11, #TRIAL_COUNT
        sub     sp, sp, x9, lsl #2
        stp     x19, x20, [sp]
        stp     x21, x22, [sp, #16]
        stp     x23, x24, [sp, #32]
        mov     x19, x10                /* original stack pointer */
        mov     x20, lr                 /* return address */
        mov     x21, x0                 /* group_size */
        mov     w22, w1                 /* seed */
        add     w23, w1, w11            /* final seed */
        mov     x24, xzr                /* tally */

.sample:
        add     x0, sp, #48
        mov     x1, x21
        mov     w2, w22
        bl      random_birthdates

        add     x0, sp, #48
        mov     x1, x21
        bl      shared_birthday
        add     w24, w24, w0
        add     w22, w22, #1
        cmp     w22, w23
        bne     .sample

        mov     w9, #100
        mul     w24, w9, w24
        ucvtf   d0, w24
        mov     w11, #TRIAL_COUNT
        ucvtf   d1, w11
        fdiv    d0, d0, d1

        mov     lr, x20
        mov     x10, x19
        ldp     x23, x24, [sp, #32]
        ldp     x21, x22, [sp, #16]
        ldp     x19, x20, [sp]
        mov     sp, x10
        ret
