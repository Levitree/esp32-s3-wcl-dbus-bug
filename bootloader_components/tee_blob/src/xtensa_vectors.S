/*
 * SPDX-FileCopyrightText: 2015-2019 Cadence Design Systems, Inc.
 *
 * SPDX-License-Identifier: MIT
 *
 * SPDX-FileContributor: 2016-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-FileContributor: 2025-2026 Koios Digital LLC
 */
 
/*
 * Copyright (c) 2015-2019 Cadence Design Systems, Inc.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*
 *  XTENSA FORWARDING VECTOR TABLE
 *
 * This vector table lives in RTC Fast memory (0x600FE000) and transparently
 * forwards all exceptions and interrupts to the application's vector table.
 *
 * MEMORY LAYOUT:
 *
 *   0x600FE000  ┌─────────────────────────────────┐  ← _TEE_VectorBase (VECBASE)
 *               │ WindowOverflow4   (0x000-0x00E) │  15 bytes
 *               │ tee_app_vecbase   (0x010-0x013) │  4 bytes (patchable literal)
 *               │ (padding)         (0x014-0x03F) │
 *   0x600FE040  │ WindowUnderflow4  (0x040-0x04E) │
 *               │ ...                             │
 *   0x600FE180  │ Level2Vector      (0x180-...)   │  ← l32r reaches back to 0x010
 *               │ ...                             │
 *   0x600FE3C0  │ DoubleException   (0x3C0-0x3CF) │
 *   ~0x600FE3D0 └─────────────────────────────────┘
 *
 * The literal is tucked into the padding between WindowOverflow4 (ends 0x00F)
 * and WindowUnderflow4 (starts 0x040). This eliminates the need for a separate
 * literal section and 1KB alignment padding, saving ~1KB of RTC Fast memory.
 *
 * RUNTIME PATCHING:
 *   tee_app_vecbase is at offset 0x10 from _TEE_VectorBase (0x600FE010).
 *   Before setting VECBASE, patch it from C:
 *
 *     extern uint32_t tee_app_vecbase;
 *     tee_app_vecbase = (uint32_t)&_init_start;
 *
 * l32r REACH:
 *   Literal at offset 0x010, furthest l32r at offset 0x3C3 (DoubleException).
 *   Distance = 0x3B3 = 947 bytes. l32r can reach 256KB, so this is fine.
 *
 * Window exception vectors are position-independent (no forwarding needed).
 * All other vectors forward to APP_VECBASE + offset + 3 (skip past wsr).
 */

#include "xtensa/coreasm.h"
#include "xtensa_context.h"
#include "sdkconfig.h"
#include "wcntl_def.h"


/*
 * Macro: get_percpu_entry_for
 * In bootloader context (single core), this is a no-op.
 * For multi-core, it converts a per-core ID into a multicore entry.
 */
    .macro get_percpu_entry_for reg scratch
    /* No-op in bootloader - single core context */
    .endm


/*
 * =============================================================================
 * VECTOR TABLE — AT START OF RTC FAST (0x600FE000)
 *
 * Single section containing both vectors and the literal pool.
 * The literal is placed in the padding between WindowOverflow4 and
 * WindowUnderflow4, eliminating the need for 1KB alignment padding.
 * =============================================================================
 */
    .section .rtc.entry.text, "ax"

    .global _TEE_VectorBase
_TEE_VectorBase:


/*
 * =============================================================================
 * WINDOW OVERFLOW AND UNDERFLOW EXCEPTION VECTORS
 *
 * Copied verbatim — position-independent and performance-critical.
 * No forwarding needed; these execute entirely from register state.
 * =============================================================================
 */

#if XCHAL_HAVE_WINDOWED

/*
 * Window Overflow Exception for Call4 (offset 0x000)
 */
    .global _TEE_WindowOverflow4
_TEE_WindowOverflow4:
    s32e    a0, a5, -16
    s32e    a1, a5, -12
    s32e    a2, a5,  -8
    s32e    a3, a5,  -4
    rfwo

