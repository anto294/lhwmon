# Made once by freeze.sh from jobs.cpp and compiler.cpp, and never to be made again for the same scale.
	.irp	copy, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
	.arch armv8-a
	.text
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy, %function
_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy:
.LFB14_\copy:
	.cfi_startproc
	ldp	x7, x8, [x0]
	ldrb	w1, [x7, x8]
	cmp	w1, 32
	ccmp	w1, 10, 4, ne
	bne	.L2_\copy
	.p2align 5,,15
.L3_\copy:
	add	x8, x8, 1
	ldrb	w1, [x7, x8]
	cmp	w1, 32
	ccmp	w1, 10, 4, ne
	beq	.L3_\copy
.L2_\copy:
	orr	w2, w1, 32
	cmp	w1, 95
	sub	w2, w2, #97
	and	w2, w2, 255
	ccmp	w2, 25, 0, ne
	bhi	.L37_\copy
	mov	x4, 8997
	mov	x9, 435
	movk	x4, 0x8422, lsl 16
	mov	x6, x8
	movk	x4, 0x9ce4, lsl 32
	movk	x9, 0x100, lsl 32
	movk	x4, 0xcbf2, lsl 48
	b	.L4_\copy
	.p2align 2,,3
.L8_\copy:
	mul	x4, x3, x9
	add	x6, x6, 1
.L4_\copy:
	ldrb	w3, [x7, x6]
	orr	w1, w3, 32
	mov	x2, x3
	sub	w1, w1, #97
	sub	w5, w2, #48
	and	w1, w1, 255
	eor	x3, x3, x4
	and	w5, w5, 255
	cmp	w1, 25
	bls	.L8_\copy
	cmp	w2, 95
	ccmp	w5, 9, 0, ne
	bls	.L8_\copy
	ubfx	x5, x4, 20, 13
	mov	w15, 24
	ldr	x10, [x0, 32]
	orr	x14, x4, 1
	umull	x1, w5, w15
	mov	x4, x5
	mov	w16, w8
	sub	w11, w6, w8
	add	x12, x10, x1
	ldr	x1, [x10, x1]
	cbnz	x1, .L10_\copy
	b	.L9_\copy
	.p2align 2,,3
.L12_\copy:
	add	w4, w5, 1
	and	w5, w4, 8191
	and	x4, x4, 8191
	umull	x1, w5, w15
	add	x12, x10, x1
	ldr	x1, [x10, x1]
	cbz	x1, .L9_\copy
.L10_\copy:
	cmp	x14, x1
	bne	.L12_\copy
	ldr	w1, [x12, 12]
	cmp	w1, w11
	bne	.L12_\copy
	cbz	w11, .L13_\copy
	ldr	w13, [x12, 8]
	add	x3, x7, x8
	mov	w1, 0
	b	.L14_\copy
	.p2align 2,,3
.L15_\copy:
	add	w1, w1, 1
	cmp	w11, w1
	beq	.L13_\copy
.L14_\copy:
	add	w2, w13, w1
	ldrb	w9, [x3]
	add	x3, x3, 1
	ldrb	w2, [x7, w2, uxtw]
	cmp	w2, w9
	beq	.L15_\copy
	cmp	w11, w1
	bne	.L12_\copy
	.p2align 5,,15
.L13_\copy:
	ldr	w1, [x12, 16]
	add	w1, w1, 1
	str	w1, [x12, 16]
	b	.L11_\copy
	.p2align 2,,3
.L9_\copy:
	mov	w1, 1
	str	x14, [x12]
	stp	w16, w11, [x12, 8]
	stp	w1, w5, [x12, 16]
.L11_\copy:
	mov	w1, 97
	str	w1, [x0, 56]
	str	x4, [x0, 64]
.L16_\copy:
	str	x6, [x0, 8]
	ret
	.p2align 2,,3
.L37_\copy:
	sub	w2, w1, #48
	and	w2, w2, 255
	cmp	w2, 9
	bhi	.L5_\copy
	ldrb	w3, [x7, x8]
	mov	x1, 0
	sub	w2, w3, #48
	and	w2, w2, 255
	cmp	w2, 9
	bhi	.L7_\copy
	.p2align 5,,15
.L6_\copy:
	add	x8, x8, 1
	uxtw	x2, w3
	add	x1, x1, x1, lsl 2
	ldrb	w3, [x7, x8]
	add	x1, x2, x1, lsl 1
	sub	x1, x1, #48
	sub	w2, w3, #48
	and	w2, w2, 255
	cmp	w2, 9
	bls	.L6_\copy
.L7_\copy:
	mov	x6, x8
	mov	w2, 48
	str	x6, [x0, 8]
	str	w2, [x0, 56]
	str	x1, [x0, 64]
	ret
.L5_\copy:
	str	w1, [x0, 56]
	mov	x6, x8
	cbz	w1, .L16_\copy
	sub	w2, w1, #60
	add	x6, x8, 1
	and	w2, w2, 255
	cmp	w2, 2
	bhi	.L16_\copy
	ldrb	w2, [x7, x6]
	cmp	w2, 61
	bne	.L16_\copy
	add	w1, w1, 128
	add	x6, x8, 2
	str	w1, [x0, 56]
	b	.L16_\copy
	.cfi_endproc
.LFE14_\copy:
	.size	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy, .-_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy, %function
_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy:
.LFB16_\copy:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -48]!
	.cfi_def_cfa_offset 48
	.cfi_offset 30, -48
	.cfi_offset 19, -40
	mov	x19, x0
	stp	x20, x21, [sp, 16]
	.cfi_offset 20, -32
	.cfi_offset 21, -24
	mov	w21, w2
	stp	x22, x23, [sp, 32]
	.cfi_offset 22, -16
	.cfi_offset 23, -8
	mov	w3, 24
	ldr	x22, [x0, 16]
	umull	x20, w1, w3
	add	x23, x22, x20
	ldr	w1, [x22, x20]
	cmp	w1, 2
	beq	.L39_\copy
	bhi	.L40_\copy
	cbz	w1, .L50_\copy
	ldr	w1, [x23, 4]
	orr	w21, w2, 65536
	bl	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	ldp	x2, x1, [x19, 40]
	add	x3, x1, 1
	ubfiz	x1, x1, 2, 16
	str	x3, [x19, 48]
	str	w21, [x2, x1]
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L40_\copy:
	.cfi_restore_state
	cmp	w1, 3
	bne	.L51_\copy
	ldr	w1, [x23, 4]
	bl	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	ldr	x1, [x23, 16]
	ldp	x4, x3, [x19, 32]
	add	x1, x1, x1, lsl 1
	ldr	x2, [x19, 48]
	add	x1, x4, x1, lsl 3
	add	x4, x2, 1
	ubfiz	x2, x2, 2, 16
	ldr	w1, [x1, 20]
	str	x4, [x19, 48]
	orr	w1, w21, w1, lsl 8
	orr	w1, w1, 196608
	str	w1, [x3, x2]
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L51_\copy:
	.cfi_restore_state
	ldr	w1, [x23, 4]
	bl	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	ldr	w1, [x23, 8]
	add	w2, w21, 1
	mov	w23, w0
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	add	w0, w0, 1
	ldp	x4, x1, [x19, 40]
	cmp	w0, w23
	ldr	w2, [x22, x20]
	csel	w0, w0, w23, cs
	ubfiz	x3, x1, 2, 16
	add	x1, x1, 1
	str	x1, [x19, 48]
	orr	w1, w21, w2, lsl 16
	str	w1, [x4, x3]
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L39_\copy:
	.cfi_restore_state
	ldr	x1, [x0, 48]
	ldp	x3, x2, [x0, 32]
	ldr	x0, [x23, 16]
	add	x0, x0, x0, lsl 1
	add	x0, x3, x0, lsl 3
	add	x3, x1, 1
	ubfiz	x1, x1, 2, 16
	ldr	w0, [x0, 20]
	str	x3, [x19, 48]
	orr	w0, w21, w0, lsl 8
	orr	w0, w0, 131072
	str	w0, [x2, x1]
	mov	w0, 1
.L52_\copy:
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L50_\copy:
	.cfi_restore_state
	ldp	x2, x0, [x0, 40]
	ldr	x1, [x23, 16]
	add	x3, x0, 1
	ubfiz	x0, x0, 2, 16
	str	x3, [x19, 48]
	orr	w1, w21, w1, lsl 8
	str	w1, [x2, x0]
	mov	w0, 1
	b	.L52_\copy
	.cfi_endproc
.LFE16_\copy:
	.size	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy, .-_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy, %function
_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy:
.LFB18_\copy:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -32]!
	.cfi_def_cfa_offset 32
	.cfi_offset 30, -32
	.cfi_offset 19, -24
	mov	x19, x0
	ldr	w1, [x0, 56]
	cmp	w1, 48
	beq	.L64_\copy
	cmp	w1, 40
	beq	.L65_\copy
	cmp	w1, 45
	beq	.L66_\copy
	stp	x20, x21, [sp, 16]
	.cfi_offset 21, -8
	.cfi_offset 20, -16
	ldr	x20, [x0, 64]
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	ldr	w1, [x0, 56]
	cmp	w1, 91
	beq	.L67_\copy
	ldr	w18, [x19, 24]
	mov	w0, 24
	ldr	x2, [x19, 16]
	add	w1, w18, 1
	adrp	x4, .LC0_\copy
	mov	w3, 65535
	umull	x0, w18, w0
	cmp	w1, w3
	csinc	w1, w1, wzr, ls
	ldr	d31, [x4, #:lo12:.LC0_\copy]
	str	w1, [x19, 24]
	add	x1, x2, x0
	str	d31, [x2, x0]
	str	wzr, [x1, 8]
	str	x20, [x1, 16]
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
.L53_\copy:
	mov	w0, w18
	ldp	x30, x19, [sp], 32
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L66_\copy:
	.cfi_restore_state
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	bl	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy
	ldr	w18, [x19, 24]
	mov	w1, 24
	ldr	x3, [x19, 16]
	add	w2, w18, 1
	mov	w4, 65535
	cmp	w2, w4
	umull	x1, w18, w1
	csinc	w2, w2, wzr, ls
	str	w2, [x19, 24]
	mov	w4, 1
	add	x2, x3, x1
	str	w4, [x3, x1]
	stp	w0, wzr, [x2, 4]
	mov	w0, w18
	str	xzr, [x2, 16]
	ldp	x30, x19, [sp], 32
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L64_\copy:
	.cfi_restore_state
	ldr	w18, [x0, 24]
	mov	w1, 24
	ldr	x3, [x0, 16]
	add	w2, w18, 1
	mov	w4, 65535
	cmp	w2, w4
	umull	x1, w18, w1
	csinc	w2, w2, wzr, ls
	str	w2, [x0, 24]
	add	x2, x3, x1
	ldr	x4, [x0, 64]
	str	xzr, [x3, x1]
	str	wzr, [x2, 8]
	str	x4, [x2, 16]
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	mov	w0, w18
	ldp	x30, x19, [sp], 32
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L67_\copy:
	.cfi_def_cfa_offset 32
	.cfi_offset 19, -24
	.cfi_offset 20, -16
	.cfi_offset 21, -8
	.cfi_offset 30, -32
	.cfi_window_save
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	mov	w1, 0
	bl	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	mov	w21, w0
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	ldr	w18, [x19, 24]
	mov	w1, 24
	mov	w0, 65535
	ldr	x3, [x19, 16]
	add	w2, w18, 1
	umull	x1, w18, w1
	cmp	w2, w0
	csinc	w2, w2, wzr, ls
	str	w2, [x19, 24]
	add	x0, x3, x1
	mov	w2, 3
	str	w2, [x3, x1]
	stp	w21, wzr, [x0, 4]
	str	x20, [x0, 16]
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
	b	.L53_\copy
	.p2align 2,,3
.L65_\copy:
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	mov	w1, 0
	bl	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	mov	w18, w0
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	b	.L53_\copy
	.cfi_endproc
.LFE18_\copy:
	.size	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy, .-_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy, %function
_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy:
.LFB15_\copy:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -48]!
	.cfi_def_cfa_offset 48
	.cfi_offset 30, -48
	.cfi_offset 19, -40
	stp	x20, x21, [sp, 16]
	.cfi_offset 20, -32
	.cfi_offset 21, -24
	mov	x20, x0
	stp	x22, x23, [sp, 32]
	.cfi_offset 22, -16
	.cfi_offset 23, -8
	mov	w22, w1
	bl	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy
	ldr	w19, [x20, 56]
	mov	w21, w0
	cmp	w19, 47
	beq	.L95_\copy
	bls	.L127_\copy
.L72_\copy:
	mov	w18, 4
	cmp	w19, 188
	beq	.L69_\copy
	bhi	.L76_\copy
	mov	w18, 1
	cmp	w19, 124
	bne	.L128_\copy
.L69_\copy:
	cmp	w18, w22
	ble	.L68_\copy
	mov	w23, 24
.L77_\copy:
	mov	x0, x20
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	mov	w1, w18
	bl	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	ldr	x4, [x20, 16]
	umull	x2, w21, w23
	umull	x1, w0, w23
	add	x5, x4, x2
	ldr	w3, [x4, x2]
	add	x2, x4, x1
	ldr	w1, [x4, x1]
	cbnz	w3, .L78_\copy
	cbnz	w1, .L79_\copy
	ldr	x0, [x2, 16]
	ldr	x1, [x5, 16]
	cmp	w19, 45
	beq	.L80_\copy
	bhi	.L81_\copy
	cmp	w19, 42
	beq	.L82_\copy
	add	x2, x1, x0
	cmp	w19, 43
	beq	.L88_\copy
	and	x2, x1, x0
	cmp	w19, 38
	bne	.L85_\copy
	.p2align 5,,15
.L88_\copy:
	ldr	w21, [x20, 24]
	mov	w0, 24
	mov	w3, 65535
	add	w1, w21, 1
	cmp	w1, w3
	umull	x0, w21, w0
	csinc	w1, w1, wzr, ls
	str	w1, [x20, 24]
	add	x1, x4, x0
	str	xzr, [x4, x0]
	str	wzr, [x1, 8]
	ldr	w19, [x20, 56]
	str	x2, [x1, 16]
	cmp	w19, 47
	bne	.L129_\copy
	.p2align 5,,15
.L71_\copy:
	mov	w18, 6
	b	.L77_\copy
	.p2align 2,,3
.L78_\copy:
	cbnz	w1, .L79_\copy
	cmp	w19, 43
	beq	.L130_\copy
	cmp	w19, 42
	beq	.L131_\copy
.L79_\copy:
	ldr	w5, [x20, 24]
	mov	w2, 24
	mov	w1, 65535
	add	w19, w19, 16
	add	w3, w5, 1
	cmp	w3, w1
	umull	x2, w5, w2
	csinc	w3, w3, wzr, ls
	str	w3, [x20, 24]
	add	x3, x4, x2
	str	w19, [x4, x2]
	stp	w21, w0, [x3, 4]
	mov	w21, w5
	str	xzr, [x3, 16]
.L90_\copy:
	ldr	w19, [x20, 56]
	cmp	w19, 47
	beq	.L71_\copy
.L129_\copy:
	bhi	.L72_\copy
	cmp	w19, 42
	beq	.L71_\copy
.L73_\copy:
	cmp	w19, 42
	bhi	.L74_\copy
	cmp	w19, 37
	beq	.L95_\copy
	mov	w18, 2
	cmp	w19, 38
	beq	.L69_\copy
.L68_\copy:
	mov	w0, w21
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L76_\copy:
	.cfi_restore_state
	mov	w18, 3
	cmp	w19, 189
	beq	.L69_\copy
	mov	w18, 4
	cmp	w19, 190
	beq	.L69_\copy
	mov	w0, w21
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L74_\copy:
	.cfi_restore_state
	sub	w0, w19, #43
	and	w0, w0, -3
	cmp	w0, 1
	beq	.L68_\copy
	mov	w18, 5
	b	.L69_\copy
	.p2align 2,,3
.L131_\copy:
	ldr	x1, [x2, 16]
	cmp	x1, 1
	bne	.L79_\copy
	b	.L90_\copy
	.p2align 2,,3
.L81_\copy:
	cmp	w19, 60
	beq	.L86_\copy
	orr	x2, x1, x0
	cmp	w19, 124
	beq	.L88_\copy
.L85_\copy:
	eor	x2, x1, x0
	b	.L88_\copy
	.p2align 2,,3
.L127_\copy:
	cmp	w19, 42
	bne	.L73_\copy
	.p2align 5,,15
.L95_\copy:
	mov	w18, 6
	b	.L69_\copy
	.p2align 2,,3
.L128_\copy:
	bhi	.L68_\copy
	and	w0, w19, -3
	mov	w18, 4
	cmp	w0, 60
	beq	.L69_\copy
	mov	w0, w21
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L130_\copy:
	.cfi_restore_state
	ldr	x1, [x2, 16]
	cbnz	x1, .L79_\copy
	b	.L90_\copy
	.p2align 2,,3
.L86_\copy:
	cmp	x1, x0
	cset	x2, cc
	b	.L88_\copy
	.p2align 2,,3
.L80_\copy:
	sub	x2, x1, x0
	b	.L88_\copy
	.p2align 2,,3
.L82_\copy:
	mul	x2, x1, x0
	b	.L88_\copy
	.cfi_endproc
.LFE15_\copy:
	.size	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy, .-_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy, %function
_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy:
.LFB13_\copy:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -64]!
	.cfi_def_cfa_offset 64
	.cfi_offset 30, -64
	.cfi_offset 19, -56
	stp	x22, x23, [sp, 32]
	ldr	w1, [x0, 56]
	.cfi_offset 22, -32
	.cfi_offset 23, -24
	cbz	w1, .L145_\copy
	mov	x19, x0
	mov	x23, 0
	stp	x20, x21, [sp, 16]
	.cfi_offset 21, -40
	.cfi_offset 20, -48
	mov	w21, 0
.L144_\copy:
	cmp	w1, 123
	beq	.L134_\copy
	bhi	.L135_\copy
	sub	w0, w1, #41
	cmp	w0, 18
	bhi	.L167_\copy
	mov	x0, 19791209299968
	movk	x0, 0x800, lsl 48
	lsr	x0, x0, x1
	tbz	x0, 0, .L167_\copy
.L137_\copy:
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	ldr	w1, [x19, 56]
.L139_\copy:
	cbnz	w1, .L144_\copy
	.p2align 5,,15
.L168_\copy:
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
.L132_\copy:
	mov	x0, x23
	ldp	x22, x23, [sp, 32]
	ldp	x30, x19, [sp], 64
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 23
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L135_\copy:
	.cfi_def_cfa_offset 64
	.cfi_offset 19, -56
	.cfi_offset 20, -48
	.cfi_offset 21, -40
	.cfi_offset 22, -32
	.cfi_offset 23, -24
	.cfi_offset 30, -64
	.cfi_window_save
	cmp	w1, 125
	bne	.L167_\copy
.L138_\copy:
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	subs	w21, w21, #1
	beq	.L168_\copy
	ldr	w1, [x19, 56]
	b	.L139_\copy
	.p2align 2,,3
.L170_\copy:
	.cfi_offset 24, -16
	ldr	x24, [sp, 48]
	.cfi_restore 24
.L134_\copy:
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	add	w21, w21, 1
	ldr	w1, [x19, 56]
	cbnz	w1, .L144_\copy
	b	.L168_\copy
	.p2align 2,,3
