#include "tee_lib.h"

// Reserve space at start of RTC FAST for the code
__attribute__((section(".lib_tee_reserved"), used))
static volatile uint8_t _lib_tee_reserved_space[0x3200];
