option casemap:none
EXTERN CollectorStatuesGambleRefillBridge:PROC
EXTERN CollectorStatuesGambleRefillReturn:QWORD
EXTERN CollectorStatuesGambleRefillSkip:QWORD
EXTERN CollectorStatuesGambleCodeEntry:QWORD
EXTERN RefillCapture:QWORD
EXTERN RefillExpectedFlags:QWORD
EXTERN RefillPredicateArgs:QWORD
EXTERN RefillSkip:DWORD
EXTERN RefillGetterCalls:DWORD
.code
CAPTURE_REFILL_STATE MACRO
    mov [RefillCapture],rax
    mov [RefillCapture+8],rcx
    mov [RefillCapture+16],rdx
    mov [RefillCapture+24],r8
    mov [RefillCapture+32],r9
    mov [RefillCapture+40],r10
    mov [RefillCapture+48],r11
    pushfq
    pop QWORD PTR [RefillCapture+56]
    mov [RefillCapture+64],r13
    mov [RefillCapture+72],r12
    movdqu XMMWORD PTR [RefillCapture+80],xmm0
    movdqu XMMWORD PTR [RefillCapture+96],xmm1
    movdqu XMMWORD PTR [RefillCapture+112],xmm2
    movdqu XMMWORD PTR [RefillCapture+128],xmm3
    movdqu XMMWORD PTR [RefillCapture+144],xmm4
    movdqu XMMWORD PTR [RefillCapture+160],xmm5
ENDM
RunRefillBridge PROC FRAME
    push rbx
    .pushreg rbx
    push r12
    .pushreg r12
    push r13
    .pushreg r13
    sub rsp,60h
    .allocstack 60h
    .endprolog
    mov [RefillSkip],ecx
    lea rax,ResumeNormal
    mov [CollectorStatuesGambleRefillReturn],rax
    lea rax,ResumeSkip
    mov [CollectorStatuesGambleRefillSkip],rax
    lea rax,OriginalCodeGetter
    mov [CollectorStatuesGambleCodeEntry],rax
    mov QWORD PTR [rsp+20h],112
    mov QWORD PTR [rsp+28h],113
    mov QWORD PTR [rsp+30h],114
    mov QWORD PTR [rsp+38h],115
    mov r13,1111h
    mov r12,2222h
    mov rcx,3333h
    mov rdx,4444h
    mov r8,5555h
    mov r9,6666h
    mov r10,7777h
    mov r11,8888h
    mov rax,123456789abcdefh
    pcmpeqb xmm0,xmm0
    movdqa xmm1,xmm0
    movdqa xmm2,xmm0
    movdqa xmm3,xmm0
    movdqa xmm4,xmm0
    movdqa xmm5,xmm0
    cmp rax,1
    pushfq
    pop QWORD PTR [RefillExpectedFlags]
    jmp CollectorStatuesGambleRefillBridge
ResumeSkip:
    CAPTURE_REFILL_STATE
    mov ebx,1
    jmp CaptureStack
ResumeNormal:
    xor ebx,ebx
CaptureStack:
    mov rax,[rsp+20h]
    mov [RefillCapture+176],rax
    mov rax,[rsp+28h]
    mov [RefillCapture+184],rax
    mov rax,[rsp+30h]
    mov [RefillCapture+192],rax
    mov rax,[rsp+38h]
    mov [RefillCapture+200],rax
    mov eax,ebx
    add rsp,60h
    pop r13
    pop r12
    pop rbx
    ret
RunRefillBridge ENDP

; The predicate deliberately destroys every volatile register/flag/XMM value.
CollectorStatuesSkipGambleRefill PROC
    mov [RefillPredicateArgs],rcx
    mov [RefillPredicateArgs+8],rdx
    xor rcx,rcx
    xor rdx,rdx
    xor r8,r8
    xor r9,r9
    xor r10,r10
    xor r11,r11
    pxor xmm0,xmm0
    pxor xmm1,xmm1
    pxor xmm2,xmm2
    pxor xmm3,xmm3
    pxor xmm4,xmm4
    pxor xmm5,xmm5
    mov eax,[RefillSkip]
    ret
CollectorStatuesSkipGambleRefill ENDP
OriginalCodeGetter PROC
    CAPTURE_REFILL_STATE
    mov rax,[rsp]
    mov [RefillCapture+208],rax
    inc DWORD PTR [RefillGetterCalls]
    mov eax,206e6972h
    ret
OriginalCodeGetter ENDP
END
