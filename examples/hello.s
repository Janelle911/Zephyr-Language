    .text
    .globl main
main:
    pushq %rbp
    movq %rsp, %rbp
    subq $40, %rsp
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    ;; string literal: Hello, Zephyr!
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
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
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
