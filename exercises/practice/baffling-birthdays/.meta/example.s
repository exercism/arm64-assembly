.equ DAY, 0
.equ MONTH, 1
.equ YEAR, 2
.equ BIRTHDATE_SIZE, 4

.equ FIRST_YEAR, 1901
.equ YEAR_COUNT, 150                    /* years 1901..2099 that are not leap years */
.equ DAY_COUNT, 365
.equ TRIALS, 10000                      /* groups generated for an estimate */

.section .rodata

month_lengths:
        .byte 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31

.text
.globl shared_birthday
.globl random_birthdates
.globl estimated_probability_of_shared_birthday

/* extern bool shared_birthday(const birthdate_t *birthdates, size_t count); */
shared_birthday:
        sub     sp, sp, #64             /* one word per month, with a bit for each day */
        stp     xzr, xzr, [sp]
        stp     xzr, xzr, [sp, #16]
        stp     xzr, xzr, [sp, #32]
        stp     xzr, xzr, [sp, #48]
        add     x1, x0, x1, lsl #2      /* end of birthdates */
        mov     w9, #1

.next:
        cmp     x0, x1
        beq     .none

        ldrb    w10, [x0, #DAY]
        ldrb    w11, [x0, #MONTH]
        add     x0, x0, #BIRTHDATE_SIZE
        ldr     w12, [sp, x11, lsl #2]  /* days seen in this month */
        lsl     w13, w9, w10
        tst     w12, w13
        orr     w12, w12, w13
        str     w12, [sp, x11, lsl #2]
        beq     .next

        mov     w0, #1
        add     sp, sp, #64
        ret

.none:
        mov     w0, #0
        add     sp, sp, #64
        ret


/*
 * Sets w\n to a random number that is at least 0 and less than \limit.
 *
 * The generator adds a constant to its state, in w2, and then scrambles a copy
 * of the state. As every output is scrambled, seeds 1, 2, 3, ... give
 * unrelated sequences.
 */
.macro  random n, limit
        add     w2, w2, w3
        eor     w\n, w2, w2, lsr #16
        mul     w\n, w\n, w4
        eor     w\n, w\n, w\n, lsr #15
        mul     w\n, w\n, w5
        eor     w\n, w\n, w\n, lsr #15
        mov     w15, #\limit
        umull   x\n, w\n, w15
        lsr     x\n, x\n, #32           /* high word of 32-bit random number * limit */
.endm

/* Sets the constants that the random macro expects in w3, w4 and w5. */
.macro  random_constants
        mov     w3, #0x79b9
        movk    w3, #0x9e37, lsl #16    /* increment */
        mov     w4, #0xaaad
        movk    w4, #0x21f0, lsl #16    /* first multiplier */
        mov     w5, #0x2d97
        movk    w5, #0x735a, lsl #16    /* second multiplier */
.endm

/* extern void random_birthdates(birthdate_t *dest, size_t count, uint32_t seed); */
random_birthdates:
        add     x1, x0, x1, lsl #2      /* end of dest */
        random_constants
        mov     w6, #3
        adrp    x7, month_lengths
        add     x7, x7, :lo12:month_lengths
        cmp     x0, x1
        beq     .return

.birthdate:
        random  9, YEAR_COUNT
        udiv    w10, w9, w6             /* a leap year follows every three valid years */
        add     w9, w9, w10
        add     w9, w9, #FIRST_YEAR
        strh    w9, [x0, #YEAR]

        random  9, DAY_COUNT            /* day of the year, from 0 */
        mov     x10, x7
        mov     w11, #1                 /* month */

.month:
        ldrb    w12, [x10], #1
        cmp     w9, w12
        blo     .store

        sub     w9, w9, w12
        add     w11, w11, #1
        b       .month

.store:
        add     w9, w9, #1
        strb    w9, [x0, #DAY]
        strb    w11, [x0, #MONTH]
        add     x0, x0, #BIRTHDATE_SIZE
        cmp     x0, x1
        bne     .birthdate

.return:
        ret


/*
 * extern double estimated_probability_of_shared_birthday(size_t group_size, uint32_t seed);
 *
 * Returns a percentage: 0.0 to 100.0, not 0.0 to 1.0.
 */
estimated_probability_of_shared_birthday:
        sub     sp, sp, #48             /* a bit for each day of the year */
        mov     w2, w1                  /* seed */
        random_constants
        mov     w6, #TRIALS             /* remaining groups */
        mov     w7, #0                  /* groups that share a birthday */
        mov     w8, #1

.group:
        stp     xzr, xzr, [sp]
        stp     xzr, xzr, [sp, #16]
        stp     xzr, xzr, [sp, #32]
        mov     x10, x0                 /* remaining people */

.person:
        cbz     x10, .group_done

        sub     x10, x10, #1
        random  9, DAY_COUNT            /* day of the year, from 0 */
        lsr     w11, w9, #5
        ldr     w12, [sp, x11, lsl #2]
        lsl     w13, w8, w9
        tst     w12, w13
        orr     w12, w12, w13
        str     w12, [sp, x11, lsl #2]
        beq     .person

        add     w7, w7, #1

.group_done:
        subs    w6, w6, #1
        bne     .group

        ucvtf   d0, w7
        mov     w9, #(TRIALS / 100)
        ucvtf   d1, w9
        fdiv    d0, d0, d1              /* percentage */
        add     sp, sp, #48
        ret
