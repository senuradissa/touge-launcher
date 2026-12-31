/* int sceKernelSetCompiledSdkVersion395(int version), which pspdev has no stub
 * for. The labels are our own, so pspdev's stubs of the same library stay in
 * order. */
    .set noreorder

    .section .rodata.sceResident, "a"
    .word   0
sdk395_library:
    .asciz  "SysMemUserForUser"
    .align  2

    .section .lib.stub, "a", @progbits
sdk395_stub:
    .word   sdk395_library
    .word   0x40000000
    .word   0x5
    .word   __executable_start
    .word   __executable_start

    .section .sceStub.text, "ax", @progbits
    .globl  sceKernelSetCompiledSdkVersion395
    .type   sceKernelSetCompiledSdkVersion395, @function
    .ent    sceKernelSetCompiledSdkVersion395, 0
sceKernelSetCompiledSdkVersion395:
    .word   sdk395_stub
    .word   0xEBD5C3E6
    .end    sceKernelSetCompiledSdkVersion395

    .section .rodata.sceNid, "a"
    .word   0xEBD5C3E6
