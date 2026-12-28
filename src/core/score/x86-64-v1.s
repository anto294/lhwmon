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
	jmp	.L61_\copy
	.p2align 4,,10
	.p2align 3
.L73_\copy:
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
	movq	%rbx, %rdi
	xorl	%esi, %esi
	call	_ZN12_GLOBAL__N_110expressionILi0EEEjRN3lhw5score6SourceEi_\copy
	movq	%rbx, %rdi
	movl	%eax, %ebp
	call	_ZN12_GLOBAL__N_18readWordILi0EEEvRN3lhw5score6SourceE_\copy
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
.L153_\copy:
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
	jne	.L153_\copy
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
	je	.L122_\copy
	movq	%rbp, %r8
	movl	$1, %edx
	movl	%r9d, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_19writeTreeILi0EEEjRN3lhw5score6SourceEjj_\copy
	salq	$5, %r8
	subq	%rbp, %r8
	movl	%eax, %ebp
	addq	%r8, %rbp
	jmp	.L122_\copy
	.p2align 4,,10
	.p2align 3
.L127_\copy:
	xorl	%ebp, %ebp
	jmp	.L113_\copy
	.size	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy, .-_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy
	.p2align 4
	.globl	lhw_score_copy_v1_\copy
	.type	lhw_score_copy_v1_\copy, @function
lhw_score_copy_v1_\copy:
	endbr64
	jmp	_ZN12_GLOBAL__N_115compileFunctionILi0EEEmRN3lhw5score6SourceE_\copy
	.size	lhw_score_copy_v1_\copy, .-lhw_score_copy_v1_\copy
	.endr
	.text
	.p2align 4
	.type	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj, @function
_ZN12_GLOBAL__N_17releaseERNS_7MachineEj:
	testl	%esi, %esi
	je	.L11
	pushq	%r12
	movl	%esi, %eax
	pushq	%rbp
	salq	$5, %rax
	pushq	%rbx
	movq	(%rdi), %r12
	movq	%rdi, %rbx
	addq	%r12, %rax
	subl	$1, (%rax)
	jne	.L1
.L16:
	movl	8(%rbx), %edi
	movl	4(%rax), %ecx
	movl	16(%rax), %ebp
	movl	20(%rax), %edx
	movl	%edi, 16(%rax)
	movl	%esi, 8(%rbx)
	cmpl	$1, %ecx
	jbe	.L1
	testl	%edx, %edx
	jne	.L15
.L4:
	testl	%ebp, %ebp
	je	.L1
	movl	%ebp, %esi
	movl	%esi, %eax
	salq	$5, %rax
	addq	%r12, %rax
	subl	$1, (%rax)
	je	.L16
.L1:
	popq	%rbx
	popq	%rbp
	popq	%r12
	ret
	.p2align 4,,10
	.p2align 3
.L15:
	movl	%edx, %esi
	movq	%rbx, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L4
	.p2align 4,,10
	.p2align 3
.L11:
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
	jmp	.L31
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L19:
	addl	$1, %edx
	andl	$8191, %edx
.L31:
	movl	%edx, %eax
	leaq	(%rbx,%rax,8), %rdi
	movl	(%rdi), %eax
	testl	%eax, %eax
	je	.L17
	salq	$5, %rax
	addq	%r10, %rax
	cmpq	8(%rax), %r9
	jne	.L19
	movl	20(%r8), %r12d
	cmpl	%r12d, 20(%rax)
	jne	.L19
	testl	%r12d, %r12d
	je	.L17
	movl	16(%rax), %r14d
	movq	24(%r11), %rsi
	xorl	%eax, %eax
	movl	16(%r8), %r13d
	jmp	.L20
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L21:
	addl	$1, %eax
	cmpl	%eax, %r12d
	je	.L17
.L20:
	leal	0(%r13,%rax), %ebp
	leal	(%r14,%rax), %ecx
	movzbl	(%rsi,%rbp), %ebp
	cmpb	%bpl, (%rsi,%rcx)
	je	.L21
	cmpl	%eax, %r12d
	jne	.L19
.L17:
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
.L33:
	cmpq	%rsi, 16(%rbx,%rax,8)
	setb	%r8b
	xorl	%edx, %edx
	cmpl	%r9d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%r8d, %edx
	addl	%edx, %ebp
	cmpq	$14, %rax
	jne	.L33
	movl	4(%rbx), %r8d
	testl	%r8d, %r8d
	jne	.L34
	movl	%ebp, %eax
	cmpl	%r9d, %ebp
	jnb	.L35
	cmpq	16(%rbx,%rax,8), %rsi
	je	.L76
.L35:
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
	je	.L37
	movq	24(%rsp), %rsi
	movl	20(%rsp), %ecx
	movl	(%rbx), %r9d
	movq	8(%rsp), %r10
	movq	(%rsp), %rdi
.L34:
	cmpl	$13, %r9d
	jbe	.L77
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
	je	.L48
	movl	$7, 0(%rbp)
	xorl	%eax, %eax
	.p2align 6
	.p2align 4
	.p2align 3
.L49:
	movq	72(%rbx,%rax,2), %rdx
	movq	%rdx, 16(%rbp,%rax,2)
	movl	164(%rbx,%rax), %edx
	movl	%edx, 136(%rbp,%rax)
	addq	$4, %rax
	cmpq	$28, %rax
	jne	.L49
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
.L51:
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
.L48:
	movq	72(%rbx), %rdi
	movl	$6, 0(%rbp)
	leaq	16(%r10,%rax), %rdx
	xorl	%eax, %eax
	leaq	80(%r10,%r13), %r9
.L52:
	movdqu	(%r9,%rax), %xmm0
	movups	%xmm0, (%rdx,%rax)
	addq	$16, %rax
	cmpq	$48, %rax
	jne	.L52
	xorl	%eax, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L53:
	movl	168(%rbx,%rax), %edx
	movl	%edx, 136(%rbp,%rax)
	addq	$4, %rax
	cmpq	$28, %rax
	jne	.L53
	movl	$7, (%rbx)
	cmpq	%rdi, %rsi
	jnb	.L78
	movl	$8, %r9d
	movl	$7, %r10d
.L54:
	xorl	%eax, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L55:
	cmpq	%rsi, 16(%rbx,%rax,8)
	setb	%bpl
	xorl	%edx, %edx
	cmpl	%r10d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%ebp, %edx
	addl	%edx, %r8d
	cmpq	$14, %rax
	jne	.L55
	cmpl	%r10d, %r8d
	jnb	.L60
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
.L59:
	movq	16(%rax,%r10,8), %rdx
	subq	$8, %rax
	movq	%rdx, 24(%rax)
	cmpq	%rbp, %rax
	jne	.L59
.L60:
	leal	1(%r8), %r12d
	cmpl	%r9d, %r12d
	jnb	.L58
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
.L61:
	movl	136(%rax,%r10,4), %edx
	subq	$4, %rax
	movl	%edx, 140(%rax)
	cmpq	%rbp, %rax
	jne	.L61
.L58:
	movq	%rsi, 16(%rbx,%r8,8)
	movl	%ecx, 136(%rbx,%r12,4)
	movl	%r9d, (%rbx)
	movq	%rdi, (%r15)
	jmp	.L51
	.p2align 4,,10
	.p2align 3
.L77:
	cmpl	%r9d, %ebp
	jnb	.L39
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
.L40:
	movq	16(%rax,%rdx,8), %rdi
	subq	$8, %rax
	movq	%rdi, 24(%rax)
	cmpq	%r8, %rax
	jne	.L40
	movl	4(%rbx), %edi
	testl	%edi, %edi
	jne	.L79
.L41:
	leal	1(%r9), %r10d
	leal	1(%rbp), %r11d
	cmpl	%r10d, %r11d
	jnb	.L46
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
.L45:
	movl	136(%rax), %edx
	movl	%edx, 136(%rax,%rdi,4)
	subq	$4, %rax
	cmpq	%r8, %rax
	jne	.L45
.L46:
	movl	%ecx, 136(%rbx,%r11,4)
	movl	%ebp, %eax
.L43:
	movq	%rsi, 16(%rbx,%rax,8)
	movl	%r10d, (%rbx)
.L37:
	addq	$40, %rsp
	xorl	%eax, %eax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L78:
	movl	0(%rbp), %r10d
	movq	%rbp, %rbx
	leal	1(%r10), %r9d
	jmp	.L54
.L79:
	salq	$2, %r10
	salq	$2, %r11
	leaq	-4(%rbx,%r10), %r8
	leaq	(%rbx,%r10), %rax
	subq	%r11, %r8
	.p2align 5
	.p2align 4
	.p2align 3
.L42:
	movl	136(%rax,%rdx,4), %edi
	subq	$4, %rax
	movl	%edi, 140(%rax)
	cmpq	%r8, %rax
	jne	.L42
.L62:
	movl	%ebp, %eax
	leal	1(%r9), %r10d
	movl	%ecx, 136(%rbx,%rax,4)
	jmp	.L43
.L76:
	leal	1(%rbp), %eax
	movq	%rax, %rbp
	jmp	.L35
.L39:
	movl	4(%rbx), %eax
	testl	%eax, %eax
	jne	.L62
	jmp	.L41
	.size	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0, .-_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	.p2align 4
	.globl	lhw_score_compile_v1
	.type	lhw_score_compile_v1, @function
lhw_score_compile_v1:
	endbr64
	pushq	%r15
	pxor	%xmm0, %xmm0
	leaq	196608(%rdx), %rax
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	subq	$104, %rsp
	movups	%xmm0, 40(%rsp)
	movups	%xmm0, 24(%rsp)
	movups	%xmm0, 56(%rsp)
	movups	%xmm0, 72(%rsp)
	movl	$1, 40(%rsp)
	movl	$59, 72(%rsp)
	movq	%rdi, 16(%rsp)
	movq	%rsi, 32(%rsp)
	movq	%rdx, 48(%rsp)
	movq	%rcx, 56(%rsp)
	.p2align 5
	.p2align 4
	.p2align 3
.L81:
	movq	$0, (%rdx)
	addq	$48, %rdx
	movq	$0, -24(%rdx)
	cmpq	%rdx, %rax
	jne	.L81
	leaq	16(%rsp), %rcx
	movq	lhw_score_copy_v1_13@GOTPCREL(%rip), %rax
	xorl	%r13d, %r13d
	xorl	%ebx, %ebx
	movq	%rcx, 8(%rsp)
	movabsq	$-7046029254386353131, %rbp
	movabsq	$-4658895280553007687, %r15
	movabsq	$-7723592293110705685, %r14
	leaq	_ZZ20lhw_score_compile_v1E6copies(%rip), %r12
	jmp	.L83
	.p2align 4,,10
	.p2align 3
.L87:
	movl	%r13d, %eax
	addq	%rbp, %rax
	movq	%rax, %rdx
	shrq	$30, %rdx
	xorq	%rax, %rdx
	imulq	%r15, %rdx
	movq	%rdx, %rax
	shrq	$27, %rax
	xorq	%rdx, %rax
	imulq	%r14, %rax
	movq	%rax, %rdx
	shrq	$31, %rdx
	xorq	%rax, %rdx
	shrq	$8, %rdx
	andl	$31, %edx
	movq	(%r12,%rdx,8), %rax
.L83:
	movq	8(%rsp), %rdi
	addl	$1, %r13d
	call	*%rax
	xorq	%rbx, %rax
	addq	%rbp, %rax
	movq	%rax, %rdx
	shrq	$30, %rdx
	xorq	%rax, %rdx
	imulq	%r15, %rdx
	movq	%rdx, %rax
	shrq	$27, %rax
	xorq	%rdx, %rax
	imulq	%r14, %rax
	movq	%rax, %rbx
	shrq	$31, %rbx
	xorq	%rax, %rbx
	movl	72(%rsp), %eax
	testl	%eax, %eax
	jne	.L87
	movl	40(%rsp), %eax
	salq	$40, %rax
	xorq	64(%rsp), %rax
	addq	$104, %rsp
	xorq	%rbx, %rax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
	.size	lhw_score_compile_v1, .-lhw_score_compile_v1
	.p2align 4
	.globl	lhw_score_pack_v1
	.type	lhw_score_pack_v1, @function
lhw_score_pack_v1:
	endbr64
	pushq	%r15
	movq	%rdi, %r11
	movq	%rsi, %r8
	pxor	%xmm0, %xmm0
	pushq	%r14
	pushq	%r13
	movq	%rdx, %r13
	movq	%rcx, %rdx
	pushq	%r12
	movq	%r13, %rax
	leaq	65536(%r13), %rcx
	pushq	%rbp
	pushq	%rbx
	.p2align 4
	.p2align 4
	.p2align 3
.L89:
	movups	%xmm0, (%rax)
	addq	$32, %rax
	movups	%xmm0, -16(%rax)
	cmpq	%rax, %rcx
	jne	.L89
	movq	%r8, -24(%rsp)
	movq	%r8, %rsi
	xorl	%eax, %eax
	xorl	%r14d, %r14d
	movq	$0, -40(%rsp)
	movl	$1, %ecx
	movabsq	$-3523014627271114752, %r15
	movq	%rdx, -16(%rsp)
	jmp	.L109
	.p2align 4,,10
	.p2align 3
.L90:
	movq	%rax, %rdx
	addq	$1, %rax
	shrq	$6, %rdx
	leaq	1(%rcx,%rdx), %rcx
	cmpq	$262111, %rcx
	ja	.L137
.L109:
	leaq	(%r11,%rcx), %r9
	movq	%rcx, %rbx
	movq	(%r9), %rdx
	movq	%rdx, %rdi
	imulq	%r15, %rdi
	shrq	$50, %rdi
	leaq	0(%r13,%rdi,4), %rdi
	movl	(%rdi), %r8d
	movl	%ecx, (%rdi)
	subq	%r8, %rbx
	movq	%r8, %r10
	cmpq	$65535, %rbx
	ja	.L90
	addq	%r11, %r8
	cmpl	%edx, (%r8)
	jne	.L90
	leaq	4(%rcx), %rbp
	cmpq	$262111, %rbp
	ja	.L138
	movl	$262107, %edi
	movl	$4, %edx
	subq	%rcx, %rdi
	andq	$-8, %rdi
	addq	$12, %rdi
	jmp	.L95
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L94:
	leaq	8(%rdx), %rax
	cmpq	%rdi, %rax
	je	.L139
	movq	%rax, %rdx
.L95:
	movq	(%r9,%rdx), %rax
	movq	(%r8,%rdx), %rbp
	cmpq	%rbp, %rax
	je	.L94
	xorq	%rbp, %rax
	movl	$15, %r12d
	rep bsfq	%rax, %rax
	cltq
	shrq	$3, %rax
	addq	%rdx, %rax
	leaq	-4(%rax), %rdx
	movq	%rax, %rdi
	leaq	(%rax,%rcx), %rbp
	cmpq	%r12, %rdx
	cmovbe	%rdx, %r12
	salq	$20, %rdi
	movq	%rdi, -32(%rsp)
.L92:
	movq	%rcx, %r9
	movl	$15, %r8d
	leaq	1(%rsi), %rdi
	subq	%r14, %r9
	cmpq	%r8, %r9
	cmovbe	%r9, %r8
	sall	$4, %r8d
	orl	%r12d, %r8d
	movb	%r8b, (%rsi)
	cmpq	$14, %r9
	ja	.L140
	testq	%r9, %r9
	je	.L102
	leaq	-1(%r9), %r12
.L100:
	shrq	$4, %r12
	addq	%r11, %r14
	xorl	%esi, %esi
	xorl	%r8d, %r8d
	addq	$1, %r12
	.p2align 5
	.p2align 4
	.p2align 3
.L103:
	movdqu	(%r14,%rsi), %xmm0
	addq	$1, %r8
	movups	%xmm0, (%rdi,%rsi)
	addq	$16, %rsi
	cmpq	%r12, %r8
	jb	.L103
.L102:
	addq	%r9, %rdi
	subl	%r10d, %ecx
	movb	%cl, (%rdi)
	leaq	2(%rdi), %rsi
	movb	%bh, 1(%rdi)
	cmpq	$14, %rdx
	ja	.L141
.L106:
	movq	-40(%rsp), %rdx
	salq	$40, %r9
	movq	%rbp, %rcx
	movq	%rbp, %r14
	xorq	%rbx, %r9
	movq	-32(%rsp), %rbx
	movq	%rdx, %rax
	salq	$5, %rax
	xorq	%rbx, %r9
	subq	%rdx, %rax
	leal	-2(%rbp), %edx
	addq	%r9, %rax
	movq	%rax, -40(%rsp)
	movq	-2(%r11,%rbp), %rax
	imulq	%r15, %rax
	shrq	$50, %rax
	movl	%edx, 0(%r13,%rax,4)
	xorl	%eax, %eax
	cmpq	$262111, %rcx
	jbe	.L109
.L137:
	movl	$262144, %edi
	movl	$15, %eax
	movq	-24(%rsp), %r8
	movq	-16(%rsp), %rdx
	subq	%r14, %rdi
	leaq	1(%rsi), %rcx
	cmpq	%rax, %rdi
	cmovbe	%rdi, %rax
	sall	$4, %eax
	movb	%al, (%rsi)
	cmpq	$14, %rdi
	jbe	.L110
	movl	$262129, %eax
	subq	%r14, %rax
	cmpq	$254, %rax
	jbe	.L142
	.p2align 5
	.p2align 4
	.p2align 3
.L111:
	movq	%rcx, %rsi
	subq	$255, %rax
	addq	$1, %rcx
	movb	$-1, -1(%rcx)
	cmpq	$254, %rax
	ja	.L111
	movb	%al, (%rcx)
	leaq	2(%rsi), %rcx
