; SPDX-License-Identifier: GPL-3.0-only
; Copyright (c) 2026 cashboxs (original project material only)
; TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

EXTERN RpaSiteReturn:QWORD
EXTERN RpaServerCell:QWORD
EXTERN RpaContinue:QWORD
EXTERN RpaObserver:QWORD
PUBLIC RpaDispatch
.code
RpaReplay PROC FRAME
    push rbx
    .pushreg rbx
    sub rsp,20h
    .allocstack 20h
    .endprolog
    mov rbx,RpaServerCell
    mov rbx,[rbx]
    jmp QWORD PTR [RpaContinue]
RpaReplay ENDP

RpaDispatchFrame PROC FRAME
    push rbx
    .pushreg rbx
    sub rsp,20h
    .allocstack 20h
    .endprolog
RpaDispatch LABEL NEAR
    mov r11,RpaSiteReturn
    cmp [rsp+28h],r11
    je observe
    mov rbx,RpaServerCell
    mov rbx,[rbx]
    jmp QWORD PTR [RpaContinue]
observe:
    add rsp,20h
    pop rbx
    jmp QWORD PTR [RpaObserver]
RpaDispatchFrame ENDP
END
