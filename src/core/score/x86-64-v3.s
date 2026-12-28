# Made once by freeze.sh from jobs.cpp and compiler.cpp, and never to be made again for the same scale.
	.irp	copy, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
	.text
	.p2align 4
	.type	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy, @function
_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy:
	movq	%rdi, %r9
	movq	(%rdi), %rdi
	movq	8(%r9), %r8
	movzbl	(%rdi,%r8), %eax
	cmpb	$10, %al
	je	.L31_\copy
	cmpb	$32, %al
	jne	.L2_\copy
	.p2align 4
	.p2align 4
	.p2align 3
.L31_\copy:
	addq	$1, %r8
	movzbl	(%rdi,%r8), %eax
	cmpb	$32, %al
	je	.L31_\copy
	cmpb	$10, %al
	je	.L31_\copy
.L2_\copy:
	movl	%eax, %edx
	orl	$32, %edx
	subl	$97, %edx
	cmpb	$25, %dl
	jbe	.L18_\copy
	cmpb	$95, %al
	jne	.L43_\copy
.L18_\copy:
	movabsq	$-3750763034362895579, %rdx
	pushq	%r15
	movq	%r8, %rsi
	movabsq	$1099511628211, %r10
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	jmp	.L5_\copy
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L9_\copy:
	xorq	%rax, %rdx
	addq	$1, %rsi
	imulq	%r10, %rdx
.L5_\copy:
	movzbl	(%rdi,%rsi), %eax
	movl	%eax, %ecx
	orl	$32, %ecx
	subl	$97, %ecx
	cmpb	$25, %cl
	jbe	.L9_\copy
	leal	-48(%rax), %ecx
	cmpb	$9, %cl
	jbe	.L9_\copy
	cmpb	$95, %al
	je	.L9_\copy
	movq	%rdx, %rbp
	movl	%esi, %ebx
	shrq	$20, %rdx
	movl	%r8d, -4(%rsp)
	movq	32(%r9), %r14
	orq	$1, %rbp
	subl	%r8d, %ebx
	andl	$8191, %edx
	jmp	.L41_\copy
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L13_\copy:
	addl	$1, %edx
	andl	$8191, %edx
.L41_\copy:
	movl	%edx, %r10d
	leaq	(%r10,%r10,2), %rax
	leaq	(%r14,%rax,8), %r11
	movq	(%r11), %rax
	testq	%rax, %rax
	je	.L44_\copy
	cmpq	%rax, %rbp
	jne	.L13_\copy
	cmpl	%ebx, 12(%r11)
	jne	.L13_\copy
	testl	%ebx, %ebx
	je	.L14_\copy
	movl	8(%r11), %r15d
	leaq	(%rdi,%r8), %rcx
	xorl	%eax, %eax
	jmp	.L15_\copy
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L16_\copy:
	addl	$1, %eax
	addq	$1, %rcx
	cmpl	%eax, %ebx
	je	.L14_\copy
.L15_\copy:
	leal	(%r15,%rax), %r13d
	movzbl	(%rcx), %r12d
	cmpb	%r12b, (%rdi,%r13)
	je	.L16_\copy
	cmpl	%eax, %ebx
	jne	.L13_\copy
	.p2align 4
	.p2align 3
.L14_\copy:
	addl	$1, 16(%r11)
	jmp	.L12_\copy
	.p2align 4,,10
	.p2align 3
.L44_\copy:
	movl	-4(%rsp), %eax
	movq	%rbp, (%r11)
	movl	%ebx, 12(%r11)
	movl	%eax, 8(%r11)
	movl	$1, 16(%r11)
	movl	%edx, 20(%r11)
.L12_\copy:
	popq	%rbx
	popq	%rbp
	movq	%r10, 64(%r9)
	popq	%r12
	popq	%r13
	movl	$97, 56(%r9)
	popq	%r14
	popq	%r15
	movq	%rsi, 8(%r9)
	ret
	.p2align 4,,10
	.p2align 3
.L43_\copy:
	leal	-48(%rax), %edx
	cmpb	$9, %dl
	ja	.L6_\copy
	movzbl	(%rdi,%r8), %eax
	xorl	%edx, %edx
	leal	-48(%rax), %ecx
	cmpb	$9, %cl
	ja	.L8_\copy
	.p2align 5
	.p2align 4
	.p2align 3
.L7_\copy:
	addq	$1, %r8
	leaq	(%rdx,%rdx,4), %rdx
	leaq	-48(%rax,%rdx,2), %rdx
	movzbl	(%rdi,%r8), %eax
	leal	-48(%rax), %ecx
	cmpb	$9, %cl
	jbe	.L7_\copy
.L8_\copy:
	movq	%rdx, 64(%r9)
	movq	%r8, %rsi
	movl	$48, 56(%r9)
.L38_\copy:
	movq	%rsi, 8(%r9)
	ret
.L6_\copy:
	movzbl	%al, %edx
	movq	%r8, %rsi
	movl	%edx, 56(%r9)
	testb	%al, %al
	je	.L38_\copy
	subl	$60, %eax
	addq	$1, %rsi
	cmpb	$2, %al
	ja	.L38_\copy
	cmpb	$61, 1(%rdi,%r8)
	jne	.L38_\copy
	subl	$-128, %edx
	leaq	2(%r8), %rsi
	movl	%edx, 56(%r9)
	jmp	.L38_\copy
	.size	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy, .-_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	.p2align 4
	.type	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy, @function
_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy:
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	movl	%edx, %ebp
	pushq	%rbx
	movq	%rdi, %rbx
	subq	$8, %rsp
	movq	16(%rdi), %rax
	movl	%esi, %esi
	leaq	(%rsi,%rsi,2), %rdx
	leaq	(%rax,%rdx,8), %r12
	movl	(%r12), %eax
	cmpl	$2, %eax
	je	.L46_\copy
	ja	.L47_\copy
	testl	%eax, %eax
	je	.L59_\copy
	movl	4(%r12), %esi
	movl	%ebp, %edx
	orl	$65536, %ebp
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	movq	48(%rbx), %rdx
	movq	40(%rbx), %rcx
	leaq	1(%rdx), %rsi
	movzwl	%dx, %edx
	movq	%rsi, 48(%rbx)
	movl	%ebp, (%rcx,%rdx,4)
	addq	$8, %rsp
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	ret
	.p2align 4,,10
	.p2align 3
.L47_\copy:
	cmpl	$3, %eax
	jne	.L60_\copy
	movl	4(%r12), %esi
	movl	%ebp, %edx
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	movq	16(%r12), %rdx
	movq	32(%rbx), %rcx
	leaq	(%rdx,%rdx,2), %rdx
	leaq	(%rcx,%rdx,8), %rdx
	movl	20(%rdx), %edx
	sall	$8, %edx
	orl	%ebp, %edx
	orl	$196608, %edx
.L58_\copy:
	movq	48(%rbx), %rcx
	movq	40(%rbx), %rsi
	leaq	1(%rcx), %rdi
	movzwl	%cx, %ecx
	movq	%rdi, 48(%rbx)
	movl	%edx, (%rsi,%rcx,4)
	addq	$8, %rsp
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	ret
	.p2align 4,,10
	.p2align 3
.L60_\copy:
	movl	4(%r12), %esi
	movl	%ebp, %edx
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	movl	8(%r12), %esi
	leal	1(%rbp), %edx
	movq	%rbx, %rdi
	movl	%eax, %r13d
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	movl	(%r12), %edx
	addl	$1, %eax
	cmpl	%r13d, %eax
	cmovb	%r13d, %eax
	sall	$16, %edx
	orl	%ebp, %edx
	jmp	.L58_\copy
	.p2align 4,,10
	.p2align 3
.L46_\copy:
	movq	16(%r12), %rax
	movq	32(%rdi), %rsi
	leaq	(%rax,%rax,2), %rax
	leaq	(%rsi,%rax,8), %rax
	movl	20(%rax), %eax
	sall	$8, %eax
	orl	%ebp, %eax
	orl	$131072, %eax
.L57_\copy:
	movq	48(%rbx), %rdx
	movq	40(%rbx), %rcx
	leaq	1(%rdx), %rsi
	movzwl	%dx, %edx
	movq	%rsi, 48(%rbx)
	movl	%eax, (%rcx,%rdx,4)
	addq	$8, %rsp
	movl	$1, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	ret
	.p2align 4,,10
	.p2align 3
.L59_\copy:
	movq	16(%r12), %rax
	sall	$8, %eax
	orl	%ebp, %eax
	jmp	.L57_\copy
	.size	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy, .-_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	.p2align 4
	.type	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy, @function
_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy:
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	movq	%rdi, %rbx
	subq	$8, %rsp
	movl	56(%rdi), %eax
	cmpl	$48, %eax
	je	.L72_\copy
	cmpl	$40, %eax
	je	.L73_\copy
	cmpl	$45, %eax
	je	.L74_\copy
	movq	64(%rdi), %r12
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	cmpl	$91, 56(%rbx)
	je	.L75_\copy
	movl	24(%rbx), %ebp
	movl	$1, %edx
	leal	1(%rbp), %eax
	cmpl	$65536, %eax
	cmovnb	%edx, %eax
	movq	16(%rbx), %rdx
	movl	%eax, 24(%rbx)
	movl	%ebp, %eax
	leaq	(%rax,%rax,2), %rcx
	leaq	(%rdx,%rcx,8), %rax
	movq	$2, (%rdx,%rcx,8)
	movl	$0, 8(%rax)
	movq	%r12, 16(%rax)
.L61_\copy:
	addq	$8, %rsp
	movl	%ebp, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	ret
	.p2align 4,,10
	.p2align 3
.L74_\copy:
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy
	movl	24(%rbx), %ebp
	movl	$1, %ecx
	movl	%eax, %edx
	leal	1(%rbp), %eax
	cmpl	$65536, %eax
	cmovnb	%ecx, %eax
	movl	%eax, 24(%rbx)
	movl	%ebp, %eax
	leaq	(%rax,%rax,2), %rcx
	movq	16(%rbx), %rax
	leaq	(%rax,%rcx,8), %rax
	movl	$1, (%rax)
	movl	%edx, 4(%rax)
	movl	$0, 8(%rax)
	movq	$0, 16(%rax)
	addq	$8, %rsp
	movl	%ebp, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	ret
	.p2align 4,,10
	.p2align 3
.L72_\copy:
	movl	24(%rdi), %ebp
	movl	$1, %ecx
	movq	64(%rdi), %rdx
	leal	1(%rbp), %eax
	cmpl	$65536, %eax
	cmovnb	%ecx, %eax
	movl	%eax, 24(%rdi)
	movl	%ebp, %eax
	leaq	(%rax,%rax,2), %rcx
	movq	16(%rdi), %rax
	leaq	(%rax,%rcx,8), %rax
	movq	$0, (%rax)
	movl	$0, 8(%rax)
	movq	%rdx, 16(%rax)
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	addq	$8, %rsp
	movl	%ebp, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	ret
	.p2align 4,,10
	.p2align 3
.L75_\copy:
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	xorl	%esi, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	movq	%rbx, %rdi
	movl	%eax, %r13d
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	movl	24(%rbx), %ebp
	movl	$1, %eax
	leal	1(%rbp), %edx
	cmpl	$65536, %edx
	cmovnb	%eax, %edx
	movl	%ebp, %eax
	movl	%edx, 24(%rbx)
	leaq	(%rax,%rax,2), %rdx
	movq	16(%rbx), %rax
	leaq	(%rax,%rdx,8), %rdx
	movl	$3, (%rdx)
	movl	%r13d, 4(%rdx)
	movl	$0, 8(%rdx)
	movq	%r12, 16(%rdx)
	vzeroupper
	jmp	.L61_\copy
	.p2align 4,,10
	.p2align 3
.L73_\copy:
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	xorl	%esi, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	movq	%rbx, %rdi
	movl	%eax, %ebp
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	vzeroupper
	jmp	.L61_\copy
	.size	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy, .-_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy
	.p2align 4
	.type	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy, @function
_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy:
	pushq	%r15
	pushq	%r14
	movl	%esi, %r14d
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	movq	%rdi, %rbp
	pushq	%rbx
	subq	$8, %rsp
	call	_ZN12_GLOBAL__N_14termILi0EEEjRN3lhw5score6SourceE_\copy
	leaq	.L81_\copy(%rip), %r15
	movl	%eax, %r12d
.L77_\copy:
	movl	56(%rbp), %ebx
	cmpl	$62, %ebx
	ja	.L78_\copy
.L112_\copy:
	cmpl	$36, %ebx
	jbe	.L76_\copy
	leal	-37(%rbx), %eax
	cmpl	$25, %eax
	ja	.L76_\copy
	movslq	(%r15,%rax,4), %rax
	addq	%r15, %rax
	notrack jmp	*%rax
	.section	.rodata
	.align 4
	.align 4
.L81_\copy:
	.long	.L82_\copy-.L81_\copy
	.long	.L84_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L82_\copy-.L81_\copy
	.long	.L102_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L102_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L82_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L106_\copy-.L81_\copy
	.long	.L76_\copy-.L81_\copy
	.long	.L106_\copy-.L81_\copy
	.text
	.p2align 4,,10
	.p2align 3
.L85_\copy:
	cmpl	$190, %ebx
	je	.L106_\copy
.L76_\copy:
	addq	$8, %rsp
	movl	%r12d, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
	.p2align 4,,10
	.p2align 3
.L84_\copy:
	movl	$2, %r13d
.L83_\copy:
	cmpl	%r14d, %r13d
	jle	.L76_\copy
	movq	%rbp, %rdi
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	movl	%r13d, %esi
	movq	%rbp, %rdi
	call	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	movq	16(%rbp), %rsi
	movl	%eax, %ecx
	movl	%r12d, %eax
	leaq	(%rax,%rax,2), %rax
	leaq	(%rsi,%rax,8), %rdi
	movl	%ecx, %eax
	leaq	(%rax,%rax,2), %rax
	movl	(%rdi), %r8d
	leaq	(%rsi,%rax,8), %rdx
	movl	(%rdx), %eax
	testl	%r8d, %r8d
	jne	.L86_\copy
	testl	%eax, %eax
	jne	.L87_\copy
	movq	16(%rdi), %rcx
	movq	16(%rdx), %rax
	cmpl	$60, %ebx
	ja	.L88_\copy
	cmpl	$37, %ebx
	jbe	.L89_\copy
	subl	$38, %ebx
	cmpl	$22, %ebx
	ja	.L89_\copy
	leaq	.L91_\copy(%rip), %rdi
	movslq	(%rdi,%rbx,4), %rdx
	addq	%rdi, %rdx
	notrack jmp	*%rdx
	.section	.rodata
	.align 4
	.align 4
.L91_\copy:
	.long	.L95_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L94_\copy-.L91_\copy
	.long	.L93_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L92_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L89_\copy-.L91_\copy
	.long	.L90_\copy-.L91_\copy
	.text
	.p2align 4,,10
	.p2align 3
.L86_\copy:
	testl	%eax, %eax
	jne	.L87_\copy
	cmpl	$43, %ebx
	je	.L110_\copy
	cmpl	$42, %ebx
	je	.L111_\copy
.L87_\copy:
	movl	24(%rbp), %edx
	addl	$16, %ebx
	movl	$1, %edi
	leal	1(%rdx), %eax
	cmpl	$65536, %eax
	cmovnb	%edi, %eax
	movl	%eax, 24(%rbp)
	movl	%edx, %eax
	leaq	(%rax,%rax,2), %rax
	leaq	(%rsi,%rax,8), %rax
	movl	%ebx, (%rax)
	movl	56(%rbp), %ebx
	movl	%r12d, 4(%rax)
	movl	%edx, %r12d
	movl	%ecx, 8(%rax)
	movq	$0, 16(%rax)
	cmpl	$62, %ebx
	jbe	.L112_\copy
.L78_\copy:
	cmpl	$189, %ebx
	je	.L103_\copy
	ja	.L85_\copy
	movl	$1, %r13d
	cmpl	$124, %ebx
	je	.L83_\copy
	cmpl	$188, %ebx
	jne	.L76_\copy
.L106_\copy:
	movl	$4, %r13d
	jmp	.L83_\copy
	.p2align 4,,10
	.p2align 3
.L103_\copy:
	movl	$3, %r13d
	jmp	.L83_\copy
	.p2align 4,,10
	.p2align 3
.L111_\copy:
	cmpq	$1, 16(%rdx)
	jne	.L87_\copy
	jmp	.L77_\copy
	.p2align 4,,10
	.p2align 3
.L82_\copy:
	movl	$6, %r13d
	jmp	.L83_\copy
	.p2align 4,,10
	.p2align 3
.L102_\copy:
	movl	$5, %r13d
	jmp	.L83_\copy
	.p2align 4,,10
	.p2align 3
.L110_\copy:
	cmpq	$0, 16(%rdx)
	jne	.L87_\copy
	jmp	.L77_\copy
	.p2align 4,,10
	.p2align 3
.L88_\copy:
	movq	%rcx, %rdx
	orq	%rax, %rdx
	cmpl	$124, %ebx
	je	.L97_\copy
	.p2align 4
	.p2align 3
.L89_\copy:
	xorq	%rax, %rcx
	movq	%rcx, %rdx
	.p2align 4
	.p2align 3
.L97_\copy:
	movl	24(%rbp), %r12d
	movl	$1, %ecx
	leal	1(%r12), %eax
	cmpl	$65536, %eax
	cmovnb	%ecx, %eax
	movl	%eax, 24(%rbp)
	movl	%r12d, %eax
	leaq	(%rax,%rax,2), %rax
	leaq	(%rsi,%rax,8), %rax
	movq	$0, (%rax)
	movl	$0, 8(%rax)
	movq	%rdx, 16(%rax)
	jmp	.L77_\copy
.L90_\copy:
	xorl	%edx, %edx
	cmpq	%rax, %rcx
	setb	%dl
	jmp	.L97_\copy
.L92_\copy:
	subq	%rax, %rcx
	movq	%rcx, %rdx
	jmp	.L97_\copy
.L93_\copy:
	leaq	(%rcx,%rax), %rdx
	jmp	.L97_\copy
.L94_\copy:
	imulq	%rax, %rcx
	movq	%rcx, %rdx
	jmp	.L97_\copy
.L95_\copy:
	andq	%rax, %rcx
	movq	%rcx, %rdx
	jmp	.L97_\copy
	.size	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy, .-_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	.p2align 4
	.type	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy, @function
_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy:
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	movl	56(%rdi), %eax
	testl	%eax, %eax
	je	.L127_\copy
	movq	%rdi, %rbx
	xorl	%r12d, %r12d
	xorl	%ebp, %ebp
.L126_\copy:
	cmpl	$123, %eax
	je	.L115_\copy
	ja	.L116_\copy
	leal	-41(%rax), %edx
	cmpl	$18, %edx
	ja	.L125_\copy
	movabsq	$576480543512723456, %rdx
	btq	%rax, %rdx
	jnc	.L125_\copy
.L123_\copy:
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
.L154_\copy:
	movl	56(%rbx), %eax
.L120_\copy:
	testl	%eax, %eax
	jne	.L126_\copy
.L113_\copy:
	popq	%rbx
	movq	%rbp, %rax
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	ret
	.p2align 4,,10
	.p2align 3
.L116_\copy:
	cmpl	$125, %eax
	je	.L119_\copy
.L125_\copy:
	movq	%rbp, %r13
	xorl	%esi, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	salq	$5, %r13
	subq	%rbp, %r13
	cmpl	$61, 56(%rbx)
	movl	%eax, %r14d
	je	.L121_\copy
	movl	$1, %edx
	movl	%eax, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	movl	%eax, %ebp
	addq	%r13, %rbp
.L122_\copy:
	movl	56(%rbx), %eax
	cmpl	$41, %eax
	setne	%dl
	testl	%eax, %eax
	setne	%cl
	andl	%ecx, %edx
	cmpl	$125, %eax
	setne	%cl
	testb	%cl, %dl
	je	.L128_\copy
	movl	%eax, %edx
	andl	$-65, %edx
	cmpl	$59, %edx
	jne	.L123_\copy
.L128_\copy:
	testl	%eax, %eax
	je	.L113_\copy
	cmpl	$123, %eax
	je	.L115_\copy
	ja	.L119_\copy
	subl	$41, %eax
	cmpl	$18, %eax
	jbe	.L123_\copy
	jmp	.L125_\copy
	.p2align 4,,10
	.p2align 3
.L119_\copy:
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	subl	$1, %r12d
	jne	.L154_\copy
	popq	%rbx
	movq	%rbp, %rax
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	ret
	.p2align 4,,10
	.p2align 3
.L115_\copy:
	movq	%rbx, %rdi
	addl	$1, %r12d
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	movl	56(%rbx), %eax
	jmp	.L120_\copy
	.p2align 4,,10
	.p2align 3
.L121_\copy:
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	xorl	%esi, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	movl	$1, %edx
	movl	%r14d, %esi
	movq	%rbx, %rdi
	movl	%eax, %r9d
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	movl	%eax, %ebp
	addq	%r13, %rbp
	testl	%r9d, %r9d
	je	.L152_\copy
	movq	%rbp, %r8
	movl	$1, %edx
	movl	%r9d, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	salq	$5, %r8
	subq	%rbp, %r8
	movl	%eax, %ebp
	addq	%r8, %rbp
	vzeroupper
	jmp	.L122_\copy
	.p2align 4,,10
	.p2align 3
.L152_\copy:
	vzeroupper
	jmp	.L122_\copy
	.p2align 4,,10
	.p2align 3
.L127_\copy:
	xorl	%ebp, %ebp
	jmp	.L113_\copy
	.size	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy, .-_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy
	.p2align 4
	.globl	lhw_score_copy_v3_\copy
	.type	lhw_score_copy_v3_\copy, @function
lhw_score_copy_v3_\copy:
	endbr64
	jmp	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy
	.size	lhw_score_copy_v3_\copy, .-lhw_score_copy_v3_\copy
	.endr
	.text
	.p2align 4
	.type	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj, @function
_ZN12_GLOBAL__N_17releaseERNS_7MachineEj:
	testl	%esi, %esi
	je	.L12
	pushq	%r12
	movl	%esi, %eax
	pushq	%rbp
	salq	$5, %rax
	pushq	%rbx
	movq	(%rdi), %r12
	movq	%rdi, %rbx
	addq	%r12, %rax
	subl	$1, (%rax)
	jne	.L10
.L17:
	movl	8(%rbx), %edi
	movl	4(%rax), %ecx
	movl	16(%rax), %ebp
	movl	20(%rax), %edx
	movl	%edi, 16(%rax)
	movl	%esi, 8(%rbx)
	cmpl	$1, %ecx
	jbe	.L10
	testl	%edx, %edx
	jne	.L16
.L4:
	testl	%ebp, %ebp
	je	.L10
	movl	%ebp, %esi
	movl	%esi, %eax
	salq	$5, %rax
	addq	%r12, %rax
	subl	$1, (%rax)
	je	.L17
.L10:
	popq	%rbx
	popq	%rbp
	popq	%r12
	ret
	.p2align 4,,10
	.p2align 3
.L16:
	movl	%edx, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L4
	.p2align 4,,10
	.p2align 3
.L12:
	ret
	.size	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj, .-_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	.p2align 4
	.type	_ZN12_GLOBAL__N_14findERNS_7MachineEj, @function
_ZN12_GLOBAL__N_14findERNS_7MachineEj:
	pushq	%r14
	movl	%esi, %r8d
	movq	%rdi, %r11
	pushq	%r13
	salq	$5, %r8
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	movq	(%rdi), %r10
	movq	16(%rdi), %rbx
	addq	%r10, %r8
	movq	8(%r8), %r9
	movq	%r9, %rdx
	shrq	$7, %rdx
	andl	$8191, %edx
	jmp	.L32
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L20:
	addl	$1, %edx
	andl	$8191, %edx
