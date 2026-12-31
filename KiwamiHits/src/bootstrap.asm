; x64 tail calls preserve stack arguments and the ABI of all 17 system exports.
; Slow path runs only on a symbol's first use. No work inside DllMain.
option casemap:none
EXTERN KHResolve:PROC
EXTERN KHExports:QWORD
.code
stub MACRO labelname, slot
LOCAL first
labelname PROC FRAME
    .endprolog
    mov rax,qword ptr [KHExports + (slot*8)]
    test rax,rax
    jz first
    jmp rax
first:
    mov r10d,slot
    jmp slow
labelname ENDP
ENDM

slow PROC FRAME
    sub rsp,068h
    .allocstack 068h
    .endprolog
    mov [rsp+070h],rcx
    mov [rsp+078h],rdx
    mov [rsp+080h],r8
    mov [rsp+088h],r9
    movaps [rsp+020h],xmm0
    movaps [rsp+030h],xmm1
    movaps [rsp+040h],xmm2
    movaps [rsp+050h],xmm3
    mov ecx,r10d
    call KHResolve
    mov rcx,[rsp+070h]
    mov rdx,[rsp+078h]
    mov r8,[rsp+080h]
    mov r9,[rsp+088h]
    movaps xmm0,[rsp+020h]
    movaps xmm1,[rsp+030h]
    movaps xmm2,[rsp+040h]
    movaps xmm3,[rsp+050h]
    add rsp,068h
    jmp rax
slow ENDP

stub D3DAssemble,1
stub DebugSetMute,2
stub D3DCompile,3
stub D3DCompressShaders,4
stub D3DCreateBlob,5
stub D3DDecompressShaders,6
stub D3DDisassemble,7
stub D3DDisassemble10Effect,8
stub D3DGetBlobPart,9
stub D3DGetDebugInfo,10
stub D3DGetInputAndOutputSignatureBlob,11
stub D3DGetInputSignatureBlob,12
stub D3DGetOutputSignatureBlob,13
stub D3DPreprocess,14
stub D3DReflect,15
stub D3DReturnFailure1,16
stub D3DStripShader,17
END
