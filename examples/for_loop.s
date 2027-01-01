    .text
    .globl sum
sum:
    pushq %rbp
    movq %rsp, %rbp
    subq $176, %rsp
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    popq %rax
    movq %rax, %rdx
    movq %rdx, %rax
    pushq %rax
    movq %rcx, %rax
    pushq %rax
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $5, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    popq %rax
    movq %rax, %rsi
    movq %rsi, %rax
    pushq %rax
    movq %rcx, %rax
    pushq %rax
    jmp .L19
.L19:
    nop
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $5, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdi
    movq %rcx, %rax
    pushq %rax
    movq %rdi, %rax
    pushq %rax
    popq %rbx
    popq %rax
    cmpq %rbx, %rax
    setl %bl
    movzbq %bl, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    testq %rax, %rax
    jz .L66
    nop
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdi
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdi
    movq %rdx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdi
    movq %rdi, %rax
    pushq %rax
    movq %rcx, %rax
    pushq %rax
    popq %rbx
    popq %rax
    addq %rbx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rdx, %rax
    pushq %rax
    movq %rcx, %rax
    pushq %rax
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $1, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdi
    movq %rcx, %rax
    pushq %rax
    movq %rdi, %rax
    pushq %rax
    popq %rbx
    popq %rax
    addq %rbx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rsi, %rax
    pushq %rax
    movq %rcx, %rax
    pushq %rax
    jmp .L19
.L66:
    nop
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rdx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    leave
    ret
    .globl main
main:
    pushq %rbp
    movq %rsp, %rbp
    subq $72, %rsp
    call sum
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $10, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    popq %rbx
    popq %rax
    cmpq %rbx, %rax
    sete %bl
    movzbq %bl, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    testq %rax, %rax
    jz .L20
    nop
    ;; string literal: sum is 10
    pushq $0
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rsi
    call print_value
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    jmp .L30
.L20:
    nop
    ;; string literal: bad
    pushq $0
    popq %rax
    movq %rax, %rdx
    movq %rdx, %rax
    pushq %rax
    popq %rsi
    call print_value
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq %rdx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    jmp .L30
.L30:
    nop
    movq %rcx, %rax
    pushq %rax
    popq %rax
    leave
    ret

    .globl print_value
print_value:
    pushq %rbp
    movq %rsp, %rbp
    subq $48, %rsp
    movq %rdi, %rax
    movl $10, %ecx
    leaq 48(%rsp), %r10
.Lprint_loop:
    decq %r10
    xorq %rdx, %rdx
    divq %rcx
    addq $48, %rdx
    movb %dl, (%r10)
    testq %rax, %rax
    jnz .Lprint_loop
    decq %r10
    movb $10, (%r10)
    movq %r10, %rsi
    leaq 48(%rsp), %rdx
    subq %r10, %rdx
    movl $1, %eax
    movl $1, %edi
    syscall
    leave
    ret
    .section .note.GNU-stack,"",@progbits