.L32:
	movl	%edx, %eax
	leaq	(%rbx,%rax,8), %rdi
	movl	(%rdi), %eax
	testl	%eax, %eax
	je	.L18
	salq	$5, %rax
	addq	%r10, %rax
	cmpq	8(%rax), %r9
	jne	.L20
	movl	20(%r8), %r12d
	cmpl	%r12d, 20(%rax)
	jne	.L20
	testl	%r12d, %r12d
	je	.L18
	movl	16(%rax), %r14d
	movq	24(%r11), %rsi
	xorl	%eax, %eax
	movl	16(%r8), %r13d
	jmp	.L21
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L22:
	addl	$1, %eax
	cmpl	%eax, %r12d
	je	.L18
.L21:
	leal	0(%r13,%rax), %ebp
	leal	(%r14,%rax), %ecx
	movzbl	(%rsi,%rbp), %ebp
	cmpb	%bpl, (%rsi,%rcx)
	je	.L22
	cmpl	%eax, %r12d
	jne	.L20
.L18:
	popq	%rbx
	movq	%rdi, %rax
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	ret
	.size	_ZN12_GLOBAL__N_14findERNS_7MachineEj, .-_ZN12_GLOBAL__N_14findERNS_7MachineEj
	.p2align 4
	.type	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0, @function
_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0:
	pushq	%r15
	movl	%esi, %eax
	movq	%rdx, %rsi
	movq	%r8, %r15
	pushq	%r14
	leaq	(%rax,%rax,2), %rdx
	movq	%r9, %r14
	pushq	%r13
	leaq	(%rax,%rdx,4), %r13
	pushq	%r12
	salq	$4, %r13
	movq	%rax, %r12
	xorl	%eax, %eax
	pushq	%rbp
	xorl	%ebp, %ebp
	pushq	%rbx
	subq	$40, %rsp
	movq	(%rdi), %r10
	leaq	(%r10,%r13), %rbx
	movl	(%rbx), %r9d
	.p2align 5
	.p2align 4
	.p2align 3
.L34:
	cmpq	%rsi, 16(%rbx,%rax,8)
	setb	%r8b
	xorl	%edx, %edx
	cmpl	%r9d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%r8d, %edx
	addl	%edx, %ebp
	cmpq	$14, %rax
	jne	.L34
	movl	4(%rbx), %r8d
	testl	%r8d, %r8d
	jne	.L35
	movl	%ebp, %eax
	cmpl	%r9d, %ebp
	jnb	.L36
	cmpq	16(%rbx,%rax,8), %rsi
	je	.L77
.L36:
	movl	136(%rbx,%rax,4), %eax
	movq	%rsi, %rdx
	leaq	20(%rsp), %r9
	leaq	24(%rsp), %r8
	movq	%r10, 8(%rsp)
	movl	%eax, %esi
	movl	$0, 20(%rsp)
	movq	$0, 24(%rsp)
	movq	%rdi, (%rsp)
	call	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	testb	%al, %al
	je	.L38
	movq	24(%rsp), %rsi
	movl	20(%rsp), %ecx
	movl	(%rbx), %r9d
	movq	8(%rsp), %r10
	movq	(%rsp), %rdi
.L35:
	cmpl	$13, %r9d
	jbe	.L78
	movl	8(%rdi), %r11d
	movl	4(%rbx), %r8d
	leal	1(%r11), %eax
	movl	%eax, 8(%rdi)
	movl	%r11d, %eax
	leaq	(%rax,%rax,2), %rdx
	leaq	(%rax,%rdx,4), %rax
	salq	$4, %rax
	leaq	(%r10,%rax), %rbp
	movl	%r8d, 4(%rbp)
	testl	%r8d, %r8d
	je	.L49
	movl	$7, 0(%rbp)
	xorl	%eax, %eax
	.p2align 6
	.p2align 4
	.p2align 3
.L50:
	movq	72(%rbx,%rax,2), %rdx
	movq	%rdx, 16(%rbp,%rax,2)
	movl	164(%rbx,%rax), %edx
	movl	%edx, 136(%rbp,%rax)
	addq	$4, %rax
	cmpq	$28, %rax
	jne	.L50
	movl	8(%rbx), %eax
	cmpq	16(%rbp), %rsi
	movl	$7, (%rbx)
	movq	%rsi, %rdx
	cmovnb	%r11d, %r12d
	leaq	20(%rsp), %r9
	leaq	24(%rsp), %r8
	movl	%r11d, (%rsp)
	movl	%eax, 8(%rbp)
	movl	%r11d, 8(%rbx)
	movl	%r12d, %esi
	call	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	movq	16(%rbp), %rax
	movl	(%rsp), %r11d
	movq	%rax, (%r15)
.L52:
	movl	%r11d, (%r14)
	addq	$40, %rsp
	movl	$1, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
	.p2align 4,,10
	.p2align 3
.L49:
	movq	72(%rbx), %rdi
	movl	$6, 0(%rbp)
	leaq	16(%r10,%rax), %rdx
	xorl	%eax, %eax
	leaq	80(%r10,%r13), %r9
.L53:
	vmovdqu	(%r9,%rax), %xmm0
	vmovdqu	%xmm0, (%rdx,%rax)
	addq	$16, %rax
	cmpq	$48, %rax
	jne	.L53
	xorl	%eax, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L54:
	movl	168(%rbx,%rax), %edx
	movl	%edx, 136(%rbp,%rax)
	addq	$4, %rax
	cmpq	$28, %rax
	jne	.L54
	movl	$7, (%rbx)
	cmpq	%rdi, %rsi
	jnb	.L79
	movl	$8, %r9d
	movl	$7, %r10d
.L55:
	xorl	%eax, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L56:
	cmpq	%rsi, 16(%rbx,%rax,8)
	setb	%bpl
	xorl	%edx, %edx
	cmpl	%r10d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%ebp, %edx
	addl	%edx, %r8d
	cmpq	$14, %rax
	jne	.L56
	cmpl	%r10d, %r8d
	jnb	.L61
	movl	%r10d, %edx
	subl	$1, %r10d
	movl	%r10d, %r12d
	leaq	0(,%rdx,8), %rbp
	subq	%rdx, %r10
	subl	%r8d, %r12d
	leaq	0(%rbp,%rbx), %rax
	leaq	-8(%rbx,%rbp), %rbp
	salq	$3, %r12
	subq	%r12, %rbp
	.p2align 5
	.p2align 4
	.p2align 3
.L60:
	movq	16(%rax,%r10,8), %rdx
	subq	$8, %rax
	movq	%rdx, 24(%rax)
	cmpq	%rbp, %rax
	jne	.L60
.L61:
	leal	1(%r8), %r12d
	cmpl	%r9d, %r12d
	jnb	.L59
	movl	%r9d, %edx
	leaq	0(,%rdx,4), %r10
	leaq	-4(%rbx,%r10), %rbp
	leaq	(%r10,%rbx), %rax
	leal	-2(%r9), %r10d
	subl	%r8d, %r10d
	salq	$2, %r10
	subq	%r10, %rbp
	leal	-1(%r9), %r10d
	subq	%rdx, %r10
	.p2align 5
	.p2align 4
	.p2align 3
.L62:
	movl	136(%rax,%r10,4), %edx
	subq	$4, %rax
	movl	%edx, 140(%rax)
	cmpq	%rbp, %rax
	jne	.L62
.L59:
	movq	%rsi, 16(%rbx,%r8,8)
	movl	%ecx, 136(%rbx,%r12,4)
	movl	%r9d, (%rbx)
	movq	%rdi, (%r15)
	jmp	.L52
	.p2align 4,,10
	.p2align 3
.L78:
	cmpl	%r9d, %ebp
	jnb	.L40
	leal	-1(%r9), %edx
	movl	%r9d, %r10d
	movl	%edx, %r11d
	leaq	0(,%r10,8), %rdi
	subq	%r10, %rdx
	subl	%ebp, %r11d
	leaq	-8(%rbx,%rdi), %r8
	leaq	(%rdi,%rbx), %rax
	leaq	0(,%r11,8), %rdi
	subq	%rdi, %r8
	.p2align 5
	.p2align 4
	.p2align 3
.L41:
	movq	16(%rax,%rdx,8), %rdi
	subq	$8, %rax
	movq	%rdi, 24(%rax)
	cmpq	%r8, %rax
	jne	.L41
	movl	4(%rbx), %edi
	testl	%edi, %edi
	jne	.L80
.L42:
	leal	1(%r9), %r10d
	leal	1(%rbp), %r11d
	cmpl	%r10d, %r11d
	jnb	.L47
	movl	%r9d, %r12d
	subl	$1, %r9d
	movl	%r10d, %edi
	leaq	0(,%r12,4), %rdx
	subl	%ebp, %r9d
	subq	%r12, %rdi
	leaq	-4(%rbx,%rdx), %r8
	leaq	(%rdx,%rbx), %rax
	leaq	0(,%r9,4), %rdx
	subq	%rdx, %r8
	.p2align 5
	.p2align 4
	.p2align 3
.L46:
	movl	136(%rax), %edx
	movl	%edx, 136(%rax,%rdi,4)
	subq	$4, %rax
	cmpq	%r8, %rax
	jne	.L46
.L47:
	movl	%ecx, 136(%rbx,%r11,4)
	movl	%ebp, %eax
.L44:
	movq	%rsi, 16(%rbx,%rax,8)
	movl	%r10d, (%rbx)
.L38:
	addq	$40, %rsp
	xorl	%eax, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L79:
	movl	0(%rbp), %r10d
	movq	%rbp, %rbx
	leal	1(%r10), %r9d
	jmp	.L55
.L80:
	salq	$2, %r10
	salq	$2, %r11
	leaq	-4(%rbx,%r10), %r8
	leaq	(%rbx,%r10), %rax
	subq	%r11, %r8
	.p2align 5
	.p2align 4
	.p2align 3
.L43:
	movl	136(%rax,%rdx,4), %edi
	subq	$4, %rax
	movl	%edi, 140(%rax)
	cmpq	%r8, %rax
	jne	.L43
.L63:
	movl	%ebp, %eax
	leal	1(%r9), %r10d
	movl	%ecx, 136(%rbx,%rax,4)
	jmp	.L44
.L77:
	leal	1(%rbp), %eax
	movq	%rax, %rbp
	jmp	.L36
.L40:
	movl	4(%rbx), %eax
	testl	%eax, %eax
	jne	.L63
	jmp	.L42
	.size	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0, .-_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	.p2align 4
	.globl	lhw_score_compile_v3
	.type	lhw_score_compile_v3, @function
lhw_score_compile_v3:
	endbr64
	pushq	%rbp
	vpxor	%xmm0, %xmm0, %xmm0
	leaq	196608(%rdx), %rax
	movq	%rsp, %rbp
	pushq	%r15
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbx
	subq	$104, %rsp
	vmovdqu	%ymm0, 24(%rsp)
	vmovdqu	%ymm0, 56(%rsp)
	movl	$1, 40(%rsp)
	movl	$59, 72(%rsp)
	movq	%rdi, 16(%rsp)
	movq	%rsi, 32(%rsp)
	movq	%rdx, 48(%rsp)
	movq	%rcx, 56(%rsp)
	.p2align 5
	.p2align 4
	.p2align 3
.L82:
	movq	$0, (%rdx)
	addq	$48, %rdx
	movq	$0, -24(%rdx)
	cmpq	%rdx, %rax
	jne	.L82
	leaq	16(%rsp), %rcx
	xorl	%r14d, %r14d
	xorl	%ebx, %ebx
	movq	lhw_score_copy_v3_13@GOTPCREL(%rip), %rax
	movabsq	$-7046029254386353131, %r13
	movq	%rcx, 8(%rsp)
	movabsq	$-4658895280553007687, %r12
	movabsq	$-7723592293110705685, %r15
	vzeroupper
	jmp	.L84
	.p2align 4,,10
	.p2align 3
.L88:
	movl	%r14d, %eax
	addq	%r13, %rax
	movq	%rax, %rdx
	shrq	$30, %rdx
	xorq	%rax, %rdx
	imulq	%r12, %rdx
	movq	%rdx, %rax
	shrq	$27, %rax
	xorq	%rdx, %rax
	imulq	%r15, %rax
	movq	%rax, %rdx
	shrq	$31, %rdx
	xorq	%rax, %rdx
	leaq	_ZZ20lhw_score_compile_v3E6copies(%rip), %rax
	shrq	$8, %rdx
	andl	$31, %edx
	movq	(%rax,%rdx,8), %rax
.L84:
	movq	8(%rsp), %rdi
	addl	$1, %r14d
	call	*%rax
	xorq	%rbx, %rax
	addq	%r13, %rax
	movq	%rax, %rdx
	shrq	$30, %rdx
	xorq	%rax, %rdx
	imulq	%r12, %rdx
	movq	%rdx, %rax
	shrq	$27, %rax
	xorq	%rdx, %rax
	imulq	%r15, %rax
	movq	%rax, %rbx
	shrq	$31, %rbx
	xorq	%rax, %rbx
	movl	72(%rsp), %eax
	testl	%eax, %eax
	jne	.L88
	movl	40(%rsp), %eax
	salq	$40, %rax
	xorq	64(%rsp), %rax
	addq	$104, %rsp
	xorq	%rbx, %rax
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
	.size	lhw_score_compile_v3, .-lhw_score_compile_v3
	.p2align 4
	.globl	lhw_score_pack_v3
	.type	lhw_score_pack_v3, @function
lhw_score_pack_v3:
	endbr64
	pushq	%rbp
	movq	%rdi, %r11
	movq	%rsi, %r8
	vpxor	%xmm0, %xmm0, %xmm0
	movq	%rsp, %rbp
	pushq	%r15
	movq	%rdx, %r15
	movq	%rcx, %rdx
	pushq	%r14
	movq	%r15, %rax
	leaq	65536(%r15), %rcx
	pushq	%r13
	pushq	%r12
	pushq	%rbx
	.p2align 5
	.p2align 4
	.p2align 3
.L90:
	vmovdqu	%ymm0, (%rax)
	addq	$64, %rax
	vmovdqu	%ymm0, -32(%rax)
	cmpq	%rcx, %rax
	jne	.L90
	movq	%r8, -24(%rsp)
	movq	%r8, %rsi
	xorl	%eax, %eax
	xorl	%r14d, %r14d
	movq	$0, -8(%rsp)
	movl	$1, %ecx
	movq	%rdx, -32(%rsp)
	jmp	.L110
	.p2align 4,,10
	.p2align 3
.L91:
	movq	%rax, %rdx
	addq	$1, %rax
	shrq	$6, %rdx
	leaq	1(%rcx,%rdx), %rcx
	cmpq	$262111, %rcx
	ja	.L138
.L110:
	leaq	(%r11,%rcx), %r9
	movq	%rcx, %rbx
	movabsq	$-3523014627271114752, %rdi
	movq	(%r9), %rdx
	imulq	%rdx, %rdi
	shrq	$50, %rdi
	leaq	(%r15,%rdi,4), %rdi
	movl	(%rdi), %r8d
	movl	%ecx, (%rdi)
	subq	%r8, %rbx
	movq	%r8, %r10
	cmpq	$65535, %rbx
	ja	.L91
	addq	%r11, %r8
	cmpl	%edx, (%r8)
	jne	.L91
	leaq	4(%rcx), %r12
	cmpq	$262111, %r12
	ja	.L139
	movl	$262107, %edi
	movl	$4, %edx
	subq	%rcx, %rdi
	andq	$-8, %rdi
	addq	$12, %rdi
	jmp	.L96
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L95:
	leaq	8(%rdx), %rax
	cmpq	%rdi, %rax
	je	.L140
	movq	%rax, %rdx
.L96:
	movq	(%r9,%rdx), %rax
	movq	(%r8,%rdx), %r12
	cmpq	%r12, %rax
	je	.L95
	xorq	%r12, %rax
	movl	$15, %r13d
	tzcntq	%rax, %rax
	shrq	$3, %rax
	addq	%rdx, %rax
	leaq	-4(%rax), %rdx
	movq	%rax, %rdi
	leaq	(%rax,%rcx), %r12
	cmpq	%r13, %rdx
	cmovbe	%rdx, %r13
	salq	$20, %rdi
	movq	%rdi, -16(%rsp)
.L93:
	movq	%rcx, %r9
	movl	$15, %r8d
	leaq	1(%rsi), %rdi
	subq	%r14, %r9
	cmpq	%r8, %r9
	cmovbe	%r9, %r8
	sall	$4, %r8d
	orl	%r13d, %r8d
	movb	%r8b, (%rsi)
	cmpq	$14, %r9
	ja	.L141
	testq	%r9, %r9
	je	.L103
	leaq	-1(%r9), %r13
.L101:
	shrq	$4, %r13
	addq	%r11, %r14
	xorl	%esi, %esi
	xorl	%r8d, %r8d
	addq	$1, %r13
	.p2align 5
	.p2align 4
	.p2align 3
.L104:
	vmovdqu	(%r14,%rsi), %xmm0
	addq	$1, %r8
	vmovdqu	%xmm0, (%rdi,%rsi)
	addq	$16, %rsi
	cmpq	%r13, %r8
	jb	.L104
.L103:
	addq	%r9, %rdi
	subl	%r10d, %ecx
	movb	%cl, (%rdi)
	leaq	2(%rdi), %rsi
	movb	%bh, 1(%rdi)
	cmpq	$14, %rdx
	ja	.L142
.L107:
	movq	-8(%rsp), %rdx
	salq	$40, %r9
	movq	%r12, %rcx
	movq	%r12, %r14
	xorq	%rbx, %r9
	movq	-16(%rsp), %rbx
	movq	%rdx, %rax
	salq	$5, %rax
	xorq	%rbx, %r9
	subq	%rdx, %rax
	leal	-2(%r12), %edx
	addq	%r9, %rax
	movq	%rax, -8(%rsp)
	movabsq	$-3523014627271114752, %rax
	imulq	-2(%r11,%r12), %rax
	shrq	$50, %rax
	movl	%edx, (%r15,%rax,4)
	xorl	%eax, %eax
	cmpq	$262111, %rcx
	jbe	.L110
.L138:
	movl	$262144, %edi
	movl	$15, %eax
	movq	-24(%rsp), %r8
	movq	-32(%rsp), %rdx
	subq	%r14, %rdi
	leaq	1(%rsi), %rcx
	cmpq	%rax, %rdi
	cmovbe	%rdi, %rax
	sall	$4, %eax
	movb	%al, (%rsi)
	cmpq	$14, %rdi
	jbe	.L111
	movl	$262129, %eax
	subq	%r14, %rax
	cmpq	$254, %rax
	jbe	.L143
	.p2align 5
	.p2align 4
	.p2align 3
.L112:
	movq	%rcx, %rsi
	subq	$255, %rax
	addq	$1, %rcx
	movb	$-1, -1(%rcx)
	cmpq	$254, %rax
	ja	.L112
	movb	%al, (%rcx)
	leaq	2(%rsi), %rcx
.L113:
	xorl	%eax, %eax
	leaq	(%r11,%r14), %r9
	.p2align 5
	.p2align 4
	.p2align 3
.L115:
	movzbl	(%r9,%rax), %esi
	movb	%sil, (%rcx,%rax)
	addq	$1, %rax
	cmpq	%rdi, %rax
	jb	.L115
.L114:
	addq	%rdi, %rcx
	movq	-8(%rsp), %rax
	subq	%r8, %rcx
	movq	%rcx, (%rdx)
	xorq	%rcx, %rax
	vzeroupper
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
.L140:
	addq	$4, %rdx
	movl	$15, %r13d
	leaq	(%rdi,%rcx), %r12
	cmpq	%r13, %rdx
	cmovbe	%rdx, %r13
	salq	$20, %rdi
	movq	%rdi, -16(%rsp)
	jmp	.L93
.L111:
	testq	%rdi, %rdi
	jne	.L113
	jmp	.L114
.L142:
	subq	$19, %rax
	cmpq	$254, %rax
	jbe	.L108
	.p2align 5
	.p2align 4
	.p2align 3
.L109:
	subq	$255, %rax
	addq	$1, %rsi
	movb	$-1, -1(%rsi)
	cmpq	$254, %rax
	ja	.L109
.L108:
	movb	%al, (%rsi)
	addq	$1, %rsi
	jmp	.L107
.L141:
	leaq	-15(%r9), %r8
	cmpq	$254, %r8
	jbe	.L98
	.p2align 5
	.p2align 4
	.p2align 3
.L99:
	movq	%rdi, %rsi
	subq	$255, %r8
	addq	$1, %rdi
	movb	$-1, -1(%rdi)
	cmpq	$254, %r8
	ja	.L99
	leaq	-1(%r9), %r13
	movb	%r8b, (%rdi)
	addq	$2, %rsi
	cmpq	$-17, %r13
	jbe	.L144
	addq	%r11, %r14
	xorl	%edi, %edi
	.p2align 5
	.p2align 4
	.p2align 3
.L105:
	vmovdqu	(%r14), %xmm0
	addq	$16, %r14
	vmovdqu	%xmm0, (%rsi,%rdi)
	addq	$16, %rdi
	cmpq	%r9, %rdi
	jb	.L105
	movq	%rsi, %rdi
	jmp	.L103
.L143:
	movb	%al, 1(%rsi)
	leaq	2(%rsi), %rcx
	jmp	.L113
.L144:
	movq	%rsi, %rdi
	jmp	.L101
.L139:
	movq	$4194304, -16(%rsp)
	xorl	%r13d, %r13d
	xorl	%edx, %edx
	movl	$4, %eax
	jmp	.L93
.L98:
	movb	%r8b, 1(%rsi)
	leaq	2(%rsi), %rdi
	leaq	-1(%r9), %r13
	jmp	.L101
	.size	lhw_score_pack_v3, .-lhw_score_pack_v3
	.p2align 4
	.globl	lhw_score_unpack_v3
	.type	lhw_score_unpack_v3, @function
lhw_score_unpack_v3:
	endbr64
	pushq	%r12
	movq	%rdi, %r8
	leaq	(%rdi,%rsi), %r10
	movq	%rdx, %r11
	pushq	%rbp
	movq	%rdx, %rdi
	xorl	%r9d, %r9d
	pushq	%rbx
	.p2align 4
	.p2align 3
.L171:
	movzbl	(%r8), %eax
	leaq	1(%r8), %rdx
	movl	%eax, %ebx
	shrl	$4, %eax
	movl	%eax, %esi
	cmpl	$15, %eax
	je	.L190
	movq	%r10, %rax
	subq	%rdx, %rax
	cmpq	%rax, %rsi
	jnb	.L149
	vmovdqu	1(%r8), %xmm0
	vmovdqu	%xmm0, (%rdi)
.L150:
	addq	%rsi, %rdx
	leaq	(%rdi,%rsi), %rcx
	movzwl	(%rdx), %eax
	leaq	2(%rdx), %r8
	movq	%rcx, %rbp
	movl	%ebx, %edx
	notl	%ebx
	andl	$15, %edx
	subq	%rax, %rbp
	andl	$15, %ebx
	je	.L191
	leal	4(%rdx), %ebx
	movzbl	%bl, %edx
	cmpq	$15, %rax
	jbe	.L162
	vmovdqu	0(%rbp), %xmm0
	leaq	(%rcx,%rdx), %r12
	vmovdqu	%xmm0, (%rcx)
	cmpb	$16, %bl
	jbe	.L166
.L165:
	addq	$16, %rsi
	leaq	-17(%rdx), %rbx
	xorl	%ecx, %ecx
	movq	%rsi, %rbp
	shrq	$4, %rbx
	addq	%rdi, %rsi
	subq	%rax, %rbp
	addq	$1, %rbx
	xorl	%eax, %eax
	addq	%rdi, %rbp
	.p2align 5
	.p2align 4
	.p2align 3
