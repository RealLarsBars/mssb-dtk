// The functions that take the most time, by hand: matrices, and the points of the players' bodies. Words are big-endian,
// so the first of two s16 is the top half of a register.
    .syntax unified
    .arm
    .macro function name
    .section .text.\name, "ax", %progbits
    .global \name
    .type \name, %function
    .balign 32
\name:
    .endm

    .macro addRow a0, a1, a2
    vmla.f32 s16, \a0, s12
    vmla.f32 s17, \a0, s13
    vmla.f32 s18, \a0, s14
    vmla.f32 s19, \a0, s15
    vmla.f32 s20, \a1, s12
    vmla.f32 s21, \a1, s13
    vmla.f32 s22, \a1, s14
    vmla.f32 s23, \a1, s15
    vmla.f32 s24, \a2, s12
    vmla.f32 s25, \a2, s13
    vmla.f32 s26, \a2, s14
    vmla.f32 s27, \a2, s15
    .endm

// void PSMTXConcat(const Mtx a, const Mtx b, Mtx out): rounds as the C version in matrix.c did
function PSMTXConcat
    vldmia r0, {s0-s11}         // a
    vldmia r1!, {s12-s15}       // b, row 0
    vpush {s16-s27}
    vmul.f32 s16, s0, s12
    vmul.f32 s17, s0, s13
    vmul.f32 s18, s0, s14
    vmul.f32 s19, s0, s15
    vmul.f32 s20, s4, s12
    vmul.f32 s21, s4, s13
    vmul.f32 s22, s4, s14
    vmul.f32 s23, s4, s15
    vmul.f32 s24, s8, s12
    vmul.f32 s25, s8, s13
    vmul.f32 s26, s8, s14
    vmul.f32 s27, s8, s15
    vldmia r1!, {s12-s15}
    addRow s1, s5, s9
    vldmia r1!, {s12-s15}
    addRow s2, s6, s10
    vadd.f32 s19, s19, s3
    vadd.f32 s23, s23, s7
    vadd.f32 s27, s27, s11
    vstmia r2, {s16-s27}
    vpop {s16-s27}
    bx lr
    .size PSMTXConcat, . - PSMTXConcat

// void PSMTXMultVec(const Mtx m, const Vec* in, Vec* out)
function PSMTXMultVec
    vldmia r1, {s12-s14}
    vldmia r0, {s0-s11}
    vmul.f32 s0, s0, s12
    vmul.f32 s4, s4, s12
    vmul.f32 s8, s8, s12
    vmla.f32 s0, s1, s13
    vmla.f32 s4, s5, s13
    vmla.f32 s8, s9, s13
    vmla.f32 s0, s2, s14
    vmla.f32 s4, s6, s14
    vmla.f32 s8, s10, s14
    vadd.f32 s0, s0, s3
    vadd.f32 s1, s4, s7
    vadd.f32 s2, s8, s11
    vstmia r2, {s0-s2}
    bx lr
    .size PSMTXMultVec, . - PSMTXMultVec

// void PSMTXCopy(const Mtx from, Mtx to)
function PSMTXCopy
    vldmia r0, {s0-s11}
    vstmia r1, {s0-s11}
    bx lr
    .size PSMTXCopy, . - PSMTXCopy

// void PSMTXIdentity(Mtx m)
function PSMTXIdentity
    push {r4, lr}
    mov r1, #0x3F800000
    mov r2, #0
    mov r3, #0
    mov r4, #0
    mov r12, #0
    mov lr, #0
    stmia r0!, {r1, r2, r3, r4, r12}
    stmia r0!, {r1, r2, r3, r4, r12}
    stmia r0, {r1, r2}
    pop {r4, pc}
    .size PSMTXIdentity, . - PSMTXIdentity

// int memcmp(const void* a, const void* b, unsigned long size)
function memcmp
    subs r2, r2, #4
    blo 2f
1:  ldr r3, [r0], #4            // the processor reads words from any address
    ldr r12, [r1], #4
    cmp r3, r12
    bne 4f
    subs r2, r2, #4
    bhs 1b
2:  adds r2, r2, #4
    moveq r0, #0
    bxeq lr
3:  ldrb r3, [r0], #1
    ldrb r12, [r1], #1
    subs r3, r3, r12
    movne r0, r3
    bxne lr
    subs r2, r2, #1
    bne 3b
    mov r0, #0
    bx lr