.L112:
	xorl	%eax, %eax
	leaq	(%r11,%r14), %r9
	.p2align 5
	.p2align 4
	.p2align 3
.L114:
	movzbl	(%r9,%rax), %esi
	movb	%sil, (%rcx,%rax)
	addq	$1, %rax
	cmpq	%rdi, %rax
	jb	.L114
.L113:
	movq	-40(%rsp), %rax
	addq	%rdi, %rcx
	subq	%r8, %rcx
	movq	%rcx, (%rdx)
	xorq	%rcx, %rax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L139:
	addq	$4, %rdx
	movl	$15, %r12d
	leaq	(%rdi,%rcx), %rbp
	cmpq	%r12, %rdx
	cmovbe	%rdx, %r12
	salq	$20, %rdi
	movq	%rdi, -32(%rsp)
	jmp	.L92
.L110:
	testq	%rdi, %rdi
	jne	.L112
	jmp	.L113
.L141:
	subq	$19, %rax
	cmpq	$254, %rax
	jbe	.L107
	.p2align 5
	.p2align 4
	.p2align 3
.L108:
	subq	$255, %rax
	addq	$1, %rsi
	movb	$-1, -1(%rsi)
	cmpq	$254, %rax
	ja	.L108
.L107:
	movb	%al, (%rsi)
	addq	$1, %rsi
	jmp	.L106
.L140:
	leaq	-15(%r9), %r8
	cmpq	$254, %r8
	jbe	.L97
	.p2align 5
	.p2align 4
	.p2align 3
.L98:
	movq	%rdi, %rsi
	subq	$255, %r8
	addq	$1, %rdi
	movb	$-1, -1(%rdi)
	cmpq	$254, %r8
	ja	.L98
	leaq	-1(%r9), %r12
	movb	%r8b, (%rdi)
	addq	$2, %rsi
	cmpq	$-17, %r12
	jbe	.L143
	addq	%r11, %r14
	xorl	%edi, %edi
	.p2align 5
	.p2align 4
	.p2align 3
.L104:
	movdqu	(%r14), %xmm0
	addq	$16, %r14
	movups	%xmm0, (%rsi,%rdi)
	addq	$16, %rdi
	cmpq	%r9, %rdi
	jb	.L104
	movq	%rsi, %rdi
	jmp	.L102
.L142:
	movb	%al, 1(%rsi)
	leaq	2(%rsi), %rcx
	jmp	.L112
.L143:
	movq	%rsi, %rdi
	jmp	.L100
.L138:
	movq	$4194304, -32(%rsp)
	xorl	%r12d, %r12d
	xorl	%edx, %edx
	movl	$4, %eax
	jmp	.L92
.L97:
	movb	%r8b, 1(%rsi)
	leaq	2(%rsi), %rdi
	leaq	-1(%r9), %r12
	jmp	.L100
	.size	lhw_score_pack_v1, .-lhw_score_pack_v1
	.p2align 4
	.globl	lhw_score_unpack_v1
	.type	lhw_score_unpack_v1, @function
lhw_score_unpack_v1:
	endbr64
	pushq	%r12
	movq	%rdi, %r8
	leaq	(%rdi,%rsi), %r11
	xorl	%r10d, %r10d
	pushq	%rbp
	movq	%rdx, %rdi
	pushq	%rbx
	movq	%rdx, %rbx
	.p2align 4
	.p2align 3
.L170:
	movzbl	(%r8), %eax
	leaq	1(%r8), %rdx
	movl	%eax, %r9d
	shrl	$4, %eax
	movl	%eax, %esi
	cmpl	$15, %eax
	je	.L189
	movq	%r11, %rax
	subq	%rdx, %rax
	cmpq	%rax, %rsi
	jnb	.L148
	movdqu	1(%r8), %xmm0
	movups	%xmm0, (%rdi)
.L149:
	addq	%rsi, %rdx
	leaq	(%rdi,%rsi), %rcx
	andl	$15, %r9d
	movzwl	(%rdx), %eax
	movq	%rcx, %rbp
	leaq	2(%rdx), %r8
	subq	%rax, %rbp
	cmpb	$15, %r9b
	je	.L190
	addl	$4, %r9d
	movzbl	%r9b, %edx
	cmpq	$15, %rax
	jbe	.L161
	movdqu	0(%rbp), %xmm0
	leaq	(%rcx,%rdx), %r12
	movups	%xmm0, (%rcx)
	cmpb	$16, %r9b
	jbe	.L165
.L164:
	addq	$16, %rsi
	leaq	-17(%rdx), %r9
	xorl	%ecx, %ecx
	movq	%rsi, %rbp
	shrq	$4, %r9
	addq	%rdi, %rsi
	subq	%rax, %rbp
	addq	$1, %r9
	xorl	%eax, %eax
	addq	%rdi, %rbp
	.p2align 5
	.p2align 4
	.p2align 3
.L167:
	movdqu	0(%rbp,%rax), %xmm0
	addq	$1, %rcx
	movups	%xmm0, (%rsi,%rax)
	addq	$16, %rax
	cmpq	%r9, %rcx
	jb	.L167
.L165:
	movq	%r12, %rdi
	jmp	.L163
	.p2align 4,,10
	.p2align 3
.L190:
	movl	$15, %edx
	.p2align 5
	.p2align 4
	.p2align 3
.L158:
	movzbl	(%r8), %r12d
	addq	$1, %r8
	addq	%r12, %rdx
	cmpb	$-1, %r12b
	je	.L158
	addq	$4, %rdx
	cmpq	$15, %rax
	ja	.L162
	movq	%rcx, %rdi
	testq	%rdx, %rdx
	je	.L163
	.p2align 4
	.p2align 3
.L161:
	xorl	%eax, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L169:
	movzbl	0(%rbp,%rax), %esi
	movb	%sil, (%rcx,%rax)
	addq	$1, %rax
	cmpq	%rdx, %rax
	jne	.L169
	leaq	(%rcx,%rdx), %rdi
.L163:
	movq	%r10, %rax
	salq	$5, %rax
	subq	%r10, %rax
	leaq	(%rax,%rdx), %r10
	jmp	.L170
	.p2align 4,,10
	.p2align 3
.L189:
	movl	$15, %esi
	.p2align 4
	.p2align 4
	.p2align 3
.L146:
	movzbl	(%rdx), %ecx
	addq	$1, %rdx
	addq	%rcx, %rsi
	cmpb	$-1, %cl
	je	.L146
	movq	%r11, %rax
	subq	%rdx, %rax
	cmpq	%rax, %rsi
	jnb	.L148
	movdqu	(%rdx), %xmm0
	movups	%xmm0, (%rdi)
	cmpq	$16, %rsi
	jbe	.L149
	cmpq	$-16, %rsi
	ja	.L172
	leaq	-17(%rsi), %r8
	movl	$16, %eax
	xorl	%ecx, %ecx
	shrq	$4, %r8
	addq	$1, %r8
	.p2align 5
	.p2align 4
	.p2align 3
.L155:
	movdqu	(%rdx,%rax), %xmm0
	addq	$1, %rcx
	movups	%xmm0, (%rdi,%rax)
	addq	$16, %rax
	cmpq	%r8, %rcx
	jb	.L155
	jmp	.L149
	.p2align 4,,10
	.p2align 3
.L148:
	xorl	%eax, %eax
	testq	%rsi, %rsi
	je	.L152
	.p2align 4
	.p2align 4
	.p2align 3
.L151:
	movzbl	(%rdx,%rax), %ecx
	movb	%cl, (%rdi,%rax)
	addq	$1, %rax
	cmpq	%rsi, %rax
	jne	.L151
.L152:
	leaq	(%rdi,%rsi), %rax
	subq	%rbx, %rax
	popq	%rbx
	popq	%rbp
	xorq	%r10, %rax
	popq	%r12
	ret
.L162:
	movdqu	0(%rbp), %xmm0
	leaq	(%rcx,%rdx), %r12
	movups	%xmm0, (%rcx)
	cmpq	$16, %rdx
	jbe	.L165
	cmpq	$-16, %rdx
	jbe	.L164
	movl	$16, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L166:
	movdqu	0(%rbp,%rax), %xmm0
	movups	%xmm0, (%rcx,%rax)
	addq	$16, %rax
	cmpq	%rdx, %rax
	jb	.L166
	movq	%r12, %rdi
	jmp	.L163
.L172:
	movl	$16, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L154:
	movdqu	(%rdx,%rax), %xmm0
	movups	%xmm0, (%rdi,%rax)
	addq	$16, %rax
	cmpq	%rsi, %rax
	jb	.L154
	jmp	.L149
	.size	lhw_score_unpack_v1, .-lhw_score_unpack_v1
	.section	.text.unlikely,"ax",@progbits
.LCOLDB4:
	.text
.LHOTB4:
	.p2align 4
	.globl	lhw_score_script_v1
	.type	lhw_score_script_v1, @function
lhw_score_script_v1:
	endbr64
	pushq	%r15
	xorl	%eax, %eax
	pxor	%xmm0, %xmm0
	pushq	%r14
	pushq	%r13
	pushq	%r12
	movq	%rsi, %r12
	movl	%edx, %esi
	pushq	%rbp
	pushq	%rbx
	movq	%rcx, %rbx
	movl	$18, %ecx
	leaq	65536(%rbx), %rbp
	subq	$488, %rsp
	movq	%rdi, (%rsp)
	leaq	80(%rsp), %rdi
	movq	$0, 76(%rsp)
	movq	%r9, 8(%rsp)
	movq	$0, 216(%rsp)
	rep stosq
	movl	$1, 72(%rsp)
	movq	%rbx, %rax
	movq	%r12, 64(%rsp)
	movq	%rbx, 80(%rsp)
	movq	%r8, 88(%rsp)
	.p2align 4
	.p2align 4
	.p2align 3
.L192:
	movups	%xmm0, (%rax)
	addq	$32, %rax
	movups	%xmm0, -16(%rax)
	cmpq	%rbp, %rax
	jne	.L192
	leal	-2(%rsi), %ecx
	movl	$-1640531535, %eax
	leal	-1(%rsi), %r9d
	xorl	%edx, %edx
	divl	%ecx
	orl	$1, %edx
	cmpl	$1, %esi
	jbe	.L193
	movl	$1, %eax
	movl	$1, %edi
	xorl	%r11d, %r11d
	jmp	.L196
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L241:
	movl	%ecx, %eax
.L196:
	leal	(%rdx,%rax), %ecx
	movl	%ecx, %r10d
	subl	%r9d, %r10d
	cmpl	%esi, %ecx
	cmovnb	%r10d, %ecx
	cmpl	%r9d, %edi
	movl	%r11d, %r10d
	cmovb	%ecx, %r10d
	salq	$5, %rax
	addl	$1, %edi
	addq	%r12, %rax
	movl	%r10d, 16(%rax)
	movl	$0, (%rax)
	cmpl	%esi, %edi
	jne	.L241
.L193:
	xorl	%r10d, %r10d
	movq	%rbx, 16(%rsp)
	xorl	%r15d, %r15d
	movq	%r12, %rbx
	movq	%rbp, 24(%rsp)
	xorl	%r11d, %r11d
	movq	%r10, %r12
	movq	%r8, %rbp
	leaq	224(%rsp), %r13
	leaq	.L200(%rip), %r14
	.p2align 6
	.p2align 4
	.p2align 3
.L197:
	movq	(%rsp), %rax
	leaq	1(%r11), %rcx
	addq	$1, %r15
	movl	(%rax,%r11,4), %edx
	movl	%edx, %r11d
	movzbl	%dl, %eax
	shrl	$8, %r11d
	cmpb	$18, %dl
	ja	.L242
	movslq	(%r14,%rax,4), %rax
	addq	%r14, %rax
	notrack jmp	*%rax
	.section	.rodata
	.align 4
	.align 4
.L200:
	.long	.L218-.L200
	.long	.L217-.L200
	.long	.L216-.L200
	.long	.L215-.L200
	.long	.L214-.L200
	.long	.L213-.L200
	.long	.L197-.L200
	.long	.L211-.L200
	.long	.L210-.L200
	.long	.L209-.L200
	.long	.L208-.L200
	.long	.L207-.L200
	.long	.L206-.L200
	.long	.L205-.L200
	.long	.L204-.L200
	.long	.L203-.L200
	.long	.L202-.L200
	.long	.L260-.L200
	.long	.L199-.L200
	.text
.L260:
	movq	%rbx, %r12
	movq	24(%rsp), %rbp
	movq	16(%rsp), %rbx
	movabsq	$-7046029254386353131, %r8
	movabsq	$-4658895280553007687, %rdi
	movabsq	$-7723592293110705685, %rsi
	.p2align 4
	.p2align 3
.L201:
	movl	(%rbx), %eax
	testl	%eax, %eax
	je	.L239
	movl	4(%rbx), %edx
	salq	$5, %rax
	salq	$5, %rdx
	movq	8(%r12,%rdx), %rdx
	xorq	8(%r12,%rax), %rdx
	movq	%rdx, %rax
	addq	%r8, %rax
	movq	%rax, %rdx
	shrq	$30, %rdx
	xorq	%rax, %rdx
	imulq	%rdi, %rdx
	movq	%rdx, %rax
	shrq	$27, %rax
	xorq	%rdx, %rax
	imulq	%rsi, %rax
	movq	%rax, %rdx
	shrq	$31, %rdx
	xorq	%rdx, %rax
	addq	%rax, %r15
.L239:
	addq	$8, %rbx
	cmpq	%rbp, %rbx
	jne	.L201
	movl	96(%rsp,%r11,4), %eax
	salq	$5, %rax
	xorq	8(%r12,%rax), %r15
	movq	%r15, %rax
.L191:
	addq	$488, %rsp
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L202:
	movl	-4(%r13), %esi
	movq	%rcx, %r11
	subq	$4, %r13
	testl	%esi, %esi
	je	.L197
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L197
.L203:
	movl	-4(%r13), %eax
	xorl	%edx, %edx
	movq	%rcx, 32(%rsp)
	movq	%rax, %rsi
	salq	$5, %rax
	movq	8(%rbx,%rax), %rax
	divq	%r11
	movl	72(%rsp), %eax
	movq	%rax, %rdi
	salq	$5, %rax
	addq	%rbx, %rax
	movl	16(%rax), %r10d
	movq	$1, (%rax)
	movl	%r10d, 72(%rsp)
.L278:
	movq	%rdx, 8(%rax)
	movq	$0, 16(%rax)
	movl	%edi, -4(%r13)
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	32(%rsp), %rcx
.L221:
	movq	%rcx, %r11
	jmp	.L197
.L204:
	movl	-4(%r13), %eax
	movq	%rcx, 32(%rsp)
	movabsq	$-7046029254386353131, %rdx
	movq	%rax, %rsi
	salq	$5, %rax
	addq	8(%rbx,%rax), %rdx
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
	movq	%rax, %rdi
	salq	$5, %rax
	addq	%rbx, %rax
	movl	16(%rax), %r10d
	movq	$1, (%rax)
	movl	%r10d, 72(%rsp)
	movq	%rdx, %r10
	shrq	$31, %r10
	xorq	%r10, %rdx
	jmp	.L278
.L205:
	movl	-4(%r13), %eax
	movq	%rax, %rsi
	salq	$5, %rax
	movl	16(%rbx,%rax), %eax
	testl	%eax, %eax
	je	.L238
	movl	%eax, %edx
	salq	$5, %rdx
	addl	$1, (%rbx,%rdx)
.L238:
	movl	%eax, -4(%r13)
	leaq	64(%rsp), %rdi
	movq	%rcx, 32(%rsp)
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	32(%rsp), %rcx
	jmp	.L221
.L206:
	movl	-4(%r13), %eax
	leaq	64(%rsp), %rdi
	movq	%rcx, 32(%rsp)
	movq	%rax, %rsi
	salq	$5, %rax
	movl	20(%rbx,%rax), %eax
	movq	%rax, %rdx
	salq	$5, %rax
	addl	$1, (%rbx,%rax)
	movl	%edx, -4(%r13)
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	32(%rsp), %rcx
	jmp	.L221
.L207:
	movq	-8(%r13), %xmm0
	movl	-8(%r13), %esi
	leaq	-4(%r13), %rdx
	pshufd	$225, %xmm0, %xmm1
	testl	%esi, %esi
	je	.L245
	movl	-4(%r13), %eax
	testl	%eax, %eax
	je	.L245
	movd	%xmm0, %esi
	pshufd	$0xe5, %xmm0, %xmm0
	movd	%xmm0, %eax
	salq	$5, %rsi
	salq	$5, %rax
	movq	8(%rbx,%rsi), %rdi
	xorq	8(%rbx,%rax), %rdi
.L236:
	movl	72(%rsp), %eax
	movq	%rcx, %r11
	movq	%rax, %rsi
	salq	$5, %rax
	addq	%rbx, %rax
	movl	%esi, -8(%r13)
	movq	%rdx, %r13
	movl	16(%rax), %r10d
	movq	%rdi, 8(%rax)
	movq	%xmm1, 16(%rax)
	movl	%r10d, 72(%rsp)
	movq	.LC2(%rip), %r10
	movq	%r10, (%rax)
	jmp	.L197
.L208:
	movl	-4(%r13), %eax
	leaq	64(%rsp), %rdi
	movq	%rcx, 48(%rsp)
	movq	%rdi, 56(%rsp)
	movl	%eax, 44(%rsp)
	leaq	-8(%r13), %rax
	movl	-8(%r13), %r13d
	movq	%rax, 32(%rsp)
	movl	%r13d, %esi
	call	_ZN12_GLOBAL__N_14findERNS_7MachineEj
	movq	48(%rsp), %rcx
	movl	(%rax), %edi
	movq	%rax, %r10
	testl	%edi, %edi
	jne	.L283
	movl	%r13d, (%rax)
