option casemap:none
EXTERN CollectorStatuesGambleOfferBridge:PROC
EXTERN CollectorStatuesGambleOfferReturn:QWORD
EXTERN CollectorStatuesChestBridge:PROC
EXTERN CollectorStatuesChestReturn:QWORD
EXTERN CollectorStatuesObjectDamageBridge:PROC
EXTERN CollectorStatuesObjectDamageReturn:QWORD
EXTERN CollectorStatuesRackArmorBridge:PROC
EXTERN CollectorStatuesRackArmorReturn:QWORD
EXTERN CollectorStatuesRunewordBridge:PROC
EXTERN CollectorStatuesRunewordReturn:QWORD
EXTERN CollectorStatuesChainBridge:PROC
EXTERN CollectorStatuesChainReturn:QWORD
.code
CollectorTestChainBridge PROC FRAME
    sub rsp,28h
    .allocstack 28h
    .endprolog
    lea rax,ResumeChain
    mov CollectorStatuesChainReturn,rax
    jmp CollectorStatuesChainBridge
ResumeChain:
    add rsp,28h
    ret
CollectorTestChainBridge ENDP
CollectorTestRunewordBridge PROC FRAME
    push r14
    .pushreg r14
    sub rsp,30h
    .allocstack 30h
    .endprolog
    mov r14,r9
    mov r9d,0BEEFh
    lea rax,ResumeRuneword
    mov CollectorStatuesRunewordReturn,rax
    jmp CollectorStatuesRunewordBridge
ResumeRuneword:
    add rsp,30h
    pop r14
    ret
CollectorTestRunewordBridge ENDP
CollectorTestObjectDamageBridge PROC FRAME
    push rdi
    .pushreg rdi
    sub rsp,60h
    .allocstack 60h
    .endprolog
    mov [rsp+20h],rcx
    mov [rsp+28h],rdx
    mov [rsp+30h],r8
    mov eax,r9d
    mov rdi,[rsp+90h]
    lea r10,ResumeDamage
    mov CollectorStatuesObjectDamageReturn,r10
    jmp CollectorStatuesObjectDamageBridge
ResumeDamage:
    add rsp,60h
    pop rdi
    ret
CollectorTestObjectDamageBridge ENDP
CollectorTestRackBridge PROC FRAME
    sub rsp,38h
    .allocstack 38h
    .endprolog
    mov rax,[rsp+60h]
    mov [rsp+20h],rax
    mov rax,[rsp+68h]
    mov [rsp+28h],rax
    lea rax,ResumeRack
    mov CollectorStatuesRackArmorReturn,rax
    jmp CollectorStatuesRackArmorBridge
ResumeRack:
    add rsp,38h
    ret
CollectorTestRackBridge ENDP
CollectorTestChestBridge PROC FRAME
    push rbx
    .pushreg rbx
    sub rsp,70h
    .allocstack 70h
    .endprolog
    mov QWORD PTR [rsp+30h],rcx
    mov QWORD PTR [rsp+38h],rdx
    mov QWORD PTR [rsp+40h],r8
    mov eax,r9d
    mov rbx,QWORD PTR [rsp+0a0h]
    lea r10,ResumeChest
    mov QWORD PTR [CollectorStatuesChestReturn],r10
    jmp CollectorStatuesChestBridge
ResumeChest:
    add rsp,70h
    pop rbx
    ret
CollectorTestChestBridge ENDP
; Exercise the production JMP bridge with a real fifth stack argument.
CollectorTestGambleOfferBridge PROC FRAME
    sub rsp,38h
    .allocstack 38h
    .endprolog
    mov rax,[rsp+60h]
    mov [rsp+20h],rax
    lea rax,ResumeGamble
    mov CollectorStatuesGambleOfferReturn,rax
    jmp CollectorStatuesGambleOfferBridge
ResumeGamble:
    add rsp,38h
    ret
CollectorTestGambleOfferBridge ENDP
END
