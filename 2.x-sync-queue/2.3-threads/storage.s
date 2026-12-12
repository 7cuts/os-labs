	.file	"storage.c"
	.text
	.section	.rodata
.LC0:
	.string	"init"
.LC1:
	.string	"%s: %s failed: %s\n"
	.text
	.type	node_sync_init, @function
node_sync_init:
.LFB6:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	%fs:40, %rax
	movq	%rax, -8(%rbp)
	xorl	%eax, %eax
	leaq	-12(%rbp), %rax
	movq	%rax, %rdi
	call	pthread_mutexattr_init@PLT
	leaq	-12(%rbp), %rax
	movl	$2, %esi
	movq	%rax, %rdi
	call	pthread_mutexattr_settype@PLT
	movq	-24(%rbp), %rax
	leaq	112(%rax), %rdx
	leaq	-12(%rbp), %rax
	movq	%rax, %rsi
	movq	%rdx, %rdi
	call	pthread_mutex_init@PLT
	movl	%eax, -16(%rbp)
	leaq	-12(%rbp), %rax
	movq	%rax, %rdi
	call	pthread_mutexattr_destroy@PLT
	cmpl	$0, -16(%rbp)
	je	.L4
	movl	-16(%rbp), %eax
	movl	%eax, %edi
	call	strerror@PLT
	movq	%rax, %rcx
	leaq	.LC0(%rip), %rdx
	leaq	__func__.10(%rip), %rsi
	leaq	.LC1(%rip), %rax
	movq	%rax, %rdi
	movl	$0, %eax
	call	printf@PLT
	call	abort@PLT
.L4:
	nop
	movq	-8(%rbp), %rax
	subq	%fs:40, %rax
	je	.L3
	call	__stack_chk_fail@PLT
.L3:
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE6:
	.size	node_sync_init, .-node_sync_init
	.section	.rodata
.LC2:
	.string	"destroy"
	.text
	.type	node_sync_destroy, @function
node_sync_destroy:
.LFB7:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	-24(%rbp), %rax
	addq	$112, %rax
	movq	%rax, %rdi
	call	pthread_mutex_destroy@PLT
	movl	%eax, -4(%rbp)
	cmpl	$0, -4(%rbp)
	je	.L7
	movl	-4(%rbp), %eax
	movl	%eax, %edi
	call	strerror@PLT
	movq	%rax, %rcx
	leaq	.LC2(%rip), %rdx
	leaq	__func__.9(%rip), %rsi
	leaq	.LC1(%rip), %rax
	movq	%rax, %rdi
	movl	$0, %eax
	call	printf@PLT
	call	abort@PLT
.L7:
	nop
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE7:
	.size	node_sync_destroy, .-node_sync_destroy
	.section	.rodata
.LC3:
	.string	"wrlock"
	.text
	.type	node_wrlock, @function
node_wrlock:
.LFB8:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	-24(%rbp), %rax
	addq	$112, %rax
	movq	%rax, %rdi
	call	pthread_mutex_lock@PLT
	movl	%eax, -4(%rbp)
	cmpl	$0, -4(%rbp)
	je	.L10
	movl	-4(%rbp), %eax
	movl	%eax, %edi
	call	strerror@PLT
	movq	%rax, %rcx
	leaq	.LC3(%rip), %rdx
	leaq	__func__.8(%rip), %rsi
	leaq	.LC1(%rip), %rax
	movq	%rax, %rdi
	movl	$0, %eax
	call	printf@PLT
	call	abort@PLT
.L10:
	nop
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE8:
	.size	node_wrlock, .-node_wrlock
	.section	.rodata
.LC4:
	.string	"rdlock"
	.text
	.type	node_rdlock, @function
node_rdlock:
.LFB9:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	-24(%rbp), %rax
	addq	$112, %rax
	movq	%rax, %rdi
	call	pthread_mutex_lock@PLT
	movl	%eax, -4(%rbp)
	cmpl	$0, -4(%rbp)
	je	.L13
	movl	-4(%rbp), %eax
	movl	%eax, %edi
	call	strerror@PLT
	movq	%rax, %rcx
	leaq	.LC4(%rip), %rdx
	leaq	__func__.7(%rip), %rsi
	leaq	.LC1(%rip), %rax
	movq	%rax, %rdi
	movl	$0, %eax
	call	printf@PLT
	call	abort@PLT
.L13:
	nop
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE9:
	.size	node_rdlock, .-node_rdlock
	.section	.rodata
.LC5:
	.string	"unlock"
	.text
	.type	node_unlock, @function