/*
 * Literal pool in padding after WindowOverflow4 (offset 0x010-0x03F)
 * Placed here to avoid wasting 1KB on alignment padding.
 * l32r instructions below reach back to these addresses.
 *
 * Layout:
 *   0x010: tee_app_vecbase      - App's VECBASE (patched at runtime)
 *   0x014: lit_tee_stack_top    - Secure stack top address
 *   0x018: lit_wcl_prepare      - WCL_CORE_0_WORLD_PREPARE_REG
 *   0x01C: lit_wcl_trigger      - WCL_CORE_0_WORLD_TRIGGER_ADDR_REG
 *   0x020: lit_wcl_update       - WCL_CORE_0_WORLD_UPDATE_REG
 *   0x024: lit_syscall_dispatch - tee_syscall_dispatch function
 *   0x028: lit_messagebox       - CORE0_MESSAGEBOX_ADDR
 *   0x02C: lit_iram_pms         - SENSITIVE_CORE_0_IRAM0_PMS_MONITOR_2_REG
 *   0x030: lit_dram_pms         - SENSITIVE_CORE_0_DRAM0_PMS_MONITOR_2_REG
 *   0x034: lit_cache_int        - EXTMEM_CORE0_ACS_CACHE_INT_ST_REG
 *   0x038: lit_statustable1     - WCL_CORE_0_STATUSTABLE1_REG
 *   0x03C: lit_ps_woe           - PS for C code (ends at 0x040)
 */
    .org    _TEE_VectorBase + 0x10
    .global tee_app_vecbase
tee_app_vecbase:
    .word   0x40000000                          /* Patch at runtime with app's VECBASE */
lit_tee_stack_top:
    .word   _tee_stack_top
lit_wcl_prepare:
    .word   WCL_CORE_0_WORLD_PREPARE_REG
lit_wcl_trigger:
    .word   WCL_CORE_0_WORLD_TRIGGER_ADDR_REG
lit_wcl_update:
    .word   WCL_CORE_0_WORLD_UPDATE_REG
lit_syscall_dispatch:
    .word   tee_syscall_dispatch
lit_messagebox:
    .word   CORE0_MESSAGEBOX_ADDR
lit_iram_pms:
    .word   SENSITIVE_CORE_0_IRAM0_PMS_MONITOR_2_REG
lit_dram_pms:
    .word   SENSITIVE_CORE_0_DRAM0_PMS_MONITOR_2_REG
lit_cache_int:
    .word   EXTMEM_CORE0_ACS_CACHE_INT_ST_REG
lit_statustable1:
    .word   WCL_CORE_0_STATUSTABLE1_REG
lit_ps_woe:
    .word   PS_INTLEVEL(1) | PS_UM | PS_WOE

/*
 * Window Underflow Exception for Call4 (offset 0x040)
 */
    .org    _TEE_VectorBase + 0x40
    .global _TEE_WindowUnderflow4
_TEE_WindowUnderflow4:
    l32e    a0, a5, -16
    l32e    a1, a5, -12
    l32e    a2, a5,  -8
    l32e    a3, a5,  -4
    rfwu

    .org    _TEE_VectorBase + 0x60
    .global lit_wcl_dbus
lit_wcl_dbus:
    .word   0x600D0154                      /* WCL_CORE_0_WORLD_DRAM0_REG */                         


/*
 * Window Overflow Exception for Call8 (offset 0x080)
 */
    .org    _TEE_VectorBase + 0x80
    .global _TEE_WindowOverflow8
_TEE_WindowOverflow8:
    s32e    a0, a9, -16
    l32e    a0, a1, -12
    s32e    a1, a9, -12
    s32e    a2, a9,  -8
    s32e    a3, a9,  -4
    s32e    a4, a0, -32
    s32e    a5, a0, -28
    s32e    a6, a0, -24
    s32e    a7, a0, -20
    rfwo

/*
 * Window Underflow Exception for Call8 (offset 0x0C0)
 */
    .org    _TEE_VectorBase + 0xC0
    .global _TEE_WindowUnderflow8
_TEE_WindowUnderflow8:
    l32e    a0, a9, -16
    l32e    a1, a9, -12
    l32e    a2, a9,  -8
    l32e    a7, a1, -12
    l32e    a3, a9,  -4
    l32e    a4, a7, -32
    l32e    a5, a7, -28
    l32e    a6, a7, -24
    l32e    a7, a7, -20
    rfwu

