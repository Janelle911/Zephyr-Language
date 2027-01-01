    .text
    .globl main
main:
    pushq %rbp
    movq %rsp, %rbp
    subq $104, %rsp
    movq $1, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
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
    jz .L16
    nop
    ;; string literal: zero
    pushq $0
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    jmp .L37
.L16:
    nop
    movq $1, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq %rdx, %rax
    pushq %rax
    popq %rax
    testq %rax, %rax
    jz .L27
    nop
    ;; string literal: other
    pushq $0
    popq %rax
    movq %rax, %rdx
    movq %rdx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    jmp .L33
.L27:
    nop
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    jmp .L33
.L33:
    nop
    movq %rdx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    jmp .L37
.L37:
    nop
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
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
