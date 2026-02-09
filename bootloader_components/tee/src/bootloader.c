#include <string.h>

#include "esp_cpu.h"
#include "esp_private/startup_internal.h"
#include "esp_image_format.h"
#include "bootloader_utility.h"

#include "esp_log.h"
#include "wcntl_ll.h"
#include "permc_ll.h"

#include "esp_chip_info.h"
#include "hal/cpu_utility_ll.h"
#include "rom/ets_sys.h"

/* TEE blob data - compiled separately, linked at 0x600FE000 */
#include "tee_blob_data.h"

static const char* TAG = "koios_ssb";

/*
 * Load TEE blob to RTC Fast memory
 * Returns the entry check address (_xt_user_exc_entry_check)
 */
static void load_tee_blob(void)
{
    /* Copy blob to RTC Fast memory */
    void* dest = (void*)TEE_BLOB_LOAD_ADDR;
    memcpy(dest, tee_blob_data, tee_blob_size);

    ESP_LOGI(TAG, "TEE blob loaded: %lu bytes to 0x%08lx",
        (unsigned long)tee_blob_size, (unsigned long)TEE_BLOB_LOAD_ADDR);
}

void patch_and_load_vector_table(uint32_t old_vecbase)
{
    uint32_t* vecbase_fwd_literal = (uint32_t*)0x600FE010;
    *vecbase_fwd_literal = old_vecbase;

    uint32_t vecbase_location = 0x600FE000;

    /* Verify the vector table is properly loaded (check for WindowOverflow4 instruction) */
    if (*(uint32_t*)0x600FE000 != 0x1049c500) {
        ESP_LOGE(TAG, "TEE blob verification failed! expected 0x1049c500 at 0x600FE000, got 0x%08lx",
            (unsigned long)*(uint32_t*)0x600FE000);
        while (1) {}
    }
    else {
        ESP_LOGI(TAG, "TEE blob verified at 0x600FE000");
    }

    permc_ll_set_vecbase(PERMC_CORE_0, PERMC_WORLD_0, vecbase_location);
    permc_ll_set_vecbase(PERMC_CORE_0, PERMC_WORLD_1, vecbase_location);
    permc_ll_set_vecbase(PERMC_CORE_1, PERMC_WORLD_0, vecbase_location);
    permc_ll_set_vecbase(PERMC_CORE_1, PERMC_WORLD_1, vecbase_location);

    permc_ll_lock_vecbase(PERMC_CORE_0, PERMC_WORLD_0);
    permc_ll_lock_vecbase(PERMC_CORE_1, PERMC_WORLD_1);

    ESP_LOGW(TAG, "vecbase locked: 0x%08lx", permc_ll_get_vecbase(PERMC_CORE_0, PERMC_WORLD_1));
}

void bootloader_before_init(void) {
    load_tee_blob();
}

void bootloader_after_init(void) {
    bootloader_state_t bs;
    if (!bootloader_utility_load_partition_table(&bs)) {
        ESP_LOGE(TAG, "Failed to load partition table");
        while (1) {}
    }

    int boot_index = bootloader_utility_get_selected_boot_partition(&bs);
    if (boot_index == INVALID_INDEX) {
        boot_index = FACTORY_INDEX;
    }

    const esp_partition_pos_t* partition = NULL;
    if (boot_index == FACTORY_INDEX) {
        partition = &bs.factory;
    }
    else {
        partition = &bs.ota[boot_index];
    }

    esp_image_metadata_t image_data = { 0 };
    esp_image_verify(ESP_IMAGE_VERIFY_SILENT, partition, &image_data);

    uint32_t app_vecbase = image_data.segments[2].load_addr;
    patch_and_load_vector_table(app_vecbase);

    /* Set up entry check 1 to trigger at UserExceptionVector (must be 4-byte aligned) */
    /* When PC hits this address, world controller switches from WORLD1 to WORLD0 */
    uint32_t user_exc_vector = TEE_BLOB_LOAD_ADDR + TEE_ENTRY_CHECK_OFFSET;
    wcntl_ll_set_entry_check(WCNTL_CORE_0, 1, user_exc_vector);
    ESP_LOGI(TAG, "Entry check set for address: 0x%08lx", (unsigned long)user_exc_vector);

    permc_ll_pif_set_perm(PERMC_CORE_0, PERMC_WORLD_CONTROLLER, PERMC_WORLD_0, PERMC_ACCESS_ALL);
    permc_ll_pif_set_perm(PERMC_CORE_0, PERMC_WORLD_CONTROLLER, PERMC_WORLD_1, PERMC_ACCESS_ALL);
    permc_ll_pif_set_perm(PERMC_CORE_1, PERMC_WORLD_CONTROLLER, PERMC_WORLD_0, PERMC_ACCESS_NONE);
    permc_ll_pif_set_perm(PERMC_CORE_1, PERMC_WORLD_CONTROLLER, PERMC_WORLD_1, PERMC_ACCESS_NONE);

    //permc_ll_irom_set_perm(PERMC_WORLD_0, PERMC_ACCESS_R);
    //permc_ll_irom_set_perm(PERMC_WORLD_1, PERMC_ACCESS_NONE);

    uint32_t entry_addr = image_data.image.entry_addr;
    wcntl_ll_set_w1_entry(WCNTL_CORE_0, entry_addr);

    ESP_LOGI(TAG, "Bootloader after init complete, entry addr: 0x%08lx", (unsigned long)entry_addr);
}

/* Force linker to include this module (hooks are weak symbols) */
void bootloader_hooks_include(void) {}
