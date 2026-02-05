#include <stdio.h>
#include "rtc_lib.h"

void app_main(void)
{
    if (RTC_LIB_JUMP_TABLE->magic == RTC_LIB_MAGIC) {
        int result = rtc_lib_test();
        printf("RTC lib test returned: %d\n", result);
    } else {
        printf("ERROR: RTC lib not loaded\n");
    }
}
