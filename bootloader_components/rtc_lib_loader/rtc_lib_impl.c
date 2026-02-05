#include "rtc_lib.h"

// Functions placed in RTC FAST via linker fragment
__attribute__((section(".rtc_lib.text")))
void rtc_lib_init_impl(void) {
    // Runs in bootloader context - keep minimal
}

__attribute__((section(".rtc_lib.text")))
int rtc_lib_test_impl(void) {
    return 42;
}

// Jump table - also in RTC FAST
__attribute__((section(".rtc_lib.data")))
const rtc_lib_table_t rtc_lib_source = {
    .magic = RTC_LIB_MAGIC,
    .version = 1,
    .init = rtc_lib_init_impl,
    .test = rtc_lib_test_impl,
};