4:  movhi r0, #1                // words are big-endian, so the first byte that differs decides
    mvnlo r0, #0
    bx lr
    .size memcmp, . - memcmp

// void movePoints(const Point* from, Point* to, const Point* end, const Bone* bone): bone->turn has 14 bits behind the
// point, bone->move has those of a place
function movePoints
    push {r4-r11, lr}
    sub sp, sp, #12
    ldmia r3!, {r4-r6}
    stmia sp, {r4-r6}
    ldmia r3, {r3-r7}           // m00:m01 m10:m11 m20:m21 m02:m12 m22
1:  pld [r0, #64]
    ldmia r0!, {r8-r10}         // x:y z:nx ny:nz
    ldmia sp, {r11, r12, lr}
    smlad r11, r3, r8, r11
    smlad r12, r4, r8, r12
    smlad lr, r5, r8, lr
    smlatt r11, r9, r6, r11
    smlatb r12, r9, r6, r12
    smlatb lr, r9, r7, lr
    pkhbt r9, r9, r10           // ny:nx
    lsl r11, r11, #2
    smuadx r8, r3, r9
    pkhtb r11, r11, r12, asr #14
    smlabt r8, r10, r6, r8
    lsl r12, lr, #2
    smuadx lr, r4, r9
    smuadx r9, r5, r9
    pkhtb r12, r12, r8, asr #14
    smlabb lr, r10, r6, lr
    smlabb r9, r10, r7, r9
    cmp r0, r2
    lsl lr, lr, #2
    pkhtb lr, lr, r9, asr #14
    stmia r1!, {r11, r12, lr}
    bne 1b
    add sp, sp, #12
    pop {r4-r11, pc}
    .size movePoints, . - movePoints

    .macro blend a, b
    pkhtb r10, \a, \b, asr #16
    pkhbt r11, \b, \a, lsl #16
    smuad r10, r10, r12
    smuad r11, r11, r12
    lsl r10, r10, #8
    pkhtb \a, r10, r11, asr #8
    .endm

// void blendPoints(const Point* a, Point* to, const Point* b, const u8* shares, int count): out of 256 for a and for b
function blendPoints
    push {r4-r11, lr}
    ldr lr, [sp, #36]
1:  ldrh r12, [r3], #2
    ldmia r0!, {r4-r6}
    ldmia r2!, {r7-r9}
    orr r12, r12, r12, lsl #8
    uxtb16 r12, r12
    blend r4, r7
    blend r5, r8
    blend r6, r9
    subs lr, lr, #1
    stmia r1!, {r4-r6}
    bne 1b
    pop {r4-r11, pc}
    .size blendPoints, . - blendPoints

// void addPoints(const Point* from, Point* to, const u16* index, const u8* shares, int count)
function addPoints
    push {r4-r11, lr}
    ldr lr, [sp, #36]
1:  ldrh r12, [r2], #2
    ldrb r11, [r3], #1
    add r12, r12, r12, lsl #1
    add r12, r1, r12, lsl #2
    ldmia r0!, {r4-r6}
    .irp a, r4, r5, r6
    smultb r9, \a, r11
    smulbb r10, \a, r11
    lsl r9, r9, #8
    pkhtb \a, r9, r10, asr #8
    .endr
    ldmia r12, {r7-r9}
    sadd16 r4, r4, r7
    sadd16 r5, r5, r8
    sadd16 r6, r6, r9
    subs lr, lr, #1
    stmia r12, {r4-r6}
    bne 1b
    pop {r4-r11, pc}
    .size addPoints, . - addPoints

// void morphPairs(s16* to, const s16* a, const s16* b, int pairs, u32 shares): out of 16384, a's in the top half. The
// addresses may be odd multiples of two.
function morphPairs
    push {r4-r7, lr}
    ldr r12, [sp, #20]
1:  ldr r4, [r1], #4            // a0:a1
    ldr r5, [r2], #4            // b0:b1
    subs r3, r3, #1
    pkhtb r6, r4, r5, asr #16   // a0:b0
    pkhbt r7, r5, r4, lsl #16   // a1:b1
    smuad r6, r6, r12
    smuad r7, r7, r12
    lsl r6, r6, #2
    pkhtb r6, r6, r7, asr #14
    str r6, [r0], #4
    bne 1b
    pop {r4-r7, pc}
    .size morphPairs, . - morphPairs
