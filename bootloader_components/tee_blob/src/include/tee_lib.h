/*
 * SPDX-FileCopyrightText: 2025-2026 Koios Digital LLC
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* Syscall error codes */
#define TEE_ERR_OK              (0)
#define TEE_ERR_INVALID_ADDR    (-1)
#define TEE_ERR_UNKNOWN_SYSCALL (-2)
#define TEE_ERR_INVALID_CORE    (-3)
#define TEE_ERR_INVALID_PARAM   (-4)

/* TEE dispatcher opcodes */
typedef enum tee_opcode_t {
    TEE_OP_TEST = 0,
    TEE_OP_MAX
} tee_opcode_t;