/*
 * Window Overflow Exception for Call12 (offset 0x100)
 */
    .org    _TEE_VectorBase + 0x100
    .global _TEE_WindowOverflow12
_TEE_WindowOverflow12:
    s32e    a0,  a13, -16
    l32e    a0,  a1,  -12
    s32e    a1,  a13, -12
    s32e    a2,  a13,  -8
    s32e    a3,  a13,  -4
    s32e    a4,  a0,  -48
    s32e    a5,  a0,  -44
    s32e    a6,  a0,  -40
    s32e    a7,  a0,  -36
    s32e    a8,  a0,  -32
    s32e    a9,  a0,  -28
    s32e    a10, a0,  -24
    s32e    a11, a0,  -20
    rfwo

/*
 * Window Underflow Exception for Call12 (offset 0x140)
 */
    .org    _TEE_VectorBase + 0x140
    .global _TEE_WindowUnderflow12
_TEE_WindowUnderflow12:
    l32e    a0,  a13, -16
    l32e    a1,  a13, -12
    l32e    a2,  a13,  -8
    l32e    a11, a1,  -12
    l32e    a3,  a13,  -4
    l32e    a4,  a11, -48
    l32e    a5,  a11, -44
    l32e    a6,  a11, -40
    l32e    a7,  a11, -36
    l32e    a8,  a11, -32
    l32e    a9,  a11, -28
    l32e    a10, a11, -24
    l32e    a11, a11, -20
    rfwu

#endif /* XCHAL_HAVE_WINDOWED */


/*
 * =============================================================================
 * INTERRUPT AND EXCEPTION FORWARDING VECTORS
 *
 * Each vector:
 *   1. Saves a0 to EXCSAVE_n
 *   2. Loads APP_VECBASE from tee_app_vecbase literal (l32r reaches back
 *      to the literal at the start of RTC Fast)
 *   3. Adds vector offset + 3 (skip app's "wsr a0, EXCSAVE")
 *   4. Jumps to app's vector
 * =============================================================================
 */

/*
 * Level 2 Interrupt Vector (offset 0x180)
 */
#if XCHAL_EXCM_LEVEL >= 2
    .org    _TEE_VectorBase + 0x180
    .global _TEE_Level2Vector
_TEE_Level2Vector:
    wsr     a0, XT_REG_EXCSAVE_2
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x100
    addi    a0, a0, 0x83            /* 0x183 = 0x180 + 3 */
    jx      a0
#endif


/*
 * Level 3 Interrupt Vector (offset 0x1C0)
 */
#if XCHAL_EXCM_LEVEL >= 3
    .org    _TEE_VectorBase + 0x1C0
    .global _TEE_Level3Vector
_TEE_Level3Vector:
    wsr     a0, XT_REG_EXCSAVE_3
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x200
    addi    a0, a0, -61             /* 0x1C3 = 0x200 - 61 */
    jx      a0
#endif


/*
 * Level 4 Interrupt Vector (offset 0x200)
 */
#if XCHAL_EXCM_LEVEL >= 4
    .org    _TEE_VectorBase + 0x200
    .global _TEE_Level4Vector
_TEE_Level4Vector:
    wsr     a0, XT_REG_EXCSAVE_4
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x200
    addi    a0, a0, 0x03            /* 0x203 = 0x200 + 3 */
    jx      a0
#endif


/*
 * Level 5 Interrupt Vector (offset 0x240)
 */
#if XCHAL_EXCM_LEVEL >= 5
    .org    _TEE_VectorBase + 0x240
    .global _TEE_Level5Vector
_TEE_Level5Vector:
    wsr     a0, XT_REG_EXCSAVE_5
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x200
    addi    a0, a0, 0x43            /* 0x243 = 0x200 + 67 */
    jx      a0
#endif


/*
 * Debug Exception Vector (offset 0x280)
 */
#if XCHAL_HAVE_DEBUG
    .org    _TEE_VectorBase + 0x280
    .global _TEE_DebugVector
_TEE_DebugVector:
    wsr     a0, XT_REG_EXCSAVE + XCHAL_DEBUGLEVEL
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x200
    addi    a0, a0, 0x83            /* 0x283 = 0x200 + 131 */
    jx      a0
#endif