.L235:
	movl	44(%rsp), %eax
	movq	32(%rsp), %r13
	movq	%rcx, %r11
	movl	%eax, 4(%r10)
	jmp	.L197
.L209:
	movl	-4(%r13), %esi
	leaq	64(%rsp), %rdi
	movq	%rcx, 48(%rsp)
	movq	%rdi, 32(%rsp)
	movl	%esi, 44(%rsp)
	call	_ZN12_GLOBAL__N_14findERNS_7MachineEj
	movq	32(%rsp), %rdi
	movl	44(%rsp), %esi
	movl	(%rax), %r8d
	movq	48(%rsp), %rcx
	testl	%r8d, %r8d
	je	.L232
	movl	4(%rax), %eax
	movq	%rax, %rdx
	salq	$5, %rax
	addl	$1, (%rbx,%rax)
.L233:
	movl	%edx, -4(%r13)
	movq	%rcx, 32(%rsp)
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	32(%rsp), %r11
	jmp	.L197
.L210:
	movq	8(%rsp), %rax
	movq	8(%rsp), %rdx
	cmpq	%rax, %r12
	jb	.L224
	jmp	.L225
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L284:
	addq	$1, %r12
	cmpq	%r12, %rdx
	je	.L225
.L224:
	movzbl	0(%rbp,%r12), %eax
	orl	$32, %eax
	subl	$97, %eax
	cmpb	$25, %al
	ja	.L284
	movq	8(%rsp), %rax
	cmpq	%rax, %r12
	jnb	.L225
	movq	8(%rsp), %r8
	movq	%r12, %rsi
	movl	$5381, %eax
	jmp	.L226
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L228:
	movq	%rax, %rdi
	addq	$1, %rsi
	salq	$5, %rdi
	addq	%rdi, %rax
	xorq	%rdx, %rax
	cmpq	%rsi, %r8
	je	.L231
.L226:
	movzbl	0(%rbp,%rsi), %edx
	movl	%edx, %edi
	orl	$32, %edi
	subl	$97, %edi
	cmpb	$25, %dil
	jbe	.L228
.L231:
	cmpq	%rsi, %r12
	jnb	.L282
	movl	72(%rsp), %edx
	movq	%rdx, %rdi
	salq	$5, %rdx
	addq	%rbx, %rdx
	movl	16(%rdx), %r10d
	movl	%r12d, 16(%rdx)
	movl	%r10d, 72(%rsp)
	movq	.LC1(%rip), %r10
	movq	%r10, (%rdx)
	movabsq	$-7046029254386353131, %r10
	imulq	%r10, %rax
	movq	%rax, 8(%rdx)
	movl	%esi, %eax
	subl	%r12d, %eax
	movl	%eax, 20(%rdx)
.L230:
	movl	%edi, 0(%r13)
	movq	%rcx, %r11
	addq	$4, %r13
	movq	%rsi, %r12
	jmp	.L197
.L211:
	movl	-4(%r13), %esi
	leaq	-4(%r13), %r10
	testl	%esi, %esi
	je	.L222
	movl	%esi, %eax
	salq	$5, %rax
	cmpq	$0, 8(%rbx,%rax)
	je	.L285
	leaq	64(%rsp), %rdi
	movq	%rcx, 32(%rsp)
	movq	%r10, %r13
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	32(%rsp), %r11
	jmp	.L197
.L213:
	movl	-8(%r13), %edx
	movl	-4(%r13), %eax
	xorl	%edi, %edi
	movq	%rcx, 32(%rsp)
	movq	%rax, %r11
	movq	%rdx, %rsi
	salq	$5, %rax
	salq	$5, %rdx
	movq	8(%rbx,%rax), %rax
	cmpq	%rax, 8(%rbx,%rdx)
	movl	72(%rsp), %eax
	setb	%dil
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%rbx, %rax
	movl	%edx, -8(%r13)
	movl	16(%rax), %r10d
	movq	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	$0, 16(%rax)
	movl	%r10d, 72(%rsp)
	leaq	-4(%r13), %r10
.L281:
	leaq	64(%rsp), %r13
	movq	%r13, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movl	%r11d, %esi
	movq	%r13, %rdi
	movq	%r10, %r13
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	32(%rsp), %r11
	jmp	.L197
.L214:
	movl	-4(%r13), %eax
	movl	-8(%r13), %edx
	movq	%rcx, 32(%rsp)
	movq	%rax, %r11
	movq	%rdx, %rsi
	salq	$5, %rax
	salq	$5, %rdx
	movq	8(%rbx,%rdx), %rdx
	imulq	8(%rbx,%rax), %rdx
.L280:
	movl	72(%rsp), %eax
	movq	%rax, %rdi
	salq	$5, %rax
	addq	%rbx, %rax
	movl	16(%rax), %r10d
	movl	%r10d, 72(%rsp)
	leaq	-4(%r13), %r10
	movq	$1, (%rax)
	movq	%rdx, 8(%rax)
	movq	$0, 16(%rax)
	movl	%edi, -8(%r13)
	jmp	.L281
.L215:
	movl	-4(%r13), %edx
	movl	-8(%r13), %eax
	movq	%rcx, 32(%rsp)
	movq	%rdx, %r11
	movq	%rax, %rsi
	salq	$5, %rdx
	salq	$5, %rax
	movq	8(%rbx,%rdx), %rdx
	addq	8(%rbx,%rax), %rdx
	jmp	.L280
.L216:
	movl	%r11d, %eax
	movl	-4(%r13), %edx
	movq	%rcx, %r11
	subq	$4, %r13
	addq	$8, %rax
	movl	64(%rsp,%rax,4), %esi
	movl	%edx, 64(%rsp,%rax,4)
	testl	%esi, %esi
	je	.L197
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	jmp	.L197
.L217:
	movl	96(%rsp,%r11,4), %eax
	testl	%eax, %eax
	je	.L220
	movl	%eax, %edx
	salq	$5, %rdx
	addl	$1, (%rbx,%rdx)
.L220:
	movl	%eax, 0(%r13)
	movq	%rcx, %r11
	addq	$4, %r13
	jmp	.L197
.L218:
	movl	72(%rsp), %eax
	addq	$4, %r13
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%rbx, %rax
	movl	%edx, -4(%r13)
	movl	16(%rax), %esi
	movq	$1, (%rax)
	movq	$0, 16(%rax)
	movl	%esi, 72(%rsp)
	movl	%r11d, %esi
	movq	%rcx, %r11
	movq	%rsi, 8(%rax)
	jmp	.L197
.L199:
	movl	72(%rsp), %eax
	movl	-4(%r13), %esi
	movq	%rcx, %r11
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%rbx, %rax
	movl	%edx, -4(%r13)
	movl	16(%rax), %edi
	movq	$1, (%rax)
	movq	$0, 16(%rax)
	movl	%edi, 72(%rsp)
	xorl	%edi, %edi
	testl	%esi, %esi
	sete	%dil
	movq	%rdi, 8(%rax)
	je	.L197
	leaq	64(%rsp), %rdi
	movq	%rcx, 32(%rsp)
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	32(%rsp), %rcx
	jmp	.L221
.L285:
	leaq	64(%rsp), %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
.L222:
	movq	%r10, %r13
	jmp	.L197
.L232:
	movl	72(%rsp), %eax
	movq	%rax, %rdx
	salq	$5, %rax
	addq	%rbx, %rax
	movl	16(%rax), %r10d
	movq	$1, (%rax)
	movq	$0, 8(%rax)
	movl	%r10d, 72(%rsp)
	movq	$0, 16(%rax)
	jmp	.L233
.L245:
	xorl	%edi, %edi
	jmp	.L236
.L225:
	movq	%r12, %rsi
.L282:
	xorl	%edi, %edi
	jmp	.L230
.L283:
	movq	56(%rsp), %r9
	movl	4(%rax), %esi
	movq	%r9, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movl	%r13d, %esi
	movq	%r9, %rdi
	call	_ZN12_GLOBAL__N_17releaseERNS_7MachineEj
	movq	48(%rsp), %rcx
	jmp	.L235
	.section	.text.unlikely
	.type	lhw_score_script_v1.cold, @function
lhw_score_script_v1.cold:
.L242:
	xorl	%eax, %eax
	jmp	.L191
	.text
	.size	lhw_score_script_v1, .-lhw_score_script_v1
	.section	.text.unlikely
	.size	lhw_score_script_v1.cold, .-lhw_score_script_v1.cold
.LCOLDE4:
	.text
.LHOTE4:
	.p2align 4
	.globl	lhw_score_database_v1
	.type	lhw_score_database_v1, @function
lhw_score_database_v1:
	endbr64
	pushq	%r15
	pushq	%r14
	movl	%esi, %r14d
	pushq	%r13
	pushq	%r12
	movq	%rdi, %r12
	pushq	%rbp
	movq	%rdx, %rbp
	pushq	%rbx
	subq	$72, %rsp
	movq	.LC5(%rip), %rdx
	movl	$0, 216(%rbp)
	movq	%rbp, 48(%rsp)
	movq	%rdx, 56(%rsp)
	movq	.LC6(%rip), %rdx
	movq	%rdx, 208(%rbp)
	testl	%r14d, %r14d
	je	.L287
	leaq	36(%rsp), %rax
	xorl	%r15d, %r15d
	movq	%rbp, %r12
	movq	%rdi, 16(%rsp)
	movq	%rax, (%rsp)
	leaq	40(%rsp), %rax
	movl	%r15d, %r13d
	movq	.LC0(%rip), %xmm1
	movq	%rax, 8(%rsp)
	leaq	48(%rsp), %rax
	movl	$1, %ebx
	movq	%rdi, %r15
	movq	%rcx, 24(%rsp)
	movq	%rax, %rbp
	jmp	.L289
.L337:
	movl	%edx, %eax
	movd	36(%rsp), %xmm2
	movd	%ebx, %xmm0
	movd	%edx, %xmm3
	leaq	(%rax,%rax,2), %rsi
	addl	$1, %r13d
	movl	%edx, %ebx
	addq	$32, %r15
	leaq	(%rax,%rsi,4), %rax
	movq	40(%rsp), %rsi
	punpckldq	%xmm2, %xmm0
	salq	$4, %rax
	addq	%r12, %rax
	movq	%xmm0, 136(%rax)
	movq	%rsi, 16(%rax)
	movq	%xmm1, (%rax)
	leal	1(%rdx), %eax
	movd	%eax, %xmm0
	punpckldq	%xmm3, %xmm0
	movq	%xmm0, 56(%rsp)
	cmpl	%r13d, %r14d
	je	.L336
.L289:
	movq	(%r15), %rdx
	movq	(%rsp), %r9
	movl	%ebx, %esi
	movl	%r13d, %ecx
	movq	8(%rsp), %r8
	movq	%rbp, %rdi
	movq	$0, 40(%rsp)
	movl	$0, 36(%rsp)
	call	_ZN12_GLOBAL__N_16insertERNS_5IndexEjmjPmPj.constprop.0
	movl	56(%rsp), %edx
	movl	60(%rsp), %esi
	testb	%al, %al
	jne	.L337
	addl	$1, %r13d
	movl	%esi, %ebx
	addq	$32, %r15
	cmpl	%r13d, %r14d
	jne	.L289
.L336:
	movl	%ebx, %edx
	movq	%r12, %rbp
	movl	%ebx, 8(%rsp)
	movq	16(%rsp), %r12
	leaq	(%rdx,%rdx,2), %rsi
	movq	24(%rsp), %rcx
	movl	56(%rsp), %r10d
	leaq	(%rdx,%rsi,4), %r11
	movabsq	$-7046029254386353131, %rsi
	salq	$4, %r11
	leaq	(%r14,%rsi), %r8
	addq	%rbp, %r11
	movq	%r11, (%rsp)
	movl	4(%r11), %r9d
.L296:
	movq	%rsi, %rax
	movq	(%rsp), %rbx
	movabsq	$-4658895280553007687, %rdi
	shrq	$30, %rax
	xorq	%rsi, %rax
	imulq	%rdi, %rax
	movq	%rax, %rdx
	shrq	$27, %rdx
	xorq	%rax, %rdx
	movabsq	$-7723592293110705685, %rax
	imulq	%rax, %rdx
	movq	%rdx, %rax
	shrq	$31, %rax
	xorq	%rdx, %rax
	xorl	%edx, %edx
	divq	%r14
	salq	$5, %rdx
	movq	(%r12,%rdx), %r13
	testl	%r9d, %r9d
	jne	.L291
	.p2align 4
	.p2align 3
.L290:
	movl	(%rbx), %r15d
	xorl	%edi, %edi
	xorl	%eax, %eax
	.p2align 5
	.p2align 4
	.p2align 3
.L292:
	cmpq	%r13, 16(%rbx,%rax,8)
	setb	%r11b
	xorl	%edx, %edx
	cmpl	%r15d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%r11d, %edx
	addl	%edx, %edi
	cmpq	$14, %rax
	jne	.L292
	movl	%edi, %eax
	cmpl	%r15d, %edi
	jnb	.L293
	cmpq	%r13, 16(%rbx,%rax,8)
	jne	.L293
	leal	1(%rdi), %eax
	.p2align 4
	.p2align 3
.L293:
	movl	136(%rbx,%rax,4), %eax
	leaq	(%rax,%rax,2), %rdx
	leaq	(%rax,%rdx,4), %rbx
	salq	$4, %rbx
	addq	%rbp, %rbx
	movl	4(%rbx), %edx
	testl	%edx, %edx
	je	.L290
.L291:
	movl	(%rbx), %r15d
	xorl	%eax, %eax
	xorl	%edi, %edi
	.p2align 5
	.p2align 4
	.p2align 3
.L294:
	cmpq	%r13, 16(%rbx,%rax,8)
	setb	%r11b
	xorl	%edx, %edx
	cmpl	%r15d, %eax
	setb	%dl
	addq	$1, %rax
	andl	%r11d, %edx
	addl	%edx, %edi
	cmpq	$14, %rax
	jne	.L294
	cmpl	%r15d, %edi
	jnb	.L295
	cmpq	%r13, 16(%rbx,%rdi,8)
	jne	.L295
	movl	136(%rbx,%rdi,4), %eax
	movq	%r10, %rdx
	salq	$5, %rdx
	salq	$5, %rax
	subq	%r10, %rdx
	andl	$15, %r10d
	addq	%r12, %rax
	movzbl	16(%rax,%r10), %r10d
	movl	12(%rax), %eax
	addq	%rax, %r10
	addq	%rdx, %r10
.L295:
	addq	$1, %rsi
	cmpq	%rsi, %r8
	jne	.L296
	movq	(%rsp), %r11
	movl	8(%rsp), %ebx
.L297:
	movq	%rcx, %rsi
	leaq	8192(%rcx), %rdi
	pxor	%xmm0, %xmm0
	movq	%rcx, %rax
	.p2align 4
	.p2align 4
	.p2align 3
.L298:
	movups	%xmm0, (%rax)
	addq	$32, %rax
	movups	%xmm0, -16(%rax)
	cmpq	%rax, %rdi
	jne	.L298
	movl	4(%r11), %eax
	testl	%eax, %eax
	jne	.L335
.L300:
	movl	136(%r11), %eax
	leaq	(%rax,%rax,2), %rdx
	movq	%rax, %rbx
	leaq	(%rax,%rdx,4), %r11
	salq	$4, %r11
	addq	%rbp, %r11
	movl	4(%r11), %eax
	testl	%eax, %eax
	je	.L300
.L335:
	testl	%ebx, %ebx
	je	.L302
.L338:
	movl	%ebx, %eax
	leaq	(%rax,%rax,2), %rdx
	leaq	(%rax,%rdx,4), %r11
	salq	$4, %r11
	addq	%rbp, %r11
	movl	(%r11), %eax
	movq	%r11, %rdx
	leaq	(%r11,%rax,4), %r9
	testl	%eax, %eax
	je	.L306
	.p2align 6
	.p2align 4
	.p2align 3
.L304:
	movl	136(%rdx), %eax
	salq	$5, %rax
	addq	%r12, %rax
	movl	12(%rax), %r8d
	testb	$3, %r8b
	je	.L303
	movl	8(%rax), %eax
	andl	$1023, %eax
	addq	%r8, (%rcx,%rax,8)
.L303:
	addq	$4, %rdx
	cmpq	%r9, %rdx
	jne	.L304
.L306:
	movl	8(%r11), %ebx
	testl	%ebx, %ebx
	jne	.L338
.L302:
	movabsq	$-7046029254386353131, %r9
	movq	%r10, %rax
	movabsq	$-4658895280553007687, %r8
	movabsq	$-7723592293110705685, %rcx
	.p2align 6
	.p2align 4
	.p2align 3
.L307:
	xorq	(%rsi), %rax
	addq	$8, %rsi
	addq	%r9, %rax
	movq	%rax, %rdx
	shrq	$30, %rdx
	xorq	%rdx, %rax
	imulq	%r8, %rax
	movq	%rax, %rdx
	shrq	$27, %rdx
	xorq	%rax, %rdx
	imulq	%rcx, %rdx
	movq	%rdx, %rax
	shrq	$31, %rax
	xorq	%rdx, %rax
	cmpq	%rsi, %rdi
	jne	.L307
	addq	$72, %rsp
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L287:
	leaq	208(%rbp), %r11
	movl	$1, %ebx
	movl	$2, %r10d
	jmp	.L297
	.size	lhw_score_database_v1, .-lhw_score_database_v1
	.p2align 4
	.globl	lhw_score_aes_v1
	.type	lhw_score_aes_v1, @function
lhw_score_aes_v1:
	endbr64
	addq	$-128, %rsp
	movq	%rdi, %r9
	xorl	%eax, %eax
	leaq	-120(%rsp), %r10
	.p2align 5
	.p2align 4
	.p2align 3
