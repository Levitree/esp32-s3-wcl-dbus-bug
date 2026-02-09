/*
 * PMS Implementation for TEE - RTC FAST Memory Permissions
 *
 * Configures ESP32-S3 SENSITIVE module for TEE operation in RTC FAST memory.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

    /**
     * @brief Configure VECBASE override for both cores and both worlds
     *
     * Sets up the hardware VECBASE override so that all exceptions in both
     * World 0 and World 1 vector through the specified address.
     *
     * When VECBASE_OVERRIDE_SEL = 0b11, the hardware ignores the CPU's
     * VECBASE special register and uses the configured override value.
     * The app's `wsr VECBASE` becomes a no-op for actual vector lookups.
     *
     * @param vecbase The vector table base address (must be 1KB aligned)
     */
    void pms_configure_vecbase_override(uint32_t vecbase);

    /**
     * @brief Lock VECBASE override configuration
     *
     * Once locked, the VECBASE override registers cannot be modified until reset.
     * This prevents World 1 from changing the vector table configuration.
     */
    void pms_lock_vecbase_override(void);

    /**
     * @brief Configure RTC FAST memory permissions with fixed split
     *
     * Splits RTC FAST at 0x600FFFE8 (boundary before ESP-IDF reserved 24 bytes):
     *   - LOW (TEE code+data): WORLD_0=RWX, WORLD_1=RX
     *   - HIGH (esp_clk reserved): WORLD_0=RWX, WORLD_1=RWX
     *
     * The HIGH region must be writable by WORLD_1 for esp_rtc_get_time_us() to work.
     */
    void pms_configure_rtcfast(void);

    /**
     * @brief Dump RTC FAST PMS configuration for debugging
     */
    void pms_dump_rtcfast_config(void);

    /**
     * @brief Configure World Controller peripheral permissions
     *
     * Locks the World Controller peripheral to Core 0, WORLD_0 only.
     * This prevents:
     *   - The app (WORLD_1) from modifying world switch configuration
     *   - Core 1 from accessing the World Controller at all
     *
     * Permissions:
     *   - Core 0 WORLD_0: R+W access
     *   - Core 0 WORLD_1: No access
     *   - Core 1 WORLD_0: No access
     *   - Core 1 WORLD_1: No access
     */
    void pms_configure_world_controller(void);

    /**
     * @brief Lock PIF PMS constraints to prevent memprot from overwriting
     */
    void pms_lock(void);

    /**
     * @brief Check if PIF PMS constraints are locked
     *
     * @return true if locked on both cores, false otherwise
     */
    bool pms_is_locked(void);

#ifdef __cplusplus
}
#endif
