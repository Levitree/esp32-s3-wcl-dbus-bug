#pragma once
#include <stdint.h>

#define RTC_LIB_BASE        0x600FE000
#define RTC_LIB_MAGIC       0x52544C42  // "RTLB"
#define RTC_LIB_JUMP_TABLE  ((rtc_lib_table_t *)RTC_LIB_BASE)

typedef struct {
    uint32_t magic;
    uint32_t version;
    void (*init)(void);
    int (*test)(void);
} rtc_lib_table_t;

// App calls via fixed address
#define rtc_lib_test()  (RTC_LIB_JUMP_TABLE->test())
