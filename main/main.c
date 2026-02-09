#include <stdio.h>
#include <stdint.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "soc/world_controller_reg.h"
#include "tee_lib.h"

static const char* TAG = "tee_syscall_test";

uint32_t debug() {
    uint32_t statustable_cur = *(volatile uint32_t*)0x600D00FC;  /* STATUSTABLE_CURRENT */
    uint32_t world_phase = *(volatile uint32_t*)0x600D0158;      /* WORLD_PHASE */
    uint32_t ibus = *(volatile uint32_t*)0x600D0150;        /* IBUS */
    uint32_t dbus = *(volatile uint32_t*)0x600D0154;             /* DBUS world */
    return (statustable_cur & 0xFF) | ((world_phase & 0xFF) << 8) | ((ibus & 0xFF) << 16) | ((dbus & 0xFF) << 24);
}

void app_main(void)
{
    ESP_LOGI(TAG, "Testing TEE syscall, before: %08lx", debug());

    uint32_t result = tee_syscall(TEE_OP_TEST, NULL, NULL);
    if (result == 0) {
        ESP_LOGI(TAG, "TEE syscall test PASSED (returned %08lx)", result);
    }
    else {
        ESP_LOGE(TAG, "TEE syscall test FAILED (returned %08lx)", result);
    }

    ESP_LOGI(TAG, "Testing TEE syscall, after: %08lx", debug());

    result = tee_syscall(TEE_OP_TEST, NULL, NULL);
    if (result == 0) {
        ESP_LOGI(TAG, "TEE syscall test PASSED (returned %08lx)", result);
    }
    else {
        ESP_LOGE(TAG, "TEE syscall test FAILED (returned %08lx)", result);
    }

    ESP_LOGI(TAG, "Testing TEE syscall, after: %08lx", debug());

    vTaskDelete(NULL);
}
