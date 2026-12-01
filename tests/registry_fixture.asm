; Registry prologue and initial instructions, with a minimal epilogue.
; Tests execute real detours in both installation orders, preserving the x64 ABI.
.code
registry_fixture proc
    mov qword ptr [rsp+20h], rbx
    push rbp
    push rsi
    push rdi
    push r12
    push r13
    sub rsp, 20h
    mov r10, qword ptr [rdx+8]
    xor esi, esi
    mov r11, qword ptr [rdx]
    mov rdi, rcx
    mov r13, r9
    mov r12, r8
    mov rbp, rdx
    mov ebx, 811c9dc5h
    mov rax, r8
    add rsp, 20h
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbp
    mov rbx, qword ptr [rsp+20h]
    ret
registry_fixture endp
end
