/*
 * SPDX-FileCopyrightText: 2025-2026 Koios Digital LLC
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

/*
 * TEE Blob Implementation Header
 *
 * When compiled as a standalone blob, all code/data automatically goes
 * to the correct sections - no explicit section attributes needed.
 *
 * These macros are kept for compatibility but are now no-ops.
 */

#define TEE_FUNC     /* All functions go to .text -> RTC Fast */
#define TEE_DATA     /* All data goes to .data -> RTC Fast */
#define TEE_RODATA   /* All rodata goes to .rodata -> RTC Fast */
#define TEE_BSS      /* All bss goes to .bss -> RTC Fast */
#define TEE_STATIC   static
