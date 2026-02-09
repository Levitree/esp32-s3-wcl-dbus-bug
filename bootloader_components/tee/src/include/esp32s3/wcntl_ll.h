// Copyright 2020-2022 Espressif Systems (Shanghai) PTE LTD
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//         http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#pragma once

#include "soc/soc.h"
#include "soc/world_controller_reg.h"
#include "wcntl_def.h"

#ifdef __cplusplus
extern "C" {
#endif

    typedef enum {
        WCNTL_CORE_0 = 0,
        WCNTL_CORE_1
    } wcntl_core_t;

    typedef enum {
        WCNTL_WORLD_0 = 0,
        WCNTL_WORLD_1
    } wcntl_world_t;

    static inline uint32_t wcntl_ll_get_reg_for_core(wcntl_core_t core, uint32_t reg) {
        switch (core) {
        case WCNTL_CORE_0:
            return reg;
        case WCNTL_CORE_1:
            return reg + 0x400; // Core 1 registers are offset by 0x1000
        default:
            assert(0);
            return 0;
        }
    }

    static inline void wcntl_ll_set_entry_check(wcntl_core_t core, int index, uint32_t addr)
    {
        if (index < 1 || index > 13) {
            assert(0);
        }

        REG_WRITE(WCL_CORE_0_MESSAGE_ADDR_REG, CORE0_MESSAGEBOX_ADDR);
        REG_WRITE(WCL_CORE_0_MESSAGE_MAX_REG, 6);

        uint32_t reg = WCL_CORE_0_ENTRY_1_ADDR_REG + ((index - 1) * 4);

        // Write ENTRY address
        REG_WRITE(reg, addr);

        // Enable check for that particular addr. When fetched, WORLD will switch to WORLD0
        REG_SET_BIT(WCL_CORE_0_ENTRY_CHECK_REG, (1 << index));
    }

    static inline uint32_t wcntl_ll_get_entry_check(wcntl_core_t core)
    {
        return REG_READ(WCL_CORE_0_ENTRY_CHECK_REG);
    }

    static inline void wcntl_ll_set_w1_entry(wcntl_core_t core, intptr_t entry)
    {
        REG_WRITE(WCL_CORE_0_WORLD_PREPARE_REG, 1 << 1);
        REG_WRITE(WCL_CORE_0_WORLD_TRIGGER_ADDR_REG, entry);
        REG_WRITE(WCL_CORE_0_WORLD_UPDATE_REG, 1);
    }

    static inline uint32_t wcntl_ll_get_statustable_entry(wcntl_core_t core, uint8_t index)
    {
        if (index < 1 || index > 13) {
            return 0;
        }
        uint32_t reg = WCL_CORE_0_STATUSTABLE1_REG;

        return REG_READ((reg + 4 * (index - 1)));
    }

    static inline uint8_t wcntl_ll_get_current_statustable(wcntl_core_t core)
    {
        return REG_READ(WCL_CORE_0_STATUSTABLE_CURRENT_REG);
    }

    static inline void wcntl_ll_set_mstatus_mie(wcntl_core_t core, bool state)
    {
        // No such register in Xtensa
    }

#ifdef __cplusplus
}
#endif