node_unlock:
.LFB10:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	-24(%rbp), %rax
	addq	$112, %rax
	movq	%rax, %rdi
	call	pthread_mutex_unlock@PLT
	movl	%eax, -4(%rbp)
	cmpl	$0, -4(%rbp)
	je	.L16
	movl	-4(%rbp), %eax
	movl	%eax, %edi
	call	strerror@PLT
	movq	%rax, %rcx
	leaq	.LC5(%rip), %rdx
	leaq	__func__.6(%rip), %rsi
	leaq	.LC1(%rip), %rax
	movq	%rax, %rdi
	movl	$0, %eax
	call	printf@PLT
	call	abort@PLT
.L16:
	nop
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE10:
	.size	node_unlock, .-node_unlock
	.section	.rodata
.LC6:
	.string	"node_new: calloc() failed"
.LC7:
	.string	"storage.c"
.LC8:
	.string	"len <= MAX_VALUE_LEN"
	.text
	.type	node_new, @function
node_new:
.LFB11:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -32(%rbp)
	movl	$168, %esi
	movl	$1, %edi
	call	calloc@PLT
	movq	%rax, -8(%rbp)
	cmpq	$0, -8(%rbp)
	jne	.L18
	leaq	.LC6(%rip), %rax
	movq	%rax, %rsi
	movl	$1, %edi
	movl	$0, %eax
	call	err@PLT
.L18:
	cmpq	$0, -24(%rbp)
	je	.L19
	cmpq	$99, -32(%rbp)
	jbe	.L20
	leaq	__PRETTY_FUNCTION__.5(%rip), %rdx
	leaq	.LC7(%rip), %rsi
	leaq	.LC8(%rip), %rax
	movq	%rdx, %rcx
	movl	$108, %edx
	movq	%rax, %rdi
	call	__assert_fail@PLT
.L20:
	movq	-8(%rbp), %rax
	leaq	8(%rax), %rcx
	movq	-32(%rbp), %rdx
	movq	-24(%rbp), %rax
	movq	%rax, %rsi
	movq	%rcx, %rdi
	call	memcpy@PLT
	movq	-8(%rbp), %rdx
	movq	-32(%rbp), %rax
	addq	%rdx, %rax
	addq	$8, %rax
	movb	$0, (%rax)
.L19:
	movq	-8(%rbp), %rax
	movq	%rax, %rdi
	call	node_sync_init
	movq	-8(%rbp), %rax
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE11:
	.size	node_new, .-node_new
	.section	.rodata
	.align 8
.LC9:
	.string	"s->len >= 2 && idx + 1 < s->len"
	.text
	.globl	storage_swap_with_next
	.type	storage_swap_with_next, @function
storage_swap_with_next:
.LFB12:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$64, %rsp
	movq	%rdi, -56(%rbp)
	movq	%rsi, -64(%rbp)
	movq	-56(%rbp), %rax
	movq	8(%rax), %rax
	cmpq	$1, %rax
	jbe	.L23
	movq	-64(%rbp), %rax
	leaq	1(%rax), %rdx
	movq	-56(%rbp), %rax
	movq	8(%rax), %rax
	cmpq	%rax, %rdx
	jb	.L27
.L23:
	leaq	__PRETTY_FUNCTION__.4(%rip), %rdx
	leaq	.LC7(%rip), %rsi
	leaq	.LC9(%rip), %rax
	movq	%rdx, %rcx
	movl	$120, %edx
	movq	%rax, %rdi
	call	__assert_fail@PLT