.L167_\copy:
	str	x24, [sp, 48]
	.cfi_offset 24, -16
	mov	w24, 125
.L143_\copy:
	mov	w1, 0
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	mov	w22, w0
	ldr	w3, [x19, 56]
	lsl	x1, x23, 5
	sub	x23, x1, x23
	mov	x0, x19
	mov	w1, w22
	mov	w2, 1
	cmp	w3, 61
	beq	.L140_\copy
.L173_\copy:
	bl	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	add	x23, x23, w0, uxtw
.L141_\copy:
	ldr	w1, [x19, 56]
	and	w0, w1, -65
	cmp	w0, 59
	ccmp	w1, w24, 4, ne
	cset	w2, ne
	cmp	w1, 41
	ccmp	w1, 0, 4, ne
	cset	w0, ne
	tst	w2, w0
	bne	.L142_\copy
	cbz	w1, .L169_\copy
	cmp	w1, 123
	beq	.L170_\copy
	sub	w1, w1, #41
	bhi	.L171_\copy
	cmp	w1, 18
	bhi	.L143_\copy
	ldr	x24, [sp, 48]
	.cfi_remember_state
	.cfi_restore 24
	b	.L137_\copy
	.p2align 2,,3
.L171_\copy:
	.cfi_restore_state
	ldr	x24, [sp, 48]
	.cfi_remember_state
	.cfi_restore 24
	b	.L138_\copy
	.p2align 2,,3
.L140_\copy:
	.cfi_restore_state
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	mov	w1, 0
	bl	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	mov	w1, w22
	mov	w5, w0
	mov	w2, 1
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	mov	w20, w0
	mov	w1, w5
	mov	x0, x19
	add	x23, x23, w20, uxtw
	mov	w2, 1
	cbz	w5, .L141_\copy
	lsl	x5, x23, 5
	sub	x23, x5, x23
	b	.L173_\copy
	.p2align 2,,3
.L142_\copy:
	mov	x0, x19
	bl	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	ldr	w1, [x19, 56]
	ldr	x24, [sp, 48]
	.cfi_remember_state
	.cfi_restore 24
	cbnz	w1, .L144_\copy
	b	.L168_\copy
	.p2align 2,,3
.L169_\copy:
	.cfi_restore_state
	ldr	x24, [sp, 48]
	.cfi_restore 24
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
	b	.L132_\copy
	.p2align 2,,3
.L145_\copy:
	mov	x23, 0
	b	.L132_\copy
	.cfi_endproc
.LFE13_\copy:
	.size	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy, .-_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy
	.align	2
	.p2align 5,,15
	.global	lhw_score_copy_arm_\copy
	.type	lhw_score_copy_arm_\copy, %function
lhw_score_copy_arm_\copy:
.LFB12_\copy:
	.cfi_startproc
	hint	34 // bti c
	b	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy
	.cfi_endproc
.LFE12_\copy:
	.size	lhw_score_copy_arm_\copy, .-lhw_score_copy_arm_\copy
	.section	.rodata.cst8,"aM",@progbits,8
	.align	3
.LC0_\copy:
	.word	2
	.word	0
	.endr
	.arch armv8-a
	.text
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj, %function
_ZN12_GLOBAL__N_17releaseERNS_7MachineEj:
.LFB3939:
	.cfi_startproc
	cbz	w1, .L11
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -32]!
	.cfi_def_cfa_offset 32
	.cfi_offset 30, -32
	.cfi_offset 19, -24
	mov	w5, w1
	stp	x20, x21, [sp, 16]
	.cfi_offset 20, -16
	.cfi_offset 21, -8
	mov	x20, x0
	ldr	x19, [x0]
.L5:
	ubfiz	x4, x5, 5, 32
	add	x3, x19, x4
	ldr	w2, [x19, x4]
	sub	w2, w2, #1
	str	w2, [x19, x4]
	cbnz	w2, .L1
	ldr	w2, [x20, 8]
	ldp	w21, w1, [x3, 16]
	str	w2, [x3, 16]
	ldr	w0, [x3, 4]
	str	w5, [x20, 8]
	cmp	w0, 1
	bls	.L1
	cbnz	w1, .L15
.L4:
	mov	w5, w21
	cbnz	w21, .L5
.L1:
	ldp	x20, x21, [sp, 16]
	ldp	x30, x19, [sp], 32
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L15:
	.cfi_restore_state
	mov	x0, x20
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L4
	.p2align 2,,3
.L11:
	.cfi_def_cfa_offset 0
	.cfi_restore 19
	.cfi_restore 20
	.cfi_restore 21
	.cfi_restore 30
	.cfi_window_save
	ret
	.cfi_endproc
.LFE3939:
	.size	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj, .-_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_14findERNS_7MachineEj, %function
_ZN12_GLOBAL__N_14findERNS_7MachineEj:
.LFB3940:
	.cfi_startproc
	ldr	x11, [x0]
	ubfiz	x1, x1, 5, 32
	ldr	x6, [x0, 16]
	add	x12, x11, x1
	mov	x13, x0
	ldr	x10, [x12, 8]
	ubfx	x1, x10, 7, 13
	ubfx	w7, w10, 7, 13
	lsl	x2, x1, 3
	add	x0, x6, x1, lsl 3
	ldr	w1, [x6, x2]
	cbnz	w1, .L21
	b	.L16
	.p2align 2,,3
.L18:
	add	w1, w7, 1
	and	w7, w1, 8191
	ubfiz	x1, x1, 3, 13
	add	x0, x6, x1
	ldr	w1, [x6, x1]
	cbz	w1, .L16
.L21:
	ubfiz	x1, x1, 5, 32
	add	x1, x11, x1
	ldr	x2, [x1, 8]
	cmp	x10, x2
	bne	.L18
	ldr	w2, [x1, 20]
	ldr	w5, [x12, 20]
	cmp	w2, w5
	bne	.L18
	cbz	w5, .L16
	ldr	x4, [x13, 24]
	ldr	w9, [x1, 16]
	mov	w1, 0
	ldr	w8, [x12, 16]
	b	.L19
	.p2align 2,,3
.L20:
	add	w1, w1, 1
	cmp	w5, w1
	beq	.L16
.L19:
	add	w3, w9, w1
	add	w2, w8, w1
	ldrb	w3, [x4, w3, uxtw]
	ldrb	w2, [x4, w2, uxtw]
	cmp	w3, w2
	beq	.L20
	cmp	w5, w1
	bne	.L18
.L16:
	ret
	.cfi_endproc
.LFE3940:
	.size	_ZN12_GLOBAL__N_14findERNS_7MachineEj, .-_ZN12_GLOBAL__N_14findERNS_7MachineEj
	.align	2
	.p2align 5,,15
	.type	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0, %function
_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0:
.LFB3974:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -112]!
	.cfi_def_cfa_offset 112
	.cfi_offset 30, -112
	.cfi_offset 19, -104
	mov	x6, 0
	mov	w19, 0
	stp	x20, x21, [sp, 16]
	.cfi_offset 20, -96
	.cfi_offset 21, -88
	mov	x21, x4
	mov	x20, x5
	stp	x22, x23, [sp, 32]
	stp	x24, x25, [sp, 48]
	.cfi_offset 22, -80
	.cfi_offset 23, -72
	.cfi_offset 24, -64
	.cfi_offset 25, -56
	mov	w24, 208
	stp	x26, x27, [sp, 64]
	umull	x24, w1, w24
	.cfi_offset 26, -48
	.cfi_offset 27, -40
	mov	x26, x0
	ldr	x25, [x0]
	mov	w27, w1
	add	x22, x25, x24
	ldr	w8, [x25, x24]
	add	x23, x22, 16
	.p2align 5,,15
.L30:
	ldr	x7, [x23, x6, lsl 3]
	cmp	x7, x2
	ccmp	w8, w6, 0, cc
	add	x6, x6, 1
	cinc	w19, w19, hi
	cmp	x6, 14
	bne	.L30
	ldr	w6, [x22, 4]
	cbnz	w6, .L31
	uxtw	x0, w19
	cmp	w8, w19
	bls	.L32
	add	x1, x0, 2
	ldr	x1, [x22, x1, lsl 3]
	cmp	x2, x1
	beq	.L77
.L32:
	add	x1, x22, x0, lsl 2
	add	x5, sp, 100
	add	x4, sp, 104
	mov	x0, x26
	str	wzr, [sp, 100]
	ldr	w1, [x1, 136]
	str	xzr, [sp, 104]
	bl	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	tbz	x0, 0, .L34
	ldr	x2, [sp, 104]
	ldr	w8, [x25, x24]
	ldr	w6, [x22, 4]
	ldr	w3, [sp, 100]
.L31:
	cmp	w8, 13
	bls	.L78
	ldr	w19, [x26, 8]
	mov	w7, 208
	str	x28, [sp, 80]
	.cfi_offset 28, -32
	add	w0, w19, 1
	str	w0, [x26, 8]
	umull	x7, w19, w7
	add	x28, x25, x7
	str	w6, [x28, 4]
	cbz	w6, .L45
	add	x8, x22, 72
	add	x5, x28, 16
	add	x1, x22, 164
	add	x4, x28, 136
	mov	w0, 7
	mov	x6, 0
	str	w0, [x25, x7]
	.p2align 5,,15
.L46:
	ldr	x0, [x8, x6, lsl 3]
	str	x0, [x5, x6, lsl 3]
	ldr	w0, [x1, x6, lsl 2]
	str	w0, [x4, x6, lsl 2]
	add	x6, x6, 1
	cmp	x6, 7
	bne	.L46
	ldr	x1, [x28, 16]
	add	x5, sp, 100
	ldr	w0, [x22, 8]
	add	x4, sp, 104
	str	w6, [x25, x24]
	cmp	x2, x1
	str	w0, [x28, 8]
	csel	w1, w27, w19, cc
	str	w19, [x22, 8]
	mov	x0, x26
	bl	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	ldr	x0, [x28, 16]
	str	x0, [x21]
.L48:
	ldr	x28, [sp, 80]
	.cfi_remember_state
	.cfi_restore 28
	str	w19, [x20]
	mov	w0, 1
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x24, x25, [sp, 48]
	ldp	x26, x27, [sp, 64]
	ldp	x30, x19, [sp], 112
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 26
	.cfi_restore 27
	.cfi_restore 24
	.cfi_restore 25
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L45:
	.cfi_restore_state
	add	x4, x24, 80
	add	x1, x7, 16
	add	x4, x25, x4
	add	x1, x25, x1
	ldr	x5, [x22, 72]
	mov	w8, 6
	mov	x0, 0
	str	w8, [x25, x7]
.L49:
	ldr	q31, [x4, x0]
	str	q31, [x1, x0]
	add	x0, x0, 16
	cmp	x0, 48
	bne	.L49
	add	x4, x28, 136
	add	x8, x22, 168
	mov	x0, 0
	.p2align 5,,15
.L50:
	ldr	w1, [x8, x0]
	str	w1, [x4, x0]
	add	x0, x0, 4
	cmp	x0, 28
	bne	.L50
	mov	w4, 7
	str	w4, [x25, x24]
	mov	w8, 8
	cmp	x2, x5
	bcs	.L79
.L51:
	mov	x0, 0
	.p2align 5,,15
.L52:
	ldr	x1, [x23, x0, lsl 3]
	cmp	x2, x1
	ccmp	w4, w0, 0, hi
	add	x0, x0, 1
	cinc	w6, w6, hi
	cmp	x0, 14
	bne	.L52
	cmp	w6, w4
	bcs	.L57
	sub	w1, w4, #1
	uxtw	x4, w4
	sub	w7, w1, w6
	add	x0, x4, 2
	sub	x7, x4, x7
	add	x9, x22, 8
	sub	x4, x1, x4
	add	x0, x22, x0, lsl 3
	add	x7, x9, x7, lsl 3
	.p2align 5,,15
.L56:
	ldr	x1, [x0, x4, lsl 3]
	str	x1, [x0], -8
	cmp	x0, x7
	bne	.L56
.L57:
	add	w9, w6, 1
	cmp	w9, w8
	bcs	.L55
	sub	w4, w8, #2
	uxtw	x1, w8
	sub	w4, w4, w6
	add	x0, x1, 34
	sub	x4, x1, x4
	add	x10, x22, 132
	sub	w7, w8, #1
	add	x0, x22, x0, lsl 2
	add	x4, x10, x4, lsl 2
	sub	x7, x7, x1
	.p2align 5,,15
.L58:
	ldr	w1, [x0, x7, lsl 2]
	str	w1, [x0], -4
	cmp	x0, x4
	bne	.L58
.L55:
	uxtw	x6, w6
	add	x9, x22, w9, uxtw 2
	add	x0, x6, 2
	str	x2, [x22, x0, lsl 3]
	str	w3, [x9, 136]
	str	w8, [x22]
	str	x5, [x21]
	b	.L48
	.p2align 2,,3
.L78:
	.cfi_restore 28
	cmp	w19, w8
	bcs	.L36
	sub	w4, w8, #1
	uxtw	x1, w8
	sub	w9, w4, w19
	add	w0, w8, 2
	sub	x9, x1, x9
	add	x7, x22, 8
	sub	x4, x4, x1
	add	x0, x22, x0, lsl 3
	add	x7, x7, x9, lsl 3
	.p2align 5,,15
.L37:
	ldr	x5, [x0, x4, lsl 3]
	str	x5, [x0], -8
	cmp	x0, x7
	bne	.L37
	cbnz	w6, .L80
.L38:
	add	w6, w8, 1
	add	w7, w19, 1
	cmp	w6, w7
	bls	.L43
	sub	w4, w8, #1
	uxtw	x9, w8
	sub	w4, w4, w19
	add	w0, w8, 34
	sub	x4, x9, x4
	add	x1, x22, 132
	uxtw	x5, w6
	add	x0, x22, x0, lsl 2
	add	x4, x1, x4, lsl 2
	sub	x5, x5, x9
	.p2align 5,,15
.L42:
	ldr	w1, [x0]
	str	w1, [x0, x5, lsl 2]
	sub	x0, x0, #4
	cmp	x0, x4
	bne	.L42
.L43:
	add	x7, x22, w7, uxtw 2
	uxtw	x0, w19
	str	w3, [x7, 136]
.L40:
	add	x0, x0, 2
	str	x2, [x22, x0, lsl 3]
	str	w6, [x25, x24]
.L34:
	ldp	x20, x21, [sp, 16]
	mov	w0, 0
	ldp	x22, x23, [sp, 32]
	ldp	x24, x25, [sp, 48]
	ldp	x26, x27, [sp, 64]
	ldp	x30, x19, [sp], 112
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 26
	.cfi_restore 27
	.cfi_restore 24
	.cfi_restore 25
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
.L79:
	.cfi_def_cfa_offset 112
	.cfi_offset 19, -104
	.cfi_offset 20, -96
	.cfi_offset 21, -88
	.cfi_offset 22, -80
	.cfi_offset 23, -72
	.cfi_offset 24, -64
	.cfi_offset 25, -56
	.cfi_offset 26, -48
	.cfi_offset 27, -40
	.cfi_offset 28, -32
	.cfi_offset 30, -112
	.cfi_window_save
	ldr	w4, [x25, x7]
	mov	x22, x28
	add	x23, x28, 16
	add	w8, w4, 1
	b	.L51
.L80:
	.cfi_restore 28
	add	w0, w1, 34
	add	x1, x22, 132
	add	x1, x1, x9, lsl 2
	add	x0, x22, x0, lsl 2
	.p2align 5,,15
.L39:
	ldr	w5, [x0, x4, lsl 2]
	str	w5, [x0], -4
	cmp	x1, x0
	bne	.L39
.L59:
	uxtw	x0, w19
	add	w6, w8, 1
	add	x1, x22, x0, lsl 2
	str	w3, [x1, 136]
	b	.L40
.L77:
	add	w0, w19, 1
	mov	x19, x0
	b	.L32
.L36:
	cbnz	w6, .L59
	b	.L38
	.cfi_endproc
.LFE3974:
	.size	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0, .-_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	.align	2
	.p2align 5,,15
	.global	lhw_score_compile_arm
	.type	lhw_score_compile_arm, %function
lhw_score_compile_arm:
.LFB3954:
	.cfi_startproc
	hint	34 // bti c
	movi	v31.4s, 0
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -144]!
	.cfi_def_cfa_offset 144
	.cfi_offset 30, -144
	.cfi_offset 19, -136
	mov	x4, x2
	add	x6, sp, 72
	stp	x20, x21, [sp, 16]
	add	x5, x2, 196608
	stp	x22, x23, [sp, 32]
	mov	w8, 1
	mov	w7, 59
	stp	x24, x25, [sp, 48]
	.cfi_offset 20, -128
	.cfi_offset 21, -120
	.cfi_offset 22, -112
	.cfi_offset 23, -104
	.cfi_offset 24, -96
	.cfi_offset 25, -88
	str	q31, [sp, 72]
	stp	q31, q31, [x6, 16]
	str	q31, [sp, 120]
	str	x0, [sp, 64]
	str	x1, [sp, 80]
	str	w8, [sp, 88]
	stp	x2, x3, [sp, 96]
	str	w7, [sp, 120]
	.p2align 5,,15
.L82:
	str	xzr, [x4], 24
	cmp	x5, x4
	bne	.L82
	mov	x25, 31765
	mov	x24, 58809
	mov	x23, 4587
	movk	x25, 0x7f4a, lsl 16
	movk	x24, 0x1ce4, lsl 16
	movk	x23, 0x1331, lsl 16
	movk	x25, 0x79b9, lsl 32
	movk	x24, 0x476d, lsl 32
	movk	x23, 0x49bb, lsl 32
	adrp	x19, .LANCHOR0
	adrp	x1, :got:lhw_score_copy_arm_13;ldr	x1, [x1, :got_lo12:lhw_score_copy_arm_13]
	add	x20, sp, 64
	add	x19, x19, :lo12:.LANCHOR0
	mov	w22, 0
	mov	x21, 0
	movk	x25, 0x9e37, lsl 48
	movk	x24, 0xbf58, lsl 48
	movk	x23, 0x94d0, lsl 48
	b	.L84
	.p2align 2,,3
.L87:
	eor	x0, x0, x0, lsr 31
	ubfx	x0, x0, 8, 5
	ldr	x1, [x19, x0, lsl 3]
.L84:
	mov	x0, x20
	blr	x1
	eor	x1, x0, x21
	add	x1, x1, x25
	add	w22, w22, 1
	ldr	w2, [sp, 120]
	eor	x1, x1, x1, lsr 30
	add	x0, x25, w22, uxtw
	eor	x0, x0, x0, lsr 30
	mul	x1, x1, x24
	mul	x0, x0, x24
	eor	x1, x1, x1, lsr 27
	eor	x0, x0, x0, lsr 27
	mul	x1, x1, x23
	mul	x0, x0, x23
	eor	x21, x1, x1, lsr 31
	cbnz	w2, .L87
	ldr	x1, [sp, 112]
	ldr	w0, [sp, 88]
	ldp	x22, x23, [sp, 32]
	eor	x0, x1, x0, lsl 40
	ldp	x24, x25, [sp, 48]
	eor	x0, x0, x21
	ldp	x20, x21, [sp, 16]
	ldp	x30, x19, [sp], 144
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 24
	.cfi_restore 25
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.cfi_endproc
.LFE3954:
	.size	lhw_score_compile_arm, .-lhw_score_compile_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_pack_arm
	.type	lhw_score_pack_arm, %function
