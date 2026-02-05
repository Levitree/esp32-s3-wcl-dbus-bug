/* RTC FAST memory region */
MEMORY
{
    rtc_fast_seg (RWX) : ORIGIN = 0x600FE000, LENGTH = 0x800
}

/* Code linked for RTC FAST (VMA) but stored in DRAM (LMA) */
SECTIONS
{
    /* Mark start in DRAM for copy source */
    .rtc_lib_load_start (NOLOAD) :
    {
        _rtc_lib_load_start = ABSOLUTE(.);
    } > dram_seg

    /* Actual content - VMA in RTC FAST, LMA follows in DRAM */
    .rtc_lib 0x600FE000 : AT(_rtc_lib_load_start)
    {
        _rtc_lib_start = ABSOLUTE(.);
        *(.rtc_lib.data)
        *(.rtc_lib.text)
        _rtc_lib_end = ABSOLUTE(.);
    }
}