.L168:
	vmovdqu	0(%rbp,%rax), %xmm0
	addq	$1, %rcx
	vmovdqu	%xmm0, (%rsi,%rax)
	addq	$16, %rax
	cmpq	%rbx, %rcx
	jb	.L168
.L166:
	movq	%r12, %rdi
	jmp	.L164
	.p2align 4,,10
	.p2align 3
.L191:
	movl	$15, %edx
	.p2align 5
	.p2align 4
	.p2align 3
.L159:
	movzbl	(%r8), %r12d
	addq	$1, %r8
	addq	%r12, %rdx
	cmpb	$-1, %r12b
	je	.L159
	addq	$4, %rdx
	cmpq	$15, %rax
	ja	.L163
	movq	%rcx, %rdi
	testq	%rdx, %rdx
	je	.L164
	.p2align 4
	.p2align 3
.L162:
	xorl	%eax, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L170:
	movzbl	0(%rbp,%rax), %esi
	movb	%sil, (%rcx,%rax)
	addq	$1, %rax
	cmpq	%rdx, %rax
	jne	.L170
	leaq	(%rcx,%rdx), %rdi
.L164:
	movq	%r9, %rax
	salq	$5, %rax
	subq	%r9, %rax
	leaq	(%rax,%rdx), %r9
	jmp	.L171
	.p2align 4,,10
	.p2align 3
.L190:
	movl	$15, %esi
	.p2align 4
	.p2align 4
	.p2align 3
.L147:
	movzbl	(%rdx), %ecx
	addq	$1, %rdx
	addq	%rcx, %rsi
	cmpb	$-1, %cl
	je	.L147
	movq	%r10, %rax
	subq	%rdx, %rax
	cmpq	%rax, %rsi
	jnb	.L149
	vmovdqu	(%rdx), %xmm0
	vmovdqu	%xmm0, (%rdi)
	cmpq	$16, %rsi
	jbe	.L150
	cmpq	$-16, %rsi
	ja	.L173
	leaq	-17(%rsi), %r8
	movl	$16, %eax
	xorl	%ecx, %ecx
	shrq	$4, %r8
	addq	$1, %r8
	.p2align 5
	.p2align 4
	.p2align 3
.L156:
	vmovdqu	(%rdx,%rax), %xmm0
	addq	$1, %rcx
	vmovdqu	%xmm0, (%rdi,%rax)
	addq	$16, %rax
	cmpq	%r8, %rcx
	jb	.L156
	jmp	.L150
	.p2align 4,,10
	.p2align 3
.L149:
	xorl	%eax, %eax
	testq	%rsi, %rsi
	je	.L153
	.p2align 4
	.p2align 4
	.p2align 3
.L152:
	movzbl	(%rdx,%rax), %ecx
	movb	%cl, (%rdi,%rax)
	addq	$1, %rax
	cmpq	%rsi, %rax
	jne	.L152
.L153:
	leaq	(%rdi,%rsi), %rax
	popq	%rbx
	popq	%rbp
	subq	%r11, %rax
	popq	%r12
	xorq	%r9, %rax
	ret
.L163:
	vmovdqu	0(%rbp), %xmm0
	leaq	(%rcx,%rdx), %r12
	vmovdqu	%xmm0, (%rcx)
	cmpq	$16, %rdx
	jbe	.L166
	cmpq	$-16, %rdx
	jbe	.L165
	movl	$16, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L167:
	vmovdqu	0(%rbp,%rax), %xmm0
	vmovdqu	%xmm0, (%rcx,%rax)
	addq	$16, %rax
	cmpq	%rdx, %rax
	jb	.L167
	movq	%r12, %rdi
	jmp	.L164
.L173:
	movl	$16, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L155:
	vmovdqu	(%rdx,%rax), %xmm0
	vmovdqu	%xmm0, (%rdi,%rax)
	addq	$16, %rax
	cmpq	%rsi, %rax
	jb	.L155
	jmp	.L150
	.size	lhw_score_unpack_v3, .-lhw_score_unpack_v3
	.section	.text.unlikely,"ax",@progbits
.LCOLDB5:
	.text
.LHOTB5:
	.p2align 4
	.globl	lhw_score_script_v3
	.type	lhw_score_script_v3, @function
lhw_score_script_v3:
	endbr64
	pushq	%rbp
	vpxor	%xmm0, %xmm0, %xmm0
	movq	%r8, %r10
	movq	%rcx, %rax
	movq	%rsp, %rbp
	pushq	%r15
	movq	%rsi, %r15
	movl	%edx, %esi
	pushq	%r14
	pushq	%r13
	pushq	%r12
	leaq	65536(%rcx), %r12
	pushq	%rbx
	movq	%rcx, %rbx
	subq	$488, %rsp
	vmovdqu	%ymm0, 76(%rsp)
	movq	%rdi, 56(%rsp)
	movq	%r9, 48(%rsp)
	movl	$1, 72(%rsp)
	movq	%r15, 64(%rsp)
	movq	%rcx, 80(%rsp)
	movq	%r8, 88(%rsp)
	vmovdqu	%ymm0, 172(%rsp)
	vmovdqu	%ymm0, 108(%rsp)
	vmovdqu	%ymm0, 140(%rsp)
	vmovdqu	%ymm0, 192(%rsp)
	vpxor	%xmm0, %xmm0, %xmm0
	.p2align 5
	.p2align 4
	.p2align 3
.L193:
	vmovdqu	%ymm0, (%rax)
	addq	$64, %rax
	vmovdqu	%ymm0, -32(%rax)
	cmpq	%r12, %rax
	jne	.L193
	leal	-2(%rsi), %ecx
	movl	$-1640531535, %eax
	leal	-1(%rsi), %r8d
	xorl	%edx, %edx
	divl	%ecx
	orl	$1, %edx
	cmpl	$1, %esi
	jbe	.L194
	movl	$1, %eax
	movl	$1, %edi
	xorl	%r11d, %r11d
	jmp	.L197
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L242:
	movl	%ecx, %eax
.L197:
	leal	(%rdx,%rax), %ecx
	movl	%ecx, %r9d
	subl	%r8d, %r9d
	cmpl	%esi, %ecx
	cmovnb	%r9d, %ecx
	cmpl	%r8d, %edi
	movl	%r11d, %r9d
	cmovb	%ecx, %r9d
	salq	$5, %rax
	addl	$1, %edi
	addq	%r15, %rax
	movl	%r9d, 16(%rax)
	movl	$0, (%rax)
	cmpl	%edi, %esi
	jne	.L242
.L194:
	xorl	%r9d, %r9d
	movq	%rbx, 40(%rsp)
	xorl	%r14d, %r14d
	leaq	224(%rsp), %r13
	movq	%r12, 32(%rsp)
	leaq	.L201(%rip), %r8
	movq	%r15, %r12
	movq	%r9, %rbx
	movq	%r10, %r15
	.p2align 6
	.p2align 4
	.p2align 3
.L198:
	movq	56(%rsp), %rax
	leaq	1(%r9), %r11
	addq	$1, %r14
	movl	(%rax,%r9,4), %edx
	movl	%edx, %r9d
	movzbl	%dl, %eax
	shrl	$8, %r9d
	cmpb	$18, %dl
	ja	.L243
	movslq	(%r8,%rax,4), %rax
	addq	%r8, %rax
	notrack jmp	*%rax
	.section	.rodata
	.align 4
	.align 4
.L201:
	.long	.L219-.L201
	.long	.L218-.L201
	.long	.L217-.L201
	.long	.L216-.L201
	.long	.L215-.L201
	.long	.L214-.L201
	.long	.L198-.L201
	.long	.L212-.L201
	.long	.L211-.L201
	.long	.L210-.L201
	.long	.L209-.L201
	.long	.L208-.L201
	.long	.L207-.L201
	.long	.L206-.L201
	.long	.L205-.L201
	.long	.L204-.L201
	.long	.L203-.L201
	.long	.L261-.L201
	.long	.L200-.L201
	.text
.L261:
	movq	%r12, %r15
	movq	40(%rsp), %rbx
	movl	%r9d, %r11d
	movq	32(%rsp), %r12
	movabsq	$-7046029254386353131, %rdi
	movabsq	$-4658895280553007687, %rsi
	movabsq	$-7723592293110705685, %rdx
	.p2align 4
	.p2align 3
.L202:
	movl	(%rbx), %eax
	testl	%eax, %eax
	je	.L240
	movl	4(%rbx), %ecx
	salq	$5, %rax
	salq	$5, %rcx
	movq	8(%r15,%rcx), %rcx
	xorq	8(%r15,%rax), %rcx
	movq	%rcx, %rax
	addq	%rdi, %rax
	movq	%rax, %rcx
	shrq	$30, %rcx
	xorq	%rax, %rcx
	imulq	%rsi, %rcx
	movq	%rcx, %rax
	shrq	$27, %rax
	xorq	%rcx, %rax
	imulq	%rdx, %rax
	movq	%rax, %rcx
	shrq	$31, %rcx
	xorq	%rcx, %rax
	addq	%rax, %r14
.L240:
	addq	$8, %rbx
	cmpq	%r12, %rbx
	jne	.L202
	movl	96(%rsp,%r11,4), %eax
	salq	$5, %rax
	xorq	8(%r15,%rax), %r14
	movq	%r14, %rax
.L192:
	vzeroupper
	addq	$488, %rsp
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
.L203:
	movl	-4(%r13), %esi
	movq	%r11, %r9
	subq	$4, %r13
	testl	%esi, %esi
	je	.L198
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L198
.L204:
	movl	-4(%r13), %eax
	xorl	%edx, %edx
	movq	%rax, %rsi
	salq	$5, %rax
	movq	8(%r12,%rax), %rax
	divq	%r9
	movl	72(%rsp), %eax
	movq	%rax, %rdi
	salq	$5, %rax
	addq	%r12, %rax
	movl	%edi, -4(%r13)
	leaq	64(%rsp), %rdi
	movl	16(%rax), %r9d
	movq	$1, (%rax)
	movq	$0, 16(%rax)
	movl	%r9d, 72(%rsp)
	movq	%rdx, 8(%rax)
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
.L222:
	movq	%r11, %r9
	jmp	.L198
.L205:
	movabsq	$-7046029254386353131, %rdx
	movl	-4(%r13), %eax
	movq	%rax, %rdi
	salq	$5, %rax
	addq	8(%r12,%rax), %rdx
	movq	%rdx, %rax
	shrq	$30, %rax
	xorq	%rdx, %rax
	movabsq	$-4658895280553007687, %rdx
	imulq	%rdx, %rax
	movq	%rax, %rdx
	shrq	$27, %rdx
	xorq	%rax, %rdx
	movabsq	$-7723592293110705685, %rax
	imulq	%rax, %rdx
	movl	72(%rsp), %eax
	movq	%rax, %r9
	salq	$5, %rax
	addq	%r12, %rax
	movl	%r9d, -4(%r13)
	movl	16(%rax), %esi
	movq	$1, (%rax)
	movq	$0, 16(%rax)
	movl	%esi, 72(%rsp)
	movq	%rdx, %rsi
	shrq	$31, %rsi
	xorq	%rdx, %rsi
	movq	%rsi, 8(%rax)
	leaq	64(%rsp), %rax
	movl	%edi, %esi
	movq	%rax, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L222
.L206:
	movl	-4(%r13), %eax
	movq	%rax, %rsi
	salq	$5, %rax
	movl	16(%r12,%rax), %eax
	testl	%eax, %eax
	je	.L239
	movl	%eax, %edx
	salq	$5, %rdx
	addl	$1, (%r12,%rdx)
.L239:
	movl	%eax, -4(%r13)
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L222
.L207:
	movl	-4(%r13), %eax
	leaq	64(%rsp), %rdi
	movq	%rax, %rsi
	salq	$5, %rax
	movl	20(%r12,%rax), %eax
	movq	%rax, %rdx
	salq	$5, %rax
	addl	$1, (%r12,%rax)
	movl	%edx, -4(%r13)
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L222
.L208:
	vmovq	-8(%r13), %xmm0
	movl	-8(%r13), %edx
	leaq	-4(%r13), %rdi
	vpshufd	$225, %xmm0, %xmm1
	testl	%edx, %edx
	je	.L246
	movl	-4(%r13), %eax
	testl	%eax, %eax
	je	.L246
	vmovd	%xmm0, %eax
	vpextrd	$1, %xmm0, %edx
	salq	$5, %rax
	salq	$5, %rdx
	movq	8(%r12,%rax), %rsi
	xorq	8(%r12,%rdx), %rsi
.L237:
	movl	72(%rsp), %eax
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%r12, %rax
	movl	%edx, -8(%r13)
	movq	%rdi, %r13
	movl	16(%rax), %r9d
	movq	%rsi, 8(%rax)
	vmovq	%xmm1, 16(%rax)
	movl	%r9d, 72(%rsp)
	movq	.LC2(%rip), %r9
	movq	%r9, (%rax)
	movq	%r11, %r9
	jmp	.L198
.L209:
	movl	-4(%r13), %eax
	leaq	64(%rsp), %rdi
	movq	%r11, 8(%rsp)
	movq	%rdi, (%rsp)
	movl	%eax, 20(%rsp)
	leaq	-8(%r13), %rax
	movl	-8(%r13), %r13d
	movq	%rax, 24(%rsp)
	movl	%r13d, %esi
	call	_ZN12_GLOBAL__N_14findERNS_7MachineEj
	movq	8(%rsp), %r11
	leaq	.L201(%rip), %r8
	movl	(%rax), %ecx
	movq	%rax, %r9
	testl	%ecx, %ecx
	jne	.L282
	movl	%r13d, (%rax)
.L236:
	movl	20(%rsp), %eax
	movq	24(%rsp), %r13
	movl	%eax, 4(%r9)
	movq	%r11, %r9
	jmp	.L198
.L210:
	movl	-4(%r13), %esi
	leaq	64(%rsp), %rdi
	movq	%r11, 8(%rsp)
	movq	%rdi, 24(%rsp)
	movl	%esi, 20(%rsp)
	call	_ZN12_GLOBAL__N_14findERNS_7MachineEj
	movq	24(%rsp), %rdi
	movq	8(%rsp), %r11
	leaq	.L201(%rip), %r8
	movl	(%rax), %esi
	testl	%esi, %esi
	movl	20(%rsp), %esi
	je	.L233
	movl	4(%rax), %eax
	movq	%rax, %rdx
	salq	$5, %rax
	addl	$1, (%r12,%rax)
.L234:
	movl	%edx, -4(%r13)
	movq	%r11, %r9
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L198
.L211:
	movq	48(%rsp), %rax
	movq	48(%rsp), %rdx
	cmpq	%rax, %rbx
	jb	.L225
	jmp	.L226
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L283:
	addq	$1, %rbx
	cmpq	%rbx, %rdx
	je	.L226
.L225:
	movzbl	(%r15,%rbx), %eax
	orl	$32, %eax
	subl	$97, %eax
	cmpb	$25, %al
	ja	.L283
	movq	48(%rsp), %rax
	cmpq	%rax, %rbx
	jnb	.L226
	movq	48(%rsp), %rdi
	movq	%rbx, %rdx
	movl	$5381, %eax
	jmp	.L227
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L229:
	movq	%rax, %rsi
	addq	$1, %rdx
	salq	$5, %rsi
	addq	%rsi, %rax
	xorq	%rcx, %rax
	cmpq	%rdx, %rdi
	je	.L232
.L227:
	movzbl	(%r15,%rdx), %ecx
	movl	%ecx, %esi
	orl	$32, %esi
	subl	$97, %esi
	cmpb	$25, %sil
	jbe	.L229
.L232:
	cmpq	%rdx, %rbx
	jnb	.L281
	movl	72(%rsp), %esi
	movq	%rsi, %rdi
	salq	$5, %rsi
	addq	%r12, %rsi
	movl	16(%rsi), %r9d
	movl	%ebx, 16(%rsi)
	movl	%r9d, 72(%rsp)
	movq	.LC1(%rip), %r9
	movq	%r9, (%rsi)
	movabsq	$-7046029254386353131, %r9
	imulq	%r9, %rax
	movq	%rax, 8(%rsi)
	movl	%edx, %eax
	subl	%ebx, %eax
	movl	%eax, 20(%rsi)
.L231:
	movl	%edi, 0(%r13)
	movq	%r11, %r9
	addq	$4, %r13
	movq	%rdx, %rbx
	jmp	.L198
.L212:
	movl	-4(%r13), %esi
	leaq	-4(%r13), %r10
	testl	%esi, %esi
	je	.L223
	movl	%esi, %edx
	leaq	64(%rsp), %rdi
	salq	$5, %rdx
	cmpq	$0, 8(%r12,%rdx)
	je	.L284
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	%r10, %r13
	movq	%r11, %r9
	jmp	.L198
.L214:
	movl	-4(%r13), %eax
	movl	-8(%r13), %edi
	xorl	%r9d, %r9d
	movq	%rax, %r10
	movq	%rdi, %rsi
	salq	$5, %rax
	salq	$5, %rdi
	movq	8(%r12,%rax), %rax
	cmpq	%rax, 8(%r12,%rdi)
	setb	%r9b
.L280:
	movl	72(%rsp), %eax
	movq	%rax, %rdi
	salq	$5, %rax
	addq	%r12, %rax
	movl	16(%rax), %edx
	movl	%edx, 72(%rsp)
	movq	%r9, 8(%rax)
	leaq	-4(%r13), %r9
	movq	$1, (%rax)
	movq	$0, 16(%rax)
	movl	%edi, -8(%r13)
	leaq	64(%rsp), %r13
	movq	%r13, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	%r13, %rdi
	movl	%r10d, %esi
	movq	%r9, %r13
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	%r11, %r9
	jmp	.L198
.L215:
	movl	-4(%r13), %eax
	movl	-8(%r13), %edi
	movq	%rax, %r10
	movq	%rdi, %rsi
	salq	$5, %rax
	salq	$5, %rdi
	movq	8(%r12,%rdi), %r9
	imulq	8(%r12,%rax), %r9
	jmp	.L280
.L216:
	movl	-4(%r13), %edi
	movl	-8(%r13), %eax
	movq	%rdi, %r10
	movq	%rax, %rsi
	salq	$5, %rdi
	salq	$5, %rax
	movq	8(%r12,%rdi), %r9
	addq	8(%r12,%rax), %r9
	jmp	.L280
.L217:
	leaq	8(%r9), %rax
	movl	-4(%r13), %edx
	movq	%r11, %r9
	subq	$4, %r13
	movl	64(%rsp,%rax,4), %esi
	movl	%edx, 64(%rsp,%rax,4)
	testl	%esi, %esi
	je	.L198
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L198
.L218:
	movl	96(%rsp,%r9,4), %eax
	testl	%eax, %eax
	je	.L221
	movl	%eax, %edx
	salq	$5, %rdx
	addl	$1, (%r12,%rdx)
.L221:
	movl	%eax, 0(%r13)
	movq	%r11, %r9
	addq	$4, %r13
	jmp	.L198
.L219:
	movl	72(%rsp), %eax
	movl	%r9d, %edi
	addq	$4, %r13
	movq	%r11, %r9
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%r12, %rax
	movl	%edx, -4(%r13)
	movl	16(%rax), %esi
	movq	$1, (%rax)
	movq	%rdi, 8(%rax)
	movl	%esi, 72(%rsp)
	movq	$0, 16(%rax)
	jmp	.L198
.L200:
	movl	72(%rsp), %eax
	movl	-4(%r13), %esi
	movq	%r11, %r9
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%r12, %rax
	movl	%edx, -4(%r13)
	movl	16(%rax), %edi
	movq	$1, (%rax)
	movq	$0, 16(%rax)
	movl	%edi, 72(%rsp)
	xorl	%edi, %edi
	testl	%esi, %esi
	sete	%dil
	movq	%rdi, 8(%rax)
	je	.L198
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L222
.L284:
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
.L223:
	movq	%r10, %r13
	jmp	.L198
.L233:
	movl	72(%rsp), %eax
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%r12, %rax
	movl	16(%rax), %r9d
	movq	$1, (%rax)
	movq	$0, 8(%rax)
	movl	%r9d, 72(%rsp)
	movq	$0, 16(%rax)
	jmp	.L234
.L246:
	xorl	%esi, %esi
	jmp	.L237
.L226:
	movq	%rbx, %rdx
.L281:
	xorl	%edi, %edi
	jmp	.L231
.L282:
	movq	(%rsp), %r10
	movl	4(%rax), %esi
	movq	%r10, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movl	%r13d, %esi
	movq	%r10, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L236
	.section	.text.unlikely
	.type	lhw_score_script_v3.cold, @function
lhw_score_script_v3.cold:
.L243:
	xorl	%eax, %eax
	jmp	.L192
	.text
	.size	lhw_score_script_v3, .-lhw_score_script_v3
	.section	.text.unlikely
	.size	lhw_score_script_v3.cold, .-lhw_score_script_v3.cold
.LCOLDE5:
	.text
.LHOTE5:
	.p2align 4
	.globl	lhw_score_database_v3
	.type	lhw_score_database_v3, @function
lhw_score_database_v3:
	endbr64
	pushq	%rbp
	movq	%rsp, %rbp
	pushq	%r15
	pushq	%r14
	movl	%esi, %r14d
	movq	%rcx, %rsi
	pushq	%r13
	pushq	%r12
	movq	%rdx, %r12
	pushq	%rbx
	subq	$88, %rsp
	movq	.LC6(%rip), %rdx
	movl	$0, 216(%r12)
	movq	%r12, 64(%rsp)
	movq	%rdx, 72(%rsp)
	movq	.LC7(%rip), %rdx
	movq	%rdx, 208(%r12)
	testl	%r14d, %r14d
	je	.L286
	leaq	52(%rsp), %rax
	xorl	%r15d, %r15d
	movq	%rdi, 16(%rsp)
	vmovq	.LC0(%rip), %xmm1
	movq	%rax, 40(%rsp)
	leaq	56(%rsp), %rax
	movl	%r15d, %r13d
	movl	$1, %ebx
	movq	%rax, 32(%rsp)
	leaq	64(%rsp), %rax
	movq	%rdi, %r15
	movq	%rax, 24(%rsp)
	movq	%rcx, 8(%rsp)
	jmp	.L288
.L336:
	movl	%edx, %eax
	vmovd	%ebx, %xmm2
	vpinsrd	$1, 52(%rsp), %xmm2, %xmm0
	movl	%edx, %ebx
	leaq	(%rax,%rax,2), %rsi
	addl	$1, %r13d
	addq	$32, %r15
	leaq	(%rax,%rsi,4), %rax
	movq	56(%rsp), %rsi
	salq	$4, %rax
	addq	%r12, %rax
	vmovq	%xmm0, 136(%rax)
	movq	%rsi, 16(%rax)
	vmovq	%xmm1, (%rax)
	leal	1(%rdx), %eax
	vmovd	%eax, %xmm0
	vpinsrd	$1, %edx, %xmm0, %xmm0
	vmovq	%xmm0, 72(%rsp)
	cmpl	%r13d, %r14d
	je	.L335
.L288:
	movq	(%r15), %rdx
	movq	40(%rsp), %r9
	movl	%ebx, %esi
	movl	%r13d, %ecx
	movq	32(%rsp), %r8
	movq	24(%rsp), %rdi
	movq	$0, 56(%rsp)
	movl	$0, 52(%rsp)
	call	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	movl	72(%rsp), %edx
	movl	76(%rsp), %esi
	testb	%al, %al
	jne	.L336
	addl	$1, %r13d
	movl	%esi, %ebx
	addq	$32, %r15
	cmpl	%r13d, %r14d
	jne	.L288
