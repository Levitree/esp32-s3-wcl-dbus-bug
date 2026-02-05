#include "rtc_lib.h"

// Reserve space at start of RTC FAST for the jump table
// This prevents heap from using this memory
__attribute__((section(".rtc_lib_reserved"), used))
static volatile uint8_t _rtc_lib_reserved_space[sizeof(rtc_lib_table_t) + 64];
