// 32-bit guest code for seh_test.cpp, written for these tests. The test copies it into guest memory, so it is position
// independent: everything it needs comes through a Block (offsets below, layout in seh_test.cpp).
#define RAISE 0
#define UNWIND 4
#define OP 8
#define HANDLER 12
#define INNER 16
#define VALUE 20
#define COUNT 24
#define LOG 28

#define EXPORT(name) .globl name; .hidden name; name:

    .section .rodata
    .code32
    .balign 16
EXPORT(guest_begin)

// eax = guarded(block), stdcall: runs block->op under block->handler. The frame is {next, handler, block}.
EXPORT(guest_guarded)
    push %ebp
    mov %esp, %ebp
    mov 8(%ebp), %ecx
    push %ecx
    pushl HANDLER(%ecx)
    pushl %fs:0
    mov %esp, %fs:0
    mov %ecx, %eax
    call *OP(%ecx)
    popl %fs:0
    add $8, %esp
    pop %ebp
    ret $4

// The same as an operation (block in eax): a second frame with block->inner around a software exception.
EXPORT(guest_nested)
    push %eax
    pushl INNER(%eax)
    pushl %fs:0
    mov %esp, %fs:0
    call guest_raise
    popl %fs:0
    add $8, %esp
    ret

// ---- operations: block in eax ----
EXPORT(guest_read)
    mov 0x10, %eax
    ret
EXPORT(guest_write)
    movl $1, 0x24
    ret
EXPORT(guest_divide)
    xor %edx, %edx
    xor %ecx, %ecx
    div %ecx
    ret
EXPORT(guest_illegal)
    ud2
EXPORT(guest_float_divide)          // zero divide unmasked; reported by the next x87 instruction
    pushl $0x27b
    fldcw (%esp)
    pop %ecx
    fldz
    fld1
    fdivp
    fwait
    ret
EXPORT(guest_raise)                 // RaiseException(0xe06d7363, 0, 3, {11, 22, 33}), then 123
    push $33
    push $22
    push $11
    mov %esp, %ecx
    push %ecx
    push $3
    push $0
    push $0xe06d7363
    call *RAISE(%eax)
    add $12, %esp
    mov $123, %eax
    ret
EXPORT(guest_resume)                // reads through a bad pointer that the handler repairs; all else must survive
    push %ebx
    push %esi
    push %edi
    push %ebp
    mov $0x20, %eax
    mov $1, %ebx
    mov $2, %ecx
    mov $4, %edx
    mov $8, %esi
    mov $16, %edi
    mov $32, %ebp
    stc
    mov (%eax), %eax
    adc $0, %eax                    // + 1 when the carry flag survived
    add %ebx, %eax
    add %ecx, %eax
    add %edx, %eax
    add %esi, %eax
    add %edi, %eax
    add %ebp, %eax
    pop %ebp
    pop %edi
    pop %esi
    pop %ebx
    ret

// ---- handlers: cdecl (record, frame, context, dispatcher) ----
log_event:                          // edx = tag, record at 8(%esp) of the caller's view; keeps nothing but the log
    push %ebx
    mov 12(%esp), %eax              // record
    mov 16(%esp), %ebx              // frame
    mov 8(%ebx), %ebx               // block
    mov COUNT(%ebx), %ecx
    incl COUNT(%ebx)
    imul $24, %ecx, %ecx
    lea LOG(%ebx,%ecx), %ecx
    mov %edx, (%ecx)
    mov (%eax), %edx
    mov %edx, 4(%ecx)               // code
    mov 4(%eax), %edx
    mov %edx, 8(%ecx)               // flags
    mov 16(%eax), %edx
    mov %edx, 12(%ecx)              // parameter count
    mov 20(%eax), %edx
    mov %edx, 16(%ecx)
    mov 24(%eax), %edx
    mov %edx, 20(%ecx)
    pop %ebx
    ret

EXPORT(guest_catch)                 // like a compiler's catch: unwind, cut the stack, leave guarded() with the code
    mov $1, %edx
    call log_event
    mov 4(%esp), %esi
    mov 8(%esp), %ebx
    mov 8(%ebx), %edi
    push $0
    push %esi
    push $0
    push %ebx
    call *UNWIND(%edi)
    mov (%esi), %eax
    mov %ebx, %esp
    popl %fs:0
    add $8, %esp
    pop %ebp
    ret $4
EXPORT(guest_pass)                  // continue the search
    mov $2, %edx
    call log_event
    mov $1, %eax
    ret
EXPORT(guest_continue)              // continue the execution
    mov $3, %edx
    call log_event
    xor %eax, %eax
    ret
EXPORT(guest_repair)                // context->eax = block->value, then continue the execution
    mov $4, %edx
    call log_event
    mov 8(%esp), %eax
    mov 8(%eax), %eax
    mov VALUE(%eax), %eax
    mov 12(%esp), %ecx
    mov %eax, 0xb0(%ecx)
    xor %eax, %eax
    ret
EXPORT(guest_end)
    .code64
    .section .note.GNU-stack,"",@progbits