lhw_score_pack_arm:
.LFB3955:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	movi	v31.4s, 0
	stp	x30, x19, [sp, -48]!
	.cfi_def_cfa_offset 48
	.cfi_offset 30, -48
	.cfi_offset 19, -40
	mov	x4, x2
	add	x5, x2, 65536
	stp	x20, x21, [sp, 16]
	str	x22, [sp, 32]
	.cfi_offset 20, -32
	.cfi_offset 21, -24
	.cfi_offset 22, -16
	.p2align 5,,15
.L89:
	str	q31, [x4], 16
	cmp	x5, x4
	bne	.L89
	mov	x13, 3137339392
	mov	x18, 65499
	movk	x13, 0xbcdc, lsl 32
	mov	x30, x1
	mov	x14, 0
	mov	x7, 0
	mov	x9, 0
	mov	x4, 1
	movk	x13, 0xcf1b, lsl 48
	mov	x15, 65535
	mov	x12, 262112
	mov	x16, 15
	movk	x18, 0x3, lsl 16
	mov	x17, 12
	b	.L108
	.p2align 2,,3
.L90:
	add	x4, x4, 1
	add	x4, x4, x7, lsr 6
	add	x7, x7, 1
	cmp	x4, x12
	bcs	.L129
.L108:
	ldr	x8, [x0, x4]
	add	x21, x0, x4
	mul	x5, x8, x13
	lsr	x5, x5, 50
	lsl	x5, x5, 2
	ldr	w19, [x2, x5]
	str	w4, [x2, x5]
	uxtw	x5, w19
	sub	x20, x4, x5
	cmp	x20, x15
	bhi	.L90
	ldr	x10, [x0, w19, uxtw]
	add	x6, x0, x5
	cmp	w10, w8
	bne	.L90
	add	x22, x4, 4
	cmp	x22, x12
	bcs	.L130
	sub	x11, x18, x4
	mov	x5, 4
	lsr	x11, x11, 3
	add	x11, x17, w11, uxtw 3
	b	.L95
	.p2align 2,,3
.L94:
	cmp	x7, x11
	beq	.L131
	mov	x5, x7
.L95:
	ldr	x8, [x21, x5]
	add	x7, x5, 8
	ldr	x10, [x6, x5]
	cmp	x8, x10
	beq	.L94
	eor	x6, x8, x10
	rbit	x6, x6
	clz	x6, x6
	add	x7, x5, x6, lsr 3
	mov	x5, 15
	sub	x6, x7, #4
	add	x22, x7, x4
	cmp	x6, x5
	lsl	x21, x7, 20
	csel	x5, x6, x5, ls
	and	w5, w5, 255
.L92:
	sub	x11, x4, x9
	mov	x10, x30
	cmp	x11, 15
	csel	x8, x11, x16, ls
	orr	w5, w5, w8, lsl 4
	strb	w5, [x10], 1
	cmp	x11, 14
	bhi	.L132
.L96:
	cbz	x11, .L104
	ldr	q31, [x0, x9]
	str	q31, [x30, 1]
.L104:
	add	x5, x10, x11
	sub	w19, w4, w19
	strb	w19, [x10, x11]
	lsr	x4, x20, 8
	add	x30, x5, 2
	strb	w4, [x5, 1]
	cmp	x6, 14
	bhi	.L133
.L105:
	add	x5, x0, x22
	lsl	x4, x14, 5
	eor	x6, x20, x11, lsl 40
	sub	x4, x4, x14
	eor	x6, x6, x21
	mov	x9, x22
	ldr	x5, [x5, -2]
	add	x14, x6, x4
	mov	x4, x22
	sub	w22, w22, #2
	mov	x7, 0
	mul	x5, x5, x13
	lsr	x5, x5, 50
	str	w22, [x2, x5, lsl 2]
	cmp	x4, x12
	bcc	.L108
.L129:
	mov	x5, 262144
	sub	x5, x5, x9
	cmp	x5, 15
	mov	x4, x30
	mov	x2, 15
	csel	x2, x5, x2, ls
	ubfiz	w2, w2, 4, 4
	strb	w2, [x4], 1
	cmp	x5, 14
	bls	.L109
	mov	x2, 65521
	mov	w6, -1
	movk	x2, 0x3, lsl 16
	sub	x2, x2, x9
	cmp	x2, 254
	bls	.L134
	.p2align 5,,15
.L110:
	mov	x7, x4
	sub	x2, x2, #255
	strb	w6, [x4], 1
	cmp	x2, 254
	bhi	.L110
	strb	w2, [x4]
	add	x4, x7, 2
.L111:
	add	x8, x0, x9
	mov	x2, 0
	.p2align 5,,15
.L113:
	ldrb	w0, [x8, x2]
	strb	w0, [x4, x2]
	add	x2, x2, 1
	cmp	x5, x2
	bhi	.L113
.L112:
	add	x0, x4, x5
	sub	x0, x0, x1
	ldr	x22, [sp, 32]
	ldp	x20, x21, [sp, 16]
	ldp	x30, x19, [sp], 48
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 22
	.cfi_restore 20
	.cfi_restore 21
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	str	x0, [x3]
	eor	x0, x14, x0
	ret
.L131:
	.cfi_restore_state
	add	x6, x5, 4
	add	x22, x11, x4
	mov	x5, 15
	lsl	x21, x11, 20
	cmp	x6, x5
	sub	x11, x4, x9
	csel	x5, x6, x5, ls
	mov	x10, x30
	cmp	x11, 15
	and	w5, w5, 255
	csel	x8, x11, x16, ls
	orr	w5, w5, w8, lsl 4
	strb	w5, [x10], 1
	cmp	x11, 14
	bls	.L96
.L132:
	sub	x5, x11, #15
	cmp	x5, 254
	bls	.L97
	mov	w30, -1
	.p2align 5,,15
.L98:
	mov	x8, x10
	sub	x5, x5, #255
	strb	w30, [x10], 1
	cmp	x5, 254
	bhi	.L98
	strb	w5, [x10]
	add	x10, x8, 2
.L100:
	add	x8, x0, x9
	mov	x5, 0
	.p2align 5,,15
.L103:
	ldr	q31, [x8, x5]
	str	q31, [x10, x5]
	add	x5, x5, 16
	cmp	x11, x5
	bhi	.L103
	add	x5, x10, x11
	sub	w19, w4, w19
	strb	w19, [x10, x11]
	lsr	x4, x20, 8
	add	x30, x5, 2
	strb	w4, [x5, 1]
	cmp	x6, 14
	bls	.L105
.L133:
	sub	x7, x7, #19
	cmp	x7, 254
	bls	.L106
	mov	w4, -1
	.p2align 5,,15
.L107:
	sub	x7, x7, #255
	strb	w4, [x30], 1
	cmp	x7, 254
	bhi	.L107
.L106:
	strb	w7, [x30], 1
	b	.L105
.L109:
	cbnz	x5, .L111
	b	.L112
.L134:
	add	x4, x30, 2
	strb	w2, [x30, 1]
	b	.L111
.L130:
	mov	x21, 4194304
	mov	w5, 0
	mov	x6, 0
	mov	x7, 4
	b	.L92
.L97:
	add	x10, x30, 2
	strb	w5, [x30, 1]
	b	.L100
	.cfi_endproc
.LFE3955:
	.size	lhw_score_pack_arm, .-lhw_score_pack_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_unpack_arm
	.type	lhw_score_unpack_arm, %function
lhw_score_unpack_arm:
.LFB3956:
	.cfi_startproc
	hint	34 // bti c
	mov	x4, x0
	add	x8, x0, x1
	mov	x7, 0
	mov	x1, x2
	ldrb	w3, [x4], 1
	lsr	w6, w3, 4
	ubfx	x5, x3, 4, 4
	cmp	w6, 15
	beq	.L170
	.p2align 5,,15
.L136:
	sub	x6, x8, x4
	cmp	x6, x5
	bls	.L139
	ldr	q31, [x0, 1]
	str	q31, [x1]
.L140:
	ldrh	w6, [x4, x5]
	add	x1, x1, x5
	add	x4, x4, x5
	and	w3, w3, 15
	add	x0, x4, 2
	sub	x5, x1, x6
	cmp	w3, 15
	beq	.L171
	.p2align 5,,15
.L146:
	add	w3, w3, 4
	and	x3, x3, 255
	cmp	x6, 15
	bls	.L150
.L149:
	ldr	q31, [x5]
	str	q31, [x1]
	cmp	x3, 16
	bls	.L169
	mov	x4, 16
	.p2align 5,,15
.L153:
	ldr	q31, [x5, x4]
	str	q31, [x1, x4]
	add	x4, x4, 16
	cmp	x4, x3
	bcc	.L153
.L169:
	add	x1, x1, x3
.L151:
	lsl	x4, x7, 5
	sub	x7, x4, x7
	mov	x4, x0
	add	x7, x7, x3
	ldrb	w3, [x4], 1
	lsr	w6, w3, 4
	ubfx	x5, x3, 4, 4
	cmp	w6, 15
	bne	.L136
.L170:
	mov	x5, 15
	.p2align 5,,15
.L137:
	ldrb	w0, [x4], 1
	add	x5, x5, w0, uxtw
	cmp	w0, 255
	beq	.L137
	sub	x0, x8, x4
	cmp	x0, x5
	bls	.L139
	ldr	q31, [x4]
	str	q31, [x1]
	cmp	x5, 16
	bls	.L140
	mov	x0, 16
	.p2align 5,,15
.L145:
	ldr	q31, [x4, x0]
	str	q31, [x1, x0]
	add	x0, x0, 16
	cmp	x5, x0
	bhi	.L145
	ldrh	w6, [x4, x5]
	add	x1, x1, x5
	add	x4, x4, x5
	and	w3, w3, 15
	add	x0, x4, 2
	sub	x5, x1, x6
	cmp	w3, 15
	bne	.L146
.L171:
	mov	x3, 15
	.p2align 5,,15
.L147:
	ldrb	w4, [x0], 1
	add	x3, x3, w4, uxtw
	cmp	w4, 255
	beq	.L147
	add	x3, x3, 4
	cmp	x6, 15
	bhi	.L149
	cbz	x3, .L151
	.p2align 5,,15
.L150:
	mov	x4, 0
	.p2align 5,,15
.L154:
	ldrb	w6, [x5, x4]
	strb	w6, [x1, x4]
	add	x4, x4, 1
	cmp	x4, x3
	bne	.L154
	b	.L169
	.p2align 2,,3
.L139:
	mov	x0, 0
	cbz	x5, .L143
	.p2align 5,,15
.L142:
	ldrb	w3, [x4, x0]
	strb	w3, [x1, x0]
	add	x0, x0, 1
	cmp	x0, x5
	bne	.L142
.L143:
	add	x0, x1, x5
	sub	x0, x0, x2
	eor	x0, x0, x7
	ret
	.cfi_endproc
.LFE3956:
	.size	lhw_score_unpack_arm, .-lhw_score_unpack_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_script_arm
	.type	lhw_score_script_arm, %function
lhw_score_script_arm:
.LFB3957:
	.cfi_startproc
	hint	34 // bti c
	movi	v30.4s, 0
	hint	25 // paciasp
	.cfi_window_save
	sub	sp, sp, #528
	.cfi_def_cfa_offset 528
	add	x7, sp, 124
	mov	x18, x1
	movi	v31.4s, 0
	mov	x14, x3
	stp	x30, x19, [sp]
	add	x15, x3, 65536
	mov	x6, x3
	stp	x20, x21, [sp, 16]
	mov	w1, 1
	stp	x22, x23, [sp, 32]
	.cfi_offset 30, -528
	.cfi_offset 19, -520
	.cfi_offset 20, -512
	.cfi_offset 21, -504
	.cfi_offset 22, -496
	.cfi_offset 23, -488
	mov	x22, x0
	mov	x23, x4
	stp	x24, x25, [sp, 48]
	.cfi_offset 24, -480
	.cfi_offset 25, -472
	mov	x24, x5
	stp	x26, x27, [sp, 64]
	str	x18, [sp, 112]
	str	q30, [sp, 124]
	stp	q30, q30, [x7, 16]
	str	wzr, [x7, 144]
	str	w1, [sp, 120]
	stp	x3, x4, [sp, 128]
	stp	q30, q30, [x7, 48]
	stp	q30, q30, [x7, 80]
	stp	q30, q30, [x7, 112]
	.cfi_offset 26, -464
	.cfi_offset 27, -456
	.p2align 5,,15
.L173:
	str	q31, [x6], 16
	cmp	x15, x6
	bne	.L173
	sub	w0, w2, #2
	mov	w1, 31153
	movk	w1, 0x9e37, lsl 16
	sub	w4, w2, #1
	udiv	w7, w1, w0
	msub	w7, w7, w0, w1
	orr	w7, w7, 1
	cmp	w2, 1
	bls	.L174
	mov	w1, 1
	mov	w3, w1
	.p2align 5,,15
.L177:
	ubfiz	x0, x1, 5, 32
	add	w1, w7, w1
	add	x5, x18, x0
	cmp	w2, w1
	sub	w6, w1, w4
	csel	w1, w6, w1, ls
	cmp	w4, w3
	csel	w6, w1, wzr, hi
	str	w6, [x5, 16]
	add	w3, w3, 1
	str	wzr, [x18, x0]
	cmp	w3, w2
	bne	.L177
.L174:
	adrp	x21, .L181
	add	x20, sp, 272
	add	x21, x21, :lo12:.L181
	mov	x19, 0
	mov	x7, 0
	mov	x25, 0
	.p2align 5,,15