/*
 * NMI Vector (offset 0x2C0)
 */
#if XCHAL_HAVE_NMI
    .org    _TEE_VectorBase + 0x2C0
    .global _TEE_NMIVector
_TEE_NMIVector:
    wsr     a0, XT_REG_EXCSAVE + XCHAL_NMILEVEL
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x300
    addi    a0, a0, -61             /* 0x2C3 = 0x300 - 61 */
    jx      a0
#endif


/*
 * Kernel Exception Vector (offset 0x300)
 */
    .org    _TEE_VectorBase + 0x300
    .global _TEE_KernelExceptionVector
_TEE_KernelExceptionVector:
    wsr     a0, XT_REG_EXCSAVE_1
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x300
    addi    a0, a0, 0x03            /* 0x303 = 0x300 + 3 */
    jx      a0



/*
 * User Exception Vector (offset 0x340)
 *
 * Intercepts all user exceptions. Syscalls are handled by the TEE;
 * other exceptions are forwarded to the application after world switch check.
 */
    .org    _TEE_VectorBase + 0x340
    .global _TEE_UserExceptionVector
_TEE_UserExceptionVector:
    wsr     a0, XT_REG_EXCSAVE_1
    j       _xt_user_exc


/*
 * Double Exception Vector (offset 0x3C0)
 */
    .org    _TEE_VectorBase + 0x3C0
    .global _TEE_DoubleExceptionVector
_TEE_DoubleExceptionVector:
    wsr     a0, XT_REG_EXCSAVE_1
    l32r    a0, tee_app_vecbase
    addmi   a0, a0, 0x400
    addi    a0, a0, -61             /* 0x3C3 = 0x400 - 61 */
    jx      a0

   .type       _xt_user_exc,@function
    .align      4

/*
 * =============================================================================
 * Permission violation handler - forward to app for now
 * TODO: Implement proper secure handling
 * =============================================================================
 */

    .align      4
_xt_perm_violation:
    /* For now, forward to app's exception handler */
    j       _xt_forward_to_app

/*
 * =============================================================================
 * Exception Trampolines - jump targets from _xt_handle_exc
 * =============================================================================
 */

#if XCHAL_HAVE_WINDOWED
    .align      4
_xt_to_alloca_exc:
    /* Forward alloca exceptions to app's handler */
    j       _xt_forward_to_app
#endif

#if XCHAL_CP_NUM > 0
    .align      4
_xt_to_coproc_exc:
    /* Forward coprocessor exceptions to app's handler */
    j       _xt_forward_to_app
#endif

/*
 * =============================================================================
 * User panic handler - forward to app for now
 * TODO: Implement proper secure handling
 * =============================================================================
 */

    .type       _xt_user_panic_handler,@function
    .align      4
_xt_user_panic_handler:
    /* For now, forward to app's exception handler */
    j       _xt_forward_to_app

    .align      4
_xt_to_syscall_exc:
    /* Only CPU0 supports syscalls - CPU1 forwards to app */
    rsr     a0, PRID
    extui   a0, a0, 13, 1           /* a0 = core ID (0 or 1) */
    bnez    a0, _xt_forward_to_app  /* CPU1 -> forward to app */

    isync
    memw

    j       _xt_syscall_exc         /* CPU0 -> handle syscall */

_xt_user_exc:
    /* Check EXCCAUSE and dispatch */
    rsr     a0, XT_REG_EXCCAUSE
    beqi    a0, EXCCAUSE_LEVEL1INTERRUPT, _xt_forward_to_app

    /* Handle alloca exceptions */
    #if XCHAL_HAVE_WINDOWED
    beqi    a0, EXCCAUSE_ALLOCA,  _xt_to_alloca_exc
    #endif

    /* Handle coprocessor exceptions */
    #if XCHAL_CP_NUM > 0
    bgeui   a0, EXCCAUSE_CP0_DISABLED, _xt_to_coproc_exc
    #endif

    /* Handle syscall exceptions - this is what we care about */
    beqi    a0, EXCCAUSE_SYSCALL, _xt_to_syscall_exc

    /* Check for permission violations */
    /* Check for IRAM violation */
    l32r    a0, lit_iram_pms
    l32i    a0, a0, 0
    extui   a0, a0, 0, 1
    beqi    a0, 1, _xt_perm_violation

    /* Check for DRAM violation */
    l32r    a0, lit_dram_pms
    l32i    a0, a0, 0
    extui   a0, a0, 0, 1
    beqi    a0, 1, _xt_perm_violation

    /* Check for IBUS Cache violation */
    l32r    a0, lit_cache_int
    l32i    a0, a0, 0
    extui   a0, a0, 0, 3
    bgei    a0, 1, _xt_perm_violation

    /* Check for DBUS Cache violation */
    l32r    a0, lit_cache_int
    l32i    a0, a0, 0
    extui   a0, a0, 2, 3
    bgei    a0, 1, _xt_perm_violation

    /* All other exceptions - forward to app */
    j       _xt_forward_to_app