.L27:
	movq	-56(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	movq	-40(%rbp), %rax
	movq	%rax, %rdi
	call	node_wrlock
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -32(%rbp)
	movq	-32(%rbp), %rax
	movq	%rax, %rdi
	call	node_wrlock
	movq	$0, -24(%rbp)
	jmp	.L25
.L26:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -8(%rbp)
	movq	-8(%rbp), %rax
	movq	%rax, %rdi
	call	node_wrlock
	movq	-40(%rbp), %rax
	movq	%rax, %rdi
	call	node_unlock
	movq	-32(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	-8(%rbp), %rax
	movq	%rax, -32(%rbp)
	addq	$1, -24(%rbp)
.L25:
	movq	-24(%rbp), %rax
	cmpq	-64(%rbp), %rax
	jb	.L26
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -16(%rbp)
	movq	-16(%rbp), %rax
	movq	%rax, %rdi
	call	node_wrlock
	movq	-40(%rbp), %rax
	movq	-16(%rbp), %rdx
	movq	%rdx, (%rax)
	movq	-16(%rbp), %rax
	movq	(%rax), %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, (%rax)
	movq	-16(%rbp), %rax
	movq	-32(%rbp), %rdx
	movq	%rdx, (%rax)
	movq	-16(%rbp), %rax
	movq	%rax, %rdi
	call	node_unlock
	movq	-32(%rbp), %rax
	movq	%rax, %rdi
	call	node_unlock
	movq	-40(%rbp), %rax
	movq	%rax, %rdi
	call	node_unlock
	nop
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE12:
	.size	storage_swap_with_next, .-storage_swap_with_next
	.section	.rodata
.LC10:
	.string	"n"
	.text
	.type	node_destroy, @function
node_destroy:
.LFB13:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$16, %rsp
	movq	%rdi, -8(%rbp)
	cmpq	$0, -8(%rbp)
	jne	.L29
	leaq	__PRETTY_FUNCTION__.3(%rip), %rdx
	leaq	.LC7(%rip), %rsi
	leaq	.LC10(%rip), %rax
	movq	%rdx, %rcx
	movl	$154, %edx
	movq	%rax, %rdi
	call	__assert_fail@PLT
.L29:
	movq	-8(%rbp), %rax
	movq	%rax, %rdi
	call	node_sync_destroy
	movq	-8(%rbp), %rax
	movq	%rax, %rdi
	call	free@PLT
	nop
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE13:
	.size	node_destroy, .-node_destroy
	.section	.rodata
.LC11:
	.string	"malloc()"
	.text
	.globl	storage_init
	.type	storage_init, @function
storage_init:
.LFB14:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$16, %rsp
	movl	$16, %esi
	movl	$1, %edi
	call	calloc@PLT
	movq	%rax, -8(%rbp)
	cmpq	$0, -8(%rbp)
	jne	.L31
	call	__errno_location@PLT
	movl	(%rax), %eax
	testl	%eax, %eax
	je	.L31
	call	__errno_location@PLT
	movl	(%rax), %eax
	movl	%eax, %edi
	call	strerror@PLT
	movq	%rax, %rcx
	leaq	.LC11(%rip), %rdx
	leaq	__func__.2(%rip), %rsi
	leaq	.LC1(%rip), %rax
	movq	%rax, %rdi
	movl	$0, %eax
	call	printf@PLT
	call	abort@PLT
.L31:
	movl	$0, %esi
	movl	$0, %edi
	call	node_new
	movq	-8(%rbp), %rdx
	movq	%rax, (%rdx)
	movq	-8(%rbp), %rax
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE14:
	.size	storage_init, .-storage_init
	.section	.rodata
.LC12:
	.string	"s"
	.align 8
.LC13:
	.string	"value length is to big for storage: %zu (maximum %d)\n"
	.text
	.globl	storage_add
	.type	storage_add, @function
storage_add:
.LFB15:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$48, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -32(%rbp)
	movq	%rdx, -40(%rbp)
	cmpq	$0, -24(%rbp)
	jne	.L34
	leaq	__PRETTY_FUNCTION__.1(%rip), %rdx
	leaq	.LC7(%rip), %rsi
	leaq	.LC12(%rip), %rax
	movq	%rdx, %rcx
	movl	$175, %edx
	movq	%rax, %rdi
	call	__assert_fail@PLT
.L34:
	movq	-40(%rbp), %rax
	movq	%rax, %rdi
	call	strlen@PLT
	movq	%rax, -8(%rbp)
	cmpq	$99, -8(%rbp)
	jbe	.L35
	movq	stderr(%rip), %rax
	movq	-8(%rbp), %rdx
	leaq	.LC13(%rip), %rsi
	movl	$99, %ecx
	movq	%rax, %rdi
	movl	$0, %eax
	call	fprintf@PLT
	call	abort@PLT
.L35:
	cmpq	$0, -32(%rbp)
	je	.L36
	movq	-32(%rbp), %rax
	movq	%rax, -16(%rbp)
	jmp	.L37
.L36:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -16(%rbp)
	jmp	.L38
.L39:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -16(%rbp)
.L38:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	testq	%rax, %rax
	jne	.L39
.L37:
	movq	-8(%rbp), %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, %rsi
	movq	%rax, %rdi
	call	node_new
	movq	-16(%rbp), %rdx
	movq	%rax, (%rdx)
	movq	-24(%rbp), %rax
	movq	8(%rax), %rax
	leaq	1(%rax), %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, 8(%rax)
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE15:
	.size	storage_add, .-storage_add
	.globl	storage_destroy
	.type	storage_destroy, @function
storage_destroy:
.LFB16:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	cmpq	$0, -24(%rbp)
	jne	.L42
	leaq	__PRETTY_FUNCTION__.0(%rip), %rdx
	leaq	.LC7(%rip), %rsi
	leaq	.LC12(%rip), %rax
	movq	%rdx, %rcx
	movl	$199, %edx
	movq	%rax, %rdi
	call	__assert_fail@PLT
.L42:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -16(%rbp)
	jmp	.L43
.L44:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -8(%rbp)
	movq	-16(%rbp), %rax
	movq	%rax, %rdi
	call	node_destroy
	movq	-8(%rbp), %rax
	movq	%rax, -16(%rbp)
.L43:
	cmpq	$0, -16(%rbp)
	jne	.L44
	movq	-24(%rbp), %rax
	movq	%rax, %rdi
	call	free@PLT
	nop
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE16:
	.size	storage_destroy, .-storage_destroy
	.type	cmp, @function
cmp:
.LFB17:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	movq	%rdi, -8(%rbp)
	movq	%rsi, -16(%rbp)
	movq	-8(%rbp), %rax
	cmpq	%rax, -16(%rbp)
	setb	%al
	movzbl	%al, %edx
	movq	-8(%rbp), %rax
	cmpq	-16(%rbp), %rax
	setb	%al
	movzbl	%al, %eax
	subl	%eax, %edx
	movl	%edx, %eax
	popq	%rbp
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE17:
	.size	cmp, .-cmp
	.globl	storage_count_pairs
	.type	storage_count_pairs, @function
storage_count_pairs:
.LFB18:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	subq	$64, %rsp
	movq	%rdi, -56(%rbp)
	movl	%esi, -60(%rbp)
	movq	$0, -40(%rbp)
	movq	-56(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -32(%rbp)
	movq	-32(%rbp), %rax
	movq	%rax, %rdi
	call	node_rdlock
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -24(%rbp)
	jmp	.L48
.L50:
	movq	-24(%rbp), %rax
	movq	%rax, %rdi
	call	node_rdlock
	movq	-56(%rbp), %rax
	movq	(%rax), %rax
	cmpq	%rax, -32(%rbp)
	je	.L49
	movq	-32(%rbp), %rax
	addq	$8, %rax
	movq	%rax, %rdi
	call	strlen@PLT
	movq	%rax, -16(%rbp)
	movq	-24(%rbp), %rax
	addq	$8, %rax
	movq	%rax, %rdi
	call	strlen@PLT
	movq	%rax, -8(%rbp)
	movq	-8(%rbp), %rdx
	movq	-16(%rbp), %rax
	movq	%rdx, %rsi
	movq	%rax, %rdi
	call	cmp
	cmpl	%eax, -60(%rbp)
	jne	.L49
	addq	$1, -40(%rbp)
.L49:
	movq	-32(%rbp), %rax
	movq	%rax, %rdi
	call	node_unlock
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -24(%rbp)
.L48:
	cmpq	$0, -24(%rbp)
	jne	.L50
	movq	-32(%rbp), %rax
	movq	%rax, %rdi
	call	node_unlock
	movq	-40(%rbp), %rax
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE18:
	.size	storage_count_pairs, .-storage_count_pairs
	.section	.rodata
	.align 8
	.type	__func__.10, @object
	.size	__func__.10, 15
__func__.10:
	.string	"node_sync_init"
	.align 16
	.type	__func__.9, @object
	.size	__func__.9, 18
__func__.9:
	.string	"node_sync_destroy"
	.align 8
	.type	__func__.8, @object
	.size	__func__.8, 12
__func__.8:
	.string	"node_wrlock"
	.align 8
	.type	__func__.7, @object
	.size	__func__.7, 12
__func__.7:
	.string	"node_rdlock"
	.align 8
	.type	__func__.6, @object
	.size	__func__.6, 12
__func__.6:
	.string	"node_unlock"
	.align 8
	.type	__PRETTY_FUNCTION__.5, @object
	.size	__PRETTY_FUNCTION__.5, 9
__PRETTY_FUNCTION__.5:
	.string	"node_new"
	.align 16
	.type	__PRETTY_FUNCTION__.4, @object
	.size	__PRETTY_FUNCTION__.4, 23
__PRETTY_FUNCTION__.4:
	.string	"storage_swap_with_next"
	.align 8
	.type	__PRETTY_FUNCTION__.3, @object
	.size	__PRETTY_FUNCTION__.3, 13
__PRETTY_FUNCTION__.3:
	.string	"node_destroy"
	.align 8
	.type	__func__.2, @object
	.size	__func__.2, 13
__func__.2:
	.string	"storage_init"
	.align 8
	.type	__PRETTY_FUNCTION__.1, @object
	.size	__PRETTY_FUNCTION__.1, 12
__PRETTY_FUNCTION__.1:
	.string	"storage_add"
	.align 16
	.type	__PRETTY_FUNCTION__.0, @object
	.size	__PRETTY_FUNCTION__.0, 16
__PRETTY_FUNCTION__.0:
	.string	"storage_destroy"
	.ident	"GCC: (GNU) 16.2.1 20260810"
	.section	.note.GNU-stack,"",@progbits
