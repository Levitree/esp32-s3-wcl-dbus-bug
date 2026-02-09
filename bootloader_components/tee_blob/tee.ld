/*
 * TEE Blob Linker Script
 *
 * Links standalone TEE code to RTC Fast memory at 0x600FE000.
 * All code and data are placed contiguously - no section attributes needed.
 *
 * Memory Layout:
 *   0x600FE000  Vector table (.rtc.entry.text)
 *   ~0x600FE4F0 TEE literals (must be before text for l32r)
 *   ...         TEE code (.text)
 *   ...         TEE rodata (.rodata)
 *   ...         TEE data (.data)
 *   ...         TEE bss (.bss) - NOLOAD
 *   ...         TEE stack - 2KB
 *   0x600FFFE4  Reserved (core0 messagebox, rtc_timer)
 */

MEMORY
{
    rtc_fast_seg (RWX) : ORIGIN = 0x600FE000, LENGTH = 0x1FE4
}

ENTRY(_TEE_VectorBase)

SECTIONS
{
    /* Vector table at start of RTC Fast */
    .vectors 0x600FE000 :
    {
        _tee_blob_start = ABSOLUTE(.);
        _rtc_tee_vectors_start = ABSOLUTE(.);
        KEEP(*(.rtc.entry.text))
        _rtc_tee_vectors_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /*
     * Literal pools MUST come before text for l32r instruction.
     * l32r loads from addresses that are lower than PC.
     */
    .literal :
    {
        . = ALIGN(4);
        *(.literal .literal.*)
    } > rtc_fast_seg

    /* All TEE executable code */
    .text :
    {
        . = ALIGN(4);
        _tee_text_start = ABSOLUTE(.);
        *(.text .text.*)
        _tee_text_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /* All TEE read-only data */
    .rodata :
    {
        . = ALIGN(4);
        _tee_rodata_start = ABSOLUTE(.);
        *(.rodata .rodata.*)
        _tee_rodata_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /* TEE initialized data */
    .data :
    {
        . = ALIGN(4);
        _tee_data_start = ABSOLUTE(.);
        *(.data .data.*)
        _tee_data_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /* TEE uninitialized data */
    .bss (NOLOAD) :
    {
        . = ALIGN(16);
        _tee_bss_start = ABSOLUTE(.);
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(16);
        _tee_bss_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /* Secure stack for TEE syscall handlers */
    .stack (NOLOAD) :
    {
        . = ALIGN(16);
        _tee_stack_bottom = ABSOLUTE(.);
        . = . + 0x800;  /* 2KB secure stack */
        _tee_stack_top = ABSOLUTE(.);
        _tee_blob_end = ABSOLUTE(.);
    } > rtc_fast_seg

    /* Symbols for blob size calculation */
    _tee_blob_size = _tee_blob_end - _tee_blob_start;

    /* Data that needs to be copied (vectors + text + rodata + data) */
    _tee_load_end = _tee_data_end;
    _tee_load_size = _tee_load_end - _tee_blob_start;
}
