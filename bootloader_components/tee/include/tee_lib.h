#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "tee_data.h"

#include <esp_log.h>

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

static inline uint32_t tee_syscall(uint32_t id, void* params, void* response) {
    register uint32_t a2 __asm__("a2") = id;
    register uint32_t a3 __asm__("a3") = (uint32_t)params;
    register uint32_t a4 __asm__("a4") = (uint32_t)response;

    __asm__ __volatile__(
        "syscall\n"                  /* This triggers the world switch */

        : "+r"(a2)                   /* a2 is both input (syscall_id) and output (return) */
        : "r"(a3), "r"(a4)
        : "a8", "a9", "memory"
    );
    return (uint32_t)a2;
}