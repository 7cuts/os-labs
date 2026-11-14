	.file	"mutex.c"
	.text
	.type	my_syscall, @function
my_syscall:
.LFB6:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	movq	%rdi, -24(%rbp)
	movq	%rsi, -32(%rbp)
	movq	%rdx, -40(%rbp)
	movq	%rcx, -48(%rbp)
	movq	%r8, -56(%rbp)
	movq	%r9, -64(%rbp)
	movq	-56(%rbp), %r10
	movq	-64(%rbp), %r8
	movq	16(%rbp), %r9
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rdi
	movq	-40(%rbp), %rsi
	movq	-48(%rbp), %rdx
#APP
# 21 "my_syscall.h" 1
	syscall
# 0 "" 2
#NO_APP
	movq	%rax, -8(%rbp)
	movq	-8(%rbp), %rax
	popq	%rbp
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE6:
	.size	my_syscall, .-my_syscall
	.type	futex, @function
futex:
.LFB7:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$16, %rsp
	movq	%rdi, -8(%rbp)
	movl	%esi, -12(%rbp)
	movl	%edx, -16(%rbp)
	movl	-16(%rbp), %ecx
	movl	-12(%rbp), %eax
	movslq	%eax, %rdx
	movq	-8(%rbp), %rax
	pushq	$0
	movl	$0, %r9d
	movl	$0, %r8d
	movq	%rax, %rsi
	movl	$202, %edi
	call	my_syscall
	addq	$8, %rsp
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE7:
	.size	futex, .-futex
	.type	a_cas, @function
a_cas:
.LFB8:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$48, %rsp
	movq	%rdi, -40(%rbp)
	movl	%esi, -44(%rbp)
	movl	%edx, -48(%rbp)
	movq	%fs:40, %rax
	movq	%rax, -8(%rbp)
	xorl	%eax, %eax
	movq	-40(%rbp), %rax
	movq	%rax, -16(%rbp)
	movl	-48(%rbp), %eax
	movl	%eax, -20(%rbp)
	movl	-20(%rbp), %ecx
	movq	-16(%rbp), %rsi
	leaq	-44(%rbp), %rdx
	movl	(%rdx), %eax
	lock cmpxchgl	%ecx, (%rsi)
	movl	%eax, %ecx
	sete	%al
	testb	%al, %al
	jne	.L7
	movl	%ecx, (%rdx)
.L7:
	movq	-8(%rbp), %rdx
	subq	%fs:40, %rdx
	je	.L8
	call	__stack_chk_fail@PLT
.L8:
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE8:
	.size	a_cas, .-a_cas
	.globl	mythread_mutex_lock
	.type	mythread_mutex_lock, @function
mythread_mutex_lock:
.LFB9:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	pushq	%rbx
	subq	$40, %rsp
	.cfi_offset 3, -24
	movq	%rdi, -40(%rbp)
.L16:
	movq	-40(%rbp), %rax
	movl	4(%rax), %ebx
	call	gettid@PLT
	cmpl	%eax, %ebx
	jne	.L10
	movl	$35, %eax
	jmp	.L11
.L10:
	movq	-40(%rbp), %rax
	movl	$1, %edx
	movl	$0, %esi
	movq	%rax, %rdi
	call	a_cas
	testb	%al, %al
	je	.L12
	movq	-40(%rbp), %rax
	movl	4(%rax), %eax
	testl	%eax, %eax
	je	.L13
	movl	$22, %eax
	jmp	.L11
.L13:
	call	gettid@PLT
	movq	-40(%rbp), %rdx
	movl	%eax, 4(%rdx)
	nop
	movl	$0, %eax
	jmp	.L11
.L12:
	movq	-40(%rbp), %rax
	movl	$1, %edx
	movl	$0, %esi
	movq	%rax, %rdi
	call	futex
	movl	%eax, -20(%rbp)
	cmpl	$0, -20(%rbp)
	jns	.L16
	cmpl	$-11, -20(%rbp)
	je	.L16
	movl	-20(%rbp), %eax
.L11:
	movq	-8(%rbp), %rbx
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE9:
	.size	mythread_mutex_lock, .-mythread_mutex_lock
	.globl	mythread_mutex_unlock
	.type	mythread_mutex_unlock, @function
mythread_mutex_unlock:
.LFB10:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	pushq	%rbx
	subq	$40, %rsp
	.cfi_offset 3, -24
	movq	%rdi, -40(%rbp)
	movq	%fs:40, %rax
	movq	%rax, -24(%rbp)
	xorl	%eax, %eax
	movq	-40(%rbp), %rax
	movl	4(%rax), %ebx
	call	gettid@PLT
	cmpl	%eax, %ebx
	je	.L18
	movl	$1, %eax
	jmp	.L19
.L18:
	movq	-40(%rbp), %rax
	movl	(%rax), %eax
	testl	%eax, %eax
	jne	.L20
	movl	$22, %eax
	jmp	.L19
.L20:
	movq	-40(%rbp), %rax
	movl	$0, 4(%rax)
	movl	$0, -32(%rbp)
	movl	-32(%rbp), %edx
	movq	-40(%rbp), %rax
	xchgl	(%rax), %edx
	movq	-40(%rbp), %rax
	movl	$1, %edx
	movl	$1, %esi
	movq	%rax, %rdi
	call	futex
	movl	%eax, -28(%rbp)
	cmpl	$0, -28(%rbp)
	jns	.L21
	movl	-28(%rbp), %eax
	jmp	.L19
.L21:
	movl	$0, %eax
.L19:
	movq	-24(%rbp), %rdx
	subq	%fs:40, %rdx
	je	.L22
	call	__stack_chk_fail@PLT
.L22:
	movq	-8(%rbp), %rbx
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE10:
	.size	mythread_mutex_unlock, .-mythread_mutex_unlock
	.globl	mythread_mutex_trylock
	.type	mythread_mutex_trylock, @function
mythread_mutex_trylock:
.LFB11:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	pushq	%rbx
	subq	$24, %rsp
	.cfi_offset 3, -24
	movq	%rdi, -24(%rbp)
	movq	-24(%rbp), %rax
	movl	4(%rax), %ebx
	call	gettid@PLT
	cmpl	%eax, %ebx
	jne	.L24
	movl	$-35, %eax
	jmp	.L25
.L24:
	movq	-24(%rbp), %rax
	movl	$1, %edx
	movl	$0, %esi
	movq	%rax, %rdi
	call	a_cas
	testb	%al, %al
	je	.L26
	movq	-24(%rbp), %rax
	movl	4(%rax), %eax
	testl	%eax, %eax
	je	.L27
	movl	$22, %eax
	jmp	.L25
.L27:
	call	gettid@PLT
	movq	-24(%rbp), %rdx
	movl	%eax, 4(%rdx)
	movl	$0, %eax
	jmp	.L25
.L26:
	movl	$16, %eax
.L25:
	movq	-8(%rbp), %rbx
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE11:
	.size	mythread_mutex_trylock, .-mythread_mutex_trylock
	.ident	"GCC: (GNU) 16.2.1 20260810"
	.section	.note.GNU-stack,"",@progbits
