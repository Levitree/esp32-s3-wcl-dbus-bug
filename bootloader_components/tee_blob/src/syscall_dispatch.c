/*
 * SPDX-FileCopyrightText: 2025-2026 Koios Digital LLC
 *
 * SPDX-License-Identifier: Apache-2.0
 */

 /*
  * TEE Syscall Dispatcher
  *
  * Called from assembly (_xt_syscall_exc) when a syscall exception occurs.
  * Dispatches to the appropriate handler based on syscall ID.
  *
  * When compiled as part of the TEE blob, all code automatically goes to
  * RTC Fast memory - no section attributes needed.
  */

#include <stdint.h>
#include "tee_lib.h"

typedef uint32_t(*syscall_handler_t)(void* params, void* response);

/* Handler prototypes */
static uint32_t handle_test(void* params, void* response);

/* Syscall dispatch table */
static const syscall_handler_t syscall_table[TEE_OP_MAX] = {
    [TEE_OP_TEST] = handle_test,
};

/*
 * Main syscall dispatcher - called from assembly
 *
 * @param id        Syscall ID (from a2)
 * @param params    Pointer to parameters (from a3, user memory)
 * @param response  Pointer to response buffer (from a4, user memory)
 * @return          Result code (returned in a2 to user)
 */
uint32_t tee_syscall_dispatch(uint32_t id, void* params, void* response)
{
    if (id >= TEE_OP_MAX) {
        return -1;  /* Invalid syscall ID */
    }

    syscall_handler_t handler = syscall_table[id];
    if (handler == NULL) {
        return -1;  /* No handler registered */
    }

    return handler(params, response);
}

/*
 * Test syscall handler - returns debug info
 * Used to verify syscall infrastructure is working.
 *
 * Returns packed value:
 *   bits 7:0  = STATUSTABLE_CURRENT (0x600D00FC) - which entry is active
 *   bits 15:8 = WORLD_PHASE (0x600D0158) - world switch phase
 *   bits 23:16 = MESSAGE_PHASE (0x600D0108)
 *   bits 31:24 = DBUS world (0x600D0154)
 */
static uint32_t handle_test(void* params, void* response)
{
    (void)params;
    (void)response;
    uint32_t statustable_cur = *(volatile uint32_t*)0x600D00FC;  /* STATUSTABLE_CURRENT */
    uint32_t world_phase = *(volatile uint32_t*)0x600D0158;      /* WORLD_PHASE */
    uint32_t ibus = *(volatile uint32_t*)0x600D0150;        /* IBUS */
    uint32_t dbus = *(volatile uint32_t*)0x600D0154;             /* DBUS world */
    return (statustable_cur & 0xFF) | ((world_phase & 0xFF) << 8) | ((ibus & 0xFF) << 16) | ((dbus & 0xFF) << 24);
}