.L335:
	movl	%ebx, %edx
	movq	8(%rsp), %rsi
	movl	%r14d, %r9d
	movq	16(%rsp), %rdi
	leaq	(%rdx,%rdx,2), %rcx
	movl	72(%rsp), %r10d
	leaq	(%rdx,%rcx,4), %r11
	movq	%rsi, 24(%rsp)
	movabsq	$-7046029254386353131, %rcx
	salq	$4, %r11
	movq	%rcx, 40(%rsp)
	leaq	(%r9,%rcx), %r14
	movl	%ebx, %ecx
	addq	%r12, %r11
	movl	4(%r11), %eax
	movq	%r11, 32(%rsp)
	movl	%eax, %esi
.L295:
	movq	40(%rsp), %rbx
	movq	%rbx, %rax
	shrq	$30, %rax
	xorq	%rbx, %rax
	movabsq	$-4658895280553007687, %rbx
	imulq	%rbx, %rax
	movq	32(%rsp), %rbx
	movq	%rax, %rdx
	shrq	$27, %rdx
	xorq	%rax, %rdx
	movabsq	$-7723592293110705685, %rax
	imulq	%rax, %rdx
	movq	%rdx, %rax
	shrq	$31, %rax
	xorq	%rdx, %rax
	xorl	%edx, %edx
	divq	%r9
	salq	$5, %rdx
	movq	(%rdi,%rdx), %r13
	testl	%esi, %esi
	jne	.L290
	.p2align 4
	.p2align 3
.L289:
	movl	(%rbx), %r15d
	xorl	%r8d, %r8d
	xorl	%eax, %eax
	.p2align 6
	.p2align 4
	.p2align 3
.L291:
	cmpq	%r13, 16(%rbx,%rax,8)
	setb	%r11b
	xorl	%edx, %edx
	cmpl	%r15d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%r11d, %edx
	addl	%edx, %r8d
	cmpq	$14, %rax
	jne	.L291
	movl	%r8d, %eax
	cmpl	%r15d, %r8d
	jnb	.L292
	cmpq	%r13, 16(%rbx,%rax,8)
	jne	.L292
	leal	1(%r8), %eax
	.p2align 4
	.p2align 3
.L292:
	movl	136(%rbx,%rax,4), %eax
	leaq	(%rax,%rax,2), %rdx
	leaq	(%rax,%rdx,4), %rbx
	salq	$4, %rbx
	addq	%r12, %rbx
	movl	4(%rbx), %edx
	testl	%edx, %edx
	je	.L289
.L290:
	movl	(%rbx), %r15d
	xorl	%eax, %eax
	xorl	%r8d, %r8d
	.p2align 6
	.p2align 4
	.p2align 3
.L293:
	cmpq	%r13, 16(%rbx,%rax,8)
	setb	%r11b
	xorl	%edx, %edx
	cmpl	%r15d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%r11d, %edx
	addl	%edx, %r8d
	cmpq	$14, %rax
	jne	.L293
	cmpl	%r15d, %r8d
	jnb	.L294
	cmpq	%r13, 16(%rbx,%r8,8)
	jne	.L294
	movl	136(%rbx,%r8,4), %eax
	movq	%r10, %rdx
	salq	$5, %rdx
	salq	$5, %rax
	subq	%r10, %rdx
	andl	$15, %r10d
	addq	%rdi, %rax
	movzbl	16(%rax,%r10), %r10d
	movl	12(%rax), %eax
	addq	%rax, %r10
	addq	%rdx, %r10
.L294:
	addq	$1, 40(%rsp)
	movq	40(%rsp), %rax
	cmpq	%r14, %rax
	jne	.L295
	movq	32(%rsp), %r11
	movq	24(%rsp), %rsi
	movl	%ecx, %ebx
.L296:
	movq	%rsi, %rcx
	leaq	8192(%rsi), %r8
	vpxor	%xmm0, %xmm0, %xmm0
	movq	%rsi, %rax
	.p2align 5
	.p2align 4
	.p2align 3
.L297:
	vmovdqu	%ymm0, (%rax)
	addq	$64, %rax
	vmovdqu	%ymm0, -32(%rax)
	cmpq	%rax, %r8
	jne	.L297
	movl	4(%r11), %eax
	testl	%eax, %eax
	jne	.L334
.L299:
	movl	136(%r11), %eax
	leaq	(%rax,%rax,2), %rdx
	movq	%rax, %rbx
	leaq	(%rax,%rdx,4), %r11
	salq	$4, %r11
	addq	%r12, %r11
	movl	4(%r11), %eax
	testl	%eax, %eax
	je	.L299
.L334:
	testl	%ebx, %ebx
	je	.L301
.L337:
	movl	%ebx, %eax
	leaq	(%rax,%rax,2), %rdx
	leaq	(%rax,%rdx,4), %rbx
	salq	$4, %rbx
	addq	%r12, %rbx
	movl	(%rbx), %eax
	movq	%rbx, %rdx
	leaq	(%rbx,%rax,4), %r11
	testl	%eax, %eax
	je	.L305
	.p2align 6
	.p2align 4
	.p2align 3
.L303:
	movl	136(%rdx), %eax
	salq	$5, %rax
	addq	%rdi, %rax
	movl	12(%rax), %r9d
	testb	$3, %r9b
	je	.L302
	movl	8(%rax), %eax
	andl	$1023, %eax
	addq	%r9, (%rsi,%rax,8)
.L302:
	addq	$4, %rdx
	cmpq	%rdx, %r11
	jne	.L303
.L305:
	movl	8(%rbx), %ebx
	testl	%ebx, %ebx
	jne	.L337
.L301:
	movabsq	$-7046029254386353131, %r9
	movq	%r10, %rax
	movabsq	$-4658895280553007687, %rdi
	movabsq	$-7723592293110705685, %rsi
	.p2align 6
	.p2align 4
	.p2align 3
.L306:
	xorq	(%rcx), %rax
	addq	$8, %rcx
	addq	%r9, %rax
	movq	%rax, %rdx
	shrq	$30, %rdx
	xorq	%rdx, %rax
	imulq	%rdi, %rax
	movq	%rax, %rdx
	shrq	$27, %rdx
	xorq	%rax, %rdx
	imulq	%rsi, %rdx
	movq	%rdx, %rax
	shrq	$31, %rax
	xorq	%rdx, %rax
	cmpq	%r8, %rcx
	jne	.L306
	vzeroupper
	addq	$88, %rsp
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
.L286:
	leaq	208(%r12), %r11
	movl	$1, %ebx
	movl	$2, %r10d
	jmp	.L296
	.size	lhw_score_database_v3, .-lhw_score_database_v3
	.p2align 4
	.globl	lhw_score_aes_v3
	.type	lhw_score_aes_v3, @function
lhw_score_aes_v3:
	endbr64
	addq	$-128, %rsp
	movq	%rdi, %r9
	xorl	%eax, %eax
	leaq	-120(%rsp), %r10
	.p2align 5
	.p2align 4
	.p2align 3
.L339:
	vmovdqu	(%r9,%rax), %xmm0
	vmovdqa	%xmm0, (%r10,%rax)
	addq	$16, %rax
	cmpq	$240, %rax
	jne	.L339
	movabsq	$-2152535657050944081, %rax
	testq	%rcx, %rcx
	je	.L338
	leaq	-1(%rcx), %r9
	movl	$7, %eax
	leaq	8(%r8), %rcx
	movq	%rsi, %rdi
	andq	$-8, %r9
	vpxor	%xmm9, %xmm9, %xmm9
	leaq	-104(%rsp), %r10
	movq	%rdx, %rsi
	vmovdqa	-120(%rsp), %xmm8
	vmovdqa	104(%rsp), %xmm7
	addq	%rcx, %r9
	leaq	104(%rsp), %rdx
	vmovq	%rax, %xmm12
	.p2align 4
	.p2align 3
.L342:
	movq	%r8, %rax
	bswap	%rax
	vpinsrq	$1, %rax, %xmm12, %xmm6
	leaq	1(%r8), %rax
	bswap	%rax
	vpinsrq	$1, %rax, %xmm12, %xmm5
	leaq	2(%r8), %rax
	vpxor	%xmm8, %xmm6, %xmm6
	bswap	%rax
	vpinsrq	$1, %rax, %xmm12, %xmm4
	leaq	3(%r8), %rax
	vpxor	%xmm8, %xmm5, %xmm5
	bswap	%rax
	vpinsrq	$1, %rax, %xmm12, %xmm10
	leaq	4(%r8), %rax
	vpxor	%xmm8, %xmm4, %xmm4
	bswap	%rax
	vpinsrq	$1, %rax, %xmm12, %xmm3
	leaq	5(%r8), %rax
	vpxor	%xmm8, %xmm10, %xmm10
	bswap	%rax
	vpinsrq	$1, %rax, %xmm12, %xmm2
	leaq	6(%r8), %rax
	addq	$7, %r8
	bswap	%rax
	bswap	%r8
	vpxor	%xmm8, %xmm3, %xmm3
	vpxor	%xmm8, %xmm2, %xmm2
	vpinsrq	$1, %rax, %xmm12, %xmm0
	vpinsrq	$1, %r8, %xmm12, %xmm1
	movq	%r10, %rax
	vpxor	%xmm8, %xmm0, %xmm11
	vpxor	%xmm8, %xmm1, %xmm1
	.p2align 6
	.p2align 4
	.p2align 3
.L341:
	vmovdqa	(%rax), %xmm0
	addq	$16, %rax
	vaesenc	%xmm0, %xmm6, %xmm6
	vaesenc	%xmm0, %xmm5, %xmm5
	vaesenc	%xmm0, %xmm4, %xmm4
	vaesenc	%xmm0, %xmm10, %xmm10
	vaesenc	%xmm0, %xmm3, %xmm3
	vaesenc	%xmm0, %xmm2, %xmm2
	vaesenc	%xmm0, %xmm11, %xmm11
	vaesenc	%xmm0, %xmm1, %xmm1
	cmpq	%rax, %rdx
	jne	.L341
	vaesenclast	%xmm7, %xmm6, %xmm6
	vpxor	(%rdi), %xmm6, %xmm6
	vaesenclast	%xmm7, %xmm5, %xmm5
	movq	%rcx, %r8
	vaesenclast	%xmm7, %xmm4, %xmm4
	vaesenclast	%xmm7, %xmm10, %xmm10
	vaesenclast	%xmm7, %xmm3, %xmm3
	subq	$-128, %rdi
	vmovdqu	%xmm6, (%rsi)
	vpxor	-112(%rdi), %xmm5, %xmm5
	vaesenclast	%xmm7, %xmm2, %xmm2
	vaesenclast	%xmm7, %xmm11, %xmm0
	vaesenclast	%xmm7, %xmm1, %xmm1
	subq	$-128, %rsi
	vmovdqu	%xmm5, -112(%rsi)
	vpxor	-96(%rdi), %xmm4, %xmm4
	vpxor	%xmm6, %xmm5, %xmm5
	vmovdqu	%xmm4, -96(%rsi)
	vpxor	-80(%rdi), %xmm10, %xmm10
	vmovdqu	%xmm10, -80(%rsi)
	vpxor	-64(%rdi), %xmm3, %xmm3
	vpxor	%xmm4, %xmm10, %xmm10
	vmovdqu	%xmm3, -64(%rsi)
	vpxor	-48(%rdi), %xmm2, %xmm2
	vmovdqu	%xmm2, -48(%rsi)
	vpxor	-32(%rdi), %xmm0, %xmm0
	vpxor	%xmm3, %xmm2, %xmm2
	vpxor	%xmm9, %xmm2, %xmm2
	vmovdqu	%xmm0, -32(%rsi)
	vpxor	-16(%rdi), %xmm1, %xmm1
	vpxor	%xmm0, %xmm10, %xmm10
	vpxor	%xmm1, %xmm5, %xmm5
	vmovdqu	%xmm1, -16(%rsi)
	vpxor	%xmm10, %xmm5, %xmm5
	vpxor	%xmm2, %xmm5, %xmm9
	cmpq	%rcx, %r9
	je	.L348
	addq	$8, %rcx
	jmp	.L342
.L348:
	movabsq	$-7046029254386353131, %rax
	vmovq	%xmm9, %rdx
	addq	%rax, %rdx
	movq	%rdx, %rax
	shrq	$30, %rax
	xorq	%rdx, %rax
	movabsq	$-4658895280553007687, %rdx
	imulq	%rdx, %rax
	vpextrq	$1, %xmm9, %rdx
	movq	%rax, %rcx
	shrq	$27, %rcx
	xorq	%rax, %rcx
	movabsq	$-7723592293110705685, %rax
	imulq	%rax, %rcx
	movq	%rcx, %rax
	xorq	%rcx, %rdx
	shrq	$31, %rax
	xorq	%rdx, %rax
.L338:
	subq	$-128, %rsp
	ret
	.size	lhw_score_aes_v3, .-lhw_score_aes_v3
	.p2align 4
	.globl	lhw_score_aesPlain_v3
	.type	lhw_score_aesPlain_v3, @function
lhw_score_aesPlain_v3:
	endbr64
	pushq	%rbp
	movq	%rsi, %r10
	movq	%rcx, %rax
	xorl	%ecx, %ecx
	movq	%rsp, %rbp
	pushq	%r15
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbx
	andq	$-32, %rsp
	subq	$232, %rsp
	leaq	-24(%rsp), %rsi
	vmovdqa	.LC9(%rip), %xmm1
	.p2align 5
	.p2align 4
	.p2align 3
.L352:
	vmovdqu	(%rdi,%rcx), %xmm0
	vpshufb	%xmm1, %xmm0, %xmm0
	vmovdqa	%xmm0, (%rsi,%rcx)
	addq	$16, %rcx
	cmpq	$240, %rcx
	jne	.L352
	leaq	1024(%r10), %r11
	leaq	2048(%r10), %r12
	movabsq	$-2152535657050944081, %rcx
	leaq	3072(%r10), %r13
	leaq	4096(%r10), %r14
	testq	%r8, %r8
	je	.L351
	movl	-24(%rsp), %edi
	movq	%rax, -40(%rsp)
	leaq	(%r8,%r9), %rax
	movq	%rax, -104(%rsp)
	leaq	-8(%rsp), %rax
	vmovq	200(%rsp), %xmm0
	xorl	$117440512, %edi
	movq	%rax, -112(%rsp)
	leaq	200(%rsp), %rax
	vmovq	208(%rsp), %xmm2
	movl	%edi, -88(%rsp)
	movl	-20(%rsp), %edi
	movq	$0, -72(%rsp)
	vmovdqa	.LC10(%rip), %xmm3
	vinsertps	$16, %xmm2, %xmm0, %xmm4
	vinsertps	$64, %xmm0, %xmm2, %xmm2
	movl	%edi, -92(%rsp)
	movl	-16(%rsp), %edi
	movq	$0, -80(%rsp)
	movl	%edi, -32(%rsp)
	movl	-12(%rsp), %edi
	movq	%rax, -120(%rsp)
	movl	%edi, -84(%rsp)
	movq	%rdx, -48(%rsp)
	.p2align 4
	.p2align 3
.L355:
	movl	-32(%rsp), %eax
	movl	-88(%rsp), %ebx
	movq	%r9, %rdx
	movq	%r9, -64(%rsp)
	shrq	$32, %rdx
	movq	%r14, -56(%rsp)
	movl	-92(%rsp), %ecx
	xorl	%eax, %edx
	movl	-84(%rsp), %eax
	movq	-112(%rsp), %rdi
	movl	%ebx, -28(%rsp)
	movq	-120(%rsp), %r14
	xorl	%r9d, %eax
	.p2align 4
	.p2align 3
.L354:
	movl	-28(%rsp), %esi
	movzbl	%al, %r8d
	addq	$16, %rdi
	movl	%esi, %r9d
	shrl	$24, %r9d
	movl	(%r10,%r9,4), %ebx
	xorl	0(%r13,%r8,4), %ebx
	movl	%ecx, %r8d
	movzbl	%sil, %r9d
	shrl	$16, %r8d
	xorl	-16(%rdi), %ebx
	movzbl	%r8b, %r8d
	xorl	(%r11,%r8,4), %ebx
	movl	%ecx, %r8d
	shrl	$24, %ecx
	movl	(%r10,%rcx,4), %ecx
	xorl	0(%r13,%r9,4), %ecx
	movl	%edx, %r9d
	movl	%ebx, %r15d
	shrl	$16, %r9d
	movzbl	%dh, %ebx
	xorl	-12(%rdi), %ecx
	xorl	(%r12,%rbx,4), %r15d
	movzbl	%r9b, %r9d
	movzbl	%ah, %ebx
	xorl	(%r11,%r9,4), %ecx
	movl	%edx, %r9d
	movl	%r15d, -28(%rsp)
	shrl	$24, %edx
	movzbl	%r8b, %r15d
	movl	(%r10,%rdx,4), %edx
	xorl	(%r12,%rbx,4), %ecx
	movl	%esi, %ebx
	xorl	0(%r13,%r15,4), %edx
	movl	%eax, %r15d
	movzbl	%bh, %ebx
	shrl	$16, %esi
	shrl	$16, %r15d
	movzbl	%sil, %esi
	xorl	-8(%rdi), %edx
	shrl	$24, %eax
	movzbl	%r15b, %r15d
	movzbl	%r9b, %r9d
	movl	(%r10,%rax,4), %eax
	xorl	(%r11,%r15,4), %edx
	xorl	(%r12,%rbx,4), %edx
	movl	%r8d, %ebx
	xorl	0(%r13,%r9,4), %eax
	xorl	-4(%rdi), %eax
	xorl	(%r11,%rsi,4), %eax
	movzbl	%bh, %esi
	xorl	(%r12,%rsi,4), %eax
	cmpq	%r14, %rdi
	jne	.L354
	movq	-56(%rsp), %r14
	movl	-28(%rsp), %ebx
	movzbl	%dh, %edi
	movl	%eax, %esi
	xorl	%r15d, %r15d
	movl	%esi, -28(%rsp)
	movq	-64(%rsp), %r9
	movzbl	(%r14,%rdi), %edi
	movzbl	%bh, %eax
	movzbl	(%r14,%rax), %r8d
	movl	%esi, %eax
	movq	%r14, %rsi
	addq	$1, %r9
	sall	$8, %edi
	shrl	$16, %eax
	vmovd	%edi, %xmm7
	sall	$8, %r8d
	vpinsrd	$1, %r8d, %xmm7, %xmm0
	movl	%ecx, %r8d
	shrl	$16, %r8d
	movzbl	%r8b, %r8d
	movb	(%r14,%r8), %r15b
	movzbl	%al, %r8d
	movq	%r8, %rdi
	movl	%ebx, %r8d
	movl	%r15d, %eax
	movb	(%rsi,%rdi), %ah
	shrl	$24, %r8d
	movl	%eax, %r15d
	xorl	%eax, %eax
	movb	(%r14,%r8), %al
	movl	%edx, %r8d
	vmovd	%r15d, %xmm6
	shrl	$24, %r8d
	movzbl	-28(%rsp), %r15d
	movq	%r8, %rdi
	xorl	%r8d, %r8d
	vpmovzxbd	%xmm6, %xmm1
	movb	(%rsi,%rdi), %ah
	movb	(%r14,%r15), %r8b
	movzbl	%cl, %r15d
	movq	%r14, %rdi
	movq	%r15, %rsi
	vpslld	$16, %xmm1, %xmm1
	vmovd	%eax, %xmm7
	movl	%r8d, %eax
	movb	(%rdi,%rsi), %ah
	vpor	%xmm1, %xmm0, %xmm0
	vpmovzxbd	%xmm7, %xmm1
	movq	%r14, %rsi
	movl	%eax, %r8d
	movl	-28(%rsp), %eax
	vpslld	$24, %xmm1, %xmm1
	vmovd	%r8d, %xmm6
	movzbl	%ah, %edi
	movzbl	%ch, %eax
	vpmovzxbd	%xmm6, %xmm5
	shrl	$24, %ecx
	movzbl	(%r14,%rdi), %edi
	movzbl	(%r14,%rax), %r8d
	vpor	%xmm5, %xmm1, %xmm1
	xorl	%eax, %eax
	vpor	%xmm1, %xmm0, %xmm0
	sall	$8, %edi
	sall	$8, %r8d
	vpxor	%xmm4, %xmm0, %xmm0
	vmovd	%edi, %xmm7
	vpmovzxdq	%xmm0, %xmm0
	vpinsrd	$1, %r8d, %xmm7, %xmm1
	vpsllq	$32, %xmm0, %xmm0
	movl	%edx, %r8d
	movzbl	%dl, %edx
	shrl	$16, %r8d
	movzbl	%r8b, %r8d
	movb	(%r14,%r8), %al
	movl	%ebx, %r8d
	movzbl	%bl, %ebx
	shrl	$16, %r8d
	movzbl	%r8b, %r8d
	movq	%r8, %rdi
	movb	(%rsi,%rdi), %ah
	xorl	%edi, %edi
	movb	(%r14,%rcx), %dil
	vmovd	%eax, %xmm6
	movl	-28(%rsp), %eax
	movl	%edi, %ecx
	vpmovzxbd	%xmm6, %xmm5
	shrl	$24, %eax
	vpslld	$16, %xmm5, %xmm5
	movb	(%rsi,%rax), %ch
	xorl	%eax, %eax
	movb	(%r14,%rbx), %al
	vpor	%xmm5, %xmm1, %xmm1
	movq	-48(%rsp), %rsi
	movl	%ecx, %edi
	vmovd	%edi, %xmm7
	movq	%r14, %rdi
	addq	$16, %rsi
	movb	(%rdi,%rdx), %ah
	vpmovzxbd	%xmm7, %xmm5
	movq	-40(%rsp), %rdi
	vpslld	$24, %xmm5, %xmm5
	vmovd	%eax, %xmm6
	addq	$16, %rdi
	vpmovzxbd	%xmm6, %xmm6
	vpor	%xmm6, %xmm5, %xmm5
	vpor	%xmm5, %xmm1, %xmm1
	vpxor	%xmm2, %xmm1, %xmm1
	vpmovzxdq	%xmm1, %xmm1
	vpor	%xmm1, %xmm0, %xmm0
	vpshufb	%xmm3, %xmm0, %xmm0
	vpxor	-16(%rsi), %xmm0, %xmm0
	movq	%rsi, -48(%rsp)
	vmovq	%xmm0, %rax
	vmovdqu	%xmm0, -16(%rdi)
	xorq	%rax, -80(%rsp)
	vpextrq	$1, %xmm0, %rax
	xorq	%rax, -72(%rsp)
	movq	%rdi, -40(%rsp)
	movq	-104(%rsp), %rax
	cmpq	%rax, %r9
	jne	.L355
	movabsq	$-7046029254386353131, %rax
	movq	-80(%rsp), %rdi
	addq	%rax, %rdi
	movq	%rdi, %rdx
	movq	%rdi, %rax
	shrq	$30, %rdx
	xorq	%rdx, %rax
	movabsq	$-4658895280553007687, %rdx
	imulq	%rdx, %rax
	movq	%rax, %rdx
	shrq	$27, %rdx
	xorq	%rax, %rdx
	movabsq	$-7723592293110705685, %rax
	imulq	%rax, %rdx
	movq	-72(%rsp), %rax
	movq	%rdx, %rcx
	xorq	%rdx, %rax
	shrq	$31, %rcx
	xorq	%rax, %rcx
.L351:
	leaq	-40(%rbp), %rsp
	movq	%rcx, %rax
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
	.size	lhw_score_aesPlain_v3, .-lhw_score_aesPlain_v3
	.p2align 4
	.globl	lhw_score_sha3_v3
	.type	lhw_score_sha3_v3, @function
