#include "esp_log.h"
#include "rtc_lib.h"
#include <string.h>

static const char* TAG = "rtc_lib";

/* Linker symbols for copy */
extern char _rtc_lib_load_start[];
extern char _rtc_lib_start[];
extern char _rtc_lib_end[];

void bootloader_after_init(void) {
    rtc_lib_table_t* dest = (rtc_lib_table_t*)RTC_LIB_BASE;

    if (dest->magic == RTC_LIB_MAGIC) {
        ESP_LOGI(TAG, "Already resident");
        return;
    }

    /* Copy from DRAM (LMA) to RTC FAST (VMA) */
    size_t size = _rtc_lib_end - _rtc_lib_start;
    memcpy((void*)_rtc_lib_start, _rtc_lib_load_start, size);

    ESP_LOGI(TAG, "Loaded %d bytes @ 0x%08x", size, RTC_LIB_BASE);
    dest->init();
    ESP_LOGI(TAG, "Init complete");
}

/* Force linker to include this module (hooks are weak symbols) */
void bootloader_hooks_include(void) {}
