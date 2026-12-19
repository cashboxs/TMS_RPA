; SPDX-License-Identifier: GPL-3.0-only
; Copyright (c) 2026 cashboxs (original project material only)
; TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

.code
CallJoinOnce PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    call rcx
    add rsp, 28h
    ret
CallJoinOnce ENDP
END
