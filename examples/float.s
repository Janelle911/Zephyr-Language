    .text
    .globl main
main:
    pushq %rbp
    movq %rsp, %rbp
    subq $168, %rsp
    movabsq $4609434218613702656, %rax
    movq %rax, %xmm0
    movq %xmm0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movabsq $4612811918334230528, %rax
    movq %rax, %xmm0
    movq %xmm0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    popq %rbx
    popq %rax
    movq %rax, %xmm0
    movq %rbx, %xmm1
    addsd %xmm1, %xmm0
    movq %xmm0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movabsq $4616189618054758400, %rax
    movq %rax, %xmm0
    movq %xmm0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    popq %rbx
    popq %rax
    movq %rax, %xmm0
    movq %rbx, %xmm1
    ucomisd %xmm1, %xmm0
    sete %al
    movzbq %al, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    testq %rax, %rax
    jz .L28
    nop
    ;; string literal: float ok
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
    jmp .L38
.L28:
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
    jmp .L38
.L38:
    nop
    movabsq $4615964438073389875, %rax
    movq %rax, %xmm0
    movq %xmm0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq %rcx, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $3, %rax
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
    jz .L62
    nop
    ;; string literal: cast ok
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
    jmp .L72
.L62:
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
    jmp .L72
.L72:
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