/*
 * =============================================================================
 * Forward to App Handler
 *
 * Switch back to WORLD1 and forward exception to app's UserException handler.
 * Used for exceptions we don't handle in the TEE (alloca, coprocessor, etc.)
 * =============================================================================
 */
    .align      4
_xt_forward_to_app:
    rsr     a2, XT_REG_EXCSAVE_1            /* restore original a0 to a2 temp */
    wsr     a2, DEPC                        /* stash it */
    rsr     a0, DEPC                        /* a0 = original a0 */
    l32r    a2, tee_app_vecbase
    addmi   a2, a2, 0x300
    addi    a2, a2, 0x43
    jx      a2                              /* jump triggers WORLD1 switch */

/*
 * =============================================================================
 * Syscall Exception Handler - TEE Syscall Dispatch
 *
 * Runs in WORLD0 (secure). Switches to secure stack, calls C dispatcher,
 * then switches back to WORLD1 and returns to user code.
 *
 * Entry state:
 *   a0 = saved in EXCSAVE_1
 *   a2 = syscall ID
 *   a3 = params pointer (user memory)
 *   a4 = response pointer (user memory)
 *   sp = user stack
 *   EPC_1 = address of syscall instruction
 *
 * Minimal context save - we only save what we need:
 *   - User SP (to restore on return)
 *   - a0, a2, a3, a4 (syscall args and original a0)
 *   - PS, EPC_1 (processor state)
 * =============================================================================
 */

/* Force cache line boundary - prefetcher won't reach past here */
    .balign 64          /* align to 64-byte boundary (2 cache lines) */
    .skip 64            /* add 64 bytes of padding */
    .global     _xt_syscall_exc
    .type       _xt_syscall_exc,@function
    .align      4

