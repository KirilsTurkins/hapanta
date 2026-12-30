# A generated prologue calls with the allocation size in RAX.
# Touch each page below the caller's RSP before it moves the stack.
.text
.globl hapanta_probe_stack
.hidden hapanta_probe_stack
.type hapanta_probe_stack, @function
hapanta_probe_stack:
    .cfi_startproc
    leaq 8(%rsp), %r11
    movq %rax, %r10
.Lpage:
    cmpq $4096, %r10
    jbe .Ltail
    subq $4096, %r11
    testb $0, (%r11)
    subq $4096, %r10
    jmp .Lpage
.Ltail:
    subq %r10, %r11
    testb $0, (%r11)
    ret
    .cfi_endproc
.size hapanta_probe_stack, .-hapanta_probe_stack
.section .note.GNU-stack,"",@progbits