.L340:
	movdqu	(%r9,%rax), %xmm0
	movaps	%xmm0, (%r10,%rax)
	addq	$16, %rax
	cmpq	$240, %rax
	jne	.L340
	movabsq	$-2152535657050944081, %rax
	testq	%rcx, %rcx
	je	.L339
	leaq	-1(%rcx), %r9
	movl	$7, %eax
	leaq	8(%r8), %rcx
	movdqa	-120(%rsp), %xmm10
	andq	$-8, %r9
	movdqa	104(%rsp), %xmm9
	movq	%rsi, %rdi
	pxor	%xmm11, %xmm11
	movq	%rdx, %rsi
	leaq	-104(%rsp), %r10
	leaq	104(%rsp), %rdx
	addq	%rcx, %r9
	movq	%rax, %xmm12
	.p2align 4
	.p2align 3
.L343:
	movq	%r8, %rax
	movdqa	%xmm12, %xmm8
	movdqa	%xmm12, %xmm7
	bswap	%rax
	movq	%rax, %xmm6
	leaq	1(%r8), %rax
	movdqa	%xmm12, %xmm5
	punpcklqdq	%xmm6, %xmm8
	bswap	%rax
	movq	%rax, %xmm6
	leaq	2(%r8), %rax
	bswap	%rax
	movq	%rax, %xmm1
	leaq	3(%r8), %rax
	punpcklqdq	%xmm6, %xmm7
	bswap	%rax
	movdqa	%xmm12, %xmm6
	movq	%rax, %xmm2
	leaq	4(%r8), %rax
	punpcklqdq	%xmm1, %xmm6
	bswap	%rax
	movq	%rax, %xmm1
	leaq	5(%r8), %rax
	punpcklqdq	%xmm2, %xmm5
	bswap	%rax
	movdqa	%xmm12, %xmm4
	movq	%rax, %xmm2
	movdqa	%xmm12, %xmm3
	leaq	6(%r8), %rax
	punpcklqdq	%xmm1, %xmm4
	addq	$7, %r8
	punpcklqdq	%xmm2, %xmm3
	bswap	%rax
	movdqa	%xmm12, %xmm2
	movq	%rax, %xmm1
	punpcklqdq	%xmm1, %xmm2
	bswap	%r8
	movdqa	%xmm12, %xmm1
	movq	%r8, %xmm0
	punpcklqdq	%xmm0, %xmm1
	pxor	%xmm10, %xmm8
	pxor	%xmm10, %xmm7
	movq	%r10, %rax
	pxor	%xmm10, %xmm6
	pxor	%xmm10, %xmm5
	pxor	%xmm10, %xmm4
	pxor	%xmm10, %xmm3
	pxor	%xmm10, %xmm2
	pxor	%xmm10, %xmm1
	.p2align 6
	.p2align 4
	.p2align 3
.L342:
	movdqa	(%rax), %xmm0
	addq	$16, %rax
	aesenc	%xmm0, %xmm8
	aesenc	%xmm0, %xmm7
	aesenc	%xmm0, %xmm6
	aesenc	%xmm0, %xmm5
	aesenc	%xmm0, %xmm4
	aesenc	%xmm0, %xmm3
	aesenc	%xmm0, %xmm2
	aesenc	%xmm0, %xmm1
	cmpq	%rax, %rdx
	jne	.L342
	movdqu	(%rdi), %xmm0
	aesenclast	%xmm9, %xmm8
	movq	%rcx, %r8
	aesenclast	%xmm9, %xmm7
	aesenclast	%xmm9, %xmm6
	aesenclast	%xmm9, %xmm5
	subq	$-128, %rdi
	subq	$-128, %rsi
	pxor	%xmm0, %xmm8
	aesenclast	%xmm9, %xmm4
	aesenclast	%xmm9, %xmm3
	movups	%xmm8, -128(%rsi)
	movdqu	-112(%rdi), %xmm0
	aesenclast	%xmm9, %xmm2
	aesenclast	%xmm9, %xmm1
	pxor	%xmm0, %xmm7
	movups	%xmm7, -112(%rsi)
	movdqu	-96(%rdi), %xmm0
	pxor	%xmm8, %xmm7
	pxor	%xmm6, %xmm0
	movups	%xmm0, -96(%rsi)
	movdqu	-80(%rdi), %xmm6
	pxor	%xmm6, %xmm5
	movups	%xmm5, -80(%rsi)
	movdqu	-64(%rdi), %xmm6
	pxor	%xmm0, %xmm5
	pxor	%xmm6, %xmm4
	movups	%xmm4, -64(%rsi)
	movdqu	-48(%rdi), %xmm6
	pxor	%xmm6, %xmm3
	movups	%xmm3, -48(%rsi)
	movdqu	-32(%rdi), %xmm6
	pxor	%xmm4, %xmm3
	pxor	%xmm11, %xmm3
	pxor	%xmm6, %xmm2
	movups	%xmm2, -32(%rsi)
	movdqu	-16(%rdi), %xmm6
	pxor	%xmm2, %xmm5
	pxor	%xmm6, %xmm1
	pxor	%xmm1, %xmm7
	movups	%xmm1, -16(%rsi)
	pxor	%xmm5, %xmm7
	pxor	%xmm3, %xmm7
	movdqa	%xmm7, %xmm11
	cmpq	%rcx, %r9
	je	.L349
	addq	$8, %rcx
	jmp	.L343
.L349:
	movabsq	$-7046029254386353131, %rax
	movq	%xmm7, %rdx
	movhlps	%xmm7, %xmm4
	addq	%rax, %rdx
	movq	%rdx, %rax
	shrq	$30, %rax
	xorq	%rdx, %rax
	movabsq	$-4658895280553007687, %rdx
	imulq	%rdx, %rax
	movq	%xmm4, %rdx
	movq	%rax, %rcx
	shrq	$27, %rcx
	xorq	%rax, %rcx
	movabsq	$-7723592293110705685, %rax
	imulq	%rax, %rcx
	movq	%rcx, %rax
	xorq	%rcx, %rdx
	shrq	$31, %rax
	xorq	%rdx, %rax
.L339:
	subq	$-128, %rsp
	ret
	.size	lhw_score_aes_v1, .-lhw_score_aes_v1
	.p2align 4
	.globl	lhw_score_aesPlain_v1
	.type	lhw_score_aesPlain_v1, @function
lhw_score_aesPlain_v1:
	endbr64
	pushq	%r15
	movq	%rcx, %rax
	movq	%r9, %r15
	movq	%rsi, %r10
	pushq	%r14
	xorl	%ecx, %ecx
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	subq	$224, %rsp
	leaq	-24(%rsp), %r9
	.p2align 5
	.p2align 4
	.p2align 3
.L353:
	movl	(%rdi,%rcx,4), %esi
	bswap	%esi
	movl	%esi, (%r9,%rcx,4)
	addq	$1, %rcx
	cmpq	$60, %rcx
	jne	.L353
	leaq	1024(%r10), %r11
	leaq	2048(%r10), %rbp
	movabsq	$-2152535657050944081, %rcx
	leaq	3072(%r10), %r12
	leaq	4096(%r10), %r13
	testq	%r8, %r8
	je	.L352
	movq	%rax, -112(%rsp)
	leaq	(%r8,%r15), %rax
	movl	-24(%rsp), %edi
	movq	%rdx, %r9
	movq	%rax, -40(%rsp)
	movl	200(%rsp), %eax
	leaq	200(%rsp), %r14
	movq	$0, -88(%rsp)
	xorl	$117440512, %edi
	movl	%eax, -64(%rsp)
	movl	204(%rsp), %eax
	movl	%edi, -48(%rsp)
	movl	-20(%rsp), %edi
	movl	%eax, -60(%rsp)
	movl	208(%rsp), %eax
	movl	%edi, -44(%rsp)
	movl	-16(%rsp), %edi
	movl	%eax, -56(%rsp)
	movl	212(%rsp), %eax
	movl	%edi, -72(%rsp)
	movl	-12(%rsp), %edi
	movl	%eax, -52(%rsp)
	leaq	-8(%rsp), %rax
	movl	%edi, -68(%rsp)
	movq	$0, -80(%rsp)
	movq	%rax, -32(%rsp)
	.p2align 4
	.p2align 3
.L356:
	movl	-72(%rsp), %eax
	movl	-48(%rsp), %ebx
	movq	%r15, %rdx
	movq	%r13, -104(%rsp)
	shrq	$32, %rdx
	movq	%r9, -96(%rsp)
	movl	-44(%rsp), %ecx
	xorl	%eax, %edx
	movl	-68(%rsp), %eax
	movq	-32(%rsp), %rdi
	movl	%ebx, -120(%rsp)
	xorl	%r15d, %eax
	.p2align 4
	.p2align 3
.L355:
	movl	-120(%rsp), %esi
	movzbl	%al, %r8d
	addq	$16, %rdi
	movl	%esi, %r9d
	shrl	$24, %r9d
	movl	(%r10,%r9,4), %ebx
	xorl	(%r12,%r8,4), %ebx
	movl	%ecx, %r8d
	shrl	$16, %r8d
	xorl	-16(%rdi), %ebx
	movzbl	%r8b, %r8d
	xorl	(%r11,%r8,4), %ebx
	movl	%ecx, %r8d
	shrl	$24, %ecx
	movl	%ebx, %r9d
	movzbl	%dh, %ebx
	movl	(%r10,%rcx,4), %ecx
	movzbl	%r8b, %r13d
	xorl	0(%rbp,%rbx,4), %r9d
	movzbl	%ah, %ebx
	movl	%r9d, -120(%rsp)
	movzbl	%sil, %r9d
	xorl	(%r12,%r9,4), %ecx
	movl	%edx, %r9d
	xorl	-12(%rdi), %ecx
	shrl	$16, %r9d
	movzbl	%r9b, %r9d
	xorl	(%r11,%r9,4), %ecx
	movl	%edx, %r9d
	shrl	$24, %edx
	xorl	0(%rbp,%rbx,4), %ecx
	movl	(%r10,%rdx,4), %edx
	xorl	(%r12,%r13,4), %edx
	movl	%eax, %r13d
	movl	%esi, %ebx
	shrl	$16, %r13d
	movzbl	%bh, %ebx
	shrl	$16, %esi
	xorl	-8(%rdi), %edx
	movzbl	%r13b, %r13d
	movzbl	%sil, %esi
	shrl	$24, %eax
	movzbl	%r9b, %r9d
	xorl	(%r11,%r13,4), %edx
	xorl	0(%rbp,%rbx,4), %edx
	movl	%r8d, %ebx
	movl	(%r10,%rax,4), %eax
	xorl	(%r12,%r9,4), %eax
	xorl	-4(%rdi), %eax
	xorl	(%r11,%rsi,4), %eax
	movzbl	%bh, %esi
	xorl	0(%rbp,%rsi,4), %eax
	cmpq	%r14, %rdi
	jne	.L355
	movl	-120(%rsp), %ebx
	movq	-104(%rsp), %r13
	movzbl	%al, %edi
	movq	-96(%rsp), %r9
	movl	%ebx, %esi
	movzbl	0(%r13,%rdi), %edi
	movzbl	%bl, %r8d
	shrl	$24, %esi
	movzbl	0(%r13,%r8), %r8d
	movdqu	(%r9), %xmm2
	movzbl	0(%r13,%rsi), %esi
	sall	$24, %esi
	orl	%edi, %esi
	movl	%ecx, %edi
	shrl	$16, %edi
	movzbl	%dil, %edi
	movzbl	0(%r13,%rdi), %edi
	sall	$16, %edi
	orl	%edi, %esi
	movzbl	%dh, %edi
	movzbl	0(%r13,%rdi), %edi
	sall	$8, %edi
	orl	%edi, %esi
	movl	-64(%rsp), %edi
	xorl	%edi, %esi
	movl	%ecx, %edi
	shrl	$24, %edi
	salq	$32, %rsi
	movzbl	0(%r13,%rdi), %edi
	movq	%rsi, -120(%rsp)
	movzbl	%ah, %esi
	sall	$24, %edi
	orl	%r8d, %edi
	movl	%edx, %r8d
	shrl	$16, %r8d
	movzbl	%r8b, %r8d
	movzbl	0(%r13,%r8), %r8d
	sall	$16, %r8d
	orl	%r8d, %edi
	movzbl	0(%r13,%rsi), %r8d
	movl	-60(%rsp), %esi
	sall	$8, %r8d
	orl	%r8d, %edi
	xorl	%esi, %edi
	movq	-120(%rsp), %rsi
	orq	%rdi, %rsi
	movl	%edx, %edi
	movzbl	%dl, %edx
	shrl	$24, %edi
	movzbl	0(%r13,%rdx), %edx
	bswap	%rsi
	movq	%rsi, %xmm0
	movzbl	0(%r13,%rdi), %r8d
	movzbl	%cl, %edi
	movzbl	%ch, %ecx
	movzbl	0(%r13,%rdi), %edi
	sall	$24, %r8d
	orl	%edi, %r8d
	movl	%eax, %edi
	shrl	$24, %eax
	shrl	$16, %edi
	movzbl	0(%r13,%rax), %eax
	movzbl	%dil, %edi
	movzbl	0(%r13,%rdi), %edi
	sall	$24, %eax
	sall	$16, %edi
	orl	%edi, %r8d
	movzbl	%bh, %edi
	movzbl	0(%r13,%rdi), %edi
	sall	$8, %edi
	orl	%edi, %r8d
	movl	-56(%rsp), %edi
	xorl	%edi, %r8d
	movl	-52(%rsp), %edi
	salq	$32, %r8
	orl	%eax, %edx
	shrl	$16, %ebx
	addq	$1, %r15
	movzbl	%bl, %ebx
	addq	$16, %r9
	movzbl	0(%r13,%rbx), %eax
	sall	$16, %eax
	orl	%edx, %eax
	movzbl	0(%r13,%rcx), %edx
	sall	$8, %edx
	orl	%edx, %eax
	xorl	%edi, %eax
	movq	-112(%rsp), %rdi
	orq	%rax, %r8
	bswap	%r8
	movq	%r8, %xmm1
	addq	$16, %rdi
	punpcklqdq	%xmm1, %xmm0
	pxor	%xmm2, %xmm0
	movhlps	%xmm0, %xmm3
	movq	%xmm0, %rax
	movups	%xmm0, -16(%rdi)
	xorq	%rax, -80(%rsp)
	movq	%xmm3, %rax
	xorq	%rax, -88(%rsp)
	movq	%rdi, -112(%rsp)
	movq	-40(%rsp), %rax
	cmpq	%rax, %r15
	jne	.L356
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
	movq	-88(%rsp), %rax
	movq	%rdx, %rcx
	xorq	%rdx, %rax
	shrq	$31, %rcx
	xorq	%rax, %rcx
.L352:
	addq	$224, %rsp
	movq	%rcx, %rax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
	.size	lhw_score_aesPlain_v1, .-lhw_score_aesPlain_v1
	.p2align 4
	.globl	lhw_score_sha3_v1
	.type	lhw_score_sha3_v1, @function
lhw_score_sha3_v1:
	endbr64
	pushq	%r15
	movq	%rdi, %r9
	movl	$25, %ecx
	xorl	%eax, %eax
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	subq	$352, %rsp
	leaq	136(%rsp), %r12
	movq	%r12, %rdi
	rep stosq
	testq	%rsi, %rsi
	je	.L372
	movq	$0, -8(%rsp)
	movq	%rsi, %r13
	xorl	%ecx, %ecx
	xorl	%esi, %esi
	movq	$0, 32(%rsp)
	xorl	%r14d, %r14d
	movq	%r12, %rdi
	leaq	272(%rsp), %rdx
	movq	$0, 24(%rsp)
	movq	%r14, %r12
	movq	%rcx, %rax
	movq	%rdx, %r14
	movq	$0, 16(%rsp)
	movq	%r13, %rdx
	movq	$0, 8(%rsp)
	movq	$0, (%rsp)
	.p2align 4
	.p2align 3
.L364:
	movq	%r9, %r8
	movq	%rdi, %rcx
	.p2align 5
	.p2align 4
	.p2align 3
.L366:
	movq	(%r8), %r10
	xorq	%r10, (%rcx)
	addq	$8, %rcx
	addq	$8, %r8
	cmpq	%rcx, %r14
	jne	.L366
	movq	256(%rsp), %rcx
	movq	136(%rsp), %rbx
	leaq	_ZZ17lhw_score_sha3_v1E9constants(%rip), %r15
	movq	%rax, 96(%rsp)
	movq	248(%rsp), %r8
	movq	184(%rsp), %rbp
	movq	%r15, -112(%rsp)
	movq	%rcx, -16(%rsp)
	movq	144(%rsp), %rcx
	movq	%rbx, -104(%rsp)
	movq	176(%rsp), %rbx
	movq	%rcx, -96(%rsp)
	movq	224(%rsp), %rcx
	movq	264(%rsp), %r11
	movq	232(%rsp), %r13
	movq	%rbx, -64(%rsp)
	movq	%rcx, -40(%rsp)
	movq	152(%rsp), %rcx
	movq	216(%rsp), %rbx
	movq	%r8, -24(%rsp)
	movq	%rcx, -88(%rsp)
	movq	192(%rsp), %rcx
	movq	%r9, 104(%rsp)
	movq	%rcx, -56(%rsp)
	movq	160(%rsp), %rcx
	movq	%rcx, -80(%rsp)
	movq	200(%rsp), %rcx
	movq	%rcx, -48(%rsp)
	movq	240(%rsp), %rcx
	movq	%rcx, -32(%rsp)
	movq	168(%rsp), %rcx
	movq	%rcx, -72(%rsp)
	movq	208(%rsp), %rcx
	movq	%rdx, 112(%rsp)
	movq	%rdi, 120(%rsp)
	movq	%r14, 128(%rsp)
	movq	%r13, %r14
	movq	%rbp, %r13
	movq	%rbx, %rbp
	movq	%r11, %rbx
	movq	%rcx, %r11
	.p2align 4
	.p2align 3
