#pragma once

/*
 * World Controller (WCL) Register Addresses for ESP32-S3
 * Base: 0x600D0000
 *
 * These are provided for assembly code that doesn't include the full SOC headers.
 * The C code should use the SOC headers directly.
 */

 /* Messagebox address for world switch */
 /* Use RTC Slow memory (same as esp-privilege-separation) */
#define CORE0_MESSAGEBOX_ADDR                       0x50000000

/*
 * The following are defined for assembly use only.
 * C code should include soc/world_controller_reg.h instead.
 */
#ifdef __ASSEMBLER__

 /* World Controller registers (for assembly) */
#define WCL_CORE_0_WORLD_TRIGGER_ADDR_REG           0x600D0140
#define WCL_CORE_0_WORLD_PREPARE_REG                0x600D0144
#define WCL_CORE_0_WORLD_UPDATE_REG                 0x600D0148
#define WCL_CORE_0_STATUSTABLE1_REG                 0x600D0080

/* Alias for assembly compatibility */
#define WORLD_CONTROLLER_WCL_CORE_0_STATUSTABLE1_REG  WCL_CORE_0_STATUSTABLE1_REG

/* Permission Management System (PMS) registers */
#define SENSITIVE_CORE_0_IRAM0_PMS_MONITOR_2_REG    0x600C10EC
#define SENSITIVE_CORE_0_DRAM0_PMS_MONITOR_2_REG    0x600C110C

/* External Memory (Cache) registers */
#define EXTMEM_CORE0_ACS_CACHE_INT_ST_REG           0x600C40F0

#endif /* __ASSEMBLER__ */
