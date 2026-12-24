// 32-bit guest code for structured exceptions. It is copied into guest memory (seh.cpp) and runs there, because a
// handler that catches never returns to its caller: only guest frames may lie between a raise and its handler.
//
// EXCEPTION_RECORD: 0 code, 4 flags, 8 next, 12 address, 16 parameter count, 20 parameters (15), 80 bytes.
// CONTEXT: 0x9c edi, 0xa0 esi, 0xa4 ebx, 0xa8 edx, 0xac ecx, 0xb0 eax, 0xb4 ebp, 0xb8 eip, 0xc0 eflags, 0xc4 esp, 716 bytes.
#define RECORD 80
#define CONTEXT 716

    .section .rodata
    .code32
    .balign 16
    .globl hgn_seh32_begin, hgn_seh32_raise, hgn_seh32_unwind, hgn_seh32_fault, hgn_seh32_unhandled_slot, hgn_seh32_end
    .hidden hgn_seh32_begin, hgn_seh32_raise, hgn_seh32_unwind, hgn_seh32_fault, hgn_seh32_unhandled_slot, hgn_seh32_end
hgn_seh32_begin:
hgn_seh32_unhandled_slot: .long 0     // thunk: void (record, context), does not return

// void dispatch(record, context): returns only when a handler asks to continue.
    .balign 16
dispatch:
    push %ebp
    mov %esp, %ebp
    push %ebx
    mov %fs:0, %ebx
1:  cmp $-1, %ebx
    je 2f
    push $0
    mov %esp, %eax
    push %eax
    pushl 12(%ebp)
    push %ebx
    pushl 8(%ebp)
    call *4(%ebx)
    add $20, %esp
    test %eax, %eax
    je 3f
    mov (%ebx), %ebx
    jmp 1b
2:  pushl 12(%ebp)
    pushl 8(%ebp)
    call 4f
4:  pop %eax
    call *(hgn_seh32_unhandled_slot - 4b)(%eax)
    ud2
3:  pop %ebx
    pop %ebp
    ret

// RaiseException(code, flags, count, arguments), stdcall
    .balign 16
hgn_seh32_raise:
    push %ebp
    mov %esp, %ebp
    sub $(RECORD + CONTEXT), %esp
    mov %esi, 0xa0(%esp)
    mov %edi, 0x9c(%esp)
    mov %ebx, 0xa4(%esp)
    movl $0x10007, (%esp)
    mov (%ebp), %eax
    mov %eax, 0xb4(%esp)
    mov 4(%ebp), %eax
    mov %eax, 0xb8(%esp)
    movl $0x202, 0xc0(%esp)
    lea 24(%ebp), %eax
    mov %eax, 0xc4(%esp)
    lea -RECORD(%ebp), %edx
    mov 8(%ebp), %eax
    mov %eax, (%edx)
    mov 12(%ebp), %eax
    and $1, %eax
    mov %eax, 4(%edx)
    movl $0, 8(%edx)
    mov 4(%ebp), %eax
    mov %eax, 12(%edx)
    mov 16(%ebp), %ecx
    mov 20(%ebp), %esi
    test %esi, %esi
    jne 1f
    xor %ecx, %ecx
1:  cmp $15, %ecx
    jbe 2f
    mov $15, %ecx
2:  mov %ecx, 16(%edx)
    lea 20(%edx), %edi
    cld
    rep movsl
    mov %esp, %eax
    push %eax
    push %edx
    call dispatch
    add $8, %esp
    mov 0xa0(%esp), %esi
    mov 0x9c(%esp), %edi
    leave
    ret $16

// RtlUnwind(target frame, target address, record, eax value), stdcall. The compilers' callers pass the address
// behind the call as target, so returning normally is the same.
    .balign 16
hgn_seh32_unwind:
    push %ebp
    mov %esp, %ebp
    sub $(RECORD + CONTEXT), %esp
    push %ebx
    push %esi
    push %edi
    mov 16(%ebp), %esi
    test %esi, %esi
    jne 1f
    lea -RECORD(%ebp), %esi
    movl $0xc0000027, (%esi)
    movl $0, 4(%esi)
    movl $0, 8(%esi)
    movl $0, 12(%esi)
    movl $0, 16(%esi)
1:  orl $2, 4(%esi)
    cmpl $0, 8(%ebp)
    jne 2f
    orl $4, 4(%esi)
2:  mov %fs:0, %ebx
    cmp $-1, %ebx
    je 3f
    cmp 8(%ebp), %ebx
    je 3f
    push $0
    mov %esp, %eax
    push %eax
    lea -(RECORD + CONTEXT)(%ebp), %eax
    push %eax
    push %ebx
    push %esi
    call *4(%ebx)
    add $20, %esp
    mov (%ebx), %eax
    mov %eax, %fs:0
    jmp 2b
3:  andl $~6, 4(%esi)
    mov 20(%ebp), %eax
    pop %edi
    pop %esi
    pop %ebx
    leave
    ret $16

// Entered from the signal handler with record and context on the stack; resumes the context when a handler continues.
    .balign 16
hgn_seh32_fault:
    call dispatch
    mov 4(%esp), %eax
    mov 0xc4(%eax), %esp
    pushl 0xb8(%eax)
    pushl 0xc0(%eax)
    pushl 0xb0(%eax)
    mov 0x9c(%eax), %edi
    mov 0xa0(%eax), %esi
    mov 0xa4(%eax), %ebx
    mov 0xa8(%eax), %edx
    mov 0xac(%eax), %ecx
    mov 0xb4(%eax), %ebp
    pop %eax
    popf
    ret
hgn_seh32_end:
    .code64
    .section .note.GNU-stack,"",@progbits
