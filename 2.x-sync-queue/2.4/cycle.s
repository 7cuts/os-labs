	.file	"cycle.c"
	.text
	.local	global_cnt
	.comm	global_cnt,8,8
	.type	thread_count, @function
thread_count:
.LFB6:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	movq	%rdi, -24(%rbp)
	movl	$0, -4(%rbp)
	jmp	.L2
.L3:
	movq	global_cnt(%rip), %rax
	addq	$1, %rax
	movq	%rax, global_cnt(%rip)
	addl	$1, -4(%rbp)
.L2:
	cmpl	$9999, -4(%rbp)
	jle	.L3
	movl	$0, %eax
	popq	%rbp
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE6:
	.size	thread_count, .-thread_count
	.section	.rodata
	.align 8
.LC0:
	.string	"usage: \n\t%s: [%d - no sync, %d - with mymutex, %d - with myspinlock]"
.LC1:
	.string	"Unknown mode: %d\n"
.LC2:
	.string	"pthread_create failed: %s\n"
	.align 8
.LC3:
	.string	"global count = %ld, expected = %ld\n"
.LC4:
	.string	"diff = %ld"
	.text
	.globl	main
	.type	main, @function
main:
.LFB7:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$8048, %rsp
	movl	%edi, -8036(%rbp)
	movq	%rsi, -8048(%rbp)
	movq	%fs:40, %rax
	movq	%rax, -8(%rbp)
	xorl	%eax, %eax
	cmpl	$2, -8036(%rbp)
	je	.L6
	movq	-8048(%rbp), %rax
	movq	(%rax), %rdx
	movq	stderr(%rip), %rax
	leaq	.LC0(%rip), %rsi
	movl	$2, %r9d
	movl	$1, %r8d
	movl	$0, %ecx
	movq	%rax, %rdi
	movl	$0, %eax
	call	fprintf@PLT
	movl	$1, %eax
	jmp	.L15
.L6:
	movq	-8048(%rbp), %rax
	addq	$8, %rax
	movq	(%rax), %rax
	movq	%rax, %rdi
	call	atoi@PLT
	movl	%eax, -8024(%rbp)
	cmpl	$0, -8024(%rbp)
	js	.L8
	cmpl	$2, -8024(%rbp)
	jle	.L9
.L8:
	movq	stderr(%rip), %rax
	movl	-8024(%rbp), %edx
	leaq	.LC1(%rip), %rcx
	movq	%rcx, %rsi
	movq	%rax, %rdi
	movl	$0, %eax
	call	fprintf@PLT
	movq	-8048(%rbp), %rax
	movq	(%rax), %rdx
	movq	stderr(%rip), %rax
	leaq	.LC0(%rip), %rsi
	movl	$2, %r9d
	movl	$1, %r8d
	movl	$0, %ecx
	movq	%rax, %rdi
	movl	$0, %eax
	call	fprintf@PLT
	movl	$1, %eax
	jmp	.L15
.L9:
	movl	$0, -8032(%rbp)
	jmp	.L10
.L12:
	leaq	-8016(%rbp), %rax
	movl	-8032(%rbp), %edx
	movslq	%edx, %rdx
	salq	$3, %rdx
	addq	%rdx, %rax
	leaq	thread_count(%rip), %rdx
	movl	$0, %ecx
	movl	$0, %esi
	movq	%rax, %rdi
	call	pthread_create@PLT
	movl	%eax, -8020(%rbp)
	cmpl	$0, -8020(%rbp)
	je	.L11
	movl	-8020(%rbp), %eax
	movl	%eax, %edi
	call	strerror@PLT
	movq	%rax, %rdx
	movq	stderr(%rip), %rax
	leaq	.LC2(%rip), %rcx
	movq	%rcx, %rsi
	movq	%rax, %rdi
	movl	$0, %eax
	call	fprintf@PLT
	movl	$1, %eax
	jmp	.L15
.L11:
	addl	$1, -8032(%rbp)
.L10:
	cmpl	$999, -8032(%rbp)
	jle	.L12
	movl	$0, -8028(%rbp)
	jmp	.L13
.L14:
	movl	-8028(%rbp), %eax
	cltq
	movq	-8016(%rbp,%rax,8), %rax
	movl	$0, %esi
	movq	%rax, %rdi
	call	pthread_join@PLT
	addl	$1, -8028(%rbp)
.L13:
	cmpl	$999, -8028(%rbp)
	jle	.L14
	movq	global_cnt(%rip), %rax
	leaq	.LC3(%rip), %rcx
	movl	$10000000, %edx
	movq	%rax, %rsi
	movq	%rcx, %rdi
	movl	$0, %eax
	call	printf@PLT
	movq	global_cnt(%rip), %rax
	leaq	-10000000(%rax), %rdx
	leaq	.LC4(%rip), %rax
	movq	%rdx, %rsi
	movq	%rax, %rdi
	movl	$0, %eax
	call	printf@PLT
	movl	$0, %eax
.L15:
	movq	-8(%rbp), %rdx
	subq	%fs:40, %rdx
	je	.L16
	call	__stack_chk_fail@PLT
.L16:
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE7:
	.size	main, .-main
	.ident	"GCC: (GNU) 16.2.1 20261122"
	.section	.note.GNU-stack,"",@progbits