.L367:
	movq	-64(%rsp), %rdi
	movq	8(%rsp), %rax
	movq	-104(%rsp), %rdx
	movq	-16(%rsp), %rcx
	xorq	%rdi, %rax
	movq	24(%rsp), %r10
	movq	-8(%rsp), %r9
	xorq	%rdx, %rax
	movq	16(%rsp), %rdi
	movq	-88(%rsp), %rdx
	xorq	%rbp, %rax
	xorq	%r9, %r10
	movq	-40(%rsp), %r8
	movq	-48(%rsp), %r9
	xorq	%rcx, %rax
	movq	-96(%rsp), %rcx
	xorq	%rdx, %r10
	movq	-56(%rsp), %rdx
	xorq	%rcx, %rdi
	xorq	%rdx, %r10
	movq	32(%rsp), %rcx
	movq	(%rsp), %rdx
	movq	%rdi, %r15
	movq	-72(%rsp), %rdi
	xorq	%r14, %r10
	xorq	%r13, %r15
	xorq	%r12, %rcx
	xorq	%rsi, %rdx
	xorq	%r8, %r15
	movq	-80(%rsp), %r8
	xorq	%rdi, %rdx
	movq	%r10, %rdi
	xorq	%rbx, %r15
	xorq	%r11, %rdx
	rolq	%rdi
	xorq	%r8, %rcx
	movq	-24(%rsp), %r8
	xorq	%rax, %rdi
	rolq	%rax
	xorq	%r9, %rcx
	movq	-32(%rsp), %r9
	xorq	%rdi, %r13
	xorq	%r8, %rdx
	movq	%r15, %r8
	rolq	%r8
	xorq	%r9, %rcx
	xorq	%rdx, %r8
	rolq	%rdx
	movq	%rcx, %r9
	xorq	%rcx, %rax
	xorq	%r10, %rdx
	movq	-104(%rsp), %r10
	rolq	%r9
	movq	-80(%rsp), %rcx
	xorq	%r15, %r9
	xorq	%r8, %r10
	rorq	$20, %r13
	xorq	%rax, %r11
	xorq	%r9, %r14
	movq	%r11, %r15
	movq	24(%rsp), %r11
	xorq	%rdx, %r12
	xorq	%rax, %rsi
	rolq	$20, %r15
	xorq	%rdx, %rcx
	xorq	%r8, %rbp
	xorq	%rdi, %rbx
	movq	%r15, 40(%rsp)
	rorq	$21, %r14
	xorq	%r9, %r11
	rolq	$21, %r12
	movq	-96(%rsp), %r15
	rorq	$3, %r11
	rolq	$14, %rsi
	movq	%r11, 24(%rsp)
	rolq	$3, %rbp
	rorq	$19, %rbx
	xorq	%rdi, %r15
	rolq	$28, %rcx
	rolq	%r15
	movq	%r15, 48(%rsp)
	movq	-56(%rsp), %r15
	xorq	%r9, %r15
	rolq	$6, %r15
	movq	%r15, 56(%rsp)
	movq	-32(%rsp), %r15
	xorq	%rdx, %r15
	rolq	$25, %r15
	movq	%r15, -32(%rsp)
	movq	(%rsp), %r15
	xorq	%rax, %r15
	rolq	$8, %r15
	movq	%r15, (%rsp)
	movq	8(%rsp), %r15
	xorq	%r8, %r15
	rolq	$18, %r15
	movq	%r15, 8(%rsp)
	movq	-72(%rsp), %r15
	movq	-88(%rsp), %r11
	xorq	%rax, %r15
	rolq	$27, %r15
	movq	%r15, 64(%rsp)
	movq	-64(%rsp), %r15
	xorq	%r8, %r15
	rorq	$28, %r15
	movq	%r15, 72(%rsp)
	movq	-40(%rsp), %r15
	xorq	%rdi, %r15
	rolq	$10, %r15
	movq	%r15, 80(%rsp)
	movq	-8(%rsp), %r15
	xorq	%r9, %r15
	xorq	%r11, %r9
	movq	-16(%rsp), %r11
	rolq	$15, %r15
	rorq	$2, %r9
	movq	%r15, -8(%rsp)
	movq	32(%rsp), %r15
	xorq	%r11, %r8
	movq	%r9, 32(%rsp)
	movq	-48(%rsp), %r9
	rorq	$23, %r8
	xorq	%rdx, %r15
	xorq	%r9, %rdx
	movq	-24(%rsp), %r9
	rorq	$8, %r15
	rorq	$9, %rdx
	xorq	%r9, %rax
	movq	-112(%rsp), %r9
	rorq	$25, %rax
	movq	%rax, 88(%rsp)
	movq	16(%rsp), %rax
	movq	(%r9), %r11
	xorq	%rdi, %rax
	movq	%rax, %rdi
	movq	%r13, %rax
	xorq	%r10, %r11
	notq	%rax
	rolq	$2, %rdi
	andq	%r14, %rax
	xorq	%rax, %r11
	movq	%r14, %rax
	notq	%rax
	movq	%r11, -104(%rsp)
	andq	%r12, %rax
	xorq	%r13, %rax
	movq	%rax, -96(%rsp)
	movq	%r12, %rax
	notq	%rax
	andq	%rsi, %rax
	xorq	%r14, %rax
	movq	24(%rsp), %r14
	movq	%rax, -88(%rsp)
	movq	%rsi, %rax
	notq	%rax
	andq	%r10, %rax
	notq	%r10
	andq	%r13, %r10
	xorq	%r12, %rax
	movq	%r10, %r11
	movq	%rax, -80(%rsp)
	movq	(%rsp), %r10
	xorq	%rsi, %r11
	movq	40(%rsp), %rsi
	movq	%r11, -72(%rsp)
	movq	%r14, %r11
	movq	%rsi, %rax
	movq	%rsi, %r13
	notq	%r11
	notq	%rax
	andq	%rbp, %rax
	xorq	%rcx, %rax
	movq	%rax, -64(%rsp)
	movq	%rbp, %rax
	notq	%rax
	andq	%rbx, %rax
	xorq	%rax, %r13
	movq	%rbx, %rax
	notq	%rax
	andq	%r14, %rax
	xorq	%rbp, %rax
	movq	%rax, -56(%rsp)
	movq	%r11, %rax
	andq	%rcx, %rax
	notq	%rcx
	andq	%rsi, %rcx
	movq	56(%rsp), %rsi
	xorq	%rbx, %rax
	movq	48(%rsp), %rbx
	xorq	%rcx, %r14
	movq	%rax, -48(%rsp)
	movq	%r14, %r11
	movq	%rsi, %rax
	movq	-32(%rsp), %r14
	movq	%rbx, %rbp
	notq	%rax
	movq	%rsi, %rcx
	andq	%r14, %rax
	xorq	%rax, %rbp
	movq	%r14, %rax
	notq	%rax
	andq	%r10, %rax
	xorq	%rax, %rcx
	movq	%r10, %rax
	movq	%rcx, -40(%rsp)
	movq	%r10, %rcx
	movq	8(%rsp), %r10
	notq	%rax
	movq	-8(%rsp), %r9
	andq	%r10, %rax
	xorq	%rax, %r14
	movq	%r10, %rax
	notq	%rax
	andq	%rbx, %rax
	notq	%rbx
	xorq	%rax, %rcx
	movq	%rbx, %rax
	andq	%rsi, %rax
	movq	%rcx, -32(%rsp)
	movq	72(%rsp), %rcx
	xorq	%rax, %r10
	movq	64(%rsp), %rsi
	movq	%rcx, %rax
	movq	%r10, -24(%rsp)
	movq	80(%rsp), %r10
	notq	%rax
	movq	%rsi, %rbx
	andq	%r10, %rax
	xorq	%rax, %rbx
	movq	%r10, %rax
	notq	%rax
	movq	%rbx, -16(%rsp)
	movq	%rcx, %rbx
	andq	%r9, %rax
	xorq	%rax, %rbx
	movq	%r9, %rax
	notq	%rax
	andq	%r15, %rax
	xorq	%rax, %r10
	movq	%r10, -8(%rsp)
	movq	%r15, %r10
	notq	%r10
	movq	%r10, %r12
	andq	%rsi, %r12
	notq	%rsi
	movq	%rsi, %rax
	movq	88(%rsp), %rsi
	xorq	%r9, %r12
	andq	%rcx, %rax
	movq	32(%rsp), %rcx
	xorq	%r15, %rax
	movq	%rax, (%rsp)
	movq	%rdx, %rax
	notq	%rax
	andq	%rsi, %rax
	xorq	%rcx, %rax
	movq	%rax, 8(%rsp)
	movq	%rsi, %rax
	notq	%rax
	andq	%r8, %rax
	xorq	%rdx, %rax
	movq	%rax, 16(%rsp)
	movq	%r8, %rax
	notq	%rax
	andq	%rdi, %rax
	xorq	%rax, %rsi
	movq	%rdi, %rax
	movq	%rsi, 24(%rsp)
	notq	%rax
	movq	%rcx, %rsi
	andq	%rcx, %rax
	notq	%rsi
	xorq	%r8, %rax
	andq	%rdx, %rsi
	addq	$8, -112(%rsp)
	movq	-112(%rsp), %r9
	movq	%rax, 32(%rsp)
	leaq	192+_ZZ17lhw_score_sha3_v1E9constants(%rip), %rax
	xorq	%rdi, %rsi
	cmpq	%r9, %rax
	jne	.L367
	movq	-104(%rsp), %rcx
	movq	%r11, %r8
	movq	%rbx, %r11
	movq	%rbp, %rbx
	movq	%rbx, 216(%rsp)
	movq	-40(%rsp), %rbx
	movq	%r13, %rbp
	movq	%r14, %r13
	movq	%rcx, 136(%rsp)
	movq	-96(%rsp), %rcx
	movq	%rbx, 224(%rsp)
	movq	-32(%rsp), %rbx
	movq	%rcx, 144(%rsp)
	movq	-88(%rsp), %rcx
	movq	%rbx, 240(%rsp)
	movq	-24(%rsp), %rbx
	movq	%rcx, 152(%rsp)
	movq	-80(%rsp), %rcx
	movq	96(%rsp), %rax
	movq	%rbx, 248(%rsp)
	movq	%rcx, 160(%rsp)
	movq	-72(%rsp), %rcx
	movq	104(%rsp), %r9
	movq	112(%rsp), %rdx
	addq	$1, %rax
	movq	%rbp, 184(%rsp)
	movq	%rcx, 168(%rsp)
	movq	-64(%rsp), %rcx
	movq	-16(%rsp), %rbx
	movq	%r8, 208(%rsp)
	addq	$136, %r9
	movq	%rcx, 176(%rsp)
	movq	-56(%rsp), %rcx
	movq	%r13, 232(%rsp)
	movq	120(%rsp), %rdi
	movq	%rcx, 192(%rsp)
	movq	-48(%rsp), %rcx
	movq	128(%rsp), %r14
	movq	%rcx, 200(%rsp)
	movq	%rbx, 256(%rsp)
	movq	%r11, 264(%rsp)
	cmpq	%rax, %rdx
	jne	.L364
.L363:
	movq	-104(%rsp), %rax
	addq	$352, %rsp
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L372:
	movq	$0, -104(%rsp)
	jmp	.L363
	.size	lhw_score_sha3_v1, .-lhw_score_sha3_v1
	.p2align 4
	.globl	lhw_score_words_v1
	.type	lhw_score_words_v1, @function
lhw_score_words_v1:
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
.L374:
	movq	$0, (%rax)
	addq	$24, %rax
	movl	$0, -8(%rax)
	cmpq	%rdi, %rax
	jne	.L374
	movabsq	$-3750763034362895579, %r15
	xorl	%ebp, %ebp
	xorl	%r10d, %r10d
	movabsq	$1099511628211, %r14
	testq	%rsi, %rsi
	je	.L376
	movq	%rsi, -48(%rsp)
	movq	%rdi, %rsi
	jmp	.L375
	.p2align 4,,10
	.p2align 3
.L414:
	subl	$48, %eax
	cmpb	$9, %al
	jbe	.L378
	addq	$1, %r10
	cmpq	%r10, -48(%rsp)
	je	.L413
.L375:
	movzbl	(%r9,%r10), %eax
	movl	%eax, %ecx
	orl	$32, %ecx
	subl	$97, %ecx
	cmpb	$25, %cl
	ja	.L414
.L378:
	movq	-48(%rsp), %rax
	cmpq	%rax, %r10
	jnb	.L413
	movq	-48(%rsp), %r11
	movq	%r10, %rcx
	movq	%r15, %rax
	jmp	.L377
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L415:
	orl	$32, %edi
.L381:
	movzbl	%dil, %edi
	addq	$1, %rcx
	xorq	%rax, %rdi
	movq	%rdi, %rax
	imulq	%r14, %rax
	cmpq	%rcx, %r11
	je	.L382
.L377:
	movzbl	(%r9,%rcx), %edi
	leal	-65(%rdi), %r8d
	cmpb	$25, %r8b
	jbe	.L415
	leal	-97(%rdi), %r8d
	cmpb	$25, %r8b
	jbe	.L381
	leal	-48(%rdi), %r8d
	cmpb	$9, %r8b
	jbe	.L381
.L382:
	cmpq	%rcx, %r10
	je	.L413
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
	je	.L392
	movq	%rdx, -16(%rsp)
	movq	%rsi, %rdx
	movq	%rcx, %rsi
	movl	%r10d, -4(%rsp)
	movq	%rdx, %rcx
	movq	%r10, -24(%rsp)
	jmp	.L385
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L387:
	addq	$1, %rax
	andl	$8191, %eax
	leaq	(%rax,%rax,2), %rdx
	leaq	0(%r13,%rdx,8), %r8
	movl	16(%r8), %ebx
	testl	%ebx, %ebx
	je	.L416
.L385:
	cmpq	%rdi, (%r8)
	jne	.L387
	cmpl	%r12d, 12(%r8)
	jne	.L387
	testl	%r12d, %r12d
	je	.L411
	movq	-24(%rsp), %rdx
	movl	8(%r8), %r11d
	movq	%rdi, -40(%rsp)
	movq	%rax, -32(%rsp)
	leaq	(%r9,%rdx), %r10
	xorl	%edx, %edx
	jmp	.L389
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L391:
	addl	$1, %edx
	addq	$1, %r10
	cmpl	%edx, %r12d
	je	.L411
.L389:
	leal	(%r11,%rdx), %eax
	movzbl	(%r9,%rax), %edi
	movzbl	(%r10), %eax
	orl	$32, %edi
	orl	$32, %eax
	cmpb	%al, %dil
	je	.L391
	movq	-40(%rsp), %rdi
	movq	-32(%rsp), %rax
	cmpl	%edx, %r12d
	jne	.L387
	.p2align 4
	.p2align 3
.L411:
	movq	%rcx, %rax
	movq	%rsi, %rcx
	addl	$1, %ebx
	movq	-16(%rsp), %rdx
	movq	%rax, %rsi
	movq	-48(%rsp), %rax
	movl	%ebx, 16(%r8)
	cmpq	%rax, %rcx
	jnb	.L413
.L396:
	movq	%rcx, %r10
	jmp	.L375
	.p2align 4,,10
	.p2align 3
.L416:
	movq	%rcx, %rax
	movl	-4(%rsp), %r11d
	movq	-16(%rsp), %rdx
	movq	%rsi, %rcx
	movq	%rax, %rsi
.L392:
	movq	-48(%rsp), %rax
	movq	%rdi, (%r8)
	movl	%r11d, 8(%r8)
	movl	%r12d, 12(%r8)
	movl	$1, 16(%r8)
	cmpq	%rax, %rcx
	jb	.L396
	.p2align 4
	.p2align 3
.L413:
	movq	%rsi, %rdi
.L376:
	movabsq	$-7046029254386353131, %r9
	movabsq	$-4658895280553007687, %r8
	movabsq	$-7723592293110705685, %rsi
	.p2align 6
	.p2align 4
	.p2align 3
.L384:
	movl	16(%rdx), %eax
	testl	%eax, %eax
	je	.L393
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
.L393:
	addq	$24, %rdx
	cmpq	%rdi, %rdx
	jne	.L384
	popq	%rbx
	movq	%rbp, %rax
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
	.size	lhw_score_words_v1, .-lhw_score_words_v1
	.p2align 4
	.globl	lhw_score_soften_v1
	.type	lhw_score_soften_v1, @function
lhw_score_soften_v1:
	endbr64
	pushq	%r12
	movdqa	.LC14(%rip), %xmm4
	movq	%rdx, %r10
	movq	%rdi, %rcx
	pushq	%rbp
	pxor	%xmm1, %xmm1
	leaq	65536(%rdi), %rbp
	pxor	%xmm10, %xmm10
	pushq	%rbx
	movq	%rsi, %rbx
	leaq	4(%rsi), %rsi
	movq	%rsi, %rdx
.L419:
	leaq	2(%rcx), %r11
	leaq	1(%rcx), %r9
	xorl	%eax, %eax
	leaq	3(%rcx), %r8
	leaq	4(%rcx), %rdi
	.p2align 4
	.p2align 3