.L178:
	hint	36 // bti j
	ldr	w2, [x22, x7, lsl 2]
	add	x26, x7, 1
	add	x19, x19, 1
	and	w1, w2, 255
	lsr	w7, w2, 8
	cmp	w1, 18
	bls	.L256
	ldp	x30, x19, [sp]
	mov	x0, 0
	ldp	x20, x21, [sp, 16]
	ldp	x22, x23, [sp, 32]
	ldp	x24, x25, [sp, 48]
	ldp	x26, x27, [sp, 64]
	add	sp, sp, 528
	.cfi_remember_state
	.cfi_restore 26
	.cfi_restore 27
	.cfi_restore 24
	.cfi_restore 25
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_restore 30
	.cfi_restore 19
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L256:
	.cfi_restore_state
	ldrh	w1, [x21,w1,uxtw #1]
	adr	x0, .Lrtx181
	add	x1, x0, w1, sxth #2
	br	x1
.Lrtx181:
	.section	.rodata
	.align	0
	.align	2
.L181:
	.2byte	(.L199 - .Lrtx181) / 4
	.2byte	(.L198 - .Lrtx181) / 4
	.2byte	(.L197 - .Lrtx181) / 4
	.2byte	(.L196 - .Lrtx181) / 4
	.2byte	(.L195 - .Lrtx181) / 4
	.2byte	(.L194 - .Lrtx181) / 4
	.2byte	(.L178 - .Lrtx181) / 4
	.2byte	(.L192 - .Lrtx181) / 4
	.2byte	(.L191 - .Lrtx181) / 4
	.2byte	(.L190 - .Lrtx181) / 4
	.2byte	(.L189 - .Lrtx181) / 4
	.2byte	(.L188 - .Lrtx181) / 4
	.2byte	(.L187 - .Lrtx181) / 4
	.2byte	(.L186 - .Lrtx181) / 4
	.2byte	(.L185 - .Lrtx181) / 4
	.2byte	(.L184 - .Lrtx181) / 4
	.2byte	(.L183 - .Lrtx181) / 4
	.2byte	(.L237 - .Lrtx181) / 4
	.2byte	(.L180 - .Lrtx181) / 4
	.text
.L183:
	hint	36 // bti j
	ldr	w1, [x20, -4]
	mov	x7, x26
	sub	x20, x20, #4
	cbz	w1, .L178
.L253:
	add	x0, sp, 112
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L184:
	hint	36 // bti j
	ldr	w1, [x20, -4]
	uxtw	x6, w7
	ldr	w4, [sp, 120]
	adrp	x2, .LC5
	str	w4, [x20, -4]
	add	x0, sp, 112
	ubfiz	x3, x1, 5, 32
	ldr	d31, [x2, #:lo12:.LC5]
	add	x3, x18, x3
	ubfiz	x4, x4, 5, 32
	add	x5, x18, x4
	ldr	x3, [x3, 8]
	ldr	w7, [x5, 16]
	str	d31, [x18, x4]
	udiv	x2, x3, x6
	str	w7, [sp, 120]
	mov	x7, x26
	msub	x2, x2, x6, x3
	stp	x2, xzr, [x5, 8]
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L185:
	hint	36 // bti j
	ldr	w1, [x20, -4]
	mov	x8, 31765
	movk	x8, 0x7f4a, lsl 16
	mov	x6, 58809
	movk	x8, 0x79b9, lsl 32
	movk	x6, 0x1ce4, lsl 16
	ubfiz	x2, x1, 5, 32
	movk	x8, 0x9e37, lsl 48
	add	x2, x18, x2
	movk	x6, 0x476d, lsl 32
	movk	x6, 0xbf58, lsl 48
	ldr	w3, [sp, 120]
	mov	x5, 4587
	adrp	x0, .LC5
	ldr	x2, [x2, 8]
	movk	x5, 0x1331, lsl 16
	movk	x5, 0x49bb, lsl 32
	str	w3, [x20, -4]
	add	x2, x2, x8
	ubfiz	x3, x3, 5, 32
	movk	x5, 0x94d0, lsl 48
	add	x4, x18, x3
	eor	x2, x2, x2, lsr 30
	ldr	d31, [x0, #:lo12:.LC5]
	add	x0, sp, 112
	ldr	w7, [x4, 16]
	mul	x2, x2, x6
	str	d31, [x18, x3]
	str	w7, [sp, 120]
	mov	x7, x26
	eor	x2, x2, x2, lsr 27
	mul	x2, x2, x5
	eor	x2, x2, x2, lsr 31
	stp	x2, xzr, [x4, 8]
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L186:
	hint	36 // bti j
	ldr	w1, [x20, -4]
	ubfiz	x0, x1, 5, 32
	add	x0, x18, x0
	ldr	w0, [x0, 16]
	cbz	w0, .L219
	ubfiz	x3, x0, 5, 32
	ldr	w2, [x18, x3]
	add	w2, w2, 1
	str	w2, [x18, x3]
.L219:
	str	w0, [x20, -4]
	mov	x7, x26
	add	x0, sp, 112
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L187:
	hint	36 // bti j
	ldr	w1, [x20, -4]
	add	x0, sp, 112
	mov	x7, x26
	ubfiz	x2, x1, 5, 32
	add	x2, x18, x2
	ldr	w2, [x2, 20]
	str	w2, [x20, -4]
	ubfiz	x2, x2, 5, 32
	ldr	w3, [x18, x2]
	add	w3, w3, 1
	str	w3, [x18, x2]
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L188:
	hint	36 // bti j
	ldp	w3, w2, [x20, -8]
	sub	x5, x20, #4
	mov	x4, 0
	cmp	w3, 0
	ccmp	w2, 0, 4, ne
	beq	.L217
	ubfiz	x1, x3, 5, 32
	ubfiz	x0, x2, 5, 32
	add	x1, x18, x1
	add	x0, x18, x0
	ldr	x4, [x1, 8]
	ldr	x0, [x0, 8]
	eor	x4, x4, x0
.L217:
	ldr	w0, [sp, 120]
	adrp	x1, .LC6
	str	w0, [x20, -8]
	mov	x20, x5
	ldr	d31, [x1, #:lo12:.LC6]
	mov	x7, x26
	ubfiz	x0, x0, 5, 32
	add	x1, x18, x0
	ldr	w5, [x1, 16]
	str	d31, [x18, x0]
	str	w5, [sp, 120]
	str	x4, [x1, 8]
	stp	w2, w3, [x1, 16]
	b	.L178
.L189:
	hint	36 // bti j
	str	x28, [sp, 80]
	.cfi_offset 28, -448
	add	x28, sp, 112
	ldp	w27, w0, [x20, -8]!
	str	w0, [sp, 108]
	mov	x0, x28
	mov	w1, w27
	bl	_ZN12_GLOBAL__N_14findERNS_7MachineEj
	mov	x6, x0
	ldr	w0, [x0]
	cbnz	w0, .L257
	str	w27, [x6]
.L216:
	ldr	w0, [sp, 108]
	mov	x7, x26
	ldr	x28, [sp, 80]
	.cfi_restore 28
	str	w0, [x6, 4]
	b	.L178
.L190:
	hint	36 // bti j
	str	x28, [sp, 80]
	.cfi_offset 28, -448
	add	x27, sp, 112
	ldr	w28, [x20, -4]
	mov	x0, x27
	mov	w1, w28
	bl	_ZN12_GLOBAL__N_14findERNS_7MachineEj
	ldr	w1, [x0]
	cbz	w1, .L213
	ldr	w0, [x0, 4]
	ubfiz	x2, x0, 5, 32
	ldr	w1, [x18, x2]
	add	w1, w1, 1
	str	w1, [x18, x2]
.L214:
	str	w0, [x20, -4]
	mov	w1, w28
	mov	x0, x27
	mov	x7, x26
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	ldr	x28, [sp, 80]
	.cfi_restore 28
	b	.L178
.L191:
	hint	36 // bti j
	cmp	x25, x24
	bcc	.L205
	b	.L206
	.p2align 2,,3
.L258:
	add	x25, x25, 1
	cmp	x24, x25
	beq	.L206
.L205:
	ldrb	w1, [x23, x25]
	orr	w1, w1, 32
	sub	w1, w1, #97
	and	w1, w1, 255
	cmp	w1, 25
	bhi	.L258
	cmp	x25, x24
	bcs	.L206
	mov	x3, x25
	mov	x0, 5381
	b	.L207
	.p2align 2,,3
.L209:
	add	x0, x0, x0, lsl 5
	add	x3, x3, 1
	eor	x0, x2, x0
	cmp	x24, x3
	beq	.L212
.L207:
	ldrb	w2, [x23, x3]
	orr	w1, w2, 32
	sub	w1, w1, #97
	and	w1, w1, 255
	cmp	w1, 25
	bls	.L209
.L212:
	cmp	x3, x25
	bls	.L255
	mov	x2, 31765
	ldr	w1, [sp, 120]
	movk	x2, 0x7f4a, lsl 16
	movi	v31.2s, 0x1
	movk	x2, 0x79b9, lsl 32
	sub	w5, w3, w25
	movk	x2, 0x9e37, lsl 48
	ubfiz	x4, x1, 5, 32
	mul	x0, x0, x2
	add	x2, x18, x4
	ldr	w6, [x2, 16]
	str	d31, [x18, x4]
	str	w6, [sp, 120]
	str	x0, [x2, 8]
	stp	w25, w5, [x2, 16]
.L211:
	mov	x7, x26
	mov	x25, x3
	str	w1, [x20], 4
	b	.L178
.L192:
	hint	36 // bti j
	ldr	w1, [x20, -4]
	sub	x20, x20, #4
	cbz	w1, .L178
	ubfiz	x0, x1, 5, 32
	add	x0, x18, x0
	ldr	x0, [x0, 8]
	cbz	x0, .L253
	add	x0, sp, 112
	mov	x7, x26
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L194:
	hint	36 // bti j
	ldp	w1, w7, [x20, -8]
	adrp	x3, .LC5
	ldr	w0, [sp, 120]
	add	x6, sp, 112
	ldr	d31, [x3, #:lo12:.LC5]
	sub	x8, x20, #4
	ubfiz	x2, x1, 5, 32
	ubfiz	x3, x7, 5, 32
	add	x2, x18, x2
	add	x3, x18, x3
	ubfiz	x5, x0, 5, 32
	str	w0, [x20, -8]
	add	x4, x18, x5
	mov	x0, x6
	ldr	x9, [x2, 8]
	mov	x20, x8
	ldr	x3, [x3, 8]
	ldr	w2, [x4, 16]
	cmp	x9, x3
	str	d31, [x18, x5]
	cset	x3, cc
	stp	x3, xzr, [x4, 8]
	str	w2, [sp, 120]
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	mov	w1, w7
	mov	x0, x6
	mov	x7, x26
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L195:
	hint	36 // bti j
	ldp	w1, w8, [x20, -8]
	adrp	x3, .LC5
	ldr	w0, [sp, 120]
	add	x6, sp, 112
	ldr	d31, [x3, #:lo12:.LC5]
	sub	x7, x20, #4
	ubfiz	x2, x1, 5, 32
	ubfiz	x3, x8, 5, 32
	add	x3, x18, x3
	add	x2, x18, x2
	ubfiz	x5, x0, 5, 32
	str	w0, [x20, -8]
	add	x4, x18, x5
	mov	x0, x6
	ldr	x9, [x3, 8]
	ldr	x2, [x2, 8]
	ldr	w3, [x4, 16]
	str	d31, [x18, x5]
	mul	x2, x2, x9
.L254:
	stp	x2, xzr, [x4, 8]
	mov	x20, x7
	mov	x7, x26
	str	w3, [sp, 120]
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	mov	w1, w8
	mov	x0, x6
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L196:
	hint	36 // bti j
	ldp	w1, w8, [x20, -8]
	adrp	x3, .LC5
	ldr	w0, [sp, 120]
	add	x6, sp, 112
	ldr	d31, [x3, #:lo12:.LC5]
	sub	x7, x20, #4
	ubfiz	x2, x1, 5, 32
	ubfiz	x3, x8, 5, 32
	add	x3, x18, x3
	add	x2, x18, x2
	ubfiz	x5, x0, 5, 32
	str	w0, [x20, -8]
	add	x4, x18, x5
	mov	x0, x6
	ldr	x9, [x3, 8]
	ldr	x2, [x2, 8]
	ldr	w3, [x4, 16]
	add	x2, x2, x9
	str	d31, [x18, x5]
	b	.L254
.L197:
	hint	36 // bti j
	ubfiz	x2, x7, 2, 24
	add	x0, sp, 112
	add	x2, x2, 32
	ldr	w3, [x20, -4]
	mov	x7, x26
	sub	x20, x20, #4
	ldr	w1, [x0, x2]
	str	w3, [x0, x2]
	cbz	w1, .L178
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L198:
	hint	36 // bti j
	ubfiz	x0, x7, 2, 24
	add	x1, sp, 112
	add	x0, x0, 32
	ldr	w0, [x1, x0]
	cbz	w0, .L201
	ubfiz	x2, x0, 5, 32
	ldr	w1, [x18, x2]
	add	w1, w1, 1
	str	w1, [x18, x2]
.L201:
	mov	x7, x26
	str	w0, [x20], 4
	b	.L178
.L180:
	hint	36 // bti j
	ldr	w0, [sp, 120]
	adrp	x1, .LC5
	mov	x7, x26
	ldr	d31, [x1, #:lo12:.LC5]
	ubfiz	x2, x0, 5, 32
	ldr	w1, [x20, -4]
	str	w0, [x20, -4]
	add	x0, x18, x2
	cmp	w1, 0
	cset	x3, eq
	ldr	w4, [x0, 16]
	str	d31, [x18, x2]
	str	w4, [sp, 120]
	stp	x3, xzr, [x0, 8]
	beq	.L178
	add	x0, sp, 112
	mov	x7, x26
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L178
.L199:
	hint	36 // bti j
	ldr	w0, [sp, 120]
	adrp	x1, .LC5
	str	w0, [x20], 4
	uxtw	x2, w7
	ldr	d31, [x1, #:lo12:.LC5]
	mov	x7, x26
	ubfiz	x1, x0, 5, 32
	add	x0, x18, x1
	ldr	w3, [x0, 16]
	str	d31, [x18, x1]
	str	w3, [sp, 120]
	stp	x2, xzr, [x0, 8]
	b	.L178
.L237:
	hint	36 // bti j
	mov	x5, 31765
	mov	x4, 58809
	mov	x3, 4587
	movk	x5, 0x7f4a, lsl 16
	movk	x4, 0x1ce4, lsl 16
	movk	x3, 0x1331, lsl 16
	movk	x5, 0x79b9, lsl 32
	movk	x4, 0x476d, lsl 32
	movk	x3, 0x49bb, lsl 32
	movk	x5, 0x9e37, lsl 48
	movk	x4, 0xbf58, lsl 48
	movk	x3, 0x94d0, lsl 48
	.p2align 5,,15
.L182:
	ldr	w0, [x14]
	cbz	w0, .L220
	ldr	w2, [x14, 4]
	ubfiz	x0, x0, 5, 32
	add	x0, x18, x0
	add	x2, x18, x2, lsl 5
	ldr	x1, [x0, 8]
	ldr	x0, [x2, 8]
	eor	x0, x0, x1
	add	x0, x0, x5
	eor	x0, x0, x0, lsr 30
	mul	x0, x0, x4
	eor	x0, x0, x0, lsr 27
	mul	x0, x0, x3
	eor	x0, x0, x0, lsr 31
	add	x19, x19, x0
.L220:
	add	x14, x14, 8
	cmp	x14, x15
	bne	.L182
	ubfiz	x0, x7, 2, 24
	add	x1, sp, 112
	add	x0, x0, 32
	ldp	x20, x21, [sp, 16]
	ldr	w0, [x1, x0]
	ldp	x22, x23, [sp, 32]
	add	x0, x18, x0, lsl 5
	ldp	x24, x25, [sp, 48]
	ldr	x0, [x0, 8]
	ldp	x26, x27, [sp, 64]
	eor	x0, x19, x0
	ldp	x30, x19, [sp]
	add	sp, sp, 528
	.cfi_restore 26
	.cfi_restore 27
	.cfi_restore 24
	.cfi_restore 25
	.cfi_restore 22
	.cfi_restore 23
	.cfi_restore 20
	.cfi_restore 21
	.cfi_restore 30
	.cfi_restore 19
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
.L213:
	.cfi_def_cfa_offset 528
	.cfi_offset 19, -520
	.cfi_offset 20, -512
	.cfi_offset 21, -504
	.cfi_offset 22, -496
	.cfi_offset 23, -488
	.cfi_offset 24, -480
	.cfi_offset 25, -472
	.cfi_offset 26, -464
	.cfi_offset 27, -456
	.cfi_offset 28, -448
	.cfi_offset 30, -528
	.cfi_window_save
	ldr	w0, [sp, 120]
	adrp	x1, .LC5
	ldr	d31, [x1, #:lo12:.LC5]
	ubfiz	x2, x0, 5, 32
	add	x1, x18, x2
	ldr	w3, [x1, 16]
	str	d31, [x18, x2]
	str	w3, [sp, 120]
	stp	xzr, xzr, [x1, 8]
	b	.L214
.L206:
	.cfi_restore 28
	mov	x3, x25
.L255:
	mov	w1, 0
	b	.L211
.L257:
	.cfi_offset 28, -448
	ldr	w1, [x6, 4]
	mov	x0, x28
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	mov	w1, w27
	mov	x0, x28
	bl	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	b	.L216
	.cfi_endproc
.LFE3957:
	.size	lhw_score_script_arm, .-lhw_score_script_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_database_arm
	.type	lhw_score_database_arm, %function
lhw_score_database_arm:
.LFB3959:
	.cfi_startproc
	hint	34 // bti c
	adrp	x4, .LC7
	mov	x11, x2
	hint	25 // paciasp
	.cfi_window_save
	adrp	x2, .LC8
	mov	x16, x11
	ldr	d31, [x4, #:lo12:.LC7]
	mov	x12, x0
	stp	x30, x19, [sp, -80]!
	.cfi_def_cfa_offset 80
	.cfi_offset 30, -80
	.cfi_offset 19, -72
	uxtw	x18, w1
	ldr	d30, [x2, #:lo12:.LC8]
	str	x11, [sp, 64]
	mov	x13, x3
	str	d31, [x16, 208]!
	str	wzr, [x16, 8]
	str	d30, [sp, 72]
	cbz	w18, .L260
	adrp	x0, .LC5
	add	x19, sp, 64
	mov	x15, 0
	mov	w14, 1
	ldr	d30, [x0, #:lo12:.LC5]
	stp	x20, x21, [sp, 16]
	.cfi_offset 21, -56
	.cfi_offset 20, -64
	add	x21, sp, 52
	add	x20, sp, 56
	str	x22, [sp, 32]
	.cfi_offset 22, -48
	mov	w22, 208
	b	.L262
.L304:
	umull	x2, w1, w22
	add	w0, w1, 1
	ldr	x4, [sp, 56]
	add	x17, x15, 1
	ldr	w3, [sp, 52]
	str	d30, [x11, x2]
	stp	w0, w1, [sp, 72]
	add	x0, x11, x2
	str	x4, [x0, 16]
	stp	w14, w3, [x0, 136]
	mov	w14, w1
	cmp	x18, x17
	beq	.L303
.L282:
	mov	x15, x17
.L262:
	ubfiz	x2, x15, 5, 32
	mov	w1, w14
	mov	x5, x21
	mov	x4, x20
	mov	w3, w15
	mov	x0, x19
	ldr	x2, [x12, x2]
	str	wzr, [sp, 52]
	str	xzr, [sp, 56]
	bl	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	ldp	w1, w2, [sp, 72]
	tbnz	x0, 0, .L304
	add	x17, x15, 1
	mov	w14, w2
	cmp	x18, x17
	bne	.L282
.L303:
	mov	w0, 208
	mov	x10, 31766
	movk	x10, 0x7f4a, lsl 16
	mov	x19, 58809
	umaddl	x16, w14, w0, x11
	mov	x30, 4587
	movk	x10, 0x79b9, lsl 32
	movk	x19, 0x1ce4, lsl 16
	movk	x30, 0x1331, lsl 16
	ldr	w9, [sp, 72]
	movk	x10, 0x9e37, lsl 48
	movk	x19, 0x476d, lsl 32
	ldr	w18, [x16, 4]
	add	x15, x15, x10
	movk	x30, 0x49bb, lsl 32
	sub	x10, x10, #1
	movk	x19, 0xbf58, lsl 48
	movk	x30, 0x94d0, lsl 48
.L269:
	eor	x1, x10, x10, lsr 30
	mov	x8, x16
	mul	x1, x1, x19
	eor	x1, x1, x1, lsr 27
	mul	x1, x1, x30
	eor	x1, x1, x1, lsr 31
	udiv	x2, x1, x17
	msub	w1, w2, w17, w1
	lsl	x1, x1, 5
	ldr	x6, [x12, x1]
	cbnz	w18, .L264
	.p2align 5,,15
.L263:
	mov	x5, x8
	mov	w3, 0
	mov	x2, 0
	ldr	w7, [x5], 16
	.p2align 5,,15
.L265:
	ldr	x4, [x5, x2, lsl 3]
	cmp	x6, x4
	ccmp	w2, w7, 2, hi
	add	x2, x2, 1
	cinc	w3, w3, cc
	cmp	x2, 14
	bne	.L265
	uxtw	x2, w3
	cmp	w7, w3
	bls	.L266
	add	x1, x2, 2
	add	w3, w3, 1
	ldr	x1, [x8, x1, lsl 3]
	cmp	x1, x6
	csel	x2, x2, x3, ne
.L266:
	add	x2, x8, x2, lsl 2
	ldr	w8, [x2, 136]
	umull	x8, w8, w0
	add	x8, x11, x8
	ldr	w1, [x8, 4]
	cbz	w1, .L263
.L264:
	mov	x5, x8
	mov	x2, 0
	mov	w3, 0
	ldr	w4, [x5], 16
	.p2align 5,,15
.L267:
	ldr	x1, [x5, x2, lsl 3]
	cmp	x6, x1
	ccmp	w4, w2, 0, hi
	add	x2, x2, 1
	cinc	w3, w3, hi
	cmp	x2, 14
	bne	.L267
	cmp	w4, w3
	bls	.L268
	uxtw	x3, w3
	add	x1, x3, 2
	ldr	x1, [x8, x1, lsl 3]
	cmp	x1, x6
	bne	.L268
	add	x3, x8, x3, lsl 2
	lsl	x1, x9, 5
	sub	x2, x1, x9
	and	x4, x9, 15
	ldr	w1, [x3, 136]
	add	x1, x12, x1, lsl 5
	add	x4, x1, x4
	ldr	w1, [x1, 12]
	ldrb	w9, [x4, 16]
	add	x9, x9, x1
	add	x9, x2, x9
.L268:
	add	x10, x10, 1
	cmp	x10, x15
	bne	.L269
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
	ldr	x22, [sp, 32]
	.cfi_restore 22
.L270:
	mov	x2, x13
	add	x5, x13, 8192
	mov	x3, x13
	.p2align 5,,15
.L271:
	str	xzr, [x3], 8
	cmp	x5, x3
	bne	.L271
	ldr	w0, [x16, 4]
	cbnz	w0, .L272
	mov	w1, 208
.L273:
	ldr	w14, [x16, 136]
	umaddl	x16, w14, w1, x11
	ldr	w0, [x16, 4]
	cbz	w0, .L273
.L272:
	mov	w8, 208
	cbz	w14, .L275
.L274:
	umull	x14, w14, w8
	add	x7, x11, x14
	mov	x3, x7
	ldr	w0, [x11, x14]
	add	x6, x7, w0, uxtw 2
	cbz	w0, .L279
	.p2align 5,,15
.L277:
	ldr	w1, [x3, 136]
	add	x3, x3, 4
	add	x1, x12, x1, lsl 5
	ldr	w4, [x1, 12]
	tst	x4, 3
	beq	.L276
	ldr	w0, [x1, 8]
	ubfiz	x0, x0, 3, 10
	ldr	x1, [x13, x0]
	add	x4, x1, w4, uxtw
	str	x4, [x13, x0]
.L276:
	cmp	x3, x6
	bne	.L277
.L279:
	ldr	w14, [x7, 8]
	cbnz	w14, .L274
.L275:
	mov	x4, 31765
	mov	x3, 58809
	mov	x1, 4587
	movk	x4, 0x7f4a, lsl 16
	movk	x3, 0x1ce4, lsl 16
	movk	x1, 0x1331, lsl 16
	movk	x4, 0x79b9, lsl 32
	movk	x3, 0x476d, lsl 32
	movk	x1, 0x49bb, lsl 32
	movk	x4, 0x9e37, lsl 48
	movk	x3, 0xbf58, lsl 48
	movk	x1, 0x94d0, lsl 48
	.p2align 5,,15
.L280:
	ldr	x0, [x2], 8
	eor	x0, x9, x0
	add	x0, x0, x4
	eor	x0, x0, x0, lsr 30
	mul	x0, x0, x3
	eor	x0, x0, x0, lsr 27
	mul	x0, x0, x1
	eor	x9, x0, x0, lsr 31
	cmp	x2, x5
	bne	.L280
	mov	x0, x9
	ldp	x30, x19, [sp], 80
	.cfi_remember_state
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
.L260:
	.cfi_restore_state
	mov	w14, 1
	mov	x9, 2
	b	.L270
	.cfi_endproc
.LFE3959:
	.size	lhw_score_database_arm, .-lhw_score_database_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_aes_arm
	.arch armv8-a+crypto
	.type	lhw_score_aes_arm, %function
lhw_score_aes_arm:
.LFB3960:
	.cfi_startproc
	hint	34 // bti c
	sub	sp, sp, #240
	.cfi_def_cfa_offset 240
	add	x6, x0, 240
	mov	x14, sp
	mov	x5, sp
	.p2align 5,,15
.L306:
	ldr	q31, [x0], 16
	str	q31, [x5], 16
	cmp	x6, x0
	bne	.L306
	cbz	x3, .L310
	sub	x13, x3, #1
	add	x12, x4, 8
	and	x13, x13, -8
	mov	x3, x1
	movi	v29.4s, 0
	add	x13, x13, x12
	ldp	q31, q30, [sp, 208]
	add	x1, x14, 208
	.p2align 5,,15
.L309:
	adrp	x0, .LC9
	add	x11, x4, 1
	add	x10, x4, 2
	add	x9, x4, 3
	ldr	q5, [x0, #:lo12:.LC9]
	add	x8, x4, 4
	add	x7, x4, 5
	add	x6, x4, 6
	add	x5, x4, 7
	rev	x11, x11
	mov	v4.16b, v5.16b
	rev	x10, x10
	mov	v3.16b, v5.16b
	rev	x9, x9
	mov	v2.16b, v5.16b
	rev	x8, x8
	mov	v1.16b, v5.16b
	rev	x7, x7
	mov	v0.16b, v5.16b
	rev	x6, x6
	mov	v21.16b, v5.16b
	rev	x5, x5
	mov	v6.16b, v5.16b
	rev	x4, x4
	ins	v5.d[1], x11
	ins	v4.d[1], x10
	ins	v3.d[1], x9
	ins	v2.d[1], x8
	ins	v1.d[1], x7
	ins	v0.d[1], x6
	ins	v21.d[1], x5
	ins	v6.d[1], x4
	mov	x0, x14
	.p2align 5,,15
.L308:
	ldr	q7, [x0], 16
	aese	v6.16b, v7.16b
	aesmc	v6.16b, v6.16b
	aese	v5.16b, v7.16b
	aesmc	v5.16b, v5.16b
	aese	v4.16b, v7.16b
	aesmc	v4.16b, v4.16b
	aese	v3.16b, v7.16b
	aesmc	v3.16b, v3.16b
	aese	v2.16b, v7.16b
	aesmc	v2.16b, v2.16b
	aese	v1.16b, v7.16b
	aesmc	v1.16b, v1.16b
	aese	v0.16b, v7.16b
	aesmc	v0.16b, v0.16b
	aese	v21.16b, v7.16b
	aesmc	v21.16b, v21.16b
	cmp	x0, x1
	bne	.L308
	ldr	q20, [x3]
	mov	x4, x12
	aese	v6.16b, v31.16b
	add	x3, x3, 128
	aese	v5.16b, v31.16b
	add	x2, x2, 128
	eor	v20.16b, v20.16b, v30.16b
	aese	v4.16b, v31.16b
	aese	v3.16b, v31.16b
	aese	v2.16b, v31.16b
	eor	v20.16b, v20.16b, v6.16b
	aese	v1.16b, v31.16b
	aese	v0.16b, v31.16b
	aese	v21.16b, v31.16b
	str	q20, [x2, -128]
	ldr	q28, [x3, -112]
	eor	v28.16b, v28.16b, v30.16b
	eor	v28.16b, v28.16b, v5.16b
	str	q28, [x2, -112]
	ldr	q27, [x3, -96]
	eor	v28.16b, v28.16b, v20.16b
	eor	v27.16b, v27.16b, v30.16b
	eor	v27.16b, v27.16b, v4.16b
	str	q27, [x2, -96]
	ldr	q26, [x3, -80]
	eor	v26.16b, v26.16b, v30.16b
	eor	v26.16b, v26.16b, v3.16b
	str	q26, [x2, -80]
	ldr	q25, [x3, -64]
	eor	v26.16b, v26.16b, v27.16b
	eor	v25.16b, v25.16b, v30.16b
	eor	v25.16b, v25.16b, v2.16b
	eor	v26.16b, v26.16b, v25.16b
	str	q25, [x2, -64]
	ldr	q24, [x3, -48]
	eor	v24.16b, v24.16b, v30.16b
	eor	v24.16b, v24.16b, v1.16b
	eor	v28.16b, v28.16b, v24.16b
	str	q24, [x2, -48]
	ldr	q23, [x3, -32]
	eor	v23.16b, v23.16b, v30.16b
	eor	v23.16b, v23.16b, v0.16b
	eor	v28.16b, v28.16b, v23.16b
	str	q23, [x2, -32]
	ldr	q22, [x3, -16]
	eor	v29.16b, v28.16b, v29.16b
	eor	v22.16b, v22.16b, v30.16b
	eor	v22.16b, v22.16b, v21.16b
	eor	v26.16b, v26.16b, v22.16b
	str	q22, [x2, -16]
	eor	v29.16b, v29.16b, v26.16b
	cmp	x13, x12
	beq	.L314
	add	x12, x12, 8
	b	.L309
.L314:
	mov	x0, 31765
	mov	x3, 58809
	movk	x0, 0x7f4a, lsl 16
	movk	x3, 0x1ce4, lsl 16
	movk	x0, 0x79b9, lsl 32
	movk	x3, 0x476d, lsl 32
	movk	x0, 0x9e37, lsl 48
	fmov	d31, x0
	movk	x3, 0xbf58, lsl 48
	mov	x2, 4587
	add	d31, d31, d29
	movk	x2, 0x1331, lsl 16
	umov	x1, v29.d[1]
	movk	x2, 0x49bb, lsl 32
	movk	x2, 0x94d0, lsl 48
	add	sp, sp, 240
	.cfi_remember_state
	.cfi_def_cfa_offset 0
	fmov	x0, d31
	eor	x0, x0, x0, lsr 30
	mul	x0, x0, x3
	eor	x0, x0, x0, lsr 27
	mul	x0, x0, x2
	eor	x1, x1, x0
	eor	x0, x1, x0, lsr 31
	ret
.L310:
	.cfi_restore_state
	mov	x0, 52655
	add	sp, sp, 240
	.cfi_def_cfa_offset 0
	movk	x0, 0x7b1d, lsl 16
	movk	x0, 0xa839, lsl 32
	movk	x0, 0xe220, lsl 48
	ret
	.cfi_endproc
.LFE3960:
	.size	lhw_score_aes_arm, .-lhw_score_aes_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_aesPlain_arm
	.arch armv8-a
	.type	lhw_score_aesPlain_arm, %function
lhw_score_aesPlain_arm:
.LFB3961:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -384]!
	.cfi_def_cfa_offset 384
	.cfi_offset 30, -384
	.cfi_offset 19, -376
	add	x6, x0, 240
	mov	x19, x2
	mov	x2, x3
	add	x3, sp, 144
	.p2align 5,,15
.L318:
	ldr	q31, [x0], 16
	rev32	v31.16b, v31.16b
	str	q31, [x3], 16
	cmp	x0, x6
	bne	.L318
	add	x9, x1, 1024
	add	x10, x1, 2048
	add	x11, x1, 3072
	add	x15, x1, 4096
	cbz	x4, .L322
	ldp	w0, w3, [sp, 144]
	stp	x20, x21, [sp, 16]
	.cfi_offset 21, -360
	.cfi_offset 20, -368
	ldr	w8, [sp, 372]
	eor	w0, w0, 117440512
	str	w0, [sp, 108]
	add	x0, sp, 160
	str	x0, [sp, 112]
	ldr	w0, [sp, 376]
	lsl	x30, x4, 4
	ldr	w20, [sp, 368]
	mov	x16, 0
	stp	x22, x23, [sp, 32]
	.cfi_offset 23, -344
	.cfi_offset 22, -352
	mov	x18, 0
	mov	x17, 0
	ldp	w22, w21, [sp, 152]
	str	w0, [sp, 100]
	ldr	w0, [sp, 380]
	str	w0, [sp, 104]
	add	x0, x19, 8
	stp	w3, w22, [sp, 136]
	add	x3, sp, 368
	stp	x24, x25, [sp, 48]
	.cfi_offset 25, -328
	.cfi_offset 24, -336
	stp	x26, x27, [sp, 64]
	.cfi_offset 27, -312
	.cfi_offset 26, -320
	str	x28, [sp, 80]
	.cfi_offset 28, -304
	str	x0, [sp, 120]
	add	x0, x2, 8
	str	x0, [sp, 128]
	.p2align 5,,15
.L321:
	ldr	w0, [sp, 140]
	lsr	x23, x5, 32
	ldr	x6, [sp, 112]
	eor	w23, w0, w23
	ldr	w24, [sp, 108]
	eor	w4, w21, w5
	ldr	w0, [sp, 136]
	.p2align 5,,15
.L320:
	mov	w7, w23
	lsr	w14, w24, 24
	ubfiz	x22, x4, 2, 8
	ubfiz	x27, x24, 2, 8
	ubfiz	x12, x0, 2, 8
	ubfiz	x26, x7, 2, 8
	lsr	w7, w23, 24
	ldr	w14, [x1, x14, lsl 2]
	ldr	w22, [x11, x22]
	lsr	w13, w0, 24
	ldr	w28, [x11, x27]
	lsr	w27, w4, 24
	eor	w14, w14, w22
	ldr	w22, [x11, x12]
	ldr	w12, [x1, x7, lsl 2]
	ubfx	x25, x0, 16, 8
	ldr	w26, [x11, x26]
	ubfx	x0, x0, 8, 8
	eor	w12, w12, w22
	ubfx	x22, x23, 8, 8
	ldr	w7, [x1, x27, lsl 2]
	ubfx	x23, x23, 16, 8
	ldr	w13, [x1, x13, lsl 2]
	ldr	w27, [x10, x22, lsl 2]
	eor	w7, w7, w26
	ldp	w26, w22, [x6]
	eor	w13, w13, w28
	ldr	w28, [x9, x25, lsl 2]
	eor	w14, w14, w26
	ubfx	x26, x24, 8, 8
	ubfx	x24, x24, 16, 8
	ldr	w25, [x10, x0, lsl 2]
	ubfx	x0, x4, 8, 8
	ubfx	x4, x4, 16, 8
	eor	w27, w28, w27
	eor	w13, w13, w22
	ldr	w28, [x9, x24, lsl 2]
	eor	w24, w27, w14
	ldp	w22, w14, [x6, 8]
	add	x6, x6, 16
	ldr	w23, [x9, x23, lsl 2]
	ldr	w4, [x9, x4, lsl 2]
	eor	w12, w12, w22
	ldr	w0, [x10, x0, lsl 2]
	eor	w7, w7, w14
	ldr	w26, [x10, x26, lsl 2]
	eor	w0, w23, w0
	eor	w23, w4, w26
	eor	w4, w28, w25
	eor	w0, w0, w13
	eor	w23, w12, w23
	eor	w4, w4, w7
	cmp	x6, x3
	bne	.L320
	ubfx	x7, x23, 8, 8
	ubfx	x25, x0, 16, 8
	lsr	w6, w24, 24
	and	w13, w4, 255
	ubfx	x27, x23, 16, 8
	ubfx	x12, x4, 8, 8
	ldrb	w7, [x15, w7, uxtw]
	ubfx	x14, x24, 8, 8
	ldrb	w25, [x15, w25, uxtw]
	lsr	w26, w0, 24
	ldrb	w13, [x15, w13, uxtw]
	add	x5, x5, 1
	ldrb	w6, [x15, w6, uxtw]
	lsl	w7, w7, 8
	ldrb	w28, [x15, w27, uxtw]
	orr	w25, w7, w25, lsl 16
	ubfx	x27, x0, 8, 8
	and	w7, w24, 255
	ubfx	x24, x24, 16, 8
	orr	w6, w13, w6, lsl 24
	ldrb	w12, [x15, w12, uxtw]
	orr	w6, w25, w6
	ldrb	w13, [x15, w7, uxtw]
	ubfx	x25, x4, 16, 8
	ldrb	w7, [x15, w24, uxtw]
	lsr	w4, w4, 24
	ldrb	w24, [x15, w27, uxtw]
	lsr	w27, w23, 24
	and	w23, w23, 255
	ldrb	w26, [x15, w26, uxtw]
	ldrb	w4, [x15, w4, uxtw]
	lsl	w12, w12, 8
	orr	w12, w12, w28, lsl 16
	and	w0, w0, 255
	ldrb	w23, [x15, w23, uxtw]
	orr	w13, w13, w26, lsl 24
	eor	w6, w6, w20
	orr	w12, w12, w13
	eor	w12, w12, w8
	lsl	w24, w24, 8
	orr	w23, w23, w4, lsl 24
	orr	x6, x12, x6, lsl 32
	ldr	x4, [x19, x16]
	orr	w7, w24, w7, lsl 16
	ldrb	w0, [x15, w0, uxtw]
	rev	x6, x6
	ldrb	w14, [x15, w14, uxtw]
	eor	x4, x6, x4
	ldrb	w26, [x15, w27, uxtw]
	orr	w23, w7, w23
	ldrb	w25, [x15, w25, uxtw]
	eor	x17, x17, x4
	ldp	x7, x6, [sp, 120]
	orr	w26, w0, w26, lsl 24
	lsl	w14, w14, 8
	ldp	w0, w12, [sp, 100]
	orr	w25, w14, w25, lsl 16
	orr	w26, w25, w26
	eor	w0, w26, w0
	eor	w23, w23, w12
	ldr	x7, [x7, x16]
	orr	x0, x23, x0, lsl 32
	rev	x0, x0
	str	x4, [x2, x16]
	eor	x0, x0, x7
	str	x0, [x6, x16]
	add	x16, x16, 16
	eor	x18, x18, x0
	cmp	x16, x30
	bne	.L321
	mov	x0, 31765
	mov	x1, 4587
	movk	x0, 0x7f4a, lsl 16
	movk	x1, 0x1331, lsl 16
	movk	x0, 0x79b9, lsl 32
	movk	x1, 0x49bb, lsl 32
	movk	x0, 0x9e37, lsl 48
	add	x17, x17, x0
	mov	x0, 58809
	movk	x1, 0x94d0, lsl 48
	movk	x0, 0x1ce4, lsl 16
	eor	x17, x17, x17, lsr 30
	movk	x0, 0x476d, lsl 32
	movk	x0, 0xbf58, lsl 48
	ldr	x28, [sp, 80]
	.cfi_restore 28
	mul	x0, x17, x0
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
	eor	x0, x0, x0, lsr 27
	ldp	x22, x23, [sp, 32]
	.cfi_restore 23
	.cfi_restore 22
	mul	x0, x0, x1
	ldp	x24, x25, [sp, 48]
	.cfi_restore 25
	.cfi_restore 24
	eor	x18, x18, x0
	ldp	x26, x27, [sp, 64]
	.cfi_restore 27
	.cfi_restore 26
	eor	x0, x18, x0, lsr 31
	ldp	x30, x19, [sp], 384
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
.L322:
	.cfi_def_cfa_offset 384
	.cfi_offset 19, -376
	.cfi_offset 30, -384
	.cfi_window_save
	mov	x0, 52655
	movk	x0, 0x7b1d, lsl 16
	movk	x0, 0xa839, lsl 32
	ldp	x30, x19, [sp], 384
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	movk	x0, 0xe220, lsl 48
	ret
	.cfi_endproc
.LFE3961:
	.size	lhw_score_aesPlain_arm, .-lhw_score_aesPlain_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_sha3_arm
	.type	lhw_score_sha3_arm, %function
lhw_score_sha3_arm:
.LFB3963:
	.cfi_startproc
	hint	25 // paciasp
	.cfi_window_save
	movi	v31.4s, 0
	stp	x30, x19, [sp, -432]!
	.cfi_def_cfa_offset 432
	.cfi_offset 30, -432
	.cfi_offset 19, -424
	str	xzr, [sp, 416]
	add	x2, sp, 224
	stp	q31, q31, [x2]
	stp	q31, q31, [x2, 32]
	stp	q31, q31, [x2, 64]
	stp	q31, q31, [x2, 96]
	stp	q31, q31, [x2, 128]
	stp	q31, q31, [x2, 160]
	cbz	x1, .L332
	mov	x5, x1
	mov	x4, 0
	mov	x30, 0
	sub	x0, x0, #8
	mov	x7, x30
	mov	x8, x4
	mov	x3, x5
	mov	x18, 0
	mov	x12, 0
	mov	x17, 0
	mov	x16, 0
	mov	x1, 0
	stp	x20, x21, [sp, 16]
	.cfi_offset 21, -408
	.cfi_offset 20, -416
	mov	x20, 0
	stp	x22, x23, [sp, 32]
	.cfi_offset 23, -392
	.cfi_offset 22, -400
	stp	x24, x25, [sp, 48]
	.cfi_offset 25, -376
	.cfi_offset 24, -384
	stp	x26, x27, [sp, 64]
	.cfi_offset 27, -360
	.cfi_offset 26, -368
	str	x28, [sp, 80]
	.cfi_offset 28, -352
	.p2align 5,,15
.L329:
	mov	x5, 1
	.p2align 5,,15
.L330:
	add	x9, x2, x5, lsl 3
	ldr	x10, [x0, x5, lsl 3]
	add	x5, x5, 1
	ldr	x6, [x9, -8]
	eor	x6, x6, x10
	str	x6, [x9, -8]
	cmp	x5, 18
	bne	.L330
	ldp	x5, x27, [sp, 224]
	str	x5, [sp, 104]
	ldp	x9, x28, [sp, 296]
	mov	x25, x12
	adrp	x5, .LANCHOR1
	add	x5, x5, :lo12:.LANCHOR1
	str	x5, [sp, 136]
	add	x5, x5, 192
	stp	x5, x1, [sp, 184]
	ldr	x5, [sp, 240]
	str	x5, [sp, 144]
	ldr	x5, [sp, 248]
	str	x5, [sp, 112]
	ldr	x5, [sp, 256]
	str	x5, [sp, 120]
	ldp	x10, x23, [sp, 272]
	mov	x30, x28
	ldp	x21, x6, [sp, 312]
	mov	x28, x9
	ldr	x5, [sp, 264]
	str	x5, [sp, 152]
	ldr	x5, [sp, 288]
	str	x5, [sp, 128]
	ldr	x5, [sp, 352]
	str	x27, [sp, 160]
	ldp	x26, x24, [sp, 328]
	mov	x9, x5
	ldr	x19, [sp, 344]
	mov	x27, x10
	mov	x5, x6
	stp	x0, x3, [sp, 200]
	str	x2, [sp, 216]
	.p2align 5,,15
.L331:
	ldp	x14, x15, [sp, 144]
	eor	x10, x8, x18
	eor	x10, x10, x5
	eor	x2, x17, x4
	ldr	x6, [sp, 104]
	eor	x1, x20, x25
	ldr	x12, [sp, 160]
	eor	x11, x14, x23
	eor	x10, x10, x11
	eor	x3, x7, x15
	ldp	x11, x22, [sp, 112]
	eor	x0, x16, x12
	ldr	x13, [sp, 128]
	eor	x6, x6, x30
	eor	x3, x3, x19
	eor	x0, x0, x9
	eor	x3, x3, x6
	eor	x6, x27, x21
	eor	x0, x0, x6
	eor	x2, x2, x26
	eor	x6, x11, x13
	eor	x1, x1, x24
	eor	x2, x2, x6
	eor	x6, x22, x28
	eor	x1, x1, x6
	eor	x6, x3, x10, ror 63
	eor	x3, x2, x3, ror 63
	eor	x2, x0, x2, ror 63
	eor	x0, x1, x0, ror 63
	eor	x1, x10, x1, ror 63
	ldr	x10, [sp, 136]
	eor	x27, x6, x27
	eor	x9, x6, x9
	eor	x22, x6, x12
	eor	x5, x2, x5
	eor	x8, x8, x2
	ldr	x11, [x10], 8
	eor	x12, x2, x18
	eor	x13, x16, x6
	stp	x10, x11, [sp, 136]
	eor	x11, x6, x21
	eor	x6, x7, x0
	eor	x21, x2, x23
	eor	x2, x2, x14
	eor	x4, x1, x4
	ldp	x7, x14, [sp, 112]
	eor	x16, x20, x3
	eor	x20, x3, x28
	str	x13, [sp, 176]
	ldr	x28, [sp, 144]
	eor	x13, x0, x15
	eor	x15, x1, x26
	mvn	x26, x5, ror 21
	eor	x23, x1, x7
	eor	x7, x1, x17
	ldr	x17, [sp, 104]
	eor	x10, x3, x24
	eor	x14, x3, x14
	and	x26, x26, x4, ror 43
	eor	x3, x3, x25
	eor	x18, x0, x30
	eor	x26, x26, x27, ror 20
	stp	x26, x11, [sp, 160]
	eor	x11, x0, x19
	eor	x0, x0, x17
	mvn	x30, x27, ror 20
	mvn	x25, x0
	eor	x28, x0, x28
	bic	x0, x0, x3, ror 50
	and	x30, x30, x5, ror 21
	eor	x0, x0, x4, ror 43
	mvn	x24, x4, ror 43
	ldr	x4, [sp, 168]
	and	x25, x25, x27, ror 20
	ldr	x19, [sp, 128]
	eor	x28, x30, x28
	and	x24, x24, x3, ror 50
	mvn	x26, x8, ror 3
	eor	x3, x25, x3, ror 50
	stp	x28, x0, [sp, 104]
	mvn	x28, x23, ror 36
	and	x25, x26, x23, ror 36
	mvn	x17, x18, ror 61
	and	x28, x28, x20, ror 44
	str	x3, [sp, 120]
	mvn	x3, x9, ror 19
	eor	x1, x1, x19
	and	x17, x17, x9, ror 19
	and	x3, x3, x8, ror 3
	mvn	x19, x20, ror 44
	eor	x28, x28, x8, ror 3
	eor	x8, x25, x9, ror 19
	mvn	x9, x4, ror 54
	and	x19, x19, x18, ror 61
	eor	x27, x17, x20, ror 44
	and	x9, x9, x12, ror 49
	mvn	x20, x14, ror 37
	eor	x0, x24, x5, ror 21
	and	x20, x20, x13, ror 28
	eor	x5, x19, x23, ror 36
	eor	x9, x9, x13, ror 28
	mvn	x19, x13, ror 28
	stp	x0, x5, [sp, 144]
	mvn	x0, x15, ror 39
	ldr	x13, [sp, 176]
	and	x0, x0, x16, ror 56
	mvn	x24, x22, ror 63
	mvn	x30, x21, ror 58
	mvn	x26, x6, ror 46
	and	x24, x24, x21, ror 58
	mvn	x5, x16, ror 56
	eor	x21, x0, x21, ror 58
	mvn	x0, x10, ror 25
	str	x8, [sp, 128]
	mvn	x8, x11, ror 23
	and	x5, x5, x6, ror 46
	and	x0, x0, x11, ror 23
	and	x26, x26, x22, ror 63
	eor	x24, x24, x6, ror 46
	and	x8, x8, x13, ror 62
	mvn	x6, x1, ror 9
	eor	x26, x26, x16, ror 56
	and	x6, x6, x10, ror 25
	eor	x16, x0, x1, ror 9
	ldr	x0, [sp, 184]
	eor	x8, x8, x10, ror 25
	ldr	x10, [sp, 136]
	and	x19, x19, x4, ror 54
	eor	x23, x3, x18, ror 61
	mvn	x25, x2, ror 2
	mov	x3, x4
	mvn	x18, x12, ror 49
	mvn	x4, x7, ror 8
	mvn	x17, x13, ror 62
	and	x18, x18, x7, ror 8
	and	x30, x30, x15, ror 39
	and	x4, x4, x14, ror 37
	and	x25, x25, x1, ror 9
	and	x17, x17, x2, ror 2
	eor	x20, x20, x7, ror 8
	eor	x30, x30, x22, ror 63
	eor	x19, x19, x14, ror 37
	eor	x4, x4, x12, ror 49
	eor	x18, x18, x3, ror 54
	eor	x25, x25, x13, ror 62
	eor	x17, x17, x11, ror 23
	eor	x5, x5, x15, ror 39
	eor	x7, x6, x2, ror 2
	cmp	x0, x10
	bne	.L331
	ldp	x1, x0, [sp, 192]
	mov	x10, x27
	ldr	x27, [sp, 160]
	mov	x6, x5
	mov	x5, x9
	stp	x10, x23, [sp, 272]
	mov	x12, x25
	ldr	x9, [sp, 104]
	stp	x9, x27, [sp, 224]
	add	x1, x1, 1
	ldr	x9, [sp, 144]
	str	x9, [sp, 240]
	ldp	x3, x2, [sp, 208]
	stp	x28, x30, [sp, 296]
	add	x0, x0, 136
	ldr	x9, [sp, 112]
	str	x9, [sp, 248]
	ldr	x9, [sp, 120]
	str	x9, [sp, 256]
	ldr	x9, [sp, 152]
	str	x9, [sp, 264]
	ldr	x9, [sp, 128]
	str	x9, [sp, 288]
	stp	x21, x6, [sp, 312]
	stp	x26, x24, [sp, 328]
	stp	x19, x5, [sp, 344]
	cmp	x3, x1
	bne	.L329
	ldr	x28, [sp, 80]
	.cfi_restore 28
	ldr	x0, [sp, 104]
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
	ldp	x22, x23, [sp, 32]
	.cfi_restore 23
	.cfi_restore 22
	ldp	x24, x25, [sp, 48]
	.cfi_restore 25
	.cfi_restore 24
	ldp	x26, x27, [sp, 64]
	.cfi_restore 27
	.cfi_restore 26
	ldp	x30, x19, [sp], 432
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
.L332:
	.cfi_def_cfa_offset 432
	.cfi_offset 19, -424
	.cfi_offset 30, -432
	.cfi_window_save
	str	xzr, [sp, 104]
	ldr	x0, [sp, 104]
	ldp	x30, x19, [sp], 432
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.cfi_endproc
.LFE3963:
	.size	lhw_score_sha3_arm, .-lhw_score_sha3_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_words_arm
	.type	lhw_score_words_arm, %function
lhw_score_words_arm:
.LFB3964:
	.cfi_startproc
	hint	34 // bti c
	mov	x9, x0
	mov	x8, x2
	hint	25 // paciasp
	.cfi_window_save
	add	x10, x2, 196608
	mov	x0, x2
	stp	x30, x19, [sp, -32]!
	.cfi_def_cfa_offset 32
	.cfi_offset 30, -32
	.cfi_offset 19, -24
	.p2align 5,,15
.L338:
	add	x0, x0, 24
	str	xzr, [x0, -24]
	str	wzr, [x0, -8]
	cmp	x0, x10
	bne	.L338
	mov	x0, 0
	mov	x11, 0
	cbz	x1, .L340
	mov	x14, 8997
	mov	x13, 435
	movk	x14, 0x8422, lsl 16
	movk	x13, 0x100, lsl 32
	movk	x14, 0x9ce4, lsl 32
	mov	w12, 24
	movk	x14, 0xcbf2, lsl 48
	mov	w15, 1
	stp	x20, x21, [sp, 16]
	.cfi_offset 21, -8
	.cfi_offset 20, -16
	b	.L339
	.p2align 2,,3
.L374:
	sub	w3, w3, #48
	and	w3, w3, 255
	cmp	w3, 9
	bls	.L342
	add	x11, x11, 1
	cmp	x1, x11
	beq	.L373
.L339:
	ldrb	w3, [x9, x11]
	orr	w4, w3, 32
	sub	w4, w4, #97
	and	w4, w4, 255
	cmp	w4, 25
	bhi	.L374
.L342:
	cmp	x1, x11
	bls	.L373
	mov	x16, x11
	mov	x3, x14
	b	.L341
	.p2align 2,,3
.L375:
	orr	w4, w4, 32
.L345:
	eor	x3, x4, x3
	add	x16, x16, 1
	mul	x3, x3, x13
	cmp	x1, x16
	beq	.L346
.L341:
	ldrb	w4, [x9, x16]
	sub	w5, w4, #65
	sub	w6, w4, #97
	and	w5, w5, 255
	and	w6, w6, 255
	cmp	w5, 25
	bls	.L375
	sub	w5, w4, #48
	cmp	w6, 25
	bls	.L345
	and	w5, w5, 255
	cmp	w5, 9
	bls	.L345
.L346:
	cmp	x11, x16
	beq	.L373
	orr	x30, x3, 1
	add	x0, x0, 1
	eor	x3, x30, x3, lsr 29
	mov	w19, w11
	and	x3, x3, 8191
	sub	w20, w16, w11
	umull	x4, w3, w12
	add	x4, x2, x4
	ldr	w18, [x4, 16]
	cbnz	w18, .L349
	b	.L356
	.p2align 2,,3
.L351:
	add	x3, x3, 1
	and	x3, x3, 8191
	umull	x4, w3, w12
	add	x4, x2, x4
	ldr	w18, [x4, 16]
	cbz	w18, .L356
.L349:
	ldr	x5, [x4]
	cmp	x5, x30
	bne	.L351
	ldr	w5, [x4, 12]
	cmp	w5, w20
	bne	.L351
	cbz	w20, .L354
	ldr	w21, [x4, 8]
	add	x17, x9, x11
	mov	w5, 0
	b	.L353
	.p2align 2,,3
.L355:
	add	w5, w5, 1
	cmp	w20, w5
	beq	.L354
.L353:
	add	w7, w21, w5
	ldrb	w6, [x17]
	add	x17, x17, 1
	orr	w6, w6, 32
	ldrb	w7, [x9, w7, uxtw]
	orr	w7, w7, 32
	cmp	w7, w6
	beq	.L355
	cmp	w20, w5
	bne	.L351
	.p2align 5,,15
.L354:
	add	w18, w18, 1
	str	w18, [x4, 16]
	cmp	x1, x16
	bhi	.L360
	.p2align 5,,15
.L373:
	ldp	x20, x21, [sp, 16]
	.cfi_restore 21
	.cfi_restore 20
.L340:
	mov	x5, 31765
	mov	x4, 58809
	mov	x3, 4587
	movk	x5, 0x7f4a, lsl 16
	movk	x4, 0x1ce4, lsl 16
	movk	x3, 0x1331, lsl 16
	movk	x5, 0x79b9, lsl 32
	movk	x4, 0x476d, lsl 32
	movk	x3, 0x49bb, lsl 32
	movk	x5, 0x9e37, lsl 48
	movk	x4, 0xbf58, lsl 48
	movk	x3, 0x94d0, lsl 48
	.p2align 5,,15
.L348:
	ldr	w2, [x8, 16]
	uxtw	x1, w2
	cbz	w2, .L357
	ldr	x2, [x8]
	madd	x1, x1, x2, x5
	eor	x1, x1, x1, lsr 30
	mul	x1, x1, x4
	eor	x1, x1, x1, lsr 27
	mul	x1, x1, x3
	eor	x1, x1, x1, lsr 31
	add	x0, x0, x1
.L357:
	add	x8, x8, 24
	cmp	x8, x10
	bne	.L348
	ldp	x30, x19, [sp], 32
	.cfi_restore 19
	.cfi_restore 30
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.p2align 2,,3
.L356:
	.cfi_def_cfa_offset 32
	.cfi_offset 19, -24
	.cfi_offset 20, -16
	.cfi_offset 21, -8
	.cfi_offset 30, -32
	.cfi_window_save
	str	x30, [x4]
	stp	w19, w20, [x4, 8]
	str	w15, [x4, 16]
	cmp	x1, x16
	bls	.L373
.L360:
	mov	x11, x16
	b	.L339
	.cfi_endproc
.LFE3964:
	.size	lhw_score_words_arm, .-lhw_score_words_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_soften_arm
	.type	lhw_score_soften_arm, %function
lhw_score_soften_arm:
.LFB3965:
	.cfi_startproc
	hint	34 // bti c
	add	x4, x1, 4
	hint	25 // paciasp
	.cfi_window_save
	stp	x30, x19, [sp, -32]!
	.cfi_def_cfa_offset 32
	.cfi_offset 30, -32
	.cfi_offset 19, -24
	mov	x12, x1
	movi	v31.4s, 0
	mov	x3, x0
	movi	v30.16b, 0x6
	mov	x8, x2
	movi	v29.8h, 0x6
	mov	x9, x4
	add	x13, x0, 65536
	str	x20, [sp, 16]
	.cfi_offset 20, -16
.L378:
	add	x7, x3, 2
	add	x6, x3, 1
	add	x5, x3, 3
	add	x2, x3, 4
	mov	x1, x9
	mov	x0, 0
	.p2align 5,,15
.L377:
	ldr	q5, [x6, x0]
	ldr	q2, [x5, x0]
	ldr	q27, [x7, x0]
	uaddl	v3.8h, v5.8b, v2.8b
	uaddl2	v2.8h, v5.16b, v2.16b
	ldr	q4, [x2, x0]
	ldr	q6, [x3, x0]
	add	x0, x0, 16
	umull	v26.8h, v27.8b, v30.8b
	shl	v3.8h, v3.8h, 2
	shl	v2.8h, v2.8h, 2
	umull2	v27.8h, v27.16b, v30.16b
	uaddw	v26.8h, v26.8h, v6.8b
	uaddw	v3.8h, v3.8h, v4.8b
	uaddw2	v2.8h, v2.8h, v4.16b
	uaddw2	v27.8h, v27.8h, v6.16b
	add	v3.8h, v3.8h, v26.8h
	add	v2.8h, v2.8h, v27.8h
	stp	q3, q2, [x1], 32
	cmp	x0, 240
	bne	.L377
	ldr	d1, [x3, 241]
	add	x3, x3, 256
	ldr	d28, [x3, -13]
	add	x9, x9, 512
	ldr	d0, [x3, -14]
	ldr	d25, [x3, -16]
	uaddl	v28.8h, v1.8b, v28.8b
	ldr	d24, [x3, -12]
	zip1	v0.16b, v0.16b, v31.16b
	ldrb	w6, [x3, -5]
	ldrb	w7, [x3, -4]
	uaddl	v24.8h, v25.8b, v24.8b
	ldrb	w16, [x3, -6]
	shl	v28.8h, v28.8h, 2
	ldrb	w19, [x3, -3]
	ldrb	w18, [x3, -7]
	ubfiz	w14, w6, 1, 15
	ldrb	w17, [x3, -2]
	ubfiz	w11, w7, 1, 15
	ubfiz	w15, w16, 1, 15
	ubfiz	w10, w19, 1, 15
	mla	v28.8h, v0.8h, v29.8h
	add	w14, w14, w6
	add	w11, w11, w7
	add	w15, w15, w16
	add	w10, w10, w19
	add	w5, w18, w6
	add	w2, w16, w7
	add	w1, w19, w6
	add	v24.8h, v28.8h, v24.8h
	add	w0, w17, w7
	ldrb	w20, [x3, -8]
	lsl	w14, w14, 1
	ldrb	w30, [x3, -1]
	lsl	w11, w11, 1
	lsl	w15, w15, 1
	lsl	w10, w10, 1
	add	w2, w14, w2, lsl 2
	add	w1, w11, w1, lsl 2
	add	w5, w15, w5, lsl 2
	add	w7, w7, w20
	add	w14, w18, w19
	add	w11, w16, w17
	add	w0, w10, w0, lsl 2
	add	w6, w6, w30
	add	w5, w5, w7
	add	w2, w2, w14
	add	w1, w1, w11
	add	w0, w0, w6
	str	q24, [x9, -32]
	strh	w5, [x9, -16]
	strh	w2, [x9, -14]
	strh	w1, [x9, -12]
	strh	w0, [x9, -10]
	cmp	x3, x13
	bne	.L378
	add	x12, x12, 126976
	add	x9, x8, 514
	movi	v23.8h, 0x6
	add	x12, x12, 2052
	movi	v22.8h, 0x80
.L380:
	mov	x2, x4
	add	x7, x4, 1536
	add	x6, x4, 2048
	add	x5, x4, 1024
	mov	x3, x9
	add	x4, x4, 512
	mov	x0, 0
	mov	x1, 16
	.p2align 5,,15
.L379:
	ldr	q27, [x7, x0]
	ldr	q26, [x4, x0]
	ldr	q5, [x7, x1]
	ldr	q4, [x4, x1]
	ldr	q25, [x6, x0]
	ldr	q24, [x2, x0]
	ldr	q3, [x6, x1]
	ldr	q2, [x2, x1]
	add	v26.8h, v27.8h, v26.8h
	add	v4.8h, v5.8h, v4.8h
	ldr	q6, [x5, x0]
	add	x0, x0, 32
	ldr	q1, [x5, x1]
	add	x1, x1, 32
	shl	v26.8h, v26.8h, 2
	add	v24.8h, v25.8h, v24.8h
	mov	v20.16b, v22.16b
	shl	v4.8h, v4.8h, 2
	add	v2.8h, v3.8h, v2.8h
	mov	v0.16b, v22.16b
	add	v24.8h, v26.8h, v24.8h
	mla	v20.8h, v6.8h, v23.8h
	add	v2.8h, v4.8h, v2.8h
	mla	v0.8h, v1.8h, v23.8h
	add	v20.8h, v24.8h, v20.8h
	add	v0.8h, v2.8h, v0.8h
	uzp2	v0.16b, v20.16b, v0.16b
	str	q0, [x3], 16
	cmp	x0, 480
	bne	.L379
	ldr	q16, [x2, 992]
	add	x9, x9, 256
	ldr	q17, [x2, 2016]
	ldr	q19, [x2, 480]
	ldr	q7, [x2, 2528]
	add	v16.8h, v17.8h, v16.8h
	ldrh	w30, [x2, 1520]
	ldr	q18, [x2, 1504]
	mov	v21.16b, v22.16b
	ldrh	w19, [x2, 1522]
	add	v19.8h, v7.8h, v19.8h
	ldrh	w18, [x2, 1524]
	shl	v16.8h, v16.8h, 2
	ldrh	w13, [x2, 1008]
	ldrh	w11, [x2, 2032]
	ubfiz	w5, w30, 1, 15
	mla	v21.8h, v18.8h, v23.8h
	ldrh	w17, [x2, 1526]
	ldrh	w16, [x2, 1010]
	add	w11, w11, w13
	add	v19.8h, v16.8h, v19.8h
	ldrh	w14, [x2, 2036]
	ldrh	w13, [x2, 1014]
	ubfiz	w3, w19, 1, 15
	ldrh	w7, [x2, 1012]
	ubfiz	w1, w18, 1, 15
	ldrh	w10, [x2, 2034]
	add	w3, w3, w19
	ldrh	w6, [x2, 2038]
	add	w7, w7, w14
	add	v21.8h, v19.8h, v21.8h
	ldrh	w14, [x2, 2548]
	ldrh	w20, [x2, 496]
	add	w10, w10, w16
	ldrh	w19, [x2, 500]
	add	w6, w6, w13
	ldrh	w16, [x2, 2544]
	add	w5, w5, w30
	ldrh	w13, [x2, 2550]
	add	w1, w1, w18
	ldrh	w15, [x2, 498]
	ubfiz	w0, w17, 1, 15
	ldrh	w18, [x2, 502]
	add	w16, w16, w20
	ldrh	w30, [x2, 2546]
	add	w14, w14, w19
	add	w0, w0, w17
	add	w13, w13, w18
	add	w2, w15, w30
	add	w11, w16, w11, lsl 2
	shrn	v21.8b, v21.8h, 8
	add	w7, w14, w7, lsl 2
	add	w6, w13, w6, lsl 2
	add	w2, w2, w10, lsl 2
	add	w2, w2, w3, lsl 1
	add	w5, w11, w5, lsl 1
	add	w1, w7, w1, lsl 1
	add	w0, w6, w0, lsl 1
	add	w1, w1, 128
	add	w0, w0, 128
	add	w3, w5, 128
	add	w2, w2, 128
	ubfx	x1, x1, 8, 8
	ubfx	x0, x0, 8, 8
	ubfx	x3, x3, 8, 8
	ubfx	x2, x2, 8, 8
	str	d21, [x9, -16]
	strb	w3, [x9, -8]
	strb	w2, [x9, -7]
	strb	w1, [x9, -6]
	strb	w0, [x9, -5]
	cmp	x4, x12
	bne	.L380
	add	x8, x8, 512
	mov	x0, 0
	mov	x4, 2
	mov	x5, 61
.L382:
	udiv	x2, x4, x5
	lsl	x1, x2, 4
	sub	x1, x1, x2
	add	x1, x2, x1, lsl 2
	sub	x1, x4, x1
	add	x1, x1, 2
.L381:
	ldrb	w2, [x8, x1]
	lsl	x3, x0, 5
	sub	x0, x3, x0
	add	x1, x1, 61
	add	x0, x2, x0
	cmp	x1, 253
	bls	.L381
	add	x4, x4, 1
	add	x8, x8, 256
	cmp	x4, 254
	bne	.L382
	ldr	x20, [sp, 16]
	ldp	x30, x19, [sp], 32
	.cfi_restore 19
	.cfi_restore 30
	.cfi_restore 20
	.cfi_def_cfa_offset 0
	hint	29 // autiasp
	.cfi_window_save
	ret
	.cfi_endproc
.LFE3965:
	.size	lhw_score_soften_arm, .-lhw_score_soften_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_path_arm
	.type	lhw_score_path_arm, %function
lhw_score_path_arm:
.LFB3966:
	.cfi_startproc
	hint	34 // bti c
	mvni	v31.4s, 0
	sub	sp, sp, #16
	.cfi_def_cfa_offset 16
	mov	x5, x1
	add	x6, x1, 1048576
	.p2align 5,,15
.L391:
	str	q31, [x5], 16
	cmp	x6, x5
	bne	.L391
	uxtw	x5, w3
	adrp	x3, .LC10
	mov	x11, -1
	add	x12, sp, 16
	ldr	q31, [x3, #:lo12:.LC10]
	stp	x5, x11, [x2, 8]
	mov	x13, 0
	str	x11, [x2, 24]
	mov	x7, 1
	str	wzr, [x1, x5, lsl 2]
	.p2align 5,,15
.L409:
	lsl	x3, x7, 3
	lsr	x16, x5, 32
	mov	w10, w16
	ubfiz	x18, x5, 2, 32
	subs	x14, x7, #1
	fmov	s30, w5
	ldr	x15, [x2, x3]
	str	x11, [x2, x3]
	bne	.L392
	ldr	w3, [x1, x18]
	cmp	w3, w16
	bcs	.L425
.L394:
	ldr	w0, [x1, w4, uxtw 2]
	add	sp, sp, 16
	.cfi_remember_state
	.cfi_def_cfa_offset 0
	orr	x0, x13, x0, lsl 32
	ret
	.p2align 2,,3
.L425:
	.cfi_restore_state
	add	x13, x13, 1
	cmp	w4, w5
	beq	.L394
.L401:
	dup	v30.4s, v30.s[0]
	mov	x7, x14
	mov	x9, sp
	add	v30.4s, v30.4s, v31.4s
	str	q30, [sp]
.L407:
	ldr	w3, [x9]
	ldrb	w6, [x0, x3]
	cbz	w6, .L403
	lsl	x8, x3, 2
	add	w6, w6, w10
	ldr	w5, [x1, x8]
	cmp	w5, w6
	bhi	.L426
.L403:
	add	x9, x9, 4
	cmp	x12, x9
	bne	.L407
	cbz	x7, .L394
	ldr	x5, [x2, 8]
	b	.L409
	.p2align 2,,3
.L426:
	add	x5, x7, 2
	str	w6, [x1, x8]
	add	x15, x7, 1
	orr	x6, x3, x6, lsl 32
	lsl	x5, x5, 3
	mov	x3, x15
	str	x11, [x2, x5]
	sub	x5, x5, #8
	add	x5, x2, x5
	cmp	x15, 1
	bhi	.L404
	b	.L405
	.p2align 2,,3
.L406:
	str	x7, [x2, x8]
	cmp	x3, 1
	beq	.L412
.L404:
	mov	x5, x3
	lsr	x3, x3, 1
	lsl	x8, x5, 3
	add	x14, x2, x3, lsl 3
	ldr	x7, [x2, x3, lsl 3]
	add	x5, x2, x5, lsl 3
	cmp	x7, x6
	bhi	.L406
.L405:
	mov	x7, x15
	str	x6, [x5]
	b	.L403
	.p2align 2,,3
.L392:
	mov	x5, 2
	mov	x3, 1
	cmp	x14, x3
	bne	.L395
	b	.L427
	.p2align 2,,3
.L429:
	str	x6, [x2, x9]
	cmp	x14, x5
	bcc	.L428
.L395:
	add	x6, x5, 1
	lsl	x9, x3, 3
	add	x17, x2, x3, lsl 3
	add	x8, x2, x6, lsl 3
	ldr	x6, [x2, x6, lsl 3]
	ldr	x3, [x8, -8]
	cmp	x6, x3
	cinc	x3, x5, cc
	lsl	x5, x3, 1
	add	x8, x2, x3, lsl 3
	ldr	x6, [x2, x3, lsl 3]
	cmp	x6, x15
	bcc	.L429
	ldr	w3, [x1, x18]
	str	x15, [x17]
	cmp	w3, w16
	bcs	.L430
.L399:
	ldr	x5, [x2, 8]
	mov	x7, x14
	b	.L409
	.p2align 2,,3
.L430:
	fmov	w3, s30
	add	x13, x13, 1
	cmp	w4, w3
	beq	.L394
	add	x7, x7, 5
	cmp	x7, 65536
	bls	.L401
	mov	x0, 0
	add	sp, sp, 16
	.cfi_remember_state
	.cfi_def_cfa_offset 0
	ret
	.p2align 2,,3
.L412:
	.cfi_restore_state
	mov	x5, x14
	mov	x7, x15
	str	x6, [x5]
	b	.L403
	.p2align 2,,3
.L428:
	mov	x17, x8
	ldr	w3, [x1, x18]
	str	x15, [x17]
	cmp	w3, w16
	bcc	.L399
	b	.L430
.L427:
	ldr	w3, [x1, x18]
	str	x15, [x2, 8]
	cmp	w3, w16
	bcc	.L399
	fmov	w3, s30
	add	x13, x13, 1
	cmp	w4, w3
	bne	.L401
	b	.L394
	.cfi_endproc
.LFE3966:
	.size	lhw_score_path_arm, .-lhw_score_path_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_wide_arm
	.type	lhw_score_wide_arm, %function
lhw_score_wide_arm:
.LFB3967:
	.cfi_startproc
	hint	34 // bti c
	mov	x2, 8024
	mov	x3, 31765
	movk	x2, 0x5ac, lsl 16
	movk	x3, 0x7f4a, lsl 16
	movk	x2, 0x3234, lsl 32
	movk	x3, 0x79b9, lsl 32
	mov	x8, 58809
	mov	x7, 4587
	movk	x3, 0x9e37, lsl 48
	movk	x2, 0xe44, lsl 48
	add	x6, x3, 48
	movk	x8, 0x1ce4, lsl 16
	movk	x7, 0x1331, lsl 16
	sub	x2, x2, x0, lsl 3
	movk	x8, 0x476d, lsl 32
	movk	x7, 0x49bb, lsl 32
	stp	d14, d15, [sp, -400]!
	.cfi_def_cfa_offset 400
	.cfi_offset 78, -400
	.cfi_offset 79, -392
	add	x3, x0, x3
	add	x4, sp, 16
	add	x6, x0, x6
	add	x5, x4, x2
	movk	x8, 0xbf58, lsl 48
	mov	x2, 4368491638549381120
	movk	x7, 0x94d0, lsl 48
	fmov	d30, x2
	fmov	d29, 5.0e-1
	.p2align 5,,15
.L432:
	eor	x2, x3, x3, lsr 30
	mul	x2, x2, x8
	eor	x2, x2, x2, lsr 27
	mul	x2, x2, x7
	eor	x2, x2, x2, lsr 31
	fmov	d31, x2
	ushr	d31, d31, 11
	scvtf	d31, d31
	fmul	d31, d31, d30
	fadd	d31, d31, d29
	str	d31, [x5, x3, lsl 3]
	add	x3, x3, 1
	cmp	x6, x3
	bne	.L432
	ldp	q31, q30, [sp, 16]
	ldp	q29, q28, [sp, 48]
	ldp	q27, q26, [sp, 80]
	ldp	q25, q24, [sp, 112]
	ldp	q23, q22, [sp, 144]
	ldp	q21, q20, [sp, 176]
	ldp	q19, q18, [sp, 208]
	ldp	q17, q16, [sp, 240]
	ldp	q7, q6, [sp, 272]
	ldp	q5, q4, [sp, 304]
	ldp	q3, q2, [sp, 336]
	ldp	q1, q0, [sp, 368]
	cbz	x1, .L433
	adrp	x3, .LC11
	mov	x2, 0
	ldr	q15, [x3, #:lo12:.LC11]
	adrp	x3, .LC12
	ldr	q14, [x3, #:lo12:.LC12]
	.p2align 5,,15
.L434:
	add	x2, x2, 1
	fmla	v31.2d, v31.2d, v15.2d
	fmla	v30.2d, v30.2d, v15.2d
	fmla	v29.2d, v29.2d, v15.2d
	fmla	v28.2d, v28.2d, v15.2d
	fmla	v27.2d, v27.2d, v15.2d
	fmla	v26.2d, v26.2d, v15.2d
	fmla	v25.2d, v25.2d, v15.2d
	fmla	v24.2d, v24.2d, v15.2d
	fmla	v23.2d, v23.2d, v15.2d
	fmla	v22.2d, v22.2d, v15.2d
	fmla	v21.2d, v21.2d, v15.2d
	fmla	v20.2d, v20.2d, v15.2d
	fmla	v19.2d, v19.2d, v15.2d
	fmla	v18.2d, v18.2d, v15.2d
	fmla	v17.2d, v17.2d, v15.2d
	fmla	v16.2d, v16.2d, v15.2d
	fmla	v7.2d, v7.2d, v15.2d
	fmla	v6.2d, v6.2d, v15.2d
	fmla	v5.2d, v5.2d, v15.2d
	fmla	v4.2d, v4.2d, v15.2d
	fmla	v3.2d, v3.2d, v15.2d
	fmla	v2.2d, v2.2d, v15.2d
	fmla	v1.2d, v1.2d, v15.2d
	fmla	v0.2d, v0.2d, v15.2d
	fmla	v31.2d, v31.2d, v14.2d
	fmla	v30.2d, v30.2d, v14.2d
	fmla	v29.2d, v29.2d, v14.2d
	fmla	v28.2d, v28.2d, v14.2d
	fmla	v27.2d, v27.2d, v14.2d
	fmla	v26.2d, v26.2d, v14.2d
	fmla	v25.2d, v25.2d, v14.2d
	fmla	v24.2d, v24.2d, v14.2d
	fmla	v23.2d, v23.2d, v14.2d
	fmla	v22.2d, v22.2d, v14.2d
	fmla	v21.2d, v21.2d, v14.2d
	fmla	v20.2d, v20.2d, v14.2d
	fmla	v19.2d, v19.2d, v14.2d
	fmla	v18.2d, v18.2d, v14.2d
	fmla	v17.2d, v17.2d, v14.2d
	fmla	v16.2d, v16.2d, v14.2d
	fmla	v7.2d, v7.2d, v14.2d
	fmla	v6.2d, v6.2d, v14.2d
	fmla	v5.2d, v5.2d, v14.2d
	fmla	v4.2d, v4.2d, v14.2d
	fmla	v3.2d, v3.2d, v14.2d
	fmla	v2.2d, v2.2d, v14.2d
	fmla	v1.2d, v1.2d, v14.2d
	fmla	v0.2d, v0.2d, v14.2d
	cmp	x1, x2
	bne	.L434
.L433:
	mov	x1, x4
	mov	x5, 31765
	mov	x4, 58809
	mov	x3, 4587
	movk	x5, 0x7f4a, lsl 16
	movk	x4, 0x1ce4, lsl 16
	movk	x3, 0x1331, lsl 16
	movk	x5, 0x79b9, lsl 32
	movk	x4, 0x476d, lsl 32
	movk	x3, 0x49bb, lsl 32
	add	x6, sp, 400
	movk	x5, 0x9e37, lsl 48
	movk	x4, 0xbf58, lsl 48
	movk	x3, 0x94d0, lsl 48
	stp	q31, q30, [sp, 16]
	stp	q29, q28, [sp, 48]
	stp	q27, q26, [sp, 80]
	stp	q25, q24, [sp, 112]
	stp	q23, q22, [sp, 144]
	stp	q21, q20, [sp, 176]
	stp	q19, q18, [sp, 208]
	stp	q17, q16, [sp, 240]
	stp	q7, q6, [sp, 272]
	stp	q5, q4, [sp, 304]
	stp	q3, q2, [sp, 336]
	stp	q1, q0, [sp, 368]
	.p2align 5,,15
.L435:
	ldr	x2, [x1], 8
	eor	x0, x0, x2
	add	x0, x0, x5
	eor	x0, x0, x0, lsr 30
	mul	x0, x0, x4
	eor	x0, x0, x0, lsr 27
	mul	x0, x0, x3
	eor	x0, x0, x0, lsr 31
	cmp	x6, x1
	bne	.L435
	ldp	d14, d15, [sp], 400
	.cfi_restore 79
	.cfi_restore 78
	.cfi_def_cfa_offset 0
	ret
	.cfi_endproc
.LFE3967:
	.size	lhw_score_wide_arm, .-lhw_score_wide_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_trace_arm
	.type	lhw_score_trace_arm, %function
lhw_score_trace_arm:
.LFB3968:
	.cfi_startproc
	hint	34 // bti c
	mov	x6, x0
	mov	w0, 57273
	movk	w0, 0x3fed, lsl 16
	fmov	s24, w0
	mov	w0, 52429
	mov	x7, x1
	movk	w0, 0x3f4c, lsl 16
	mov	w1, 4719
	movk	w1, 0x3a83, lsl 16
	fmov	s18, w0
	mov	w0, 39322
	fmov	s19, w1
	movk	w0, 0x3e19, lsl 16
	mov	w1, 49807
	stp	d8, d9, [sp, -96]!
	.cfi_def_cfa_offset 96
	.cfi_offset 72, -96
	.cfi_offset 73, -88
	movk	w1, 0x3ef5, lsl 16
	fmov	s8, w0
	mov	w0, 52429
	fmov	s17, w1
	movk	w0, 0x3e4c, lsl 16
	mov	w1, 20972
	movk	w1, 0xbeb8, lsl 16
	movi	v30.2s, #0
	movi	v9.2s, 0x43, lsl 24
	str	w0, [sp, 76]
	mov	w0, 26214
	stp	d10, d11, [sp, 16]
	movk	w0, 0x3f66, lsl 16
	.cfi_offset 74, -80
	.cfi_offset 75, -72
	fmov	s11, w1
	mov	w1, 55050
	movk	w1, 0x3c23, lsl 16
	mov	x2, 0
	stp	d12, d13, [sp, 32]
	.cfi_offset 76, -64
	.cfi_offset 77, -56
	fmov	s12, w1
	str	w0, [sp, 84]
	mov	x0, 0
	stp	d14, d15, [sp, 48]
	.cfi_offset 78, -48
	.cfi_offset 79, -40
.L444:
	mov	w1, 1102839808
	fmov	s31, w1
	fmov	s29, 2.5e-1
	mov	w1, 1120403456
	mov	w5, 256
	fsub	s31, s31, s30
	movi	v30.2s, 0x3d, lsl 24
	fmov	s1, w1
	mov	w1, 52429
	movk	w1, 0x3ecc, lsl 16
	mov	w3, 39322
	umaddl	x5, w2, w5, x7
	movk	w3, 0x3f59, lsl 16
	fmul	s31, s31, s30
	movi	v30.2s, #0
	str	w1, [sp, 88]
	mov	w1, 39322
	movk	w1, 0x3f19, lsl 16
	fmov	s4, 1.0e+0
	str	w3, [sp, 72]
	mov	x3, 0
	fsub	s2, s31, s29
	str	w1, [sp, 92]
	fmul	s28, s2, s2
	str	s2, [sp, 80]
	fmov	s3, s28
	.p2align 5,,15
.L468:
	fdiv	s24, s4, s24
	mov	w1, 1107034112
	fmov	s31, w1
	movi	v25.2s, #0
	fmov	s28, 1.5e+0
	add	x4, x6, 768
	fsub	s23, s30, s31
	movi	v31.2s, 0x3d, lsl 24
	mov	w11, 4
	fmov	s26, 3.5e+0
	fmov	s7, s25
	fmov	s10, s25
	fmov	s2, s25
	fmov	s29, -6.0e+0
	fmul	s23, s23, s31
	ldr	s31, [sp, 80]
	fmov	s6, 1.0e+0
	fmul	s23, s23, s24
	fmul	s22, s31, s24
	fmul	s24, s24, s28
	fmov	s28, s3
.L445:
	fmov	s21, s1
	mov	x9, x6
	mov	x1, x6
	mov	w10, 24
	mov	w8, 0
	.p2align 5,,15
.L448:
	ldp	s31, s20, [x1]
	ldr	s27, [x1, 8]
	fsub	s31, s31, s25
	fsub	s20, s20, s26
	fsub	s27, s27, s29
	fmul	s30, s31, s23
	fmul	s15, s20, s22
	fmul	s16, s24, s27
	fadd	s30, s30, s15
	fadd	s30, s30, s16
	fcmpe	s30, #0.0
	bls	.L446
	fmul	s31, s31, s31
	fmul	s20, s20, s20
	fmul	s27, s27, s27
	fmul	s15, s30, s30
	ldr	s16, [x1, 12]
	fadd	s31, s31, s20
	fmul	s16, s16, s16
	fadd	s31, s31, s27
	fsub	s31, s31, s15
	fsub	s16, s16, s31
	fcmpe	s16, #0.0
	bls	.L446
	fsqrt	s16, s16
	fsub	s30, s30, s16
	fcmpe	s30, s19
	bgt	.L475
.L446:
	add	w8, w8, 1
	add	x1, x1, 32
	cmp	w8, 24
	bne	.L448
	fcmpe	s22, #0.0
	bmi	.L476
	fmov	s31, s1
.L449:
	fcmpe	s31, s21
	bmi	.L477
	cmp	w10, 23
	bhi	.L455
	ubfiz	x8, x10, 5, 32
	fmul	s0, s21, s23
	add	x1, x6, x8
	fmul	s27, s21, s22
	fmul	s30, s24, s21
	ldr	s21, [x6, x8]
	ldp	s31, s3, [x1, 12]
	fadd	s0, s0, s25
	fadd	s27, s27, s26
	fadd	s30, s30, s29
	ldp	s16, s15, [x1, 4]
	fdiv	s31, s4, s31
	fsub	s21, s0, s21
	ldr	s13, [x1, 28]
	fsub	s16, s27, s16
	fsub	s15, s30, s15
	ldp	s14, s5, [x1, 20]
	fmul	s21, s21, s31
	fmul	s16, s16, s31
	fmul	s15, s15, s31
	fmul	s29, s16, s18
	fmul	s20, s21, s17
	fmul	s31, s15, s11
	fmul	s25, s21, s19
	fmul	s26, s16, s19
	fadd	s20, s20, s29
	fmul	s29, s15, s19
	fadd	s25, s25, s0
	fadd	s26, s26, s27
	fadd	s20, s20, s31
	fadd	s29, s29, s30
	fcmpe	s20, #0.0
	bgt	.L487
.L490:
	fmov	s27, s8
.L456:
	fmul	s0, s21, s23
	fmul	s31, s16, s22
	fmul	s20, s24, s15
	fmul	s27, s27, s6
	fsub	s30, s4, s13
	subs	w11, w11, #1
	fadd	s31, s0, s31
	fmul	s30, s27, s30
	fadd	s31, s31, s20
	fmul	s27, s30, s3
	fmul	s14, s30, s14
	fmul	s30, s30, s5
	fadd	s31, s31, s31
	fadd	s7, s7, s27
	fadd	s10, s10, s14
	fadd	s2, s2, s30
	fmul	s21, s31, s21
	fmul	s16, s31, s16
	fmul	s31, s31, s15
	fsub	s23, s23, s21
	fsub	s22, s22, s16
	fsub	s24, s24, s31
	beq	.L488
	fmul	s6, s6, s13
	fcmpe	s6, s12
	bgt	.L445
	.p2align 5,,15
.L488:
	fmov	s3, s28
.L457:
	fcmpe	s7, s4
	mov	w1, 16711680
	bge	.L463
	mov	w1, 1132396544
	fmov	s31, w1
	fmul	s31, s7, s31
	fcvtzu	s31, s31
	fmov	w1, s31
	lsl	w1, w1, 16
.L463:
	fcmpe	s10, s4
	mov	w4, 65280
	bge	.L464
	mov	w4, 1132396544
	fmov	s31, w4
	fmul	s31, s10, s31
	fcvtzu	s31, s31
	fmov	w4, s31
	lsl	w4, w4, 8
.L464:
	fcmpe	s2, s4
	movi	v31.2s, 0xff
	orr	w1, w1, w4
	bge	.L465
	mov	w4, 1132396544
	fmov	s31, w4
	fmul	s2, s2, s31
	fcvtzu	s31, s2
.L465:
	fmov	w4, s31
	orr	w8, w1, w4
	mov	x4, 435
	eor	x0, x8, x0
	movk	x4, 0x100, lsl 32
	str	w8, [x5, x3, lsl 2]
	add	x3, x3, 1
	mul	x0, x0, x4
	cmp	x3, 64
	beq	.L491
	scvtf	s30, w3
	mov	w1, 1107034112
	fmov	s31, w1
	movi	v28.2s, 0x3d, lsl 24
	fmov	s29, 2.25e+0
	fsub	s31, s30, s31
	fmul	s31, s31, s28
	fmul	s31, s31, s31
	fadd	s24, s31, s3
	fadd	s24, s24, s29
	fsqrt	s24, s24
	b	.L468
.L487:
	stp	s3, s20, [sp, 64]
	.p2align 5,,15
.L460:
	ldr	s27, [x9, 8]
	ldp	s20, s31, [x9]
	fsub	s27, s27, s29
	fsub	s20, s20, s25
	fsub	s31, s31, s26
	fmul	s3, s27, s11
	fmul	s30, s20, s17
	fmul	s0, s31, s18
	fadd	s30, s30, s0
	fadd	s30, s30, s3
	fcmpe	s30, #0.0
	bgt	.L478
.L458:
	add	x9, x9, 32
	cmp	x9, x4
	bne	.L460
	ldp	s3, s20, [sp, 64]
	ldr	s31, [sp, 72]
	fmul	s27, s20, s31
	fadd	s27, s27, s8
	b	.L456
	.p2align 2,,3
.L475:
	fcmpe	s30, s21
	bmi	.L469
	b	.L446
	.p2align 2,,3
.L469:
	fmov	s21, s30
	mov	w10, w8
	b	.L446
	.p2align 2,,3
.L478:
	fmul	s20, s20, s20
	fmul	s31, s31, s31
	fmul	s27, s27, s27
	fmul	s30, s30, s30
	ldr	s3, [x9, 12]
	fadd	s31, s20, s31
	fmul	s3, s3, s3
	fadd	s31, s31, s27
	fsub	s31, s31, s30
	fcmpe	s3, s31
	bgt	.L471
	b	.L458
	.p2align 2,,3
.L471:
	ldr	s3, [sp, 64]
	b	.L490
	.p2align 2,,3
.L477:
	fmul	s27, s31, s23
	fmul	s30, s31, s24
	fmul	s31, s31, s22
	fadd	s27, s27, s25
	fadd	s30, s30, s29
	fadd	s31, s31, s26
	fadd	s29, s30, s9
	fadd	s26, s27, s9
	fcvtzs	s29, s29
	fcvtzs	s26, s26
	eor	v29.8b, v26.8b, v29.8b
	fmov	w1, s29
	tbnz	x1, 0, .L453
	movi	v29.2s, #0
	ldr	s14, [sp, 84]
	fadd	s26, s31, s19
	fmov	s16, 1.0e+0
	ldp	s5, s13, [sp, 72]
	stp	s14, s18, [sp, 64]
	fmov	s21, s29
	fadd	s25, s27, s29
	fadd	s29, s30, s29
	fmov	s15, s21
	b	.L460
	.p2align 2,,3
.L476:
	fneg	s31, s26
	fdiv	s31, s31, s22
	b	.L449
.L453:
	movi	v21.2s, #0
	ldr	s13, [sp, 76]
	fadd	s26, s31, s19
	fmov	s16, 1.0e+0
	fmov	s5, 2.5e-1
	fmov	s14, s13
	stp	s13, s18, [sp, 64]
	fadd	s25, s27, s21
	fadd	s29, s30, s21
	fmov	s15, s21
	b	.L460
.L455:
	fmov	s30, 5.0e-1
	fmov	s3, s28
	fmul	s31, s22, s30
	fadd	s31, s31, s30
	ldr	s30, [sp, 88]
	fmul	s31, s31, s6
	fmul	s29, s31, s30
	ldr	s30, [sp, 92]
	fadd	s2, s2, s31
	fmul	s30, s31, s30
	fadd	s7, s7, s29
	fadd	s10, s10, s30
	b	.L457
.L491:
	add	x2, x2, 1
	cmp	x2, 64
	beq	.L443
	scvtf	s30, w2
	mov	w1, 1102839808
	fmov	s31, w1
	movi	v26.2s, 0x3d, lsl 24
	fmov	s27, 2.5e-1
	mov	w1, 4096
	movk	w1, 0x3f78, lsl 16
	fmov	s29, w1
	fsub	s31, s31, s30
	fmov	s28, 2.25e+0
	fmul	s31, s31, s26
	fsub	s31, s31, s27
	fmul	s31, s31, s31
	fadd	s24, s31, s29
	fadd	s24, s24, s28
	fsqrt	s24, s24
	b	.L444
.L443:
	ldp	d10, d11, [sp, 16]
	ldp	d12, d13, [sp, 32]
	ldp	d14, d15, [sp, 48]
	ldp	d8, d9, [sp], 96
	.cfi_restore 73
	.cfi_restore 72
	.cfi_restore 78
	.cfi_restore 79
	.cfi_restore 76
	.cfi_restore 77
	.cfi_restore 74
	.cfi_restore 75
	.cfi_def_cfa_offset 0
	ret
	.cfi_endproc
.LFE3968:
	.size	lhw_score_trace_arm, .-lhw_score_trace_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_cycles_arm
	.type	lhw_score_cycles_arm, %function
lhw_score_cycles_arm:
.LFB3969:
	.cfi_startproc
	hint	34 // bti c
	mov	x4, x0
	cbz	x0, .L495
	mov	x2, 31765
	mov	x3, 0
	movk	x2, 0x7f4a, lsl 16
	mov	x0, 1
	movk	x2, 0x79b9, lsl 32
	movk	x2, 0x9e37, lsl 48
	.p2align 5,,15
.L494:
	add	x0, x0, x2
	eor	x0, x0, x2
	add	x1, x0, x2
	eor	x1, x1, x2
	add	x1, x1, x2
	eor	x1, x1, x2
	add	x1, x1, x2
	eor	x1, x1, x2
	add	x1, x1, x2
	eor	x1, x1, x2
	add	x1, x1, x2
	eor	x1, x1, x2
	add	x1, x1, x2
	eor	x1, x1, x2
	add	x0, x1, x2
	eor	x0, x0, x2
	add	x3, x3, 16
	cmp	x4, x3
	bhi	.L494
	ret
	.p2align 2,,3
.L495:
	mov	x0, 1
	ret
	.cfi_endproc
.LFE3969:
	.size	lhw_score_cycles_arm, .-lhw_score_cycles_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_read_arm
	.type	lhw_score_read_arm, %function
lhw_score_read_arm:
.LFB3970:
	.cfi_startproc
	hint	34 // bti c
	lsr	x1, x1, 2
	cbz	x1, .L497
	adrp	x6, .LC13
	add	x6, x6, :lo12:.LC13
	sub	x4, x1, #1
	add	x5, x0, 128
	add	x3, x0, 32
	add	x2, x0, 64
	ld1	{v30.16b - v31.16b}, [x6]
	lsr	x4, x4, 2
	add	x1, x0, 96
	add	x4, x5, x4, lsl 7
	mov	v28.16b, v30.16b
	mov	v29.16b, v31.16b
	mov	v26.16b, v30.16b
	mov	v27.16b, v31.16b
	mov	v24.16b, v30.16b
	mov	v25.16b, v31.16b
	.p2align 5,,15
.L499:
	ldp	q22, q23, [x0], 128
	ldp	q20, q21, [x3], 128
	ldp	q18, q19, [x2], 128
	ldp	q16, q17, [x1], 128
	add	v22.2d, v22.2d, v24.2d
	add	v23.2d, v23.2d, v25.2d
	add	v20.2d, v20.2d, v26.2d
	add	v21.2d, v21.2d, v27.2d
	add	v18.2d, v18.2d, v28.2d
	add	v19.2d, v19.2d, v29.2d
	add	v16.2d, v16.2d, v30.2d
	add	v17.2d, v17.2d, v31.2d
	mov	v24.16b, v22.16b
	mov	v25.16b, v23.16b
	mov	v26.16b, v20.16b
	mov	v27.16b, v21.16b
	mov	v28.16b, v18.16b
	mov	v29.16b, v19.16b
	mov	v30.16b, v16.16b
	mov	v31.16b, v17.16b
	cmp	x4, x0
	bne	.L499
	add	v1.2d, v20.2d, v22.2d
	add	v0.2d, v23.2d, v21.2d
	add	v1.2d, v1.2d, v18.2d
	add	v0.2d, v0.2d, v19.2d
	add	v1.2d, v1.2d, v16.2d
	add	v0.2d, v0.2d, v17.2d
	dup	d30, v1.d[1]
	dup	d31, v0.d[1]
	add	d1, d30, d1
	add	d0, d31, d0
	add	d31, d0, d1
	fmov	x1, d31
.L497:
	mov	x0, x1
	ret
	.cfi_endproc
.LFE3970:
	.size	lhw_score_read_arm, .-lhw_score_read_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_write_arm
	.type	lhw_score_write_arm, %function
lhw_score_write_arm:
.LFB3971:
	.cfi_startproc
	hint	34 // bti c
	lsr	x1, x1, 2
	cbz	x1, .L504
	sub	x6, x1, #1
	add	x4, x0, 32
	add	x3, x0, 64
	add	x1, x0, 96
	lsr	x6, x6, 2
	add	x6, x0, x6, lsl 7
	.p2align 5,,15
.L506:
	stp	x2, x2, [x0]
	cmp	x0, x6
	add	x4, x4, 128
	stp	x2, x2, [x0, 16]
	add	x3, x3, 128
	add	x1, x1, 128
	stp	x2, x2, [x4, -128]
	add	x0, x0, 128
	stp	x2, x2, [x4, -112]
	stp	x2, x2, [x3, -128]
	stp	x2, x2, [x3, -112]
	stp	x2, x2, [x1, -128]
	stp	x2, x2, [x1, -112]
	bne	.L506
.L504:
	ret
	.cfi_endproc
.LFE3971:
	.size	lhw_score_write_arm, .-lhw_score_write_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_copy_arm
	.type	lhw_score_copy_arm, %function
lhw_score_copy_arm:
.LFB3972:
	.cfi_startproc
	hint	34 // bti c
	lsr	x2, x2, 2
	cbz	x2, .L511
	sub	x5, x2, #1
	mov	x4, 0
	lsr	x5, x5, 2
	add	x5, x5, 1
	lsl	x5, x5, 7
	.p2align 5,,15
.L513:
	add	x3, x1, x4
	add	x2, x0, x4
	add	x9, x3, 64
	add	x8, x3, 96
	add	x7, x2, 64
	add	x6, x2, 96
	ld1	{v24.16b - v25.16b}, [x3], 32
	add	x4, x4, 128
	ld1	{v28.16b - v29.16b}, [x9]
	ld1	{v26.16b - v27.16b}, [x3]
	ld1	{v30.16b - v31.16b}, [x8]
	st1	{v24.16b - v25.16b}, [x2], 32
	st1	{v26.16b - v27.16b}, [x2]
	st1	{v28.16b - v29.16b}, [x7]
	st1	{v30.16b - v31.16b}, [x6]
	cmp	x5, x4
	bne	.L513
.L511:
	ret
	.cfi_endproc
.LFE3972:
	.size	lhw_score_copy_arm, .-lhw_score_copy_arm
	.align	2
	.p2align 5,,15
	.global	lhw_score_walk_arm
	.type	lhw_score_walk_arm, %function
lhw_score_walk_arm:
.LFB3973:
	.cfi_startproc
	hint	34 // bti c
	cbz	x1, .L519
	mov	x2, 0
	.p2align 5,,15
.L520:
	ldr	x0, [x0]
	add	x2, x2, 8
	ldr	x0, [x0]
	ldr	x0, [x0]
	ldr	x0, [x0]
	ldr	x0, [x0]
	ldr	x0, [x0]
	ldr	x0, [x0]
	ldr	x0, [x0]
	cmp	x1, x2
	bhi	.L520
.L519:
	ret
	.cfi_endproc
.LFE3973:
	.size	lhw_score_walk_arm, .-lhw_score_walk_arm
	.section	.rodata.cst8,"aM",@progbits,8
	.align	3
.LC5:
	.word	1
	.word	0
	.align	3
.LC6:
	.word	1
	.word	2
	.align	3
.LC7:
	.word	0
	.word	1
	.align	3
.LC8:
	.word	2
	.word	1
	.section	.rodata.cst16,"aM",@progbits,16
	.align	4
.LC9:
	.xword	7
	.xword	7
	.align	4
.LC10:
	.word	1
	.word	-1
	.word	512
	.word	-512
	.align	4
.LC11:
	.word	0
	.word	1062207488
	.word	0
	.word	1062207488
	.align	4
.LC12:
	.word	-8380424
	.word	-1085278207
	.word	-8380424
	.word	-1085278207
	.section	.rodata
	.align	4
	.set	.LANCHOR1,. + 0
	.type	_ZZ18lhw_score_sha3_armE9constants, %object
	.size	_ZZ18lhw_score_sha3_armE9constants, 192
_ZZ18lhw_score_sha3_armE9constants:
	.xword	1
	.xword	32898
	.xword	-9223372036854742902
	.xword	-9223372034707259392
	.xword	32907
	.xword	2147483649
	.xword	-9223372034707259263
	.xword	-9223372036854743031
	.xword	138
	.xword	136
	.xword	2147516425
	.xword	2147483658
	.xword	2147516555
	.xword	-9223372036854775669
	.xword	-9223372036854742903
	.xword	-9223372036854743037
	.xword	-9223372036854743038
	.xword	-9223372036854775680
	.xword	32778
	.xword	-9223372034707292150
	.xword	-9223372034707259263
	.xword	-9223372036854742912
	.xword	2147483649
	.xword	-9223372034707259384
.LC13:
	.xword	0
	.xword	0
	.xword	0
	.xword	0
	.section	.data.rel.ro,"aw"
	.align	4
	.set	.LANCHOR0,. + 0
	.type	_ZZ21lhw_score_compile_armE6copies, %object
	.size	_ZZ21lhw_score_compile_armE6copies, 256
_ZZ21lhw_score_compile_armE6copies:
	.xword	lhw_score_copy_arm_0
	.xword	lhw_score_copy_arm_1
	.xword	lhw_score_copy_arm_2
	.xword	lhw_score_copy_arm_3
	.xword	lhw_score_copy_arm_4
	.xword	lhw_score_copy_arm_5
	.xword	lhw_score_copy_arm_6
	.xword	lhw_score_copy_arm_7
	.xword	lhw_score_copy_arm_8
	.xword	lhw_score_copy_arm_9
	.xword	lhw_score_copy_arm_10
	.xword	lhw_score_copy_arm_11
	.xword	lhw_score_copy_arm_12
	.xword	lhw_score_copy_arm_13
	.xword	lhw_score_copy_arm_14
	.xword	lhw_score_copy_arm_15
	.xword	lhw_score_copy_arm_16
	.xword	lhw_score_copy_arm_17
	.xword	lhw_score_copy_arm_18
	.xword	lhw_score_copy_arm_19
	.xword	lhw_score_copy_arm_20
	.xword	lhw_score_copy_arm_21
	.xword	lhw_score_copy_arm_22
	.xword	lhw_score_copy_arm_23
	.xword	lhw_score_copy_arm_24
	.xword	lhw_score_copy_arm_25
	.xword	lhw_score_copy_arm_26
	.xword	lhw_score_copy_arm_27
	.xword	lhw_score_copy_arm_28
	.xword	lhw_score_copy_arm_29
	.xword	lhw_score_copy_arm_30
	.xword	lhw_score_copy_arm_31
	.section	.note.GNU-stack,"",@progbits
	.section	.note.gnu.property,"a"
	.align	3
	.word	4
	.word	16
	.word	5
	.string	"GNU"
	.word	3221225472
	.word	4
	.word	3
	.align	3