lhw_score_sha3_v3:
	endbr64
	pushq	%rbp
	movq	%rdi, %r8
	movl	$25, %ecx
	xorl	%eax, %eax
	movq	%rsp, %rbp
	pushq	%r15
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbx
	andq	$-32, %rsp
	subq	$392, %rsp
	leaq	168(%rsp), %r11
	movq	%r11, %rdi
	rep stosq
	testq	%rsi, %rsi
	je	.L371
	movq	$0, (%rsp)
	movq	%rsi, %rbx
	xorl	%r12d, %r12d
	xorl	%esi, %esi
	movq	$0, 16(%rsp)
	movq	%rbx, %r14
	xorl	%edx, %edx
	leaq	304(%rsp), %rax
	movq	$0, -16(%rsp)
	movq	%r12, %r15
	movq	%r11, %rbx
	movq	$0, -8(%rsp)
	movq	$0, 152(%rsp)
	movq	$0, 8(%rsp)
	.p2align 4
	.p2align 3
.L363:
	movq	%r8, %rdi
	movq	%rbx, %rcx
	.p2align 5
	.p2align 4
	.p2align 3
.L365:
	movq	(%rdi), %r9
	xorq	%r9, (%rcx)
	addq	$8, %rcx
	addq	$8, %rdi
	cmpq	%rax, %rcx
	jne	.L365
	movq	168(%rsp), %rdi
	movq	232(%rsp), %rcx
	movq	216(%rsp), %r12
	movq	240(%rsp), %r11
	movq	%rdi, 104(%rsp)
	movq	208(%rsp), %rdi
	movq	%rcx, 48(%rsp)
	movq	200(%rsp), %rcx
	movq	%rdi, 64(%rsp)
	movq	248(%rsp), %rdi
	movq	%rcx, 72(%rsp)
	movq	280(%rsp), %rcx
	movq	%rdi, 120(%rsp)
	movq	288(%rsp), %rdi
	movq	264(%rsp), %r13
	movq	%rcx, 32(%rsp)
	leaq	_ZZ17lhw_score_sha3_v3E9constants(%rip), %rcx
	movq	%rdi, 24(%rsp)
	movq	176(%rsp), %rdi
	movq	296(%rsp), %r10
	movq	%rcx, 136(%rsp)
	movq	%rdi, 96(%rsp)
	movq	256(%rsp), %rdi
	movq	%r12, 160(%rsp)
	movq	%r10, %r9
	movq	%rdi, 40(%rsp)
	movq	184(%rsp), %rdi
	movq	%r11, 112(%rsp)
	movq	%rdi, 88(%rsp)
	movq	224(%rsp), %rdi
	movq	%rdi, 56(%rsp)
	movq	192(%rsp), %rdi
	movq	%rdi, 80(%rsp)
	movq	272(%rsp), %rdi
	movq	%rdx, -64(%rsp)
	movq	%r8, -72(%rsp)
	movq	%rdi, %r10
	movq	%rbx, -88(%rsp)
	movq	%rax, -96(%rsp)
	movq	%r14, -80(%rsp)
	movq	%r13, %r14
	movq	%r15, %r13
	movq	152(%rsp), %r15
	.p2align 4
	.p2align 3
.L366:
	movq	64(%rsp), %rax
	movq	104(%rsp), %rbx
	movq	120(%rsp), %rdi
	movq	24(%rsp), %rcx
	xorq	%r15, %rax
	movq	(%rsp), %r12
	movq	40(%rsp), %r8
	xorq	%rbx, %rax
	movq	160(%rsp), %rdx
	xorq	%rdi, %rax
	movq	-8(%rsp), %rdi
	xorq	%rcx, %rax
	movq	96(%rsp), %rcx
	xorq	%rcx, %r12
	movq	16(%rsp), %rcx
	xorq	%rdx, %r12
	movq	88(%rsp), %rdx
	xorq	%rcx, %rdi
	movq	-16(%rsp), %rcx
	xorq	%r8, %r12
	movq	80(%rsp), %r8
	movq	%rdi, %rbx
	movq	48(%rsp), %rdi
	xorq	%r9, %r12
	xorq	%r13, %rcx
	xorq	%rdx, %rbx
	movq	56(%rsp), %rdx
	movq	%rcx, %r11
	xorq	%rdx, %rbx
	xorq	%r8, %r11
	movq	8(%rsp), %rdx
	movq	112(%rsp), %r8
	xorq	%rdi, %r11
	movq	72(%rsp), %rdi
	xorq	%r14, %rbx
	xorq	%rsi, %rdx
	xorq	%r10, %r11
	rorx	$63, %rbx, %rcx
	xorq	%rax, %rcx
	xorq	%rdi, %rdx
	rorx	$63, %r12, %rdi
	rorx	$63, %rax, %rax
	xorq	%r11, %rax
	xorq	%r8, %rdx
	movq	32(%rsp), %r8
	xorq	%rax, %rsi
	rorx	$50, %rsi, %rsi
	movq	%rsi, 144(%rsp)
	xorq	%r8, %rdx
	rorx	$63, %r11, %r8
	xorq	%r12, %r8
	movq	160(%rsp), %r11
	xorq	%rdx, %rdi
	rorx	$63, %rdx, %rdx
	xorq	%rbx, %rdx
	xorq	%r8, %r14
	xorq	%rdx, %r13
	rorx	$21, %r14, %r14
	movq	120(%rsp), %r12
	movq	104(%rsp), %rbx
	movq	%r14, 160(%rsp)
	rorx	$43, %r13, %r13
	movq	80(%rsp), %r14
	xorq	%rcx, %r11
	movq	%r13, 152(%rsp)
	movq	112(%rsp), %r13
	xorq	%rdi, %rbx
	rorx	$20, %r11, %r11
	xorq	%rdx, %r14
	movq	%rbx, -24(%rsp)
	xorq	%rax, %r13
	rorx	$36, %r14, %r14
	movq	%r14, -40(%rsp)
	xorq	%rdi, %r12
	rorx	$44, %r13, %r14
	movq	%r9, %r13
	xorq	%rdi, %r15
	rorx	$61, %r12, %rbx
	xorq	%rcx, %r13
	movq	%rbx, -32(%rsp)
	xorq	%rdx, %r10
	rorx	$19, %r13, %r9
	movq	%r11, 128(%rsp)
	rorx	$46, %r15, %r13
	rorx	$39, %r10, %r10
	movq	%r9, 120(%rsp)
	movq	-8(%rsp), %r11
	movq	64(%rsp), %r15
	movq	96(%rsp), %r9
	xorq	%r8, %r11
	xorq	%rdi, %r15
	xorq	%rcx, %r9
	rorx	$3, %r11, %r11
	movq	%r11, 112(%rsp)
	rorx	$28, %r15, %rbx
	movq	40(%rsp), %r15
	rorx	$63, %r9, %r12
	movq	56(%rsp), %r9
	movq	%rbx, -48(%rsp)
	movq	88(%rsp), %rbx
	xorq	%rcx, %r15
	xorq	%r8, %r9
	movq	72(%rsp), %r11
	rorx	$54, %r15, %r15
	movq	%r15, -56(%rsp)
	movq	16(%rsp), %r15
	rorx	$58, %r9, %rsi
	movq	8(%rsp), %r9
	movq	%r13, 8(%rsp)
	xorq	%rax, %r11
	xorq	%r8, %r15
	xorq	%rbx, %r8
	movq	48(%rsp), %rbx
	movq	%rsi, -8(%rsp)
	rorx	$49, %r15, %r13
	movq	-16(%rsp), %r15
	xorq	%rax, %r9
	rorx	$37, %r11, %r11
	movq	160(%rsp), %rsi
	rorx	$56, %r9, %r9
	rorx	$2, %r8, %r8
	xorq	%rdx, %r15
	xorq	%rbx, %rdx
	movq	32(%rsp), %rbx
	rorx	$8, %r15, %r15
	rorx	$9, %rdx, %rdx
	xorq	%rbx, %rax
	movq	136(%rsp), %rbx
	rorx	$25, %rax, %rax
	movq	%rax, -16(%rsp)
	movq	24(%rsp), %rax
	xorq	%rax, %rdi
	movq	(%rsp), %rax
	rorx	$23, %rdi, %rdi
	xorq	%rcx, %rax
	rorx	$62, %rax, %rcx
	movq	128(%rsp), %rax
	andn	%rsi, %rax, %rax
	movq	%rax, 160(%rsp)
	movq	-24(%rsp), %rax
	xorq	(%rbx), %rax
	movq	160(%rsp), %rbx
	movq	%rsi, 160(%rsp)
	xorq	%rax, %rbx
	movq	%rbx, 104(%rsp)
	movq	152(%rsp), %rbx
	andn	%rbx, %rsi, %rax
	movq	128(%rsp), %rsi
	xorq	%rax, %rsi
	movq	%rbx, %rax
	movq	%rsi, 96(%rsp)
	movq	144(%rsp), %rbx
	movq	160(%rsp), %rsi
	andn	%rbx, %rax, %rax
	xorq	%rax, %rsi
	movq	%rsi, 88(%rsp)
	movq	%rbx, %rsi
	movq	-24(%rsp), %rbx
	andn	%rbx, %rsi, %rax
	movq	152(%rsp), %rsi
	xorq	%rax, %rsi
	andn	128(%rsp), %rbx, %rax
	movq	%rsi, 80(%rsp)
	movq	144(%rsp), %rsi
	xorq	%rax, %rsi
	andn	-32(%rsp), %r14, %rax
	movq	%rsi, 72(%rsp)
	movq	-40(%rsp), %rsi
	movq	%rsi, %rbx
	xorq	%rax, %rbx
	movq	%rbx, 64(%rsp)
	movq	-32(%rsp), %rbx
	andn	120(%rsp), %rbx, %rax
	xorq	%r14, %rax
	movq	%rax, 160(%rsp)
	movq	120(%rsp), %rax
	andn	112(%rsp), %rax, %rax
	xorq	%rax, %rbx
	movq	112(%rsp), %rax
	movq	%rbx, 56(%rsp)
	movq	120(%rsp), %rbx
	andn	%rsi, %rax, %rax
	xorq	%rax, %rbx
	andn	%r14, %rsi, %rax
	movq	-8(%rsp), %rsi
	movq	%rbx, 48(%rsp)
	movq	112(%rsp), %rbx
	xorq	%rax, %rbx
	andn	%r10, %rsi, %rax
	xorq	%r12, %rax
	movq	%rbx, 112(%rsp)
	movq	8(%rsp), %rbx
	movq	%rax, 120(%rsp)
	andn	%r9, %r10, %rax
	xorq	%rsi, %rax
	movq	%rax, 40(%rsp)
	andn	%rbx, %r9, %rax
	movq	%rax, %r14
	andn	%r12, %rbx, %rax
	xorq	%r10, %r14
	movq	%rax, %r10
	andn	%rsi, %r12, %rax
	xorq	%rax, %rbx
	movq	-56(%rsp), %rsi
	movq	%rbx, 32(%rsp)
	xorq	%r9, %r10
	movq	-48(%rsp), %rbx
	andn	%rsi, %rbx, %rax
	xorq	%r11, %rax
	movq	%rax, 24(%rsp)
	andn	%r13, %rsi, %rax
	movq	%rax, %r9
	andn	%r15, %r13, %rax
	xorq	%rax, %rsi
	andn	%r11, %r15, %rax
	xorq	%rax, %r13
	andn	%rbx, %r11, %rax
	xorq	%r15, %rax
	movq	%rsi, 16(%rsp)
	xorq	%rbx, %r9
	movq	%rax, 8(%rsp)
	movq	-16(%rsp), %rbx
	andn	%rbx, %rdx, %rax
	xorq	%r8, %rax
	movq	%rax, %r15
	andn	%rdi, %rbx, %rax
	xorq	%rdx, %rax
	movq	%rax, (%rsp)
	andn	%rcx, %rdi, %rax
	xorq	%rax, %rbx
	andn	%r8, %rcx, %rax
	addq	$8, 136(%rsp)
	xorq	%rdi, %rax
	andn	%rdx, %r8, %rsi
	xorq	%rcx, %rsi
	movq	%rbx, -8(%rsp)
	movq	136(%rsp), %rbx
	movq	%rax, -16(%rsp)
	leaq	192+_ZZ17lhw_score_sha3_v3E9constants(%rip), %rax
	cmpq	%rax, %rbx
	jne	.L366
	movq	104(%rsp), %rdi
	movq	88(%rsp), %rcx
	movq	%r15, 152(%rsp)
	movq	%r13, %r15
	movq	160(%rsp), %r12
	movq	112(%rsp), %r11
	movq	%r14, %r13
	movq	%r10, 160(%rsp)
	movq	%rdi, 168(%rsp)
	movq	96(%rsp), %rdi
	movq	%rcx, 184(%rsp)
	movq	72(%rsp), %rcx
	movq	%rdi, 176(%rsp)
	movq	80(%rsp), %rdi
	movq	%rcx, 200(%rsp)
	movq	56(%rsp), %rcx
	movq	%rdi, 192(%rsp)
	movq	64(%rsp), %rdi
	movq	%rcx, 224(%rsp)
	movq	120(%rsp), %rcx
	movq	%rdi, 208(%rsp)
	movq	48(%rsp), %rdi
	movq	-64(%rsp), %rdx
	movq	-72(%rsp), %r8
	movq	%r12, 216(%rsp)
	movq	%rdi, 232(%rsp)
	movq	40(%rsp), %rdi
	movq	-80(%rsp), %r14
	movq	-88(%rsp), %rbx
	addq	$1, %rdx
	movq	%r11, 240(%rsp)
	movq	%rdi, 256(%rsp)
	movq	-96(%rsp), %rax
	addq	$136, %r8
	movq	%rcx, 248(%rsp)
	movq	%r13, 264(%rsp)
	movq	160(%rsp), %rcx
	movq	32(%rsp), %rdi
	movq	%r9, 296(%rsp)
	movq	%rcx, 272(%rsp)
	movq	24(%rsp), %rcx
	movq	%rdi, 280(%rsp)
	movq	%rcx, 288(%rsp)
	cmpq	%rdx, %r14
	jne	.L363
.L362:
	movq	104(%rsp), %rax
	leaq	-40(%rbp), %rsp
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
.L371:
	movq	$0, 104(%rsp)
	jmp	.L362
	.size	lhw_score_sha3_v3, .-lhw_score_sha3_v3
	.p2align 4
	.globl	lhw_score_words_v3
	.type	lhw_score_words_v3, @function
lhw_score_words_v3:
	endbr64
	pushq	%r15
	movq	%rdi, %r9
	movq	%rdx, %rax
	leaq	196608(%rdx), %rdi
	pushq	%r14
	pushq	%r13
	movq	%rdx, %r13
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	.p2align 5
	.p2align 4
	.p2align 3
.L373:
	movq	$0, (%rax)
	addq	$24, %rax
	movl	$0, -8(%rax)
	cmpq	%rdi, %rax
	jne	.L373
	movabsq	$-3750763034362895579, %r15
	xorl	%ebp, %ebp
	xorl	%r10d, %r10d
	movabsq	$1099511628211, %r14
	testq	%rsi, %rsi
	je	.L375
	movq	%rsi, -48(%rsp)
	movq	%rdi, %rsi
	jmp	.L374
	.p2align 4,,10
	.p2align 3
.L413:
	subl	$48, %eax
	cmpb	$9, %al
	jbe	.L377
	addq	$1, %r10
	cmpq	%r10, -48(%rsp)
	je	.L412
.L374:
	movzbl	(%r9,%r10), %eax
	movl	%eax, %ecx
	orl	$32, %ecx
	subl	$97, %ecx
	cmpb	$25, %cl
	ja	.L413
.L377:
	movq	-48(%rsp), %rax
	cmpq	%rax, %r10
	jnb	.L412
	movq	-48(%rsp), %r11
	movq	%r10, %rcx
	movq	%r15, %rax
	jmp	.L376
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L414:
	orl	$32, %edi
.L380:
	movzbl	%dil, %edi
	addq	$1, %rcx
	xorq	%rax, %rdi
	movq	%rdi, %rax
	imulq	%r14, %rax
	cmpq	%rcx, %r11
	je	.L381
.L376:
	movzbl	(%r9,%rcx), %edi
	leal	-65(%rdi), %r8d
	cmpb	$25, %r8b
	jbe	.L414
	leal	-97(%rdi), %r8d
	cmpb	$25, %r8b
	jbe	.L380
	leal	-48(%rdi), %r8d
	cmpb	$9, %r8b
	jbe	.L380
.L381:
	cmpq	%rcx, %r10
	je	.L412
	movq	%rax, %rdi
	shrq	$29, %rax
	movl	%ecx, %r12d
	addq	$1, %rbp
	orq	$1, %rdi
	movl	%r10d, %r11d
	subl	%r10d, %r12d
	xorq	%rdi, %rax
	andl	$8191, %eax
	leaq	(%rax,%rax,2), %r8
	leaq	0(%r13,%r8,8), %r8
	movl	16(%r8), %ebx
	testl	%ebx, %ebx
	je	.L391
	movq	%rdx, -16(%rsp)
	movq	%rsi, %rdx
	movq	%rcx, %rsi
	movl	%r10d, -4(%rsp)
	movq	%rdx, %rcx
	movq	%r10, -24(%rsp)
	jmp	.L384
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L386:
	addq	$1, %rax
	andl	$8191, %eax
	leaq	(%rax,%rax,2), %rdx
	leaq	0(%r13,%rdx,8), %r8
	movl	16(%r8), %ebx
	testl	%ebx, %ebx
	je	.L415
.L384:
	cmpq	%rdi, (%r8)
	jne	.L386
	cmpl	%r12d, 12(%r8)
	jne	.L386
	testl	%r12d, %r12d
	je	.L410
	movq	-24(%rsp), %rdx
	movl	8(%r8), %r11d
	movq	%rdi, -40(%rsp)
	movq	%rax, -32(%rsp)
	leaq	(%r9,%rdx), %r10
	xorl	%edx, %edx
	jmp	.L388
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L390:
	addl	$1, %edx
	addq	$1, %r10
	cmpl	%edx, %r12d
	je	.L410
.L388:
	leal	(%r11,%rdx), %eax
	movzbl	(%r9,%rax), %edi
	movzbl	(%r10), %eax
	orl	$32, %edi
	orl	$32, %eax
	cmpb	%al, %dil
	je	.L390
	movq	-40(%rsp), %rdi
	movq	-32(%rsp), %rax
	cmpl	%edx, %r12d
	jne	.L386
	.p2align 4
	.p2align 3
.L410:
	movq	%rcx, %rax
	movq	%rsi, %rcx
	addl	$1, %ebx
	movq	-16(%rsp), %rdx
	movq	%rax, %rsi
	movq	-48(%rsp), %rax
	movl	%ebx, 16(%r8)
	cmpq	%rax, %rcx
	jnb	.L412
.L395:
	movq	%rcx, %r10
	jmp	.L374
	.p2align 4,,10
	.p2align 3
.L415:
	movq	%rcx, %rax
	movl	-4(%rsp), %r11d
	movq	-16(%rsp), %rdx
	movq	%rsi, %rcx
	movq	%rax, %rsi
.L391:
	movq	-48(%rsp), %rax
	movq	%rdi, (%r8)
	movl	%r11d, 8(%r8)
	movl	%r12d, 12(%r8)
	movl	$1, 16(%r8)
	cmpq	%rax, %rcx
	jb	.L395
	.p2align 4
	.p2align 3
.L412:
	movq	%rsi, %rdi
.L375:
	movabsq	$-7046029254386353131, %r9
	movabsq	$-4658895280553007687, %r8
	movabsq	$-7723592293110705685, %rsi
	.p2align 6
	.p2align 4
	.p2align 3
.L383:
	movl	16(%rdx), %eax
	testl	%eax, %eax
	je	.L392
	imulq	(%rdx), %rax
	addq	%r9, %rax
	movq	%rax, %rcx
	shrq	$30, %rcx
	xorq	%rax, %rcx
	imulq	%r8, %rcx
	movq	%rcx, %rax
	shrq	$27, %rax
	xorq	%rcx, %rax
	imulq	%rsi, %rax
	movq	%rax, %rcx
	shrq	$31, %rcx
	xorq	%rcx, %rax
	addq	%rax, %rbp
.L392:
	addq	$24, %rdx
	cmpq	%rdi, %rdx
	jne	.L383
	popq	%rbx
	movq	%rbp, %rax
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
	.size	lhw_score_words_v3, .-lhw_score_words_v3
	.p2align 4
	.globl	lhw_score_soften_v3
	.type	lhw_score_soften_v3, @function
lhw_score_soften_v3:
	endbr64
	pushq	%rbp
	vmovdqa	.LC12(%rip), %xmm0
	movq	%rdi, %rax
	movq	%rsi, %rdi
	vmovdqa	.LC13(%rip), %xmm7
	movq	%rdx, %rsi
	vmovdqa	.LC14(%rip), %xmm6
	movq	%rax, %rdx
	vpmovzxbw	%xmm0, %ymm1
	leaq	4(%rdi), %rax
	vpmovzxbw	%xmm0, %xmm3
	vmovdqa	.LC15(%rip), %xmm5
	movq	%rsp, %rbp
	pushq	%r15
	vpsrldq	$8, %xmm0, %xmm0
	vmovdqa	.LC16(%rip), %xmm4
	pushq	%r14
	leaq	65536(%rdx), %r8
	movq	%rax, %rcx
	vpmovzxbw	%xmm0, %xmm2
	pushq	%r13
	pushq	%r12
	pushq	%rbx
