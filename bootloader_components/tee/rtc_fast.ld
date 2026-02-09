/*
 * RTC Fast Memory Layout for TEE
 *
 * 0x600FE000  ┌─────────────────────────────────┐  ← _TEE_VectorBase (VECBASE)
 *             │ .rtc_tee_vectors                │
 *             │   WindowOverflow4  (0x000)      │
 *             │   literals         (0x010-0x03F)│  ← embedded in padding
 *             │   WindowUnderflow4 (0x040)      │
 *             │   ...                           │
 *             │   DoubleException  (0x3C0)      │
 *             │   _xt_user_exc, _xt_syscall_exc │
 * ~0x600FE4F0 ├─────────────────────────────────┤
 *             │ .tee_text                       │  ← TEE C code (tee_syscall_dispatch)
 *             ├─────────────────────────────────┤
 *             │ .tee_rodata                     │  ← TEE constants
 *             ├─────────────────────────────────┤
 *             │ .tee_data                       │  ← TEE initialized data
 *             ├─────────────────────────────────┤
 *             │ .tee_bss (NOLOAD)               │  ← TEE uninitialized data
 *             ├─────────────────────────────────┤
 *             │ .tee_stack (NOLOAD)             │  ← 2KB secure stack
 * ~0x600FF???├─────────────────────────────────┤
 * 0x600FFFE4  │ Reserved: core0 messagebox      │  4 bytes
 * 0x600FFFE8  │ Reserved: rtc_timer_retain      │  24 bytes
 * 0x60100000  └─────────────────────────────────┘
 */

MEMORY
{
    rtc_fast_seg (RWX) : ORIGIN = 0x600FE000, LENGTH = 0x1FE4  /* 8KB - 28 bytes reserved */
}

SECTIONS
{
    /*
     * Vector table at start of RTC Fast (0x600FE000)
     * Literals are embedded at offset 0x010 within the table padding.
     */
    .rtc_tee_vectors 0x600FE000 :
    {
        _rtc_tee_vectors_start = ABSOLUTE(.);
        KEEP(*(.rtc.entry.text))
        _rtc_tee_vectors_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /*
     * TEE executable code - C functions for syscall handlers
     * Place functions here with: __attribute__((section(".tee.text")))
     * Or use TEE_FUNC macro from tee_internal.h
     */
    .tee_text :
    {
        . = ALIGN(4);
        _tee_text_start = ABSOLUTE(.);
        *(.tee.text)
        *(.tee.text.*)
        _tee_text_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /*
     * TEE read-only data - constants, lookup tables
     */
    .tee_rodata :
    {
        . = ALIGN(4);
        _tee_rodata_start = ABSOLUTE(.);
        *(.tee.rodata)
        *(.tee.rodata.*)
        _tee_rodata_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /*
     * TEE initialized data
     */
    .tee_data :
    {
        . = ALIGN(4);
        _tee_data_start = ABSOLUTE(.);
        *(.tee.data)
        *(.tee.data.*)
        _tee_data_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /*
     * TEE BSS - uninitialized data (NOLOAD)
     */
    .tee_bss (NOLOAD) :
    {
        . = ALIGN(16);
        _tee_bss_start = ABSOLUTE(.);
        *(.tee.bss)
        *(.tee.bss.*)
        . = ALIGN(16);
        _tee_bss_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /*
     * Secure stack for TEE syscall handlers (NOLOAD)
     * 2KB stack for C code execution in secure world
     */
    .tee_stack (NOLOAD) :
    {
        . = ALIGN(16);
        _tee_stack_bottom = ABSOLUTE(.);
        . = . + 0x800;              /* 2KB secure stack */
        _tee_stack_top = ABSOLUTE(.);
    } > rtc_fast_seg
}
