    .text
    .globl main
main:
    pushq %rbp
    movq %rsp, %rbp
    subq $272, %rsp
    movq $1, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $2, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $1, %rax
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
    jz .L31
    nop
    ;; string literal: field ok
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
    jmp .L41
.L31:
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
    jmp .L41
.L41:
    nop
    movq $7, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    ;; string literal: Red
    pushq $0
    popq %rax
    movq %rax, %rsi
    movq %rdx, %rax
    pushq %rax
    movq %rsi, %rax
    pushq %rax
    popq %rbx
    popq %rax
    cmpq %rbx, %rax
    sete %bl
    movzbq %bl, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq %rdx, %rax
    pushq %rax
    popq %rax
    testq %rax, %rax
    jz .L68
    nop
    ;; string literal: red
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
    movq %rax, %rdx
    jmp .L126
.L68:
    nop
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    ;; string literal: Blue
    pushq $0
    popq %rax
    movq %rax, %rdi
    movq %rsi, %rax
    pushq %rax
    movq %rdi, %rax
    pushq %rax
    popq %rbx
    popq %rax
    cmpq %rbx, %rax
    sete %bl
    movzbq %bl, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rsi, %rax
    pushq %rax
    popq %rax
    testq %rax, %rax
    jz .L116
    nop
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $7, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rcx, %rax
    pushq %rax
    movq %rsi, %rax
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
    jz .L102
    nop
    ;; string literal: variant ok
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
    jmp .L112
.L102:
    nop
    ;; string literal: bad
    pushq $0
    popq %rax
    movq %rax, %rsi
    movq %rsi, %rax
    pushq %rax
    popq %rsi
    call print_value
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    jmp .L112
.L112:
    nop
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    jmp .L122
.L116:
    nop
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    jmp .L122
.L122:
    nop
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    jmp .L126
.L126:
    nop
    movq %rdx, %rax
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