.L418:
	movdqu	(%r9,%rax), %xmm0
	movdqu	(%r8,%rax), %xmm8
	movdqu	(%rdi,%rax), %xmm7
	movdqu	(%r11,%rax), %xmm3
	movdqa	%xmm8, %xmm6
	movdqa	%xmm0, %xmm2
	movdqu	(%rcx,%rax), %xmm5
	punpckhbw	%xmm1, %xmm8
	punpcklbw	%xmm1, %xmm6
	punpcklbw	%xmm1, %xmm2
	punpckhbw	%xmm1, %xmm0
	paddw	%xmm6, %xmm2
	movdqa	%xmm7, %xmm6
	movdqa	%xmm5, %xmm9
	punpcklbw	%xmm1, %xmm6
	psllw	$2, %xmm2
	paddw	%xmm8, %xmm0
	paddw	%xmm6, %xmm2
	movdqa	%xmm3, %xmm6
	punpckhbw	%xmm1, %xmm3
	punpcklbw	%xmm1, %xmm6
	pmullw	%xmm4, %xmm3
	punpcklbw	%xmm1, %xmm9
	pmullw	%xmm4, %xmm6
	psllw	$2, %xmm0
	punpckhbw	%xmm1, %xmm7
	punpckhbw	%xmm1, %xmm5
	paddw	%xmm7, %xmm0
	paddw	%xmm5, %xmm3
	paddw	%xmm9, %xmm6
	paddw	%xmm3, %xmm0
	paddw	%xmm6, %xmm2
	movups	%xmm0, 16(%rdx,%rax,2)
	movups	%xmm2, (%rdx,%rax,2)
	addq	$16, %rax
	cmpq	$240, %rax
	jne	.L418
	movq	242(%rcx), %xmm6
	movzbl	248(%rcx), %eax
	addq	$256, %rcx
	addq	$512, %rdx
	movq	-15(%rcx), %xmm8
	movq	-13(%rcx), %xmm0
	movdqa	%xmm6, %xmm9
	movq	-16(%rcx), %xmm5
	movq	-12(%rcx), %xmm3
	punpcklbw	%xmm10, %xmm6
	movdqa	%xmm8, %xmm7
	movdqa	%xmm0, %xmm2
	punpcklbw	%xmm10, %xmm9
	movzbl	-4(%rcx), %r9d
	punpcklbw	%xmm10, %xmm7
	punpcklbw	%xmm10, %xmm2
	movzbl	-6(%rcx), %r8d
	movzbl	-5(%rcx), %r11d
	paddw	%xmm7, %xmm2
	movdqa	%xmm9, %xmm7
	movzbl	-7(%rcx), %edi
	addl	%r9d, %eax
	psllw	$1, %xmm7
	leal	(%r8,%r8,2), %r12d
	pshufd	$78, %xmm6, %xmm6
	paddw	%xmm9, %xmm7
	movdqa	%xmm5, %xmm9
	leal	(%rax,%r12,2), %r12d
	psllw	$2, %xmm2
	punpcklbw	%xmm10, %xmm9
	leal	(%rdi,%r11), %eax
	leal	(%r12,%rax,4), %eax
	leal	(%r11,%r11,2), %r12d
	punpcklbw	%xmm10, %xmm8
	psllw	$1, %xmm7
	movw	%ax, -16(%rdx)
	movzbl	-3(%rcx), %eax
	punpcklbw	%xmm10, %xmm0
	paddw	%xmm7, %xmm2
	movdqa	%xmm3, %xmm7
	pshufd	$78, %xmm8, %xmm8
	punpcklbw	%xmm10, %xmm7
	addl	%eax, %edi
	pshufd	$78, %xmm0, %xmm0
	paddw	%xmm9, %xmm7
	leal	(%rdi,%r12,2), %r12d
	punpcklbw	%xmm10, %xmm5
	leal	(%r8,%r9), %edi
	paddw	%xmm8, %xmm0
	punpcklbw	%xmm10, %xmm3
	leal	(%r12,%rdi,4), %edi
	leal	(%r9,%r9,2), %r12d
	pshufd	$78, %xmm5, %xmm5
	paddw	%xmm7, %xmm2
	movw	%di, -14(%rdx)
	movzbl	-2(%rcx), %edi
	pshufd	$78, %xmm3, %xmm3
	psllw	$2, %xmm0
	paddw	%xmm5, %xmm3
	addl	%edi, %r8d
	addl	%r9d, %edi
	movq	%xmm2, -32(%rdx)
	movdqa	%xmm6, %xmm2
	leal	(%r8,%r12,2), %r12d
	leal	(%rax,%r11), %r8d
	psllw	$1, %xmm2
	leal	(%r12,%r8,4), %r8d
	leal	(%rax,%rax,2), %eax
	paddw	%xmm6, %xmm2
	movw	%r8w, -12(%rdx)
	movzbl	-1(%rcx), %r8d
	addl	%r11d, %r8d
	psllw	$1, %xmm2
	leal	(%r8,%rax,2), %eax
	paddw	%xmm2, %xmm0
	leal	(%rax,%rdi,4), %eax
	movw	%ax, -10(%rdx)
	paddw	%xmm3, %xmm0
	movq	%xmm0, -24(%rdx)
	cmpq	%rbp, %rcx
	jne	.L419
	movl	$8388736, %eax
	leaq	514(%r10), %r9
	movq	.LC11(%rip), %xmm7
	movq	.LC12(%rip), %xmm6
	movd	%eax, %xmm4
	movl	$16711935, %eax
	leaq	129028(%rbx), %r11
	movd	%eax, %xmm3
	pshufd	$0, %xmm4, %xmm4
	pshufd	$0, %xmm3, %xmm3
.L421:
	movq	%rsi, %rdx
	leaq	1024(%rsi), %r8
	xorl	%eax, %eax
	addq	$512, %rsi
	leaq	1536(%rdx), %rdi
	leaq	2048(%rdx), %rcx
	.p2align 4
	.p2align 3
.L420:
	movdqu	(%rsi,%rax,2), %xmm5
	movdqu	(%rdi,%rax,2), %xmm0
	movdqu	(%rcx,%rax,2), %xmm1
	movdqu	(%r8,%rax,2), %xmm2
	paddw	%xmm5, %xmm0
	movdqu	(%rdx,%rax,2), %xmm5
	psllw	$2, %xmm0
	paddw	%xmm5, %xmm1
	movdqu	16(%rsi,%rax,2), %xmm5
	paddw	%xmm1, %xmm0
	movdqa	%xmm2, %xmm1
	psllw	$1, %xmm1
	paddw	%xmm2, %xmm1
	movdqu	16(%rcx,%rax,2), %xmm2
	psllw	$1, %xmm1
	paddw	%xmm4, %xmm1
	paddw	%xmm1, %xmm0
	movdqu	16(%rdi,%rax,2), %xmm1
	psrlw	$8, %xmm0
	paddw	%xmm5, %xmm1
	movdqu	16(%rdx,%rax,2), %xmm5
	pand	%xmm3, %xmm0
	psllw	$2, %xmm1
	paddw	%xmm5, %xmm2
	movdqu	16(%r8,%rax,2), %xmm5
	paddw	%xmm2, %xmm1
	movdqa	%xmm5, %xmm2
	psllw	$1, %xmm2
	paddw	%xmm5, %xmm2
	psllw	$1, %xmm2
	paddw	%xmm4, %xmm2
	paddw	%xmm2, %xmm1
	psrlw	$8, %xmm1
	pand	%xmm3, %xmm1
	packuswb	%xmm1, %xmm0
	movups	%xmm0, (%r9,%rax)
	addq	$16, %rax
	cmpq	$240, %rax
	jne	.L420
	movq	992(%rdx), %xmm1
	movzwl	1520(%rdx), %eax
	addq	$256, %r9
	movq	2016(%rdx), %xmm0
	movzwl	2544(%rdx), %ecx
	movq	480(%rdx), %xmm2
	addw	496(%rdx), %cx
	leal	(%rax,%rax,2), %eax
	paddw	%xmm1, %xmm0
	leal	128(%rcx,%rax,2), %eax
	movq	2528(%rdx), %xmm1
	movq	488(%rdx), %xmm5
	movzwl	1008(%rdx), %ecx
	addw	2032(%rdx), %cx
	paddw	%xmm2, %xmm1
	leal	(%rax,%rcx,4), %ecx
	movq	1504(%rdx), %xmm2
	movzwl	1522(%rdx), %eax
	psllw	$2, %xmm0
	movzwl	2546(%rdx), %edi
	movzbl	%ch, %ecx
	addw	498(%rdx), %di
	leal	(%rax,%rax,2), %eax
	movzwl	1010(%rdx), %ebx
	addw	2034(%rdx), %bx
	paddw	%xmm1, %xmm0
	movdqa	%xmm2, %xmm1
	leal	128(%rdi,%rax,2), %eax
	movzwl	2548(%rdx), %edi
	psllw	$1, %xmm1
	leal	(%rax,%rbx,4), %ebx
	movzwl	1524(%rdx), %eax
	addw	500(%rdx), %di
	paddw	%xmm2, %xmm1
	movzwl	502(%rdx), %r8d
	movzbl	%bh, %ebx
	movq	1000(%rdx), %xmm2
	leal	(%rax,%rax,2), %eax
	addw	2550(%rdx), %r8w
	leal	128(%rdi,%rax,2), %eax
	movzwl	2036(%rdx), %edi
	addw	1012(%rdx), %di
	psllw	$1, %xmm1
	leal	(%rax,%rdi,4), %edi
	movzwl	1526(%rdx), %eax
	paddw	%xmm7, %xmm1
	leal	(%rax,%rax,2), %eax
	leal	128(%r8,%rax,2), %r8d
	movzwl	1014(%rdx), %eax
	addw	2038(%rdx), %ax
	paddw	%xmm1, %xmm0
	leal	(%r8,%rax,4), %eax
	movq	2024(%rdx), %xmm1
	andl	$65280, %eax
	paddw	%xmm2, %xmm1
	movq	2536(%rdx), %xmm2
	psrlw	$8, %xmm0
	paddw	%xmm5, %xmm2
	pand	%xmm6, %xmm0
	movq	1512(%rdx), %xmm5
	movl	%edi, %edx
	psllw	$2, %xmm1
	movzbl	%dh, %edi
	orl	%edi, %eax
	paddw	%xmm2, %xmm1
	movdqa	%xmm5, %xmm2
	sall	$8, %eax
	psllw	$1, %xmm2
	orl	%ebx, %eax
	paddw	%xmm5, %xmm2
	sall	$8, %eax
	orl	%ecx, %eax
	movl	%eax, -8(%r9)
	psllw	$1, %xmm2
	paddw	%xmm7, %xmm2
	paddw	%xmm2, %xmm1
	psrlw	$8, %xmm1
	pand	%xmm6, %xmm1
	packuswb	%xmm1, %xmm0
	pshufd	$8, %xmm0, %xmm0
	movq	%xmm0, -16(%r9)
	cmpq	%rsi, %r11
	jne	.L421
	addq	$512, %r10
	movl	$2, %esi
	xorl	%ecx, %ecx
	movabsq	$907216921657846801, %rdi
.L423:
	movq	%rsi, %rax
	mulq	%rdi
	movq	%rsi, %rax
	subq	%rdx, %rax
	shrq	%rax
	addq	%rdx, %rax
	shrq	$5, %rax
	movq	%rax, %rdx
	salq	$4, %rdx
	subq	%rax, %rdx
	leaq	(%rax,%rdx,4), %rdx
	movq	%rsi, %rax
	subq	%rdx, %rax
	addq	$2, %rax
.L422:
	movq	%rcx, %rdx
	salq	$5, %rdx
	subq	%rcx, %rdx
	movzbl	(%r10,%rax), %ecx
	addq	$61, %rax
	addq	%rdx, %rcx
	cmpq	$253, %rax
	jbe	.L422
	addq	$1, %rsi
	addq	$256, %r10
	cmpq	$254, %rsi
	jne	.L423
	popq	%rbx
	movq	%rcx, %rax
	popq	%rbp
	popq	%r12
	ret
	.size	lhw_score_soften_v1, .-lhw_score_soften_v1
	.p2align 4
	.globl	lhw_score_path_v1
	.type	lhw_score_path_v1, @function
lhw_score_path_v1:
	endbr64
	pushq	%r15
	movq	%rdx, %rax
	pcmpeqd	%xmm0, %xmm0
	movq	%rsi, %rdx
	pushq	%r14
	pushq	%r13
	pushq	%r12
	movq	%rsi, %r12
	leaq	1048576(%rsi), %rsi
	pushq	%rbp
	movq	%rdi, %rbp
	pushq	%rbx
	movl	%r8d, -28(%rsp)
	.p2align 4
	.p2align 4
	.p2align 3
.L432:
	movups	%xmm0, (%rdx)
	addq	$32, %rdx
	movups	%xmm0, -16(%rdx)
	cmpq	%rdx, %rsi
	jne	.L432
	movl	%ecx, %edx
	movl	$1, %esi
	movq	$-1, 24(%rax)
	movdqa	.LC17(%rip), %xmm1
	movq	%rdx, 8(%rax)
	leaq	-8(%rsp), %r15
	movq	$-1, 16(%rax)
	movq	$0, -40(%rsp)
	movl	$0, (%r12,%rdx,4)
	.p2align 4
	.p2align 3
.L450:
	leaq	(%rax,%rsi,8), %rcx
	movq	%rdx, %r11
	movq	%rsi, %r9
	movl	%edx, %ebx
	movq	(%rcx), %r10
	shrq	$32, %r11
	movq	$-1, (%rcx)
	movl	%edx, %ecx
	leaq	(%r12,%rcx,4), %r14
	movl	%r11d, %r13d
	subq	$1, %r9
	jne	.L433
	cmpl	%r11d, (%r14)
	jnb	.L472
.L435:
	movl	-28(%rsp), %eax
	movq	-40(%rsp), %rbx
	movl	(%r12,%rax,4), %eax
	salq	$32, %rax
	orq	%rbx, %rax
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
	.p2align 4,,10
	.p2align 3
.L472:
	addq	$1, -40(%rsp)
	cmpl	%edx, -28(%rsp)
	je	.L435
.L442:
	movd	%ebx, %xmm2
	leaq	-24(%rsp), %rdi
	movq	%r9, %rsi
	pshufd	$0, %xmm2, %xmm0
	paddd	%xmm1, %xmm0
	movaps	%xmm0, -24(%rsp)
.L448:
	movl	(%rdi), %r8d
	movzbl	0(%rbp,%r8), %edx
	testb	%dl, %dl
	je	.L444
	movzbl	%dl, %ecx
	leaq	(%r12,%r8,4), %rdx
	addl	%r13d, %ecx
	cmpl	(%rdx), %ecx
	jb	.L473
.L444:
	addq	$4, %rdi
	cmpq	%rdi, %r15
	jne	.L448
	testq	%rsi, %rsi
	je	.L435
.L438:
	movq	8(%rax), %rdx
	jmp	.L450
	.p2align 4,,10
	.p2align 3
.L473:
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
	ja	.L445
	jmp	.L446
	.p2align 5
	.p2align 4,,10
	.p2align 3
.L447:
	movq	%rsi, (%r8)
	cmpq	$1, %rdx
	je	.L453
.L445:
	movq	%rdx, %r8
	shrq	%rdx
	leaq	(%rax,%rdx,8), %r9
	leaq	(%rax,%r8,8), %r8
	movq	(%r9), %rsi
	cmpq	%rsi, %rcx
	jb	.L447
.L446:
	movq	%rcx, (%r8)
	movq	%r10, %rsi
	jmp	.L444
	.p2align 4,,10
	.p2align 3
.L433:
	movl	$2, %edx
	movl	$1, %ecx
	cmpq	$1, %r9
	jne	.L436
	jmp	.L474
	.p2align 6
	.p2align 4,,10
	.p2align 3
.L476:
	movq	%rdx, (%r8)
	leaq	(%rcx,%rcx), %rdx
	cmpq	%rdx, %r9
	jb	.L475
.L436:
	movq	(%rax,%rdx,8), %rdi
	movq	%rcx, %r8
	cmpq	%rdi, 8(%rax,%rdx,8)
	movq	%rdx, %rcx
	adcq	$0, %rcx
	leaq	(%rax,%r8,8), %r8
	leaq	(%rax,%rcx,8), %rdi
	movq	(%rdi), %rdx
	cmpq	%r10, %rdx
	jb	.L476
	movq	%r10, (%r8)
	cmpl	%r11d, (%r14)
	jnb	.L477
.L440:
	movq	%r9, %rsi
	jmp	.L438
	.p2align 4,,10
	.p2align 3
.L453:
	movq	%r9, %r8
	movq	%r10, %rsi
	movq	%rcx, (%r8)
	jmp	.L444
	.p2align 4,,10
	.p2align 3
.L475:
	movq	%rdi, %r8
	movq	%r10, (%r8)
	cmpl	%r11d, (%r14)
	jb	.L440
.L477:
	addq	$1, -40(%rsp)
	cmpl	%ebx, -28(%rsp)
	je	.L435
	addq	$5, %rsi
	cmpq	$65536, %rsi
	jbe	.L442
	popq	%rbx
	xorl	%eax, %eax
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L474:
	movq	%r10, 8(%rax)
	movl	$1, %esi
	cmpl	%r11d, (%r14)
	jb	.L438
	addq	$1, -40(%rsp)
	cmpl	%ebx, -28(%rsp)
	jne	.L442
	jmp	.L435
	.size	lhw_score_path_v1, .-lhw_score_path_v1
	.p2align 4
	.globl	lhw_score_wide_v1
	.type	lhw_score_wide_v1, @function
