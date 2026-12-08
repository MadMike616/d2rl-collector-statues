option casemap:none
EXTERN CollectorStatuesGambleFull:PROC
EXTERN CollectorStatuesGambleOffer:PROC
EXTERN CollectorStatuesGambleIdentify:PROC
EXTERN CollectorStatuesGambleFullReturn:QWORD
EXTERN CollectorStatuesGambleOfferReturn:QWORD
EXTERN CollectorStatuesGambleIdentifyReturn:QWORD
EXTERN CollectorStatuesChestDispatch:PROC
EXTERN CollectorStatuesChestReturn:QWORD
EXTERN CollectorStatuesSkipGambleRefill:PROC
EXTERN CollectorStatuesGambleRefillReturn:QWORD
EXTERN CollectorStatuesGambleRefillSkip:QWORD
EXTERN CollectorStatuesGambleCodeEntry:QWORD
EXTERN CollectorStatuesObjectDamageReturn:QWORD
EXTERN CollectorStatuesRackArmorReturn:QWORD
EXTERN CollectorStatuesRackWeaponReturn:QWORD
EXTERN CollectorStatuesChainReturn:QWORD
EXTERN CollectorStatuesRackArmor:PROC
EXTERN CollectorStatuesRackWeapon:PROC
EXTERN CollectorStatuesChainExplosion:PROC
EXTERN CollectorStatuesRunewordReturn:QWORD
EXTERN CollectorStatuesApplyRuneword:PROC
.code
; This mid-function site has live volatile state. Preserve it while checking
; R13=game/R12=purchased item. A statue skips only automatic stock refill,
; reaching the native success acknowledgement after payment and transfer.
RESTORE_REFILL_STATE MACRO
    movdqu xmm0,[rsp+20h]
    movdqu xmm1,[rsp+30h]
    movdqu xmm2,[rsp+40h]
    movdqu xmm3,[rsp+50h]
    movdqu xmm4,[rsp+60h]
    movdqu xmm5,[rsp+70h]
    add rsp,80h
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdx
    pop rcx
    pop rax
    popfq
ENDM
CollectorStatuesGambleRefillBridge PROC
    pushfq
    push rax
    push rcx
    push rdx
    push r8
    push r9
    push r10
    push r11
    sub rsp,80h
    movdqu [rsp+20h],xmm0
    movdqu [rsp+30h],xmm1
    movdqu [rsp+40h],xmm2
    movdqu [rsp+50h],xmm3
    movdqu [rsp+60h],xmm4
    movdqu [rsp+70h],xmm5
    mov rcx,r13
    mov rdx,r12
    call CollectorStatuesSkipGambleRefill
    test al,al
    jnz SkipStatueRefill
    RESTORE_REFILL_STATE
    mov rcx,r12
    push QWORD PTR [CollectorStatuesGambleRefillReturn]
    jmp QWORD PTR [CollectorStatuesGambleCodeEntry]
SkipStatueRefill:
    RESTORE_REFILL_STATE
    jmp QWORD PTR [CollectorStatuesGambleRefillSkip]
CollectorStatuesGambleRefillBridge ENDP
; Restore the operation argument and its class field at the native indirect
; call site. RBX is the dispatcher-selected one-argument handler.
CollectorStatuesChestBridge PROC
    lea rcx,[rsp+30h]
    mov DWORD PTR [rsp+50h],eax
    mov rdx,rbx
    push QWORD PTR [CollectorStatuesChestReturn]
    jmp CollectorStatuesChestDispatch
CollectorStatuesChestBridge ENDP
; Alternate object activation path used by native object damage/skills.
CollectorStatuesObjectDamageBridge PROC
    lea rcx,[rsp+20h]
    mov DWORD PTR [rsp+40h],eax
    mov rdx,rdi
    push QWORD PTR [CollectorStatuesObjectDamageReturn]
    jmp CollectorStatuesChestDispatch
CollectorStatuesObjectDamageBridge ENDP
CollectorStatuesRackArmorBridge PROC
    push QWORD PTR [CollectorStatuesRackArmorReturn]
    jmp CollectorStatuesRackArmor
CollectorStatuesRackArmorBridge ENDP
CollectorStatuesRackWeaponBridge PROC
    push QWORD PTR [CollectorStatuesRackWeaponReturn]
    jmp CollectorStatuesRackWeapon
CollectorStatuesRackWeaponBridge ENDP
CollectorStatuesChainBridge PROC
    push QWORD PTR [CollectorStatuesChainReturn]
    jmp CollectorStatuesChainExplosion
CollectorStatuesChainBridge ENDP
; Native args RCX=target, RDX=inserted rune, R8D=argument are unchanged.
; The guarded caller owns R14=player; provide it as the observer's fourth arg.
; Reproduce CALL's original stack alignment, shadow space and return address.
CollectorStatuesRunewordBridge PROC
    mov r9,r14
    push QWORD PTR [CollectorStatuesRunewordReturn]
    jmp CollectorStatuesApplyRuneword
CollectorStatuesRunewordBridge ENDP
; Each bridge replaces one CALL with a JMP. Reproduce CALL's stack layout,
; including the original return address and all caller-supplied stack args.
; The C++ wrapper forwards the exact native ABI and returns to that address.
CollectorStatuesGambleFullBridge PROC
    push QWORD PTR [CollectorStatuesGambleFullReturn]
    jmp CollectorStatuesGambleFull
CollectorStatuesGambleFullBridge ENDP
CollectorStatuesGambleOfferBridge PROC
    push QWORD PTR [CollectorStatuesGambleOfferReturn]
    jmp CollectorStatuesGambleOffer
CollectorStatuesGambleOfferBridge ENDP
CollectorStatuesGambleIdentifyBridge PROC
    push QWORD PTR [CollectorStatuesGambleIdentifyReturn]
    jmp CollectorStatuesGambleIdentify
CollectorStatuesGambleIdentifyBridge ENDP
END