.L417:
	vmovdqu	2(%rdx), %ymm9
	vmovdqu	(%rdx), %ymm8
	addq	$256, %rdx
	addq	$512, %rcx
	vmovdqu	-253(%rdx), %ymm12
	vmovdqu	-255(%rdx), %ymm0
	vpmovzxbw	%xmm9, %ymm14
	vmovdqu	-252(%rdx), %ymm11
	vextracti128	$0x1, %ymm9, %xmm9
	vpmullw	%ymm1, %ymm14, %ymm14
	vpmovzxbw	%xmm12, %ymm13
	vpmovzxbw	%xmm0, %ymm10
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm11, %ymm13
	vpmovzxbw	%xmm9, %ymm9
	vpsllw	$2, %ymm10, %ymm10
	vpmullw	%ymm1, %ymm9, %ymm9
	vextracti128	$0x1, %ymm0, %xmm0
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm8, %ymm13
	vpmovzxbw	%xmm0, %ymm0
	vextracti128	$0x1, %ymm8, %xmm8
	vpaddw	%ymm14, %ymm13, %ymm13
	vpmovzxbw	%xmm8, %ymm8
	vpaddw	%ymm13, %ymm10, %ymm10
	vmovdqu	%ymm10, -512(%rcx)
	vextracti128	$0x1, %ymm12, %xmm10
	vpaddw	%ymm9, %ymm8, %ymm8
	vmovdqu	-222(%rdx), %ymm9
	vpmovzxbw	%xmm10, %ymm10
	vmovdqu	-221(%rdx), %ymm12
	vpaddw	%ymm10, %ymm0, %ymm0
	vextracti128	$0x1, %ymm11, %xmm10
	vpmovzxbw	%xmm9, %ymm14
	vmovdqu	-220(%rdx), %ymm11
	vpmovzxbw	%xmm10, %ymm10
	vpsllw	$2, %ymm0, %ymm0
	vpmovzxbw	%xmm12, %ymm13
	vpaddw	%ymm10, %ymm0, %ymm0
	vpmullw	%ymm1, %ymm14, %ymm14
	vextracti128	$0x1, %ymm9, %xmm9
	vpaddw	%ymm8, %ymm0, %ymm0
	vmovdqu	-224(%rdx), %ymm8
	vpmovzxbw	%xmm9, %ymm9
	vmovdqu	%ymm0, -480(%rcx)
	vmovdqu	-223(%rdx), %ymm0
	vpmullw	%ymm1, %ymm9, %ymm9
	vpmovzxbw	%xmm0, %ymm10
	vextracti128	$0x1, %ymm0, %xmm0
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm11, %ymm13
	vpmovzxbw	%xmm0, %ymm0
	vpsllw	$2, %ymm10, %ymm10
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm8, %ymm13
	vextracti128	$0x1, %ymm8, %xmm8
	vpaddw	%ymm14, %ymm13, %ymm13
	vpmovzxbw	%xmm8, %ymm8
	vpaddw	%ymm13, %ymm10, %ymm10
	vpaddw	%ymm9, %ymm8, %ymm8
	vmovdqu	-190(%rdx), %ymm9
	vmovdqu	%ymm10, -448(%rcx)
	vextracti128	$0x1, %ymm12, %xmm10
	vmovdqu	-189(%rdx), %ymm12
	vpmovzxbw	%xmm10, %ymm10
	vpmovzxbw	%xmm9, %ymm14
	vextracti128	$0x1, %ymm9, %xmm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vextracti128	$0x1, %ymm11, %xmm10
	vpmovzxbw	%xmm12, %ymm13
	vmovdqu	-188(%rdx), %ymm11
	vpmovzxbw	%xmm10, %ymm10
	vpsllw	$2, %ymm0, %ymm0
	vpmovzxbw	%xmm9, %ymm9
	vpmullw	%ymm1, %ymm14, %ymm14
	vpmullw	%ymm1, %ymm9, %ymm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vpaddw	%ymm8, %ymm0, %ymm0
	vmovdqu	-192(%rdx), %ymm8
	vmovdqu	%ymm0, -416(%rcx)
	vmovdqu	-191(%rdx), %ymm0
	vpmovzxbw	%xmm0, %ymm10
	vextracti128	$0x1, %ymm0, %xmm0
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm11, %ymm13
	vpmovzxbw	%xmm0, %ymm0
	vpsllw	$2, %ymm10, %ymm10
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm8, %ymm13
	vextracti128	$0x1, %ymm8, %xmm8
	vpaddw	%ymm14, %ymm13, %ymm13
	vpmovzxbw	%xmm8, %ymm8
	vpaddw	%ymm13, %ymm10, %ymm10
	vpaddw	%ymm9, %ymm8, %ymm8
	vmovdqu	-158(%rdx), %ymm9
	vmovdqu	%ymm10, -384(%rcx)
	vextracti128	$0x1, %ymm12, %xmm10
	vmovdqu	-157(%rdx), %ymm12
	vpmovzxbw	%xmm10, %ymm10
	vpmovzxbw	%xmm9, %ymm14
	vextracti128	$0x1, %ymm9, %xmm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vextracti128	$0x1, %ymm11, %xmm10
	vpmovzxbw	%xmm12, %ymm13
	vmovdqu	-156(%rdx), %ymm11
	vpmovzxbw	%xmm10, %ymm10
	vpsllw	$2, %ymm0, %ymm0
	vpmovzxbw	%xmm9, %ymm9
	vpmullw	%ymm1, %ymm14, %ymm14
	vpmullw	%ymm1, %ymm9, %ymm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vpaddw	%ymm8, %ymm0, %ymm0
	vmovdqu	-160(%rdx), %ymm8
	vmovdqu	%ymm0, -352(%rcx)
	vmovdqu	-159(%rdx), %ymm0
	vpmovzxbw	%xmm0, %ymm10
	vextracti128	$0x1, %ymm0, %xmm0
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm11, %ymm13
	vpmovzxbw	%xmm0, %ymm0
	vpsllw	$2, %ymm10, %ymm10
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm8, %ymm13
	vextracti128	$0x1, %ymm8, %xmm8
	vpaddw	%ymm14, %ymm13, %ymm13
	vpmovzxbw	%xmm8, %ymm8
	vpaddw	%ymm13, %ymm10, %ymm10
	vpaddw	%ymm9, %ymm8, %ymm8
	vmovdqu	-126(%rdx), %ymm9
	vmovdqu	%ymm10, -320(%rcx)
	vextracti128	$0x1, %ymm12, %xmm10
	vmovdqu	-125(%rdx), %ymm12
	vpmovzxbw	%xmm10, %ymm10
	vpmovzxbw	%xmm9, %ymm14
	vextracti128	$0x1, %ymm9, %xmm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vextracti128	$0x1, %ymm11, %xmm10
	vpmovzxbw	%xmm12, %ymm13
	vpmovzxbw	%xmm10, %ymm10
	vpsllw	$2, %ymm0, %ymm0
	vpmovzxbw	%xmm9, %ymm9
	vpmullw	%ymm1, %ymm14, %ymm14
	vpmullw	%ymm1, %ymm9, %ymm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vpaddw	%ymm8, %ymm0, %ymm0
	vmovdqu	-128(%rdx), %ymm8
	vmovdqu	%ymm0, -288(%rcx)
	vmovdqu	-127(%rdx), %ymm0
	vmovdqu	-124(%rdx), %ymm11
	vpmovzxbw	%xmm0, %ymm10
	vextracti128	$0x1, %ymm0, %xmm0
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm11, %ymm13
	vpmovzxbw	%xmm0, %ymm0
	vpsllw	$2, %ymm10, %ymm10
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm8, %ymm13
	vextracti128	$0x1, %ymm8, %xmm8
	vpaddw	%ymm14, %ymm13, %ymm13
	vpmovzxbw	%xmm8, %ymm8
	vpaddw	%ymm13, %ymm10, %ymm10
	vpaddw	%ymm9, %ymm8, %ymm8
	vmovdqu	-94(%rdx), %ymm9
	vmovdqu	%ymm10, -256(%rcx)
	vextracti128	$0x1, %ymm12, %xmm10
	vmovdqu	-93(%rdx), %ymm12
	vpmovzxbw	%xmm10, %ymm10
	vpmovzxbw	%xmm9, %ymm14
	vextracti128	$0x1, %ymm9, %xmm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vextracti128	$0x1, %ymm11, %xmm10
	vpmovzxbw	%xmm12, %ymm13
	vmovdqu	-92(%rdx), %ymm11
	vpmovzxbw	%xmm10, %ymm10
	vpsllw	$2, %ymm0, %ymm0
	vpmovzxbw	%xmm9, %ymm9
	vpmullw	%ymm1, %ymm14, %ymm14
	vpmullw	%ymm1, %ymm9, %ymm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vpaddw	%ymm8, %ymm0, %ymm0
	vmovdqu	-96(%rdx), %ymm8
	vmovdqu	%ymm0, -224(%rcx)
	vmovdqu	-95(%rdx), %ymm0
	vpmovzxbw	%xmm0, %ymm10
	vextracti128	$0x1, %ymm0, %xmm0
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm11, %ymm13
	vpmovzxbw	%xmm0, %ymm0
	vpsllw	$2, %ymm10, %ymm10
	vpaddw	%ymm13, %ymm10, %ymm10
	vpmovzxbw	%xmm8, %ymm13
	vextracti128	$0x1, %ymm8, %xmm8
	vpaddw	%ymm14, %ymm13, %ymm13
	vpmovzxbw	%xmm8, %ymm8
	vpaddw	%ymm13, %ymm10, %ymm10
	vpaddw	%ymm9, %ymm8, %ymm8
	vmovdqu	-63(%rdx), %ymm13
	vmovdqu	-64(%rdx), %ymm9
	vmovdqu	%ymm10, -192(%rcx)
	vextracti128	$0x1, %ymm12, %xmm10
	vpmovzxbw	%xmm10, %ymm10
	vpmovzxbw	%xmm13, %ymm12
	vpmovzxbw	%xmm9, %ymm14
	vpaddw	%ymm10, %ymm0, %ymm0
	vextracti128	$0x1, %ymm11, %xmm10
	vmovdqu	-60(%rdx), %ymm11
	vextracti128	$0x1, %ymm9, %xmm9
	vpmovzxbw	%xmm10, %ymm10
	vpsllw	$2, %ymm0, %ymm0
	vpmovzxbw	%xmm9, %ymm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vpaddw	%ymm8, %ymm0, %ymm0
	vmovdqu	-62(%rdx), %ymm8
	vmovdqu	%ymm0, -160(%rcx)
	vmovdqu	-61(%rdx), %ymm0
	vpmovzxbw	%xmm0, %ymm10
	vextracti128	$0x1, %ymm0, %xmm0
	vpaddw	%ymm12, %ymm10, %ymm10
	vpmovzxbw	%xmm11, %ymm12
	vpmovzxbw	%xmm0, %ymm0
	vpsllw	$2, %ymm10, %ymm10
	vpaddw	%ymm12, %ymm10, %ymm10
	vpmovzxbw	%xmm8, %ymm12
	vextracti128	$0x1, %ymm8, %xmm8
	vpmullw	%ymm1, %ymm12, %ymm12
	vpmovzxbw	%xmm8, %ymm8
	vpmullw	%ymm1, %ymm8, %ymm8
	vpaddw	%ymm14, %ymm12, %ymm12
	vpaddw	%ymm12, %ymm10, %ymm10
	vpaddw	%ymm9, %ymm8, %ymm8
	vmovdqu	-30(%rdx), %xmm9
	vmovdqu	%ymm10, -128(%rcx)
	vextracti128	$0x1, %ymm13, %xmm10
	vpmovzxbw	%xmm10, %ymm10
	vpmovzxbw	%xmm9, %xmm14
	vpsrldq	$8, %xmm9, %xmm9
	vpmullw	%xmm3, %xmm14, %xmm14
	vpaddw	%ymm10, %ymm0, %ymm0
	vextracti128	$0x1, %ymm11, %xmm10
	vpsllw	$2, %ymm0, %ymm0
	vmovdqu	-29(%rdx), %xmm11
	vpmovzxbw	%xmm9, %xmm9
	vpmovzxbw	%xmm10, %ymm10
	vpmullw	%xmm2, %xmm9, %xmm9
	vpaddw	%ymm10, %ymm0, %ymm0
	vpmovzxbw	%xmm11, %xmm13
	vmovdqu	-28(%rdx), %xmm10
	vpaddw	%ymm8, %ymm0, %ymm0
	vpsrldq	$8, %xmm11, %xmm11
	vmovdqu	-32(%rdx), %xmm8
	vmovdqu	%ymm0, -96(%rcx)
	vmovdqu	-31(%rdx), %xmm0
	vpmovzxbw	%xmm11, %xmm11
	vpmovzxbw	%xmm0, %xmm12
	vpsrldq	$8, %xmm0, %xmm0
	vpaddw	%xmm13, %xmm12, %xmm12
	vpmovzxbw	%xmm0, %xmm0
	vpmovzxbw	%xmm10, %xmm13
	vpsllw	$2, %xmm12, %xmm12
	vpsrldq	$8, %xmm10, %xmm10
	vpaddw	%xmm11, %xmm0, %xmm0
	vpaddw	%xmm13, %xmm12, %xmm12
	vpmovzxbw	%xmm8, %xmm13
	vpmovzxbw	%xmm10, %xmm10
	vpsrldq	$8, %xmm8, %xmm8
	vpsllw	$2, %xmm0, %xmm0
	vpaddw	%xmm14, %xmm13, %xmm13
	vpmovzxbw	%xmm8, %xmm8
	vpaddw	%xmm10, %xmm0, %xmm0
	vmovd	-8(%rdx), %xmm10
	vpaddw	%xmm13, %xmm12, %xmm12
	vpaddw	%xmm9, %xmm8, %xmm8
	vmovdqu	%xmm12, -64(%rcx)
	vpmovzxbw	-14(%rdx), %xmm12
	vpaddw	%xmm8, %xmm0, %xmm0
	vmovd	-4(%rdx), %xmm8
	vmovdqu	%xmm0, -48(%rcx)
	vpshufb	%xmm7, %xmm10, %xmm0
	vpshufb	%xmm6, %xmm8, %xmm9
	vpshufb	%xmm4, %xmm8, %xmm11
	vpmovzxbw	%xmm8, %xmm8
	vpor	%xmm9, %xmm0, %xmm0
	vpshufb	%xmm5, %xmm10, %xmm9
	vpmovzxbw	%xmm10, %xmm10
	vpor	%xmm11, %xmm9, %xmm9
	vmovd	-6(%rdx), %xmm11
	vpmovzxbw	%xmm0, %xmm0
	vpaddw	%xmm10, %xmm8, %xmm8
	vpmovzxbw	%xmm9, %xmm9
	vpmovzxbw	%xmm11, %xmm11
	vpaddw	%xmm9, %xmm0, %xmm0
	vpsllw	$1, %xmm11, %xmm9
	vpaddw	%xmm11, %xmm9, %xmm9
	vpmovzxbw	-15(%rdx), %xmm11
	vpsllw	$2, %xmm0, %xmm0
	vpsllw	$1, %xmm9, %xmm9
	vpaddw	%xmm9, %xmm0, %xmm0
	vpmovzxbw	-13(%rdx), %xmm9
	vpaddw	%xmm11, %xmm9, %xmm9
	vpsllw	$1, %xmm12, %xmm11
	vpaddw	%xmm12, %xmm11, %xmm11
	vpsllw	$2, %xmm9, %xmm9
	vpmovzxbw	-16(%rdx), %xmm12
	vpaddw	%xmm0, %xmm8, %xmm0
	vpsllw	$1, %xmm11, %xmm11
	vpaddw	%xmm11, %xmm9, %xmm9
	vpmovzxbw	-12(%rdx), %xmm11
	vpaddw	%xmm12, %xmm11, %xmm11
	vpaddw	%xmm11, %xmm9, %xmm9
	vmovdqu	%xmm9, -32(%rcx)
	vmovq	%xmm0, -16(%rcx)
	cmpq	%r8, %rdx
	jne	.L417
	movl	$8388736, %ebx
	leaq	514(%rsi), %rcx
	addq	$129028, %rdi
	vmovd	%ebx, %xmm4
	movl	$16711935, %ebx
	vmovd	%ebx, %xmm3
	vpbroadcastd	%xmm4, %ymm1
	vpbroadcastd	%xmm4, %xmm4
	vpbroadcastd	%xmm3, %ymm0
	vpbroadcastd	%xmm3, %xmm3
.L418:
	vmovdqu	1536(%rax), %ymm2
	vpaddw	512(%rax), %ymm2, %ymm2
	vmovdqu	1024(%rax), %ymm6
	vmovdqu	2048(%rax), %ymm5
	vpaddw	(%rax), %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vmovdqu	1056(%rax), %ymm7
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsllw	$1, %ymm6, %ymm5
	vpaddw	%ymm6, %ymm5, %ymm5
	vmovdqu	2080(%rax), %ymm6
	vpaddw	32(%rax), %ymm6, %ymm6
	vpsllw	$1, %ymm5, %ymm5
	vpaddw	%ymm1, %ymm5, %ymm5
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm5
	vmovdqu	1568(%rax), %ymm2
	vpaddw	544(%rax), %ymm2, %ymm2
	vpand	%ymm0, %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsllw	$1, %ymm7, %ymm6
	vpaddw	%ymm7, %ymm6, %ymm6
	vmovdqu	1120(%rax), %ymm7
	vpsllw	$1, %ymm6, %ymm6
	vpaddw	%ymm1, %ymm6, %ymm6
	vpaddw	%ymm6, %ymm2, %ymm2
	vmovdqu	1088(%rax), %ymm6
	vpsrlw	$8, %ymm2, %ymm2
	vpand	%ymm0, %ymm2, %ymm2
	vpackuswb	%ymm2, %ymm5, %ymm2
	vmovdqu	2112(%rax), %ymm5
	vpaddw	64(%rax), %ymm5, %ymm5
	vpermq	$216, %ymm2, %ymm2
	vmovdqu	%ymm2, (%rcx)
	vmovdqu	1600(%rax), %ymm2
	vpaddw	576(%rax), %ymm2, %ymm2
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsllw	$1, %ymm6, %ymm5
	vpaddw	%ymm6, %ymm5, %ymm5
	vmovdqu	2144(%rax), %ymm6
	vpaddw	96(%rax), %ymm6, %ymm6
	vpsllw	$1, %ymm5, %ymm5
	vpaddw	%ymm1, %ymm5, %ymm5
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm5
	vmovdqu	1632(%rax), %ymm2
	vpaddw	608(%rax), %ymm2, %ymm2
	vpand	%ymm0, %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsllw	$1, %ymm7, %ymm6
	vpaddw	%ymm7, %ymm6, %ymm6
	vmovdqu	1184(%rax), %ymm7
	vpsllw	$1, %ymm6, %ymm6
	vpaddw	%ymm1, %ymm6, %ymm6
	vpaddw	%ymm6, %ymm2, %ymm2
	vmovdqu	1152(%rax), %ymm6
	vpsrlw	$8, %ymm2, %ymm2
	vpand	%ymm0, %ymm2, %ymm2
	vpackuswb	%ymm2, %ymm5, %ymm2
	vmovdqu	2176(%rax), %ymm5
	vpaddw	128(%rax), %ymm5, %ymm5
	vpermq	$216, %ymm2, %ymm2
	vmovdqu	%ymm2, 32(%rcx)
	vmovdqu	1664(%rax), %ymm2
	vpaddw	640(%rax), %ymm2, %ymm2
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsllw	$1, %ymm6, %ymm5
	vpaddw	%ymm6, %ymm5, %ymm5
	vmovdqu	2208(%rax), %ymm6
	vpaddw	160(%rax), %ymm6, %ymm6
	vpsllw	$1, %ymm5, %ymm5
	vpaddw	%ymm1, %ymm5, %ymm5
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm5
	vmovdqu	1696(%rax), %ymm2
	vpaddw	672(%rax), %ymm2, %ymm2
	vpand	%ymm0, %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsllw	$1, %ymm7, %ymm6
	vpaddw	%ymm7, %ymm6, %ymm6
	vpsllw	$1, %ymm6, %ymm6
	vpaddw	%ymm1, %ymm6, %ymm6
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm2
	vpand	%ymm0, %ymm2, %ymm2
	vpackuswb	%ymm2, %ymm5, %ymm2
	vpermq	$216, %ymm2, %ymm2
	vmovdqu	%ymm2, 64(%rcx)
	vmovdqu	1728(%rax), %ymm2
	vpaddw	704(%rax), %ymm2, %ymm2
	vmovdqu	1216(%rax), %ymm6
	vmovdqu	2240(%rax), %ymm5
	vpaddw	192(%rax), %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vmovdqu	1248(%rax), %ymm7
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsllw	$1, %ymm6, %ymm5
	vpaddw	%ymm6, %ymm5, %ymm5
	vmovdqu	2272(%rax), %ymm6
	vpaddw	224(%rax), %ymm6, %ymm6
	vpsllw	$1, %ymm5, %ymm5
	vpaddw	%ymm1, %ymm5, %ymm5
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm5
	vmovdqu	1760(%rax), %ymm2
	vpaddw	736(%rax), %ymm2, %ymm2
	vpand	%ymm0, %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsllw	$1, %ymm7, %ymm6
	vpaddw	%ymm7, %ymm6, %ymm6
	vmovdqu	1312(%rax), %ymm7
	vpsllw	$1, %ymm6, %ymm6
	vpaddw	%ymm1, %ymm6, %ymm6
	vpaddw	%ymm6, %ymm2, %ymm2
	vmovdqu	1280(%rax), %ymm6
	vpsrlw	$8, %ymm2, %ymm2
	vpand	%ymm0, %ymm2, %ymm2
	vpackuswb	%ymm2, %ymm5, %ymm2
	vmovdqu	2304(%rax), %ymm5
	vpaddw	256(%rax), %ymm5, %ymm5
	vpermq	$216, %ymm2, %ymm2
	vmovdqu	%ymm2, 96(%rcx)
	vmovdqu	1792(%rax), %ymm2
	vpaddw	768(%rax), %ymm2, %ymm2
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsllw	$1, %ymm6, %ymm5
	vpaddw	%ymm6, %ymm5, %ymm5
	vmovdqu	2336(%rax), %ymm6
	vpaddw	288(%rax), %ymm6, %ymm6
	vpsllw	$1, %ymm5, %ymm5
	vpaddw	%ymm1, %ymm5, %ymm5
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm5
	vmovdqu	1824(%rax), %ymm2
	vpaddw	800(%rax), %ymm2, %ymm2
	vpand	%ymm0, %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsllw	$1, %ymm7, %ymm6
	vpaddw	%ymm7, %ymm6, %ymm6
	vmovdqu	1376(%rax), %ymm7
	vpsllw	$1, %ymm6, %ymm6
	vpaddw	%ymm1, %ymm6, %ymm6
	vpaddw	%ymm6, %ymm2, %ymm2
	vmovdqu	1344(%rax), %ymm6
	vpsrlw	$8, %ymm2, %ymm2
	vpand	%ymm0, %ymm2, %ymm2
	vpackuswb	%ymm2, %ymm5, %ymm2
	vmovdqu	2368(%rax), %ymm5
	vpaddw	320(%rax), %ymm5, %ymm5
	vpermq	$216, %ymm2, %ymm2
	vmovdqu	%ymm2, 128(%rcx)
	vmovdqu	1856(%rax), %ymm2
	vpaddw	832(%rax), %ymm2, %ymm2
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsllw	$1, %ymm6, %ymm5
	vpaddw	%ymm6, %ymm5, %ymm5
	vmovdqu	2400(%rax), %ymm6
	vpaddw	352(%rax), %ymm6, %ymm6
	vpsllw	$1, %ymm5, %ymm5
	vpaddw	%ymm1, %ymm5, %ymm5
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm5
	vmovdqu	1888(%rax), %ymm2
	vpaddw	864(%rax), %ymm2, %ymm2
	vpand	%ymm0, %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsllw	$1, %ymm7, %ymm6
	vpaddw	%ymm7, %ymm6, %ymm6
	vpsllw	$1, %ymm6, %ymm6
	vpaddw	%ymm1, %ymm6, %ymm6
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm2
	vpand	%ymm0, %ymm2, %ymm2
	vpackuswb	%ymm2, %ymm5, %ymm2
	vpermq	$216, %ymm2, %ymm2
	vmovdqu	%ymm2, 160(%rcx)
	vmovdqu	896(%rax), %ymm2
	vpaddw	1920(%rax), %ymm2, %ymm2
	vmovdqu	1408(%rax), %ymm6
	vmovdqu	384(%rax), %ymm5
	vpaddw	2432(%rax), %ymm5, %ymm5
	vpsllw	$2, %ymm2, %ymm2
	vmovdqu	1440(%rax), %ymm7
	movzwl	1504(%rax), %edx
	movzwl	2528(%rax), %r8d
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsllw	$1, %ymm6, %ymm5
	addw	480(%rax), %r8w
	movzwl	2016(%rax), %ebx
	vpaddw	%ymm6, %ymm5, %ymm5
	vmovdqu	416(%rax), %ymm6
	leal	(%rdx,%rdx,2), %edx
	addw	992(%rax), %bx
	vpsllw	$1, %ymm5, %ymm5
	vpaddw	2464(%rax), %ymm6, %ymm6
	leal	128(%r8,%rdx,2), %edx
	movzwl	482(%rax), %r8d
	vpaddw	%ymm1, %ymm5, %ymm5
	leal	(%rdx,%rbx,4), %r15d
	movzwl	1506(%rax), %edx
	addw	2530(%rax), %r8w
	vpaddw	%ymm5, %ymm2, %ymm2
	vpsrlw	$8, %ymm2, %ymm5
	vmovdqu	928(%rax), %ymm2
	leal	(%rdx,%rdx,2), %edx
	vpaddw	1952(%rax), %ymm2, %ymm2
	vpand	%ymm0, %ymm5, %ymm5
	leal	128(%r8,%rdx,2), %edx
	movzwl	994(%rax), %r8d
	addw	2018(%rax), %r8w
	vpsllw	$2, %ymm2, %ymm2
	leal	(%rdx,%r8,4), %r8d
	vpaddw	%ymm6, %ymm2, %ymm2
	vpsllw	$1, %ymm7, %ymm6
	vpaddw	%ymm7, %ymm6, %ymm6
	vmovdqu	1488(%rax), %xmm7
	vpsllw	$1, %ymm6, %ymm6
	vpaddw	%ymm1, %ymm6, %ymm6
	vpaddw	%ymm6, %ymm2, %ymm2
	vmovdqu	1472(%rax), %xmm6
	vpsrlw	$8, %ymm2, %ymm2
	vpand	%ymm0, %ymm2, %ymm2
	vpackuswb	%ymm2, %ymm5, %ymm2
	vmovdqu	448(%rax), %xmm5
	vpaddw	2496(%rax), %xmm5, %xmm5
	vpermq	$216, %ymm2, %ymm2
	vmovdqu	%ymm2, 192(%rcx)
	vmovdqu	960(%rax), %xmm2
	vpaddw	1984(%rax), %xmm2, %xmm2
	vpsllw	$2, %xmm2, %xmm2
	vpaddw	%xmm5, %xmm2, %xmm2
	vpsllw	$1, %xmm6, %xmm5
	vpaddw	%xmm6, %xmm5, %xmm5
	vpsllw	$1, %xmm5, %xmm5
	vpaddw	%xmm4, %xmm5, %xmm5
	vpaddw	%xmm5, %xmm2, %xmm2
	vmovdqu	464(%rax), %xmm5
	vpaddw	2512(%rax), %xmm5, %xmm5
	vpsrlw	$8, %xmm2, %xmm6
	vmovdqu	976(%rax), %xmm2
	vpaddw	2000(%rax), %xmm2, %xmm2
	vpsllw	$2, %xmm2, %xmm2
	vpaddw	%xmm5, %xmm2, %xmm2
	vpsllw	$1, %xmm7, %xmm5
	vpaddw	%xmm7, %xmm5, %xmm5
	vpsllw	$1, %xmm5, %xmm5
	vpaddw	%xmm4, %xmm5, %xmm5
	vpaddw	%xmm5, %xmm2, %xmm2
	vpand	%xmm3, %xmm6, %xmm5
	vpsrlw	$8, %xmm2, %xmm2
	vpand	%xmm3, %xmm2, %xmm2
	vpackuswb	%xmm2, %xmm5, %xmm2
	vmovdqu	%xmm2, 224(%rcx)
	movzwl	2532(%rax), %r9d
	movzwl	1508(%rax), %edx
	addw	484(%rax), %r9w
	movzwl	2534(%rax), %r10d
	leal	(%rdx,%rdx,2), %edx
	addw	486(%rax), %r10w
	movzwl	2536(%rax), %r11d
	leal	128(%r9,%rdx,2), %edx
	movzwl	996(%rax), %r9d
	addw	2020(%rax), %r9w
	leal	(%rdx,%r9,4), %r9d
	movzwl	1510(%rax), %edx
	addw	488(%rax), %r11w
	movzwl	2538(%rax), %r12d
	addw	490(%rax), %r12w
	leal	(%rdx,%rdx,2), %edx
	movzwl	2540(%rax), %r13d
	addw	492(%rax), %r13w
	leal	128(%r10,%rdx,2), %edx
	movzwl	2022(%rax), %r10d
	addw	998(%rax), %r10w
	leal	(%rdx,%r10,4), %r10d
	movzwl	1512(%rax), %edx
	movzwl	2542(%rax), %r14d
	addw	494(%rax), %r14w
	leal	(%rdx,%rdx,2), %edx
	leal	128(%r11,%rdx,2), %edx
	movzwl	2024(%rax), %r11d
	addw	1000(%rax), %r11w
	leal	(%rdx,%r11,4), %r11d
	movzwl	1514(%rax), %edx
	leal	(%rdx,%rdx,2), %edx
	leal	128(%r12,%rdx,2), %edx
	movzwl	2026(%rax), %r12d
	addw	1002(%rax), %r12w
	leal	(%rdx,%r12,4), %r12d
	movzwl	1516(%rax), %edx
	leal	(%rdx,%rdx,2), %edx
	leal	128(%r13,%rdx,2), %edx
	movzwl	2028(%rax), %r13d
	addw	1004(%rax), %r13w
	leal	(%rdx,%r13,4), %r13d
	movzwl	1518(%rax), %edx
	movl	%r13d, %ebx
	leal	(%rdx,%rdx,2), %edx
	movzbl	%bh, %ebx
	leal	128(%r14,%rdx,2), %r14d
	movzwl	2030(%rax), %edx
	addw	1006(%rax), %dx
	leal	(%r14,%rdx,4), %edx
	andl	$65280, %edx
	orq	%rbx, %rdx
	movl	%r12d, %ebx
	movzbl	%bh, %ebx
	salq	$8, %rdx
	orq	%rbx, %rdx
	movl	%r11d, %ebx
	movzbl	%bh, %ebx
	salq	$8, %rdx
	orq	%rbx, %rdx
	movl	%r10d, %ebx
	movzbl	%bh, %ebx
	salq	$8, %rdx
	orq	%rbx, %rdx
	movl	%r9d, %ebx
	movzbl	%bh, %ebx
	salq	$8, %rdx
	orq	%rbx, %rdx
	movl	%r8d, %ebx
	movzwl	2544(%rax), %r8d
	movzbl	%bh, %ebx
	salq	$8, %rdx
	orq	%rbx, %rdx
	movl	%r15d, %ebx
	movzbl	%bh, %ebx
	salq	$8, %rdx
	orq	%rbx, %rdx
	movq	%rdx, 240(%rcx)
	addw	496(%rax), %r8w
	movzwl	1520(%rax), %edx
	movzwl	2032(%rax), %ebx
	addw	1008(%rax), %bx
	movzwl	2548(%rax), %r9d
	leal	(%rdx,%rdx,2), %edx
	leal	128(%r8,%rdx,2), %edx
	movzwl	2546(%rax), %r8d
	addw	498(%rax), %r8w
	addq	$512, %rax
	leal	(%rdx,%rbx,4), %r15d
	movzwl	1010(%rax), %edx
	addw	-12(%rax), %r9w
	addq	$256, %rcx
	leal	(%rdx,%rdx,2), %edx
	leal	128(%r8,%rdx,2), %edx
	movzwl	1522(%rax), %r8d
	addw	498(%rax), %r8w
	leal	(%rdx,%r8,4), %r8d
	movzwl	1012(%rax), %edx
	leal	(%rdx,%rdx,2), %edx
	leal	128(%r9,%rdx,2), %edx
	movzwl	1524(%rax), %r9d
	addw	500(%rax), %r9w
	leal	(%rdx,%r9,4), %r10d
	movzwl	1014(%rax), %edx
	movzwl	-10(%rax), %r9d
	addw	2038(%rax), %r9w
	movl	%r10d, %ebx
	leal	(%rdx,%rdx,2), %edx
	movzbl	%bh, %ebx
	leal	128(%r9,%rdx,2), %r9d
	movzwl	502(%rax), %edx
	addw	1526(%rax), %dx
	leal	(%r9,%rdx,4), %edx
	andl	$65280, %edx
	orl	%ebx, %edx
	movl	%r8d, %ebx
	movzbl	%bh, %ebx
	sall	$8, %edx
	orl	%ebx, %edx
	movl	%r15d, %ebx
	movzbl	%bh, %ebx
	sall	$8, %edx
	orl	%ebx, %edx
	movl	%edx, -8(%rcx)
	cmpq	%rax, %rdi
	jne	.L418
	addq	$512, %rsi
	movl	$2, %edi
	xorl	%ecx, %ecx
	movabsq	$907216921657846801, %r8