lhw_score_wide_v1:
	endbr64
	movabsq	$1028001813962170200, %rax
	pushq	%r15
	movq	%rdi, %rdx
	movabsq	$-7046029254386353083, %r9
	movabsq	$-7046029254386353131, %rdi
	pushq	%r14
	addq	%rdx, %r9
	movabsq	$-4658895280553007687, %r11
	movabsq	$-7723592293110705685, %r10
	pushq	%r13
	addq	%rdx, %rdi
	pushq	%r12
	pushq	%rbp
	pushq	%rbx
	movq	%rsi, %rbx
	movq	%rdx, %rsi
	negq	%rsi
	leaq	(%rax,%rsi,8), %r8
	subq	$432, %rsp
	movsd	.LC18(%rip), %xmm2
	movsd	.LC19(%rip), %xmm1
	leaq	40(%rsp), %rcx
	addq	%rcx, %r8
	.p2align 4
	.p2align 3
.L479:
	movq	%rdi, %rsi
	pxor	%xmm0, %xmm0
	shrq	$30, %rsi
	xorq	%rdi, %rsi
	imulq	%r11, %rsi
	movq	%rsi, %rax
	shrq	$27, %rax
	xorq	%rsi, %rax
	imulq	%r10, %rax
	movq	%rax, %rsi
	shrq	$31, %rsi
	xorq	%rsi, %rax
	shrq	$11, %rax
	cvtsi2sdq	%rax, %xmm0
	mulsd	%xmm2, %xmm0
	addsd	%xmm1, %xmm0
	movsd	%xmm0, (%r8,%rdi,8)
	addq	$1, %rdi
	cmpq	%rdi, %r9
	jne	.L479
	movsd	.LC21(%rip), %xmm9
	movq	%rdx, 24(%rsp)
	movq	%rcx, %rdi
	movsd	.LC23(%rip), %xmm8
	movq	%rcx, 32(%rsp)
	unpcklpd	%xmm9, %xmm9
	unpcklpd	%xmm8, %xmm8
.L482:
	movq	8(%rdi), %rax
	movq	(%rdi), %r14
	movq	16(%rdi), %xmm3
	movq	40(%rdi), %xmm4
	movq	%rax, 16(%rsp)
	movq	%r14, %xmm5
	movq	112(%rdi), %rdx
	movq	24(%rdi), %xmm2
	movq	64(%rdi), %xmm11
	movdqa	%xmm3, %xmm6
	movq	72(%rdi), %xmm10
	movq	96(%rdi), %xmm15
	movhps	16(%rsp), %xmm5
	punpcklqdq	%xmm2, %xmm6
	movdqa	%xmm11, %xmm13
	movq	120(%rdi), %rax
	movaps	%xmm5, -120(%rsp)
	movq	32(%rdi), %xmm5
	punpcklqdq	%xmm10, %xmm13
	movdqa	%xmm15, %xmm0
	movaps	%xmm6, -104(%rsp)
	movq	56(%rdi), %xmm6
	movq	%rax, %xmm1
	movdqa	%xmm5, %xmm7
	movaps	%xmm13, -56(%rsp)
	movq	80(%rdi), %xmm13
	punpcklqdq	%xmm4, %xmm7
	movaps	%xmm7, -88(%rsp)
	movq	48(%rdi), %xmm7
	movdqa	%xmm13, %xmm14
	movdqa	%xmm7, %xmm12
	punpcklqdq	%xmm6, %xmm12
	movaps	%xmm12, -72(%rsp)
	movq	88(%rdi), %xmm12
	punpcklqdq	%xmm12, %xmm14
	movaps	%xmm14, -40(%rsp)
	movq	104(%rdi), %xmm14
	punpcklqdq	%xmm14, %xmm0
	movaps	%xmm0, -24(%rsp)
	movq	%rdx, %xmm0
	punpcklqdq	%xmm1, %xmm0
	movaps	%xmm0, -8(%rsp)
	testq	%rbx, %rbx
	je	.L484
	xorl	%eax, %eax
	.p2align 4
	.p2align 3
.L481:
	movapd	-120(%rsp), %xmm7
	movapd	-104(%rsp), %xmm6
	addq	$1, %rax
	movapd	-88(%rsp), %xmm5
	movapd	-72(%rsp), %xmm4
	mulpd	%xmm9, %xmm7
	movapd	-56(%rsp), %xmm3
	movapd	-40(%rsp), %xmm2
	addpd	-120(%rsp), %xmm7
	mulpd	%xmm9, %xmm6
	movapd	-24(%rsp), %xmm1
	addpd	-104(%rsp), %xmm6
	mulpd	%xmm9, %xmm5
	movapd	-8(%rsp), %xmm0
	addpd	-88(%rsp), %xmm5
	mulpd	%xmm9, %xmm4
	addpd	-72(%rsp), %xmm4
	mulpd	%xmm9, %xmm3
	movapd	%xmm7, %xmm10
	mulpd	%xmm8, %xmm10
	addpd	-56(%rsp), %xmm3
	mulpd	%xmm9, %xmm2
	addpd	-40(%rsp), %xmm2
	mulpd	%xmm9, %xmm1
	addpd	-24(%rsp), %xmm1
	mulpd	%xmm9, %xmm0
	addpd	-8(%rsp), %xmm0
	addpd	%xmm7, %xmm10
	movapd	%xmm6, %xmm7
	mulpd	%xmm8, %xmm7
	movaps	%xmm10, -120(%rsp)
	addpd	%xmm6, %xmm7
	movapd	%xmm5, %xmm6
	mulpd	%xmm8, %xmm6
	movaps	%xmm7, -104(%rsp)
	addpd	%xmm5, %xmm6
	movapd	%xmm4, %xmm5
	mulpd	%xmm8, %xmm5
	movaps	%xmm6, -88(%rsp)
	addpd	%xmm4, %xmm5
	movapd	%xmm3, %xmm4
	mulpd	%xmm8, %xmm4
	movaps	%xmm5, -72(%rsp)
	addpd	%xmm3, %xmm4
	movapd	%xmm2, %xmm3
	mulpd	%xmm8, %xmm3
	movaps	%xmm4, -56(%rsp)
	addpd	%xmm2, %xmm3
	movapd	%xmm1, %xmm2
	mulpd	%xmm8, %xmm2
	movaps	%xmm3, -40(%rsp)
	addpd	%xmm1, %xmm2
	movapd	%xmm0, %xmm1
	mulpd	%xmm8, %xmm1
	movaps	%xmm2, -24(%rsp)
	addpd	%xmm0, %xmm1
	movaps	%xmm1, -8(%rsp)
	cmpq	%rax, %rbx
	jne	.L481
	movq	-16(%rsp), %rax
	movdqa	-40(%rsp), %xmm5
	movdqa	-24(%rsp), %xmm6
	movq	-88(%rsp), %rbp
	movq	-112(%rsp), %r14
	movq	-96(%rsp), %r12
	movq	%rax, -88(%rsp)
	movq	-80(%rsp), %r11
	movq	-72(%rsp), %r10
	movq	-64(%rsp), %r9
	movq	-56(%rsp), %r8
	movq	-48(%rsp), %rsi
	movq	-32(%rsp), %rcx
	movq	-8(%rsp), %rdx
	movq	(%rsp), %rax
	movq	-120(%rsp), %r15
	movq	-104(%rsp), %r13
	movq	%xmm5, -120(%rsp)
	movq	%xmm6, -104(%rsp)
.L480:
	movq	%rcx, 88(%rdi)
	movq	-104(%rsp), %rcx
	subq	$-128, %rdi
	movq	%rsi, -56(%rdi)
	movq	-120(%rsp), %rsi
	movq	%rcx, -32(%rdi)
	movq	-88(%rsp), %rcx
	movq	%rax, -8(%rdi)
	leaq	424(%rsp), %rax
	movq	%r15, -128(%rdi)
	movq	%r14, -120(%rdi)
	movq	%r13, -112(%rdi)
	movq	%r12, -104(%rdi)
	movq	%rbp, -96(%rdi)
	movq	%r11, -88(%rdi)
	movq	%r10, -80(%rdi)
	movq	%r9, -72(%rdi)
	movq	%r8, -64(%rdi)
	movq	%rsi, -48(%rdi)
	movq	%rcx, -24(%rdi)
	movq	%rdx, -16(%rdi)
	cmpq	%rax, %rdi
	jne	.L482
	movq	24(%rsp), %rdx
	movq	32(%rsp), %rcx
	movq	%rax, %r8
	movabsq	$-7046029254386353131, %r9
	movabsq	$-4658895280553007687, %rdi
	movabsq	$-7723592293110705685, %rsi
	movq	%rdx, %rax
	.p2align 6
	.p2align 4
	.p2align 3
.L483:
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
	cmpq	%rcx, %r8
	jne	.L483
	addq	$432, %rsp
	popq	%rbx
	popq	%rbp
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	ret
.L484:
	movq	%r14, %r15
	movq	%xmm15, -104(%rsp)
	movq	16(%rsp), %r14
	movq	%xmm12, %rcx
	movq	%xmm11, %r8
	movq	%xmm10, %rsi
	movq	%xmm7, %r10
	movq	%xmm14, -88(%rsp)
	movq	%xmm6, %r9
	movq	%xmm5, %rbp
	movq	%xmm4, %r11
	movq	%xmm13, -120(%rsp)
	movq	%xmm3, %r13
	movq	%xmm2, %r12
	jmp	.L480
	.size	lhw_score_wide_v1, .-lhw_score_wide_v1
	.p2align 4
	.globl	lhw_score_trace_v1
	.type	lhw_score_trace_v1, @function
lhw_score_trace_v1:
	endbr64
	pushq	%r15
	pxor	%xmm1, %xmm1
	movss	.LC35(%rip), %xmm0
	xorl	%edx, %edx
	pushq	%r14
	movq	%rdi, %r9
	movq	%rsi, %r8
	xorl	%eax, %eax
	pushq	%rbx
	movaps	%xmm1, %xmm9
.L491:
	movss	.LC50(%rip), %xmm2
	movq	%rdx, %r10
	xorl	%ecx, %ecx
	pxor	%xmm7, %xmm7
	salq	$8, %r10
	subss	%xmm1, %xmm2
	mulss	.LC37(%rip), %xmm2
	addq	%r8, %r10
	subss	.LC31(%rip), %xmm2
	movaps	%xmm2, %xmm3
	movss	%xmm2, -8(%rsp)
	mulss	%xmm2, %xmm3
	movss	%xmm3, -4(%rsp)
	.p2align 4
	.p2align 3
.L515:
	movss	.LC27(%rip), %xmm1
	subss	.LC36(%rip), %xmm7
	movl	$0x3f800000, -24(%rsp)
	pxor	%xmm15, %xmm15
	mulss	.LC37(%rip), %xmm7
	movss	-8(%rsp), %xmm3
	movl	$4, %r15d
	movss	%xmm15, -36(%rsp)
	divss	%xmm0, %xmm1
	movss	%xmm15, -32(%rsp)
	movss	.LC39(%rip), %xmm4
	movss	.LC33(%rip), %xmm6
	movss	.LC34(%rip), %xmm12
	movss	%xmm15, -28(%rsp)
	leaq	768(%r9), %rdi
	mulss	%xmm1, %xmm7
	mulss	%xmm1, %xmm3
	mulss	%xmm1, %xmm4
	movaps	%xmm7, %xmm11
	movss	%xmm3, -44(%rsp)
	movss	%xmm4, -40(%rsp)
.L492:
	movss	.LC24(%rip), %xmm1
	movq	%r9, %r14
	movq	%r9, %r11
	xorl	%ebx, %ebx
	movss	-44(%rsp), %xmm5
	movss	-40(%rsp), %xmm7
	movl	$24, %esi
	.p2align 4
	.p2align 3
.L495:
	movss	4(%r11), %xmm4
	movss	(%r11), %xmm3
	movaps	%xmm11, %xmm2
	movss	8(%r11), %xmm0
	subss	%xmm6, %xmm4
	subss	%xmm15, %xmm3
	subss	%xmm12, %xmm0
	mulss	%xmm3, %xmm2
	movaps	%xmm4, %xmm8
	mulss	%xmm5, %xmm8
	addss	%xmm8, %xmm2
	movaps	%xmm0, %xmm8
	mulss	%xmm7, %xmm8
	addss	%xmm8, %xmm2
	comiss	%xmm2, %xmm9
	jnb	.L493
	mulss	%xmm3, %xmm3
	movss	12(%r11), %xmm14
	mulss	%xmm4, %xmm4
	mulss	%xmm0, %xmm0
	mulss	%xmm14, %xmm14
	addss	%xmm4, %xmm3
	addss	%xmm3, %xmm0
	movaps	%xmm2, %xmm3
	mulss	%xmm2, %xmm3
	subss	%xmm3, %xmm0
	subss	%xmm0, %xmm14
	comiss	%xmm14, %xmm9
	jnb	.L493
	sqrtss	%xmm14, %xmm14
	subss	%xmm14, %xmm2
	comiss	.LC40(%rip), %xmm2
	jbe	.L493
	comiss	%xmm2, %xmm1
	minss	%xmm1, %xmm2
	cmova	%rbx, %rsi
	movaps	%xmm2, %xmm1
.L493:
	addl	$1, %ebx
	addq	$32, %r11
	cmpl	$24, %ebx
	jne	.L495
	movss	-44(%rsp), %xmm5
	movss	.LC24(%rip), %xmm0
	comiss	%xmm5, %xmm9
	jbe	.L496
	movaps	%xmm6, %xmm0
	xorps	.LC41(%rip), %xmm0
	divss	%xmm5, %xmm0
.L496:
	comiss	%xmm0, %xmm1
	jbe	.L532
	movss	-44(%rsp), %xmm2
	movaps	%xmm0, %xmm1
	pxor	%xmm7, %xmm7
	movss	.LC25(%rip), %xmm10
	mulss	%xmm11, %xmm1
	movaps	%xmm7, %xmm5
	movss	.LC27(%rip), %xmm8
	mulss	%xmm0, %xmm2
	mulss	-40(%rsp), %xmm0
	addss	%xmm15, %xmm1
	addss	%xmm2, %xmm6
	addss	.LC40(%rip), %xmm6
	addss	%xmm12, %xmm0
	movaps	%xmm0, %xmm2
	movss	.LC42(%rip), %xmm0
	addss	%xmm1, %xmm0
	addss	%xmm9, %xmm1
	cvttss2sil	%xmm0, %esi
	movss	.LC42(%rip), %xmm0
	movaps	%xmm1, %xmm15
	addss	%xmm2, %xmm0
	addss	%xmm9, %xmm2
	cvttss2sil	%xmm0, %r11d
	movaps	%xmm2, %xmm12
	movaps	%xmm10, %xmm0
	xorl	%r11d, %esi
	andl	$1, %esi
	jne	.L500
	movss	.LC29(%rip), %xmm1
	movl	.LC28(%rip), %r11d
	movss	%xmm7, -12(%rsp)
	movss	.LC43(%rip), %xmm14
	movss	.LC44(%rip), %xmm13
	movss	%xmm1, -20(%rsp)
	movss	.LC30(%rip), %xmm1
	movl	%r11d, %ebx
	movss	%xmm1, -16(%rsp)
	.p2align 4
	.p2align 3
.L507:
	movss	(%r14), %xmm7
	movss	4(%r14), %xmm1
	movss	8(%r14), %xmm4
	subss	%xmm15, %xmm7
	subss	%xmm6, %xmm1
	subss	%xmm12, %xmm4
	movaps	%xmm7, %xmm2
	movaps	%xmm1, %xmm3
	mulss	%xmm14, %xmm2
	mulss	%xmm10, %xmm3
	addss	%xmm2, %xmm3
	movaps	%xmm4, %xmm2
	mulss	%xmm13, %xmm2
	addss	%xmm2, %xmm3
	comiss	%xmm9, %xmm3
	jbe	.L505
	mulss	%xmm7, %xmm7
	movss	12(%r14), %xmm2
	mulss	%xmm1, %xmm1
	mulss	%xmm4, %xmm4
	mulss	%xmm3, %xmm3
	mulss	%xmm2, %xmm2
	addss	%xmm7, %xmm1
	addss	%xmm4, %xmm1
	subss	%xmm3, %xmm1
	comiss	%xmm1, %xmm2
	ja	.L518
.L505:
	addq	$32, %r14
	cmpq	%r14, %rdi
	jne	.L507
	mulss	.LC29(%rip), %xmm0
	movss	-12(%rsp), %xmm7
	addss	.LC32(%rip), %xmm0
.L503:
	movss	-24(%rsp), %xmm2
	movss	-44(%rsp), %xmm4
	movaps	%xmm8, %xmm14
	movss	.LC27(%rip), %xmm1
	movss	-16(%rsp), %xmm10
	mulss	%xmm2, %xmm0
	movss	-40(%rsp), %xmm3
	subss	%xmm10, %xmm1
	mulss	%xmm1, %xmm0
	movd	%r11d, %xmm1
	mulss	%xmm0, %xmm1
	addss	-36(%rsp), %xmm1
	movss	%xmm1, -36(%rsp)
	movd	%ebx, %xmm1
	mulss	%xmm0, %xmm1
	mulss	-20(%rsp), %xmm0
	addss	-32(%rsp), %xmm1
	addss	-28(%rsp), %xmm0
	movss	%xmm1, -32(%rsp)
	movaps	%xmm11, %xmm1
	movss	%xmm0, -28(%rsp)
	mulss	%xmm7, %xmm1
	movaps	%xmm4, %xmm0
	mulss	%xmm8, %xmm0
	addss	%xmm1, %xmm0
	movaps	%xmm3, %xmm1
	mulss	%xmm5, %xmm1
	addss	%xmm1, %xmm0
	addss	%xmm0, %xmm0
	mulss	%xmm0, %xmm7
	mulss	%xmm0, %xmm14
	mulss	%xmm5, %xmm0
	subss	%xmm7, %xmm11
	subss	%xmm14, %xmm4
	subss	%xmm0, %xmm3
	movss	%xmm4, -44(%rsp)
	movss	%xmm3, -40(%rsp)
	subl	$1, %r15d
	je	.L504
	mulss	%xmm10, %xmm2
	comiss	.LC48(%rip), %xmm2
	movss	%xmm2, -24(%rsp)
	ja	.L492
	.p2align 4
	.p2align 3
