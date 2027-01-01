    .text
    .globl main
main:
    pushq %rbp
    movq %rsp, %rbp
    subq $312, %rsp
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    call canvas_clear
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $79, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $209, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq $197, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    popq %rax
    movq %rax, %rsi
    popq %rax
    movq %rax, %rdi
    call set_color
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $40, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $40, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq $180, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq $100, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdi
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    movq %rsi, %rax
    pushq %rax
    movq %rdi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    popq %rax
    movq %rax, %rdx
    popq %rax
    movq %rax, %rsi
    popq %rax
    movq %rax, %rdi
    call draw_rect
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $246, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $173, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq $85, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    popq %rax
    movq %rax, %rsi
    popq %rax
    movq %rax, %rdi
    call set_color
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $340, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $180, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq $60, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    popq %rax
    movq %rax, %rsi
    popq %rax
    movq %rax, %rdi
    call draw_circle
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $252, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $129, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq $129, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    movq %rsi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    popq %rax
    movq %rax, %rsi
    popq %rax
    movq %rax, %rdi
    call set_color
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $40, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $280, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdx
    movq $600, %rax
    pushq %rax
    popq %rax
    movq %rax, %rsi
    movq $280, %rax
    pushq %rax
    popq %rax
    movq %rax, %rdi
    movq %rcx, %rax
    pushq %rax
    movq %rdx, %rax
    pushq %rax
    movq %rsi, %rax
    pushq %rax
    movq %rdi, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    popq %rax
    movq %rax, %rdx
    popq %rax
    movq %rax, %rsi
    popq %rax
    movq %rax, %rdi
    call draw_line
    pushq %rax
    popq %rax
    movq %rax, %rcx
    movq $0, %rax
    pushq %rax
    popq %rax
    movq %rax, %rcx
    ;; string literal: canvas_demo ready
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