/* Entry check triggers here - CPU0 only (checked in _xt_to_syscall_exc) */
_xt_syscall_exc:
    wsr     a2, DEPC
    movi    a5, 5                   /* Build 0x50000000 without literal */
    slli    a5, a5, 28              /* a5 = 5 << 28 = 0x50000000 */
    movi    a2, 0
    s32i    a2, a5, 0
    addi    a2, a2, 1
    s32i    a2, a5, 0
    addi    a2, a2, 1
    s32i    a2, a5, 0
    addi    a2, a2, 1
    s32i    a2, a5, 0
    addi    a2, a2, 1
    s32i    a2, a5, 0
    addi    a2, a2, 1
    s32i    a2, a5, 0
    addi    a2, a2, 1
    s32i    a2, a5, 0
    l32i    a5, a5, 0
    memw
    rsr     a2, DEPC

    /* 1. Save user SP to DEPC, switch to secure stack */
    wsr     sp, DEPC
    l32r    sp, lit_tee_stack_top

    /* 2. Allocate minimal stack frame for syscall context (64 bytes) */
    /*    Layout: [0]=user_sp, [4]=a0, [8]=a2, [12]=a3, [16]=a4, [20]=PS, [24]=PC,
     *            [28]=a5, [32]=a6, [36]=a7, [40]=a10, [44]=a11, [48-63]=reserved */
    addi    sp, sp, -64

    /* 3. Save user SP */
    rsr     a0, DEPC
    s32i    a0, sp, 0                       /* [0] = user SP */

    /* 4. Save syscall args and original a0 */
    rsr     a0, XT_REG_EXCSAVE_1
    s32i    a0, sp, 4                       /* [4] = original a0 */
    s32i    a2, sp, 8                       /* [8] = syscall ID */
    s32i    a3, sp, 12                      /* [12] = params */
    s32i    a4, sp, 16                      /* [16] = response */

    /* 5. Save additional registers that will be clobbered */
    s32i    a5, sp, 28                      /* [28] = a5 */
    s32i    a6, sp, 32                      /* [32] = a6 */
    s32i    a7, sp, 36                      /* [36] = a7 */
    s32i    a10, sp, 40                     /* [40] = a10 */
    s32i    a11, sp, 44                     /* [44] = a11 */

    /* 6. Save PS and EPC */
    rsr     a0, XT_REG_PS
    s32i    a0, sp, 20                      /* [20] = PS */
    rsr     a0, XT_REG_EPC_1
    addi    a0, a0, 3                       /* skip 'syscall' instruction */
    s32i    a0, sp, 24                      /* [24] = return PC */

    /* 7. Clear STATUSTABLE1 entry - required for WCL state machine */
    l32r    a2, lit_statustable1
    l32i    a3, a2, 0
    movi    a3, 0
    s32i    a3, a2, 0

    /* 8. Set up world switch BEFORE clearing EXCM */
    /* Arm WORLD1 switch to trigger at return address */
    /* a0 already has return PC */

    l32r    a2, lit_wcl_prepare
    movi    a3, (1 << 1)                    /* Prepare for WORLD1 */
    s32i    a3, a2, 0

    l32r    a2, lit_wcl_trigger
    s32i    a0, a2, 0                       /* trigger addr = return PC */

    l32r    a2, lit_wcl_update
    movi    a3, 1
    s32i    a3, a2, 0                       /* commit update */

    /* 9. Set up PS for C code: clear EXCM, enable WOE */
    l32r    a0, lit_ps_woe
    wsr     a0, XT_REG_PS
    rsync

    /* 10. Call C dispatcher: int32_t tee_syscall_dispatch(id, params, response) */
    /* For windowed call4: args in a6, a7, a8 */
    l32i    a6, sp, 8                       /* arg0: syscall ID */
    l32i    a7, sp, 12                      /* arg1: params */
    l32i    a8, sp, 16                      /* arg2: response */
    l32r    a4, lit_syscall_dispatch
    callx4  a4
    /* Return value in a6 */

    /* 11. Store return value (will be restored to a2) */
    s32i    a6, sp, 8                       /* [8] = return value (overwrites syscall ID) */

    /* 12. Restore PS and EPC */
    l32i    a0, sp, 20
    wsr     a0, XT_REG_PS
    l32i    a0, sp, 24
    wsr     a0, XT_REG_EPC_1

    /* 13. Restore all clobbered registers */
    l32i    a2, sp, 8                       /* a2 = return value */
    l32i    a3, sp, 12                      /* a3 = original params */
    l32i    a4, sp, 16                      /* a4 = original response */
    l32i    a5, sp, 28                      /* a5 = original a5 */
    l32i    a6, sp, 32                      /* a6 = original a6 */
    l32i    a7, sp, 36                      /* a7 = original a7 */
    l32i    a10, sp, 40                     /* a10 = original a10 */
    l32i    a11, sp, 44                     /* a11 = original a11 */
    l32i    a0, sp, 4                       /* a0 = original a0 */

    /* 14. Restore user stack pointer */
    l32i    sp, sp, 0

_xt_syscall_exc_exit:
    /* 15. Return - world switch to WORLD1 triggers at EPC_1 */
    rsync
    rfe

/*
 * =============================================================================
 * END OF TEE VECTOR TABLE
 *
 * RUNTIME PATCHING from C:
 *
 *     extern uint32_t tee_app_vecbase;
 *     extern void _TEE_VectorBase;
 *
 *     void tee_install_vectors(uint32_t app_vecbase_addr) {
 *         tee_app_vecbase = app_vecbase_addr;
 *         asm volatile("wsr %0, vecbase" :: "r"(&_TEE_VectorBase));
 *         asm volatile("isync");
 *     }
 *
 * TOTAL RTC FAST USAGE:
 *   Vector table:  ~0x3D0 bytes (0x000 to ~0x3D0)
 *   (literal is embedded at offset 0x010, no wasted padding)
 * =============================================================================
 */