.L420:
	movq	%rdi, %rax
	mulq	%r8
	movq	%rdi, %rax
	subq	%rdx, %rax
	shrq	%rax
	addq	%rdx, %rax
	shrq	$5, %rax
	movq	%rax, %rdx
	salq	$4, %rdx
	subq	%rax, %rdx
	leaq	(%rax,%rdx,4), %rdx
	movq	%rdi, %rax
	subq	%rdx, %rax
	addq	$2, %rax
.L419:
	movq	%rcx, %rdx
	salq	$5, %rdx
	subq	%rcx, %rdx
	movzbl	(%rsi,%rax), %ecx
	addq	$61, %rax
	addq	%rdx, %rcx
	cmpq	$253, %rax
	jbe	.L419
	addq	$1, %rdi
	addq	$256, %rsi
	cmpq	$254, %rdi
	jne	.L420
	vzeroupper
	movq	%rcx, %rax
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
	.size	lhw_score_soften_v3, .-lhw_score_soften_v3
	.p2align 4
	.globl	lhw_score_path_v3
	.type	lhw_score_path_v3, @function
lhw_score_path_v3:
	endbr64
	pushq	%rbp
	movq	%rdx, %rax
	vpcmpeqd	%ymm0, %ymm0, %ymm0
	movq	%rsi, %rdx
	movq	%rsp, %rbp
	pushq	%r15
	pushq	%r14
	pushq	%r13
	pushq	%r12
	movq	%rsi, %r12
	leaq	1048576(%rsi), %rsi
	pushq	%rbx
	movq	%rdi, %rbx
	subq	$8, %rsp
	movl	%r8d, -24(%rsp)
	.p2align 5
	.p2align 4
	.p2align 3
.L427:
	vmovdqu	%ymm0, (%rdx)
	addq	$64, %rdx
	vmovdqu	%ymm0, -32(%rdx)
	cmpq	%rsi, %rdx
	jne	.L427
	movl	%ecx, %edx
	movl	$1, %esi
	movq	%rsp, %r11
	movq	$-1, 24(%rax)
	movq	%rdx, 8(%rax)
	vmovdqa	.LC28(%rip), %xmm1
	movq	$-1, 16(%rax)
	movq	$0, -32(%rsp)
	movl	$0, (%r12,%rdx,4)
	.p2align 4
	.p2align 3
.L445:
	leaq	(%rax,%rsi,8), %rcx
	movq	%rdx, %r13
	movq	%rsi, %r9
	movl	%edx, -20(%rsp)
	movq	(%rcx), %r10
	shrq	$32, %r13
	movq	$-1, (%rcx)
	movl	%edx, %ecx
	leaq	(%r12,%rcx,4), %r15
	movl	%r13d, %r14d
	subq	$1, %r9
	jne	.L428
	cmpl	%r13d, (%r15)
	jnb	.L467
.L430:
	movl	-24(%rsp), %eax
	movq	-32(%rsp), %rbx
	movl	(%r12,%rax,4), %eax
	salq	$32, %rax
	orq	%rbx, %rax
.L426:
	vzeroupper
	addq	$8, %rsp
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	ret
	.p2align 4,,10
	.p2align 3
.L467:
	addq	$1, -32(%rsp)
	cmpl	%edx, -24(%rsp)
	je	.L430
.L437:
	vpbroadcastd	-20(%rsp), %xmm0
	leaq	-16(%rsp), %rdi
	movq	%r9, %rsi
	vpaddd	%xmm1, %xmm0, %xmm0
	vmovdqa	%xmm0, -16(%rsp)
.L443:
	movl	(%rdi), %r8d
	movzbl	(%rbx,%r8), %edx
	testb	%dl, %dl
	je	.L439
	movzbl	%dl, %ecx
	leaq	(%r12,%r8,4), %rdx
	addl	%r14d, %ecx
	cmpl	(%rdx), %ecx
	jb	.L468
.L439:
	addq	$4, %rdi
	cmpq	%r11, %rdi
	jne	.L443
	testq	%rsi, %rsi
	je	.L430
.L433:
	movq	8(%rax), %rdx
	jmp	.L445
	.p2align 4,,10
	.p2align 3
.L468:
	movl	%ecx, (%rdx)
	leaq	1(%rsi), %r10
	salq	$32, %rcx
	addq	$2, %rsi
	orq	%r8, %rcx
	leaq	0(,%rsi,8), %r8
	movq	$-1, (%rax,%rsi,8)
	movq	%r10, %rdx
	leaq	-8(%rax,%r8), %r8
	cmpq	$1, %r10
	ja	.L440
	jmp	.L441
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L442:
	movq	%rsi, (%r8)
	cmpq	$1, %rdx
	je	.L448
.L440:
	movq	%rdx, %r8
	shrq	%rdx
	leaq	(%rax,%rdx,8), %r9
	leaq	(%rax,%r8,8), %r8
	movq	(%r9), %rsi
	cmpq	%rsi, %rcx
	jb	.L442
.L441:
	movq	%rcx, (%r8)
	movq	%r10, %rsi
	jmp	.L439
	.p2align 4,,10
	.p2align 3
.L428:
	movl	$2, %edx
	movl	$1, %ecx
	cmpq	$1, %r9
	jne	.L431
	jmp	.L469
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L471:
	movq	%rdx, (%r8)
	leaq	(%rcx,%rcx), %rdx
	cmpq	%rdx, %r9
	jb	.L470
.L431:
	movq	(%rax,%rdx,8), %rdi
	movq	%rcx, %r8
	cmpq	%rdi, 8(%rax,%rdx,8)
	movq	%rdx, %rcx
	adcq	$0, %rcx
	leaq	(%rax,%r8,8), %r8
	leaq	(%rax,%rcx,8), %rdi
	movq	(%rdi), %rdx
	cmpq	%r10, %rdx
	jb	.L471
	movq	%r10, (%r8)
	cmpl	%r13d, (%r15)
	jnb	.L472
.L435:
	movq	%r9, %rsi
	jmp	.L433
	.p2align 4,,10
	.p2align 3
.L448:
	movq	%r9, %r8
	movq	%r10, %rsi
	movq	%rcx, (%r8)
	jmp	.L439
	.p2align 4,,10
	.p2align 3
.L470:
	movq	%rdi, %r8
	movq	%r10, (%r8)
	cmpl	%r13d, (%r15)
	jb	.L435
.L472:
	addq	$1, -32(%rsp)
	movl	-20(%rsp), %ecx
	cmpl	%ecx, -24(%rsp)
	je	.L430
	addq	$5, %rsi
	cmpq	$65536, %rsi
	jbe	.L437
	xorl	%eax, %eax
	jmp	.L426
.L469:
	movq	%r10, 8(%rax)
	movl	$1, %esi
	cmpl	%r13d, (%r15)
	jb	.L433
	addq	$1, -32(%rsp)
	movl	-20(%rsp), %esi
	cmpl	%esi, -24(%rsp)
	jne	.L437
	jmp	.L430
	.size	lhw_score_path_v3, .-lhw_score_path_v3
	.p2align 4
	.globl	lhw_score_wide_v3
	.type	lhw_score_wide_v3, @function
lhw_score_wide_v3:
	endbr64
	pushq	%rbp
	movq	%rdi, %rax
	movabsq	$-7046029254386353083, %r9
	movabsq	$1028001813962170200, %rdx
	movq	%rax, %rcx
	addq	%rdi, %r9
	vxorps	%xmm3, %xmm3, %xmm3
	movabsq	$-4658895280553007687, %r11
	movabsq	$-7723592293110705685, %r10
	negq	%rcx
	movq	%rsp, %rbp
	pushq	%rbx
	movq	%rsi, %rbx
	leaq	(%rdx,%rcx,8), %r8
	movabsq	$-7046029254386353131, %rsi
	addq	%rdi, %rsi
	andq	$-32, %rsp
	subq	$264, %rsp
	leaq	-120(%rsp), %rdi
	addq	%rdi, %r8
	vmovsd	.LC29(%rip), %xmm2
	vmovsd	.LC30(%rip), %xmm1
	.p2align 4
	.p2align 3
.L474:
	movq	%rsi, %rcx
	shrq	$30, %rcx
	xorq	%rsi, %rcx
	imulq	%r11, %rcx
	movq	%rcx, %rdx
	shrq	$27, %rdx
	xorq	%rcx, %rdx
	imulq	%r10, %rdx
	movq	%rdx, %rcx
	shrq	$31, %rcx
	xorq	%rcx, %rdx
	shrq	$11, %rdx
	vcvtsi2sdq	%rdx, %xmm3, %xmm0
	vmulsd	%xmm2, %xmm0, %xmm0
	vaddsd	%xmm1, %xmm0, %xmm0
	vmovsd	%xmm0, (%r8,%rsi,8)
	addq	$1, %rsi
	cmpq	%rsi, %r9
	jne	.L474
	vmovapd	-120(%rsp), %ymm4
	vmovapd	-88(%rsp), %ymm3
	vmovapd	-56(%rsp), %ymm2
	vmovapd	-24(%rsp), %ymm13
	vmovapd	8(%rsp), %ymm12
	vmovapd	40(%rsp), %ymm11
	vmovapd	72(%rsp), %ymm10
	vmovapd	104(%rsp), %ymm9
	vmovapd	136(%rsp), %ymm8
	vmovapd	168(%rsp), %ymm7
	vmovapd	200(%rsp), %ymm6
	vmovapd	232(%rsp), %ymm5
	testq	%rbx, %rbx
	je	.L475
	vbroadcastsd	.LC32(%rip), %ymm1
	xorl	%edx, %edx
	vbroadcastsd	.LC34(%rip), %ymm0
	.p2align 4
	.p2align 3
.L476:
	vfmadd132pd	%ymm1, %ymm4, %ymm4
	vfmadd132pd	%ymm1, %ymm3, %ymm3
	addq	$1, %rdx
	vfmadd132pd	%ymm1, %ymm2, %ymm2
	vfmadd132pd	%ymm1, %ymm13, %ymm13
	vfmadd132pd	%ymm1, %ymm12, %ymm12
	vfmadd132pd	%ymm1, %ymm11, %ymm11
	vfmadd132pd	%ymm1, %ymm10, %ymm10
	vfmadd132pd	%ymm1, %ymm9, %ymm9
	vfmadd132pd	%ymm1, %ymm8, %ymm8
	vfmadd132pd	%ymm1, %ymm7, %ymm7
	vfmadd132pd	%ymm1, %ymm6, %ymm6
	vfmadd132pd	%ymm1, %ymm5, %ymm5
	vfmadd132pd	%ymm0, %ymm4, %ymm4
	vfmadd132pd	%ymm0, %ymm3, %ymm3
	vfmadd132pd	%ymm0, %ymm2, %ymm2
	vfmadd132pd	%ymm0, %ymm13, %ymm13
	vfmadd132pd	%ymm0, %ymm12, %ymm12
	vfmadd132pd	%ymm0, %ymm11, %ymm11
	vfmadd132pd	%ymm0, %ymm10, %ymm10
	vfmadd132pd	%ymm0, %ymm9, %ymm9
	vfmadd132pd	%ymm0, %ymm8, %ymm8
	vfmadd132pd	%ymm0, %ymm7, %ymm7
	vfmadd132pd	%ymm0, %ymm6, %ymm6
	vfmadd132pd	%ymm0, %ymm5, %ymm5
	cmpq	%rdx, %rbx
	jne	.L476
.L475:
	vmovapd	%ymm4, -120(%rsp)
	leaq	264(%rsp), %r9
	movabsq	$-7046029254386353131, %r8
	movabsq	$-4658895280553007687, %rsi
	vmovapd	%ymm3, -88(%rsp)
	movabsq	$-7723592293110705685, %rcx
	vmovapd	%ymm2, -56(%rsp)
	vmovapd	%ymm13, -24(%rsp)
	vmovapd	%ymm12, 8(%rsp)
	vmovapd	%ymm11, 40(%rsp)
	vmovapd	%ymm10, 72(%rsp)
	vmovapd	%ymm9, 104(%rsp)
	vmovapd	%ymm8, 136(%rsp)
	vmovapd	%ymm7, 168(%rsp)
	vmovapd	%ymm6, 200(%rsp)
	vmovapd	%ymm5, 232(%rsp)
	.p2align 6
	.p2align 4
	.p2align 3
.L477:
	xorq	(%rdi), %rax
	addq	$8, %rdi
	leaq	(%rax,%r8), %rdx
	movq	%rdx, %rax
	shrq	$30, %rax
	xorq	%rdx, %rax
	imulq	%rsi, %rax
	movq	%rax, %rdx
	shrq	$27, %rdx
	xorq	%rax, %rdx
	imulq	%rcx, %rdx
	movq	%rdx, %rax
	shrq	$31, %rax
	xorq	%rdx, %rax
	cmpq	%rdi, %r9
	jne	.L477
	vzeroupper
	movq	-8(%rbp), %rbx
	leave
	ret
	.size	lhw_score_wide_v3, .-lhw_score_wide_v3
	.p2align 4
	.globl	lhw_score_trace_v3
	.type	lhw_score_trace_v3, @function
lhw_score_trace_v3:
	endbr64
	pushq	%r15
	vxorps	%xmm0, %xmm0, %xmm0
	vmovss	.LC46(%rip), %xmm7
	xorl	%edx, %edx
	pushq	%r14
	movq	%rdi, %r9
	movq	%rsi, %r8
	xorl	%eax, %eax
	pushq	%rbx
	vmovaps	%xmm0, %xmm14
.L486:
	vmovss	.LC61(%rip), %xmm4
	movq	%rdx, %r10
	xorl	%ecx, %ecx
	vxorps	%xmm8, %xmm8, %xmm8
	salq	$8, %r10
	vsubss	%xmm0, %xmm4, %xmm0
	vmulss	.LC48(%rip), %xmm0, %xmm0
	addq	%r8, %r10
	vsubss	.LC42(%rip), %xmm0, %xmm4
	vmulss	%xmm4, %xmm4, %xmm3
	vmovss	%xmm4, -8(%rsp)
	vmovss	%xmm3, -4(%rsp)
	.p2align 4
	.p2align 3
.L510:
	vmovss	.LC38(%rip), %xmm6
	vsubss	.LC47(%rip), %xmm8, %xmm1
	vxorps	%xmm12, %xmm12, %xmm12
	movl	$0x3f800000, -40(%rsp)
	vmulss	.LC48(%rip), %xmm1, %xmm1
	vmovss	.LC45(%rip), %xmm4
	movl	$4, %r15d
	vmovss	%xmm12, -52(%rsp)
	vdivss	%xmm7, %xmm6, %xmm0
	vmovss	.LC44(%rip), %xmm6
	vmovss	%xmm12, -48(%rsp)
	leaq	768(%r9), %rdi
	vmovss	%xmm12, -44(%rsp)
	vmulss	-8(%rsp), %xmm0, %xmm15
	vmulss	.LC50(%rip), %xmm0, %xmm8
	vmulss	%xmm0, %xmm1, %xmm11
.L487:
	vmovss	.LC35(%rip), %xmm2
	movq	%r9, %r14
	movq	%r9, %r11
	xorl	%ebx, %ebx
	movl	$24, %esi
	.p2align 4
	.p2align 3
.L490:
	vmovss	(%r11), %xmm3
	vmovss	4(%r11), %xmm5
	vmovss	8(%r11), %xmm0
	vsubss	%xmm12, %xmm3, %xmm3
	vsubss	%xmm6, %xmm5, %xmm5
	vsubss	%xmm4, %xmm0, %xmm0
	vmulss	%xmm15, %xmm5, %xmm7
	vmulss	%xmm3, %xmm11, %xmm1
	vaddss	%xmm7, %xmm1, %xmm1
	vmulss	%xmm8, %xmm0, %xmm7
	vaddss	%xmm7, %xmm1, %xmm1
	vcomiss	%xmm1, %xmm14
	jnb	.L488
	vmulss	%xmm3, %xmm3, %xmm3
	vmovss	12(%r11), %xmm13
	vmulss	%xmm5, %xmm5, %xmm5
	vmulss	%xmm0, %xmm0, %xmm0
	vmulss	%xmm13, %xmm13, %xmm13
	vaddss	%xmm5, %xmm3, %xmm3
	vaddss	%xmm0, %xmm3, %xmm0
	vmulss	%xmm1, %xmm1, %xmm3
	vsubss	%xmm3, %xmm0, %xmm0
	vsubss	%xmm0, %xmm13, %xmm13
	vcomiss	%xmm13, %xmm14
	jnb	.L488
	vsqrtss	%xmm13, %xmm13, %xmm13
	vsubss	%xmm13, %xmm1, %xmm1
	vcomiss	.LC51(%rip), %xmm1
	jbe	.L488
	vcomiss	%xmm1, %xmm2
	vminss	%xmm2, %xmm1, %xmm2
	cmova	%rbx, %rsi
.L488:
	addl	$1, %ebx
	addq	$32, %r11
	cmpl	$24, %ebx
	jne	.L490
	vcomiss	%xmm15, %xmm14
	vmovss	.LC35(%rip), %xmm0
	jbe	.L491
	vxorps	.LC52(%rip), %xmm6, %xmm0
	vdivss	%xmm15, %xmm0, %xmm0
.L491:
	vcomiss	%xmm0, %xmm2
	jbe	.L527
	vmulss	%xmm15, %xmm0, %xmm2
	vmovss	.LC36(%rip), %xmm9
	vxorps	%xmm5, %xmm5, %xmm5
	vmovss	.LC38(%rip), %xmm3
	vmulss	%xmm11, %xmm0, %xmm1
	vmulss	%xmm8, %xmm0, %xmm0
	vaddss	%xmm6, %xmm2, %xmm6
	vaddss	.LC51(%rip), %xmm6, %xmm6
	vaddss	%xmm12, %xmm1, %xmm1
	vaddss	%xmm4, %xmm0, %xmm2
	vaddss	.LC53(%rip), %xmm1, %xmm0
	vaddss	%xmm14, %xmm1, %xmm12
	vmovaps	%xmm5, %xmm1
	vcvttss2sil	%xmm0, %esi
	vaddss	.LC53(%rip), %xmm2, %xmm0
	vaddss	%xmm14, %xmm2, %xmm4
	vcvttss2sil	%xmm0, %r11d
	vmovaps	%xmm9, %xmm0
	xorl	%r11d, %esi
	andl	$1, %esi
	jne	.L495
	vmovss	.LC39(%rip), %xmm2
	vmovss	%xmm2, -36(%rsp)
	vmovss	%xmm2, -32(%rsp)
	vmovss	.LC40(%rip), %xmm2
	vmovss	%xmm2, -28(%rsp)
	vmovss	.LC41(%rip), %xmm2
.L531:
	vmovss	.LC54(%rip), %xmm13
	vmovss	.LC55(%rip), %xmm10
	vmovss	%xmm2, -24(%rsp)
	vmovss	%xmm5, -20(%rsp)
	vmovss	%xmm3, -16(%rsp)
	vmovss	%xmm1, -12(%rsp)
	.p2align 4
	.p2align 3
.L502:
	vmovss	(%r14), %xmm5
	vmovss	4(%r14), %xmm3
	vmovss	8(%r14), %xmm1
	vsubss	%xmm12, %xmm5, %xmm5
	vsubss	%xmm6, %xmm3, %xmm3
	vsubss	%xmm4, %xmm1, %xmm1
	vmulss	%xmm13, %xmm5, %xmm7
	vmulss	%xmm9, %xmm3, %xmm2
	vaddss	%xmm2, %xmm7, %xmm2
	vmulss	%xmm10, %xmm1, %xmm7
	vaddss	%xmm7, %xmm2, %xmm2
	vcomiss	%xmm14, %xmm2
	jbe	.L500
	vmulss	%xmm5, %xmm5, %xmm5
	vmovss	12(%r14), %xmm7
	vmulss	%xmm3, %xmm3, %xmm3
	vmulss	%xmm1, %xmm1, %xmm1
	vmulss	%xmm2, %xmm2, %xmm2
	vmulss	%xmm7, %xmm7, %xmm7
	vaddss	%xmm3, %xmm5, %xmm3
	vaddss	%xmm1, %xmm3, %xmm5
	vsubss	%xmm2, %xmm5, %xmm1
	vcomiss	%xmm1, %xmm7
	ja	.L513
.L500:
	addq	$32, %r14
	cmpq	%r14, %rdi
	jne	.L502
	vmulss	.LC40(%rip), %xmm0, %xmm0
	vmovss	-20(%rsp), %xmm5
	vaddss	.LC43(%rip), %xmm0, %xmm0
	vmovss	-16(%rsp), %xmm3
	vmovss	-12(%rsp), %xmm1
.L498:
	vmovss	-40(%rsp), %xmm7
	vmovss	.LC38(%rip), %xmm2
	vmovss	-24(%rsp), %xmm10
	vmulss	%xmm7, %xmm0, %xmm0
	vsubss	%xmm10, %xmm2, %xmm2
	vmulss	%xmm2, %xmm0, %xmm2
	vmulss	-36(%rsp), %xmm2, %xmm0
	vaddss	-52(%rsp), %xmm0, %xmm0
	vmovss	%xmm0, -52(%rsp)
	vmulss	-32(%rsp), %xmm2, %xmm0
	vmulss	-28(%rsp), %xmm2, %xmm2
	vaddss	-48(%rsp), %xmm0, %xmm0
	vaddss	-44(%rsp), %xmm2, %xmm2
	vmovss	%xmm0, -48(%rsp)
	vmulss	%xmm15, %xmm3, %xmm0
	vmovss	%xmm2, -44(%rsp)
	vmulss	%xmm5, %xmm11, %xmm2
	vaddss	%xmm0, %xmm2, %xmm0
	vmulss	%xmm8, %xmm1, %xmm2
	vaddss	%xmm2, %xmm0, %xmm0
	vaddss	%xmm0, %xmm0, %xmm0
	vmulss	%xmm5, %xmm0, %xmm2
	vsubss	%xmm2, %xmm11, %xmm11
	vmulss	%xmm3, %xmm0, %xmm2
	vmulss	%xmm1, %xmm0, %xmm0
	vsubss	%xmm2, %xmm15, %xmm15
	vsubss	%xmm0, %xmm8, %xmm8
	subl	$1, %r15d
	je	.L499
	vmulss	%xmm10, %xmm7, %xmm2
	vcomiss	.LC59(%rip), %xmm2
	vmovss	%xmm2, -40(%rsp)
	ja	.L487
	.p2align 4
	.p2align 3
.L499:
	vmovss	-52(%rsp), %xmm6
	vcomiss	.LC38(%rip), %xmm6
	movl	$16711680, %esi
	jnb	.L505
	vmulss	.LC60(%rip), %xmm6, %xmm1
	vcvttss2siq	%xmm1, %rsi
	sall	$16, %esi
.L505:
	vmovss	-48(%rsp), %xmm4
	vcomiss	.LC38(%rip), %xmm4
	movl	$65280, %edi
	jnb	.L506
	vmulss	.LC60(%rip), %xmm4, %xmm15
	vcvttss2siq	%xmm15, %rdi
	sall	$8, %edi
.L506:
	orl	%edi, %esi
	vmovss	-44(%rsp), %xmm6
	vcomiss	.LC38(%rip), %xmm6
	movl	$255, %edi
	jnb	.L507
	vmulss	.LC60(%rip), %xmm6, %xmm0
	vcvttss2siq	%xmm0, %rdi
.L507:
	orl	%edi, %esi
	movl	%esi, (%r10,%rcx,4)
	xorq	%rsi, %rax
	addq	$1, %rcx
	movabsq	$1099511628211, %rsi
	imulq	%rsi, %rax
	cmpq	$64, %rcx
	je	.L533
	vxorps	%xmm4, %xmm4, %xmm4
	vcvtsi2ssl	%ecx, %xmm4, %xmm8
	vsubss	.LC47(%rip), %xmm8, %xmm7
	vmulss	.LC48(%rip), %xmm7, %xmm7
	vmulss	%xmm7, %xmm7, %xmm7
	vaddss	-4(%rsp), %xmm7, %xmm7
	vaddss	.LC49(%rip), %xmm7, %xmm7
	vsqrtss	%xmm7, %xmm7, %xmm7
	jmp	.L510
	.p2align 4,,10
	.p2align 3
.L527:
	cmpl	$23, %esi
	ja	.L497
	vmulss	%xmm2, %xmm11, %xmm0
	salq	$5, %rsi
	vmovss	.LC54(%rip), %xmm13
	vmovss	.LC36(%rip), %xmm9
	vmulss	%xmm2, %xmm15, %xmm7
	addq	%r9, %rsi
	vmovss	.LC55(%rip), %xmm10
	vmulss	%xmm2, %xmm8, %xmm2
	vaddss	%xmm12, %xmm0, %xmm12
	vsubss	(%rsi), %xmm12, %xmm1
	vaddss	%xmm6, %xmm7, %xmm7
	vmovss	.LC38(%rip), %xmm6
	vdivss	12(%rsi), %xmm6, %xmm0
	vmovss	16(%rsi), %xmm6
	vaddss	%xmm4, %xmm2, %xmm2
	vmovss	20(%rsi), %xmm4
	vmulss	%xmm0, %xmm1, %xmm5
	vsubss	4(%rsi), %xmm7, %xmm1
	vmovss	%xmm6, -36(%rsp)
	vmovss	24(%rsi), %xmm6
	vmovss	%xmm4, -32(%rsp)
	vmovss	28(%rsi), %xmm4
	vmovss	%xmm6, -28(%rsp)
	vmulss	%xmm0, %xmm1, %xmm3
	vsubss	8(%rsi), %xmm2, %xmm1
	vmovss	%xmm4, -24(%rsp)
	vmulss	.LC51(%rip), %xmm3, %xmm6
	vmulss	%xmm13, %xmm5, %xmm4
	vmulss	%xmm0, %xmm1, %xmm1
	vmulss	%xmm9, %xmm3, %xmm0
	vaddss	%xmm7, %xmm6, %xmm6
	vaddss	%xmm0, %xmm4, %xmm4
	vmulss	%xmm10, %xmm1, %xmm0
	vaddss	%xmm0, %xmm4, %xmm0
	vmulss	.LC51(%rip), %xmm5, %xmm4
	vcomiss	%xmm14, %xmm0
	vaddss	%xmm12, %xmm4, %xmm12
	vmulss	.LC51(%rip), %xmm1, %xmm4
	vaddss	%xmm2, %xmm4, %xmm4
	ja	.L529
.L532:
	vmovss	.LC43(%rip), %xmm0
	jmp	.L498
	.p2align 4,,10
	.p2align 3
.L513:
	vmovss	-20(%rsp), %xmm5
	vmovss	-16(%rsp), %xmm3
	vmovss	-12(%rsp), %xmm1
	jmp	.L532
.L495:
	vmovss	.LC41(%rip), %xmm2
	movl	$0x3e800000, -28(%rsp)
	vmovss	%xmm2, -36(%rsp)
	vmovss	%xmm2, -32(%rsp)
	jmp	.L531
.L529:
	vmovss	%xmm5, -20(%rsp)
	vmovss	%xmm3, -16(%rsp)
	vmovss	%xmm1, -12(%rsp)
	jmp	.L502
.L497:
	vmovss	.LC56(%rip), %xmm1
	vmulss	%xmm1, %xmm15, %xmm0
	vaddss	%xmm1, %xmm0, %xmm0
	vmulss	-40(%rsp), %xmm0, %xmm0
	vmulss	.LC57(%rip), %xmm0, %xmm1
	vaddss	-52(%rsp), %xmm1, %xmm4
	vmulss	.LC58(%rip), %xmm0, %xmm1
	vmovss	%xmm4, -52(%rsp)
	vaddss	-48(%rsp), %xmm1, %xmm4
	vmovss	%xmm4, -48(%rsp)
	vaddss	-44(%rsp), %xmm0, %xmm4
	vmovss	%xmm4, -44(%rsp)
	jmp	.L499
.L533:
	addq	$1, %rdx
	cmpq	$64, %rdx
	je	.L485
	vxorps	%xmm4, %xmm4, %xmm4
	vmovss	.LC61(%rip), %xmm6
	vcvtsi2ssl	%edx, %xmm4, %xmm0
	vsubss	%xmm0, %xmm6, %xmm1
	vmulss	.LC48(%rip), %xmm1, %xmm1
	vsubss	.LC42(%rip), %xmm1, %xmm1
	vmulss	%xmm1, %xmm1, %xmm1
	vaddss	.LC62(%rip), %xmm1, %xmm7
	vaddss	.LC49(%rip), %xmm7, %xmm7
	vsqrtss	%xmm7, %xmm7, %xmm7
	jmp	.L486
.L485:
	popq	%rbx
	popq	%r14
	popq	%r15
	ret
	.size	lhw_score_trace_v3, .-lhw_score_trace_v3
	.p2align 4
	.globl	lhw_score_cycles_v3
	.type	lhw_score_cycles_v3, @function
lhw_score_cycles_v3:
	endbr64
	movq	%rdi, %rsi
	testq	%rdi, %rdi
	je	.L537
	xorl	%ecx, %ecx
	movl	$1, %eax
	movabsq	$-7046029254386353131, %rdx
	.p2align 4
	.p2align 3
.L536:
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	%rdx, %rax
	xorq	%rdx, %rax
	addq	$16, %rcx
	cmpq	%rsi, %rcx
	jb	.L536
	ret
	.p2align 4,,10
	.p2align 3
.L537:
	movl	$1, %eax
	ret
	.size	lhw_score_cycles_v3, .-lhw_score_cycles_v3
	.p2align 4
	.globl	lhw_score_read_v3
	.type	lhw_score_read_v3, @function
lhw_score_read_v3:
	endbr64
	movq	%rsi, %rax
	shrq	$2, %rax
	je	.L539
	subq	$1, %rax
	vpxor	%xmm2, %xmm2, %xmm2
	vmovdqa	%ymm2, %ymm1
	shrq	$2, %rax
	vmovdqa	%ymm2, %ymm3
	vmovdqa	%ymm2, %ymm0
	salq	$7, %rax
	leaq	128(%rdi,%rax), %rax
	.p2align 5
	.p2align 4
	.p2align 3
.L541:
	vpaddq	(%rdi), %ymm0, %ymm0
	vpaddq	32(%rdi), %ymm3, %ymm3
	subq	$-128, %rdi
	vpaddq	-64(%rdi), %ymm1, %ymm1
	vpaddq	-32(%rdi), %ymm2, %ymm2
	cmpq	%rdi, %rax
	jne	.L541
	vpaddq	%ymm2, %ymm1, %ymm1
	vpaddq	%ymm3, %ymm0, %ymm0
	vpaddq	%ymm1, %ymm0, %ymm0
	vextracti128	$0x1, %ymm0, %xmm1
	vpaddq	%xmm0, %xmm1, %xmm0
	vpsrldq	$8, %xmm0, %xmm1
	vpaddq	%xmm1, %xmm0, %xmm0
	vmovq	%xmm0, %rax
	vzeroupper
.L539:
	ret
	.size	lhw_score_read_v3, .-lhw_score_read_v3
	.p2align 4
	.globl	lhw_score_write_v3
	.type	lhw_score_write_v3, @function
lhw_score_write_v3:
	endbr64
	vmovq	%rdx, %xmm1
	shrq	$2, %rsi
	vpbroadcastq	%xmm1, %ymm0
	je	.L553
	subq	$1, %rsi
	shrq	$2, %rsi
	salq	$7, %rsi
	leaq	(%rdi,%rsi), %rax
	.p2align 5
	.p2align 4
	.p2align 3
.L548:
	movq	%rdi, %rdx
	vmovdqa	%ymm0, (%rdi)
	subq	$-128, %rdi
	vmovdqa	%ymm0, -96(%rdi)
	vmovdqa	%ymm0, -64(%rdi)
	vmovdqa	%ymm0, -32(%rdi)
	cmpq	%rax, %rdx
	jne	.L548
.L553:
	vzeroupper
	ret
	.size	lhw_score_write_v3, .-lhw_score_write_v3
	.p2align 4
	.globl	lhw_score_copy_v3
	.type	lhw_score_copy_v3, @function
lhw_score_copy_v3:
	endbr64
	shrq	$2, %rdx
	je	.L561
	subq	$1, %rdx
	shrq	$2, %rdx
	salq	$7, %rdx
	leaq	128(%rsi,%rdx), %rax
	.p2align 6
	.p2align 4
	.p2align 3
.L556:
	vmovdqa	(%rsi), %ymm3
	vmovdqa	32(%rsi), %ymm2
	subq	$-128, %rsi
	subq	$-128, %rdi
	vmovdqa	-64(%rsi), %ymm1
	vmovdqa	-32(%rsi), %ymm0
	vmovdqa	%ymm3, -128(%rdi)
	vmovdqa	%ymm2, -96(%rdi)
	vmovdqa	%ymm1, -64(%rdi)
	vmovdqa	%ymm0, -32(%rdi)
	cmpq	%rax, %rsi
	jne	.L556
	vzeroupper
.L561:
	ret
	.size	lhw_score_copy_v3, .-lhw_score_copy_v3
	.p2align 4
	.globl	lhw_score_walk_v3
	.type	lhw_score_walk_v3, @function
lhw_score_walk_v3:
	endbr64
	movq	%rdi, %rax
	testq	%rsi, %rsi
	je	.L563
	xorl	%edx, %edx
	.p2align 6
	.p2align 4
	.p2align 3
.L564:
	movq	(%rax), %rax
	addq	$8, %rdx
	movq	(%rax), %rax
	movq	(%rax), %rax
	movq	(%rax), %rax
	movq	(%rax), %rax
	movq	(%rax), %rax
	movq	(%rax), %rax
	movq	(%rax), %rax
	cmpq	%rsi, %rdx
	jb	.L564
.L563:
	ret
	.size	lhw_score_walk_v3, .-lhw_score_walk_v3
	.section	.rodata
	.align 32
	.type	_ZZ17lhw_score_sha3_v3E9constants, @object
	.size	_ZZ17lhw_score_sha3_v3E9constants, 192
_ZZ17lhw_score_sha3_v3E9constants:
	.quad	1
	.quad	32898
	.quad	-9223372036854742902
	.quad	-9223372034707259392
	.quad	32907
	.quad	2147483649
	.quad	-9223372034707259263
	.quad	-9223372036854743031
	.quad	138
	.quad	136
	.quad	2147516425
	.quad	2147483658
	.quad	2147516555
	.quad	-9223372036854775669
	.quad	-9223372036854742903
	.quad	-9223372036854743037
	.quad	-9223372036854743038
	.quad	-9223372036854775680
	.quad	32778
	.quad	-9223372034707292150
	.quad	-9223372034707259263
	.quad	-9223372036854742912
	.quad	2147483649
	.quad	-9223372034707259384
	.section	.data.rel.ro,"aw"
	.align 32
	.type	_ZZ20lhw_score_compile_v3E6copies, @object
	.size	_ZZ20lhw_score_compile_v3E6copies, 256
_ZZ20lhw_score_compile_v3E6copies:
	.quad	lhw_score_copy_v3_0
	.quad	lhw_score_copy_v3_1
	.quad	lhw_score_copy_v3_2
	.quad	lhw_score_copy_v3_3
	.quad	lhw_score_copy_v3_4
	.quad	lhw_score_copy_v3_5
	.quad	lhw_score_copy_v3_6
	.quad	lhw_score_copy_v3_7
	.quad	lhw_score_copy_v3_8
	.quad	lhw_score_copy_v3_9
	.quad	lhw_score_copy_v3_10
	.quad	lhw_score_copy_v3_11
	.quad	lhw_score_copy_v3_12
	.quad	lhw_score_copy_v3_13
	.quad	lhw_score_copy_v3_14
	.quad	lhw_score_copy_v3_15
	.quad	lhw_score_copy_v3_16
	.quad	lhw_score_copy_v3_17
	.quad	lhw_score_copy_v3_18
	.quad	lhw_score_copy_v3_19
	.quad	lhw_score_copy_v3_20
	.quad	lhw_score_copy_v3_21
	.quad	lhw_score_copy_v3_22
	.quad	lhw_score_copy_v3_23
	.quad	lhw_score_copy_v3_24
	.quad	lhw_score_copy_v3_25
	.quad	lhw_score_copy_v3_26
	.quad	lhw_score_copy_v3_27
	.quad	lhw_score_copy_v3_28
	.quad	lhw_score_copy_v3_29
	.quad	lhw_score_copy_v3_30
	.quad	lhw_score_copy_v3_31
	.section	.rodata.cst8,"aM",@progbits,8
	.align 8
.LC0:
	.long	1
	.long	0
	.align 8
.LC1:
	.long	1
	.long	1
	.align 8
.LC2:
	.long	1
	.long	2
	.align 8
.LC6:
	.long	2
	.long	1
	.align 8
.LC7:
	.long	0
	.long	1
	.section	.rodata.cst16,"aM",@progbits,16
	.align 16
.LC9:
	.byte	3
	.byte	2
	.byte	1
	.byte	0
	.byte	7
	.byte	6
	.byte	5
	.byte	4
	.byte	11
	.byte	10
	.byte	9
	.byte	8
	.byte	15
	.byte	14
	.byte	13
	.byte	12
	.align 16
.LC10:
	.byte	7
	.byte	6
	.byte	5
	.byte	4
	.byte	3
	.byte	2
	.byte	1
	.byte	0
	.byte	15
	.byte	14
	.byte	13
	.byte	12
	.byte	11
	.byte	10
	.byte	9
	.byte	8
	.align 16
.LC12:
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.align 16
.LC13:
	.byte	1
	.byte	2
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.align 16
.LC14:
	.byte	-128
	.byte	-128
	.byte	1
	.byte	2
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.align 16
.LC15:
	.byte	3
	.byte	-128
	.byte	3
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.align 16
.LC16:
	.byte	-128
	.byte	0
	.byte	-128
	.byte	0
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.align 16
.LC28:
	.long	1
	.long	-1
	.long	512
	.long	-512
	.section	.rodata.cst8
	.align 8
.LC29:
	.long	0
	.long	1017118720
	.align 8
.LC30:
	.long	0
	.long	1071644672
	.align 8
.LC32:
	.long	0
	.long	1062207488
	.align 8
.LC34:
	.long	-8380424
	.long	-1085278207
	.section	.rodata.cst4,"aM",@progbits,4
	.align 4
.LC35:
	.long	1120403456
	.align 4
.LC36:
	.long	1061997773
	.align 4
.LC38:
	.long	1065353216
	.align 4
.LC39:
	.long	1063675494
	.align 4
.LC40:
	.long	1062836634
	.align 4
.LC41:
	.long	1045220557
	.align 4
.LC42:
	.long	1048576000
	.align 4
.LC43:
	.long	1041865114
	.align 4
.LC44:
	.long	1080033280
	.align 4
.LC45:
	.long	-1061158912
	.align 4
.LC46:
	.long	1072553913
	.align 4
.LC47:
	.long	1107034112
	.align 4
.LC48:
	.long	1023410176
	.align 4
.LC49:
	.long	1074790400
	.align 4
.LC50:
	.long	1069547520
	.align 4
.LC51:
	.long	981668463
	.section	.rodata.cst16
	.align 16
.LC52:
	.long	-2147483648
	.long	0
	.long	0
	.long	0
	.section	.rodata.cst4
	.align 4
.LC53:
	.long	1124073472
	.align 4
.LC54:
	.long	1056293519
	.align 4
.LC55:
	.long	-1095216660
	.align 4
.LC56:
	.long	1056964608
	.align 4
.LC57:
	.long	1053609165
	.align 4
.LC58:
	.long	1058642330
	.align 4
.LC59:
	.long	1008981770
	.align 4
.LC60:
	.long	1132396544
	.align 4
.LC61:
	.long	1102839808
	.align 4
.LC62:
	.long	1064833024
	.section	.note.GNU-stack,"",@progbits
	.section	.note.gnu.property,"a"
	.align 8
	.long	1f - 0f
	.long	4f - 1f
	.long	5
0:
	.string	"GNU"
1:
	.align 8
	.long	0xc0000002
	.long	3f - 2f
2:
	.long	0x3
3:
	.align 8
4:
