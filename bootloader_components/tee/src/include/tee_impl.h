/*
 * SPDX-FileCopyrightText: 2025-2026 Koios Digital LLC
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

/*
 * TEE Internal Implementation Header
 *
 * Macros for placing code and data in RTC Fast memory sections.
 * All TEE code runs in WORLD0 (secure) and must be in RTC Fast.
 */

/*
 * Section placement macros for TEE code/data in RTC Fast memory
 *
 * Usage:
 *   TEE_FUNC int32_t my_handler(void *params, void *response) { ... }
 *   TEE_DATA int my_variable = 42;
 *   TEE_RODATA const char *my_string = "hello";
 *   TEE_BSS uint8_t my_buffer[256];
 */

/* TEE executable code - placed in .tee.text */
#define TEE_FUNC    __attribute__((section(".tee.text")))

/* TEE initialized data - placed in .tee.data */
#define TEE_DATA    __attribute__((section(".tee.data")))

/* TEE read-only data - placed in .tee.rodata */
#define TEE_RODATA  __attribute__((section(".tee.rodata")))

/* TEE uninitialized data - placed in .tee.bss */
#define TEE_BSS     __attribute__((section(".tee.bss")))

/*
 * For static functions that should stay in TEE text
 * (prevents compiler from inlining into non-TEE code)
 */
#define TEE_STATIC  static TEE_FUNC __attribute__((noinline))