.L504:
	movss	-36(%rsp), %xmm5
	comiss	.LC27(%rip), %xmm5
	movl	$16711680, %esi
	jnb	.L510
	movss	.LC49(%rip), %xmm2
	mulss	%xmm5, %xmm2
	cvttss2siq	%xmm2, %rsi
	sall	$16, %esi
.L510:
	movss	-32(%rsp), %xmm5
	comiss	.LC27(%rip), %xmm5
	movl	$65280, %edi
	jnb	.L511
	movss	.LC49(%rip), %xmm1
	mulss	%xmm5, %xmm1
	cvttss2siq	%xmm1, %rdi
	sall	$8, %edi
.L511:
	orl	%edi, %esi
	movss	-28(%rsp), %xmm5
	comiss	.LC27(%rip), %xmm5
	movl	$255, %edi
	jnb	.L512
	movss	.LC49(%rip), %xmm0
	mulss	%xmm5, %xmm0
	cvttss2siq	%xmm0, %rdi
.L512:
	orl	%edi, %esi
	movl	%esi, (%r10,%rcx,4)
	xorq	%rsi, %rax
	addq	$1, %rcx
	movabsq	$1099511628211, %rsi
	imulq	%rsi, %rax
	cmpq	$64, %rcx
	je	.L537
	pxor	%xmm7, %xmm7
	cvtsi2ssl	%ecx, %xmm7
	movaps	%xmm7, %xmm0
	subss	.LC36(%rip), %xmm0
	mulss	.LC37(%rip), %xmm0
	mulss	%xmm0, %xmm0
	addss	-4(%rsp), %xmm0
	addss	.LC38(%rip), %xmm0
	sqrtss	%xmm0, %xmm0
	jmp	.L515
	.p2align 4,,10
	.p2align 3
.L532:
	cmpl	$23, %esi
	ja	.L502
	movss	-44(%rsp), %xmm2
	movaps	%xmm11, %xmm5
	salq	$5, %rsi
	movss	.LC27(%rip), %xmm0
	mulss	%xmm1, %xmm5
	addq	%r9, %rsi
	movss	.LC25(%rip), %xmm10
	movss	.LC40(%rip), %xmm3
	mulss	%xmm1, %xmm2
	divss	12(%rsi), %xmm0
	movl	16(%rsi), %r11d
	mulss	-40(%rsp), %xmm1
	addss	%xmm15, %xmm5
	addss	%xmm6, %xmm2
	addss	%xmm12, %xmm1
	movss	.LC40(%rip), %xmm12
	movaps	%xmm5, %xmm13
	subss	(%rsi), %xmm13
	movaps	%xmm5, %xmm4
	movaps	%xmm2, %xmm14
	subss	4(%rsi), %xmm14
	movaps	%xmm1, %xmm6
	subss	8(%rsi), %xmm6
	movaps	%xmm13, %xmm7
	movss	.LC44(%rip), %xmm13
	mulss	%xmm0, %xmm14
	mulss	%xmm0, %xmm7
	movaps	%xmm6, %xmm5
	movss	20(%rsi), %xmm6
	mulss	%xmm0, %xmm5
	movd	%xmm6, %ebx
	movss	24(%rsi), %xmm6
	movaps	%xmm14, %xmm8
	movss	%xmm6, -20(%rsp)
	movss	28(%rsi), %xmm6
	movss	.LC43(%rip), %xmm14
	mulss	%xmm7, %xmm3
	movss	%xmm6, -16(%rsp)
	movaps	%xmm14, %xmm0
	movaps	%xmm10, %xmm6
	mulss	%xmm8, %xmm6
	mulss	%xmm7, %xmm0
	mulss	%xmm5, %xmm12
	addss	%xmm4, %xmm3
	addss	%xmm6, %xmm0
	movaps	%xmm13, %xmm6
	movaps	%xmm3, %xmm15
	mulss	%xmm5, %xmm6
	addss	%xmm1, %xmm12
	addss	%xmm6, %xmm0
	movss	.LC40(%rip), %xmm6
	mulss	%xmm8, %xmm6
	comiss	%xmm9, %xmm0
	addss	%xmm2, %xmm6
	ja	.L534
.L536:
	movss	.LC32(%rip), %xmm0
	jmp	.L503
	.p2align 4,,10
	.p2align 3
.L518:
	movss	-12(%rsp), %xmm7
	jmp	.L536
.L500:
	movl	.LC30(%rip), %r11d
	movss	%xmm7, -12(%rsp)
	movss	.LC43(%rip), %xmm14
	movl	$0x3e800000, -20(%rsp)
	movss	.LC44(%rip), %xmm13
	movl	%r11d, -16(%rsp)
	movl	%r11d, %ebx
	jmp	.L507
.L534:
	movss	%xmm7, -12(%rsp)
	jmp	.L507
.L502:
	movss	-44(%rsp), %xmm3
	movss	.LC45(%rip), %xmm1
	movaps	%xmm3, %xmm0
	mulss	%xmm1, %xmm0
	addss	%xmm1, %xmm0
	mulss	-24(%rsp), %xmm0
	movss	.LC46(%rip), %xmm1
	mulss	%xmm0, %xmm1
	addss	-36(%rsp), %xmm1
	movss	%xmm1, -36(%rsp)
	movss	.LC47(%rip), %xmm1
	mulss	%xmm0, %xmm1
	addss	-28(%rsp), %xmm0
	addss	-32(%rsp), %xmm1
	movss	%xmm0, -28(%rsp)
	movss	%xmm1, -32(%rsp)
	jmp	.L504
.L537:
	addq	$1, %rdx
	cmpq	$64, %rdx
	je	.L490
	pxor	%xmm1, %xmm1
	movss	.LC50(%rip), %xmm0
	cvtsi2ssl	%edx, %xmm1
	subss	%xmm1, %xmm0
	mulss	.LC37(%rip), %xmm0
	subss	.LC31(%rip), %xmm0
	mulss	%xmm0, %xmm0
	addss	.LC51(%rip), %xmm0
	addss	.LC38(%rip), %xmm0
	sqrtss	%xmm0, %xmm0
	jmp	.L491
.L490:
	popq	%rbx
	popq	%r14
	popq	%r15
	ret
	.size	lhw_score_trace_v1, .-lhw_score_trace_v1
	.p2align 4
	.globl	lhw_score_cycles_v1
	.type	lhw_score_cycles_v1, @function
lhw_score_cycles_v1:
	endbr64
	movq	%rdi, %rsi
	testq	%rdi, %rdi
	je	.L541
	xorl	%ecx, %ecx
	movl	$1, %eax
	movabsq	$-7046029254386353131, %rdx
	.p2align 4
	.p2align 3
.L540:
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
	jb	.L540
	ret
	.p2align 4,,10
	.p2align 3
.L541:
	movl	$1, %eax
	ret
	.size	lhw_score_cycles_v1, .-lhw_score_cycles_v1
	.p2align 4
	.globl	lhw_score_read_v1
	.type	lhw_score_read_v1, @function
lhw_score_read_v1:
	endbr64
	movq	%rsi, %rax
	shrq	$2, %rax
	je	.L551
	pushq	%rbp
	subq	$1, %rax
	pxor	%xmm0, %xmm0
	shrq	$2, %rax
	salq	$7, %rax
	movq	%rsp, %rbp
	andq	$-32, %rsp
	leaq	128(%rdi,%rax), %rax
	subq	$40, %rsp
	movaps	%xmm0, 8(%rsp)
	movaps	%xmm0, 24(%rsp)
	movaps	%xmm0, -24(%rsp)
	movaps	%xmm0, -8(%rsp)
	movaps	%xmm0, -56(%rsp)
	movaps	%xmm0, -40(%rsp)
	movaps	%xmm0, -88(%rsp)
	movaps	%xmm0, -72(%rsp)
	.p2align 4
	.p2align 3
.L545:
	movdqa	(%rdi), %xmm7
	movdqa	16(%rdi), %xmm0
	subq	$-128, %rdi
	movdqa	-96(%rdi), %xmm1
	movdqa	-80(%rdi), %xmm4
	movdqa	-64(%rdi), %xmm6
	movdqa	-48(%rdi), %xmm3
	movdqa	-32(%rdi), %xmm5
	movdqa	-16(%rdi), %xmm2
	paddq	-88(%rsp), %xmm7
	paddq	-72(%rsp), %xmm0
	paddq	-56(%rsp), %xmm1
	paddq	-40(%rsp), %xmm4
	paddq	-24(%rsp), %xmm6
	paddq	-8(%rsp), %xmm3
	movaps	%xmm7, -88(%rsp)
	paddq	8(%rsp), %xmm5
	paddq	24(%rsp), %xmm2
	movaps	%xmm0, -72(%rsp)
	movaps	%xmm1, -56(%rsp)
	movaps	%xmm4, -40(%rsp)
	movaps	%xmm6, -24(%rsp)
	movaps	%xmm3, -8(%rsp)
	movaps	%xmm5, 8(%rsp)
	movaps	%xmm2, 24(%rsp)
	cmpq	%rdi, %rax
	jne	.L545
	paddq	%xmm7, %xmm1
	paddq	%xmm4, %xmm0
	paddq	%xmm6, %xmm1
	paddq	%xmm3, %xmm0
	leave
	paddq	%xmm5, %xmm1
	paddq	%xmm2, %xmm0
	movdqa	%xmm1, %xmm2
	psrldq	$8, %xmm1
	paddq	%xmm2, %xmm1
	paddq	%xmm0, %xmm1
	psrldq	$8, %xmm0
	paddq	%xmm1, %xmm0
	movq	%xmm0, %rax
	ret
	.p2align 4,,10
	.p2align 3
.L551:
	ret
	.size	lhw_score_read_v1, .-lhw_score_read_v1
	.p2align 4
	.globl	lhw_score_write_v1
	.type	lhw_score_write_v1, @function
lhw_score_write_v1:
	endbr64
	pushq	%rbp
	movq	%rsp, %rbp
	andq	$-32, %rsp
	shrq	$2, %rsi
	movq	%rdx, -64(%rsp)
	movq	%rdx, -56(%rsp)
	movq	%rdx, -48(%rsp)
	movdqa	-64(%rsp), %xmm0
	movq	%rdx, -40(%rsp)
	movdqa	-48(%rsp), %xmm1
	je	.L554
	subq	$1, %rsi
	shrq	$2, %rsi
	salq	$7, %rsi
	leaq	(%rdi,%rsi), %rax
	.p2align 6
	.p2align 4
	.p2align 3
.L556:
	movq	%rdi, %rdx
	movaps	%xmm0, (%rdi)
	subq	$-128, %rdi
	movaps	%xmm1, -112(%rdi)
	movaps	%xmm0, -96(%rdi)
	movaps	%xmm1, -80(%rdi)
	movaps	%xmm0, -64(%rdi)
	movaps	%xmm1, -48(%rdi)
	movaps	%xmm0, -32(%rdi)
	movaps	%xmm1, -16(%rdi)
	cmpq	%rax, %rdx
	jne	.L556
.L554:
	leave
	ret
	.size	lhw_score_write_v1, .-lhw_score_write_v1
	.p2align 4
	.globl	lhw_score_copy_v1
	.type	lhw_score_copy_v1, @function
lhw_score_copy_v1:
	endbr64
	shrq	$2, %rdx
	je	.L562
	subq	$1, %rdx
	shrq	$2, %rdx
	salq	$7, %rdx
	leaq	128(%rsi,%rdx), %rax
	.p2align 4
	.p2align 3
.L564:
	movdqa	(%rsi), %xmm7
	movdqa	16(%rsi), %xmm6
	subq	$-128, %rsi
	subq	$-128, %rdi
	movdqa	-96(%rsi), %xmm5
	movdqa	-80(%rsi), %xmm4
	movdqa	-64(%rsi), %xmm3
	movdqa	-48(%rsi), %xmm2
	movdqa	-32(%rsi), %xmm1
	movdqa	-16(%rsi), %xmm0
	movaps	%xmm7, -128(%rdi)
	movaps	%xmm6, -112(%rdi)
	movaps	%xmm5, -96(%rdi)
	movaps	%xmm4, -80(%rdi)
	movaps	%xmm3, -64(%rdi)
	movaps	%xmm2, -48(%rdi)
	movaps	%xmm1, -32(%rdi)
	movaps	%xmm0, -16(%rdi)
	cmpq	%rax, %rsi
	jne	.L564
.L562:
	ret
	.size	lhw_score_copy_v1, .-lhw_score_copy_v1
	.p2align 4
	.globl	lhw_score_walk_v1
	.type	lhw_score_walk_v1, @function
lhw_score_walk_v1:
	endbr64
	movq	%rdi, %rax
	testq	%rsi, %rsi
	je	.L570
	xorl	%edx, %edx
	.p2align 6
	.p2align 4
	.p2align 3
.L571:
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
	jb	.L571
.L570:
	ret
	.size	lhw_score_walk_v1, .-lhw_score_walk_v1
	.section	.rodata
	.align 32
	.type	_ZZ17lhw_score_sha3_v1E9constants, @object
	.size	_ZZ17lhw_score_sha3_v1E9constants, 192
_ZZ17lhw_score_sha3_v1E9constants:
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
	.type	_ZZ20lhw_score_compile_v1E6copies, @object
	.size	_ZZ20lhw_score_compile_v1E6copies, 256
_ZZ20lhw_score_compile_v1E6copies:
	.quad	lhw_score_copy_v1_0
	.quad	lhw_score_copy_v1_1
	.quad	lhw_score_copy_v1_2
	.quad	lhw_score_copy_v1_3
	.quad	lhw_score_copy_v1_4
	.quad	lhw_score_copy_v1_5
	.quad	lhw_score_copy_v1_6
	.quad	lhw_score_copy_v1_7
	.quad	lhw_score_copy_v1_8
	.quad	lhw_score_copy_v1_9
	.quad	lhw_score_copy_v1_10
	.quad	lhw_score_copy_v1_11
	.quad	lhw_score_copy_v1_12
	.quad	lhw_score_copy_v1_13
	.quad	lhw_score_copy_v1_14
	.quad	lhw_score_copy_v1_15
	.quad	lhw_score_copy_v1_16
	.quad	lhw_score_copy_v1_17
	.quad	lhw_score_copy_v1_18
	.quad	lhw_score_copy_v1_19
	.quad	lhw_score_copy_v1_20
	.quad	lhw_score_copy_v1_21
	.quad	lhw_score_copy_v1_22
	.quad	lhw_score_copy_v1_23
	.quad	lhw_score_copy_v1_24
	.quad	lhw_score_copy_v1_25
	.quad	lhw_score_copy_v1_26
	.quad	lhw_score_copy_v1_27
	.quad	lhw_score_copy_v1_28
	.quad	lhw_score_copy_v1_29
	.quad	lhw_score_copy_v1_30
	.quad	lhw_score_copy_v1_31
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
.LC5:
	.long	2
	.long	1
	.align 8
.LC6:
	.long	0
	.long	1
	.align 8
.LC11:
	.value	128
	.value	128
	.value	128
	.value	128
	.align 8
.LC12:
	.value	255
	.value	255
	.value	255
	.value	255
	.section	.rodata.cst16,"aM",@progbits,16
	.align 16
.LC14:
	.byte	6
	.byte	0
	.byte	6
	.byte	0
	.byte	6
	.byte	0
	.byte	6
	.byte	0
	.byte	6
	.byte	0
	.byte	6
	.byte	0
	.byte	6
	.byte	0
	.byte	6
	.byte	0
	.align 16
.LC17:
	.long	1
	.long	-1
	.long	512
	.long	-512
	.section	.rodata.cst8
	.align 8
.LC18:
	.long	0
	.long	1017118720
	.align 8
.LC19:
	.long	0
	.long	1071644672
	.align 8
.LC21:
	.long	0
	.long	1062207488
	.align 8
.LC23:
	.long	-8380424
	.long	-1085278207
	.section	.rodata.cst4,"aM",@progbits,4
	.align 4
.LC24:
	.long	1120403456
	.align 4
.LC25:
	.long	1061997773
	.align 4
.LC27:
	.long	1065353216
	.align 4
.LC28:
	.long	1063675494
	.align 4
.LC29:
	.long	1062836634
	.align 4
.LC30:
	.long	1045220557
	.align 4
.LC31:
	.long	1048576000
	.align 4
.LC32:
	.long	1041865114
	.align 4
.LC33:
	.long	1080033280
	.align 4
.LC34:
	.long	-1061158912
	.align 4
.LC35:
	.long	1072553913
	.align 4
.LC36:
	.long	1107034112
	.align 4
.LC37:
	.long	1023410176
	.align 4
.LC38:
	.long	1074790400
	.align 4
.LC39:
	.long	1069547520
	.align 4
.LC40:
	.long	981668463
	.section	.rodata.cst16
	.align 16
.LC41:
	.long	-2147483648
	.long	0
	.long	0
	.long	0
	.section	.rodata.cst4
	.align 4
.LC42:
	.long	1124073472
	.align 4
.LC43:
	.long	1056293519
	.align 4
.LC44:
	.long	-1095216660
	.align 4
.LC45:
	.long	1056964608
	.align 4
.LC46:
	.long	1053609165
	.align 4
.LC47:
	.long	1058642330
	.align 4
.LC48:
	.long	1008981770
	.align 4
.LC49:
	.long	1132396544
	.align 4
.LC50:
	.long	1102839808
	.align 4
.LC51:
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
