/**
 * @file tee_data.h
 * @brief TEE Data Partition Format v4 (32KB)
 *
 * Features:
 *   - 3× DS peripheral blocks (for different key purposes)
 *   - 16 certificate slots with A/B rotation
 *   - Optional raw private key storage (non-DS devices)
 *   - Atomic cert updates with fallback
 *
 * Partition layout:
 * ┌────────────────────────────────────┐ 0x0000
 * │ Header (64 bytes)                  │
 * ├────────────────────────────────────┤ 0x0040
 * │ DS Block Array (4864 bytes)        │
 * │  - 3 × ~1620 byte blocks           │
 * ├────────────────────────────────────┤ 0x1340
 * │ Cert Directory (1536 bytes)        │
 * │  - 16 × 96 byte entries            │
 * ├────────────────────────────────────┤ 0x1940
 * │ Cert Pool A (~9KB)                 │
 * ├────────────────────────────────────┤ 0x3D40
 * │ Cert Pool B (~9KB)                 │
 * ├────────────────────────────────────┤ 0x6140
 * │ Private Key Pool (~8KB)            │
 * │  - Raw keys for non-DS devices     │
 * └────────────────────────────────────┘ 0x8000
 */

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

    /* ========== Constants ========== */

#define TEE_DATA_MAGIC              0x54454534  /* "TEE4" */
#define TEE_DATA_VERSION            4

#define TEE_DATA_PARTITION_SIZE     0x8000      /* 32KB */

/* Layout offsets and sizes */
#define TEE_DATA_HEADER_OFFSET      0x0000
#define TEE_DATA_HEADER_SIZE        64

#define TEE_DATA_DS_ARRAY_OFFSET    0x0040
#define TEE_DATA_DS_BLOCK_SIZE      1620        /* Single DS block with padding */
#define TEE_DATA_DS_BLOCK_COUNT     3
#define TEE_DATA_DS_ARRAY_SIZE      (TEE_DATA_DS_BLOCK_SIZE * TEE_DATA_DS_BLOCK_COUNT)  /* 4860, pad to 4864 */

#define TEE_DATA_CERT_DIR_OFFSET    0x1340
#define TEE_DATA_CERT_ENTRY_SIZE    96
#define TEE_DATA_MAX_CERTS          16
#define TEE_DATA_CERT_DIR_SIZE      (TEE_DATA_MAX_CERTS * TEE_DATA_CERT_ENTRY_SIZE)  /* 1536 */

#define TEE_DATA_POOL_A_OFFSET      0x1940
#define TEE_DATA_POOL_A_SIZE        0x2400      /* 9216 bytes (~9KB) */
#define TEE_DATA_POOL_B_OFFSET      0x3D40
#define TEE_DATA_POOL_B_SIZE        0x2400      /* 9216 bytes (~9KB) */
#define TEE_DATA_KEY_POOL_OFFSET    0x6140
#define TEE_DATA_KEY_POOL_SIZE      (TEE_DATA_PARTITION_SIZE - TEE_DATA_KEY_POOL_OFFSET)  /* 8128 bytes */

#define TEE_DATA_CERT_TAG_MAX_LEN   15          /* 15 chars + null */

/* Header flags */
#define TEE_DATA_FLAG_PROVISIONED   (1 << 0)
#define TEE_DATA_FLAG_LOCKED        (1 << 1)    /* Security locked */
#define TEE_DATA_FLAG_HAS_DS        (1 << 2)    /* Device supports DS peripheral */

/* DS block index values */
#define TEE_DS_INDEX_NONE           0xFF        /* No DS block associated */
#define TEE_DS_INDEX_0              0
#define TEE_DS_INDEX_1              1
#define TEE_DS_INDEX_2              2

/* ========== DS Peripheral Types ========== */

#define TEE_DS_IV_LEN               16
#define TEE_DS_C_LEN                1556        /* For RSA 4096 */

/**
 * @brief RSA key length for DS peripheral
 */
    typedef enum {
        TEE_DS_RSA_1024 = (1024 / 32) - 1,   /* 31 */
        TEE_DS_RSA_2048 = (2048 / 32) - 1,   /* 63 */
        TEE_DS_RSA_3072 = (3072 / 32) - 1,   /* 95 */
        TEE_DS_RSA_4096 = (4096 / 32) - 1,   /* 127 */
    } tee_ds_rsa_length_t;

    /**
     * @brief DS peripheral encrypted key data
     *
     * Binary compatible with esp_ds_data_t from ESP-IDF
     */
    typedef struct __attribute__((packed)) {
        uint32_t rsa_length;                 /* tee_ds_rsa_length_t value */
        uint8_t iv[TEE_DS_IV_LEN];           /* AES-CBC IV */
        uint8_t c[TEE_DS_C_LEN];             /* Encrypted key material */
    } tee_ds_data_t;

    _Static_assert(sizeof(tee_ds_data_t) == (4 + 16 + 1556), "DS data struct size mismatch");

    /**
     * @brief DS block flags
     */
#define TEE_DS_FLAG_PRESENT         (1 << 0)    /* Block contains valid data */
#define TEE_DS_FLAG_LOCKED          (1 << 1)    /* Cannot be overwritten */

     /**
      * @brief Single DS block (one of 3)
      */
    typedef struct __attribute__((packed)) {
        uint8_t hmac_key_id;                 /* eFuse HMAC key block ID (0-5) */
        uint8_t flags;                       /* TEE_DS_FLAG_* */
        uint8_t reserved[2];                 /* Alignment */
        tee_ds_data_t ds_data;               /* Encrypted DS parameters */
        uint32_t crc;                        /* CRC32 of fields above */
        /* 4 + 1576 + 4 = 1584, need 1620, so pad 36 */
        uint8_t padding[36];
    } tee_ds_block_t;

    _Static_assert(sizeof(tee_ds_block_t) == TEE_DATA_DS_BLOCK_SIZE, "DS block size mismatch");

    /* ========== Key Types (for raw keys) ========== */

    /**
     * @brief Private key type (when not using DS peripheral)
     */
    typedef enum {
        TEE_KEY_TYPE_NONE = 0,
        /* RSA */
        TEE_KEY_TYPE_RSA_1024,
        TEE_KEY_TYPE_RSA_2048,
        TEE_KEY_TYPE_RSA_3072,
        TEE_KEY_TYPE_RSA_4096,
        /* ECC */
        TEE_KEY_TYPE_ECC_P256,              /* secp256r1 / prime256v1 */
        TEE_KEY_TYPE_ECC_P384,              /* secp384r1 */
        TEE_KEY_TYPE_ECC_P521,              /* secp521r1 */
        TEE_KEY_TYPE_ECC_ED25519,           /* Ed25519 */
    } tee_key_type_t;

    /* ========== Certificate Types ========== */

    /**
     * @brief Certificate chain position
     */
    typedef enum {
        TEE_CERT_POS_NONE = 0,      /* Standalone / not part of chain */
        TEE_CERT_POS_LEAF,          /* End-entity certificate */
        TEE_CERT_POS_INTR_1,        /* Intermediate CA level 1 (closest to leaf) */
        TEE_CERT_POS_INTR_2,        /* Intermediate CA level 2 */
        TEE_CERT_POS_INTR_3,        /* Intermediate CA level 3 */
        TEE_CERT_POS_CA,            /* Root CA */
    } tee_cert_position_t;

    /**
     * @brief A/B slot identifier
     */
    typedef enum {
        TEE_SLOT_A = 0,
        TEE_SLOT_B = 1,
    } tee_slot_t;

    /**
     * @brief Slot flags
     */
#define TEE_SLOT_FLAG_VALID         (1 << 0)    /* Slot contains valid data */
#define TEE_SLOT_FLAG_VERIFIED      (1 << 1)    /* CRC verified after write */

     /**
      * @brief Per-slot metadata (for cert data in pool A/B)
      */
    typedef struct __attribute__((packed)) {
        uint16_t offset;             /* Offset within pool */
        uint16_t length;             /* DER cert length */
        uint32_t crc;                /* CRC32 of cert data */
        uint8_t flags;               /* TEE_SLOT_FLAG_* */
        uint8_t reserved;            /* Pad to 10 bytes */
    } tee_slot_info_t;

    _Static_assert(sizeof(tee_slot_info_t) == 10, "Slot info must be 10 bytes");

    /**
     * @brief Private key reference (in key pool or via DS)
     */
    typedef struct __attribute__((packed)) {
        uint8_t key_type;            /* tee_key_type_t */
        uint8_t ds_block_index;      /* 0-2 for DS, TEE_DS_INDEX_NONE for raw key */
        uint16_t key_offset;         /* Offset in key pool (if raw) */
        uint16_t key_length;         /* Length in key pool (if raw) */
        uint8_t reserved[2];
    } tee_key_ref_t;

    _Static_assert(sizeof(tee_key_ref_t) == 8, "Key ref must be 8 bytes");

    /**
     * @brief Certificate entry flags
     */
#define TEE_CERT_FLAG_PRESENT       (1 << 0)    /* Entry is in use */
#define TEE_CERT_FLAG_PINNED        (1 << 1)    /* Don't auto-rotate */
#define TEE_CERT_FLAG_HAS_KEY       (1 << 2)    /* Has associated private key */

     /**
      * @brief Certificate directory entry (96 bytes)
      */
    typedef struct __attribute__((packed)) {
        /* Identity - 20 bytes */
        char tag[TEE_DATA_CERT_TAG_MAX_LEN + 1];    /* Purpose tag, null-terminated (16) */
        uint8_t position;                            /* tee_cert_position_t */
        uint8_t flags;                               /* TEE_CERT_FLAG_* */
        uint8_t active_slot;                         /* TEE_SLOT_A or TEE_SLOT_B */
        uint8_t reserved1;

        /* Cert slot A - 10 bytes */
        tee_slot_info_t slot_a;

        /* Cert slot B - 10 bytes */
        tee_slot_info_t slot_b;

        /* Private key reference - 8 bytes */
        tee_key_ref_t key_ref;

        /* 20 + 10 + 10 + 8 = 48, need 96, so pad 48 */
        uint8_t reserved2[48];
    } tee_cert_entry_t;

    _Static_assert(sizeof(tee_cert_entry_t) == TEE_DATA_CERT_ENTRY_SIZE, "Cert entry must be 96 bytes");

    /* ========== Partition Header ========== */

    /**
     * @brief Partition header (64 bytes)
     */
    typedef struct __attribute__((packed)) {
        uint32_t magic;                      /* TEE_DATA_MAGIC */
        uint16_t version;                    /* Format version */
        uint16_t flags;                      /* TEE_DATA_FLAG_* */

        /* Counts */
        uint8_t cert_count;                  /* Valid cert entries */
        uint8_t ds_block_count;              /* Valid DS blocks (0-3) */
        uint8_t reserved1[2];

        /* Pool usage tracking */
        uint16_t pool_a_used;                /* Bytes used in cert pool A */
        uint16_t pool_b_used;                /* Bytes used in cert pool B */
        uint16_t key_pool_used;              /* Bytes used in private key pool */
        uint16_t reserved2;

        /* Integrity */
        uint32_t header_crc;                 /* CRC32 of bytes 0-23 */

        /* 4+2+2+1+1+2+2+2+2+2+4 = 24, need 64, so pad 40 */
        uint8_t reserved3[40];
    } tee_data_header_t;

    _Static_assert(sizeof(tee_data_header_t) == TEE_DATA_HEADER_SIZE, "Header must be 64 bytes");

    /* ========== Error Codes ========== */

    typedef enum {
        TEE_DATA_OK = 0,
        TEE_DATA_ERR_INVALID_ARG = -1,
        TEE_DATA_ERR_NOT_FOUND = -2,
        TEE_DATA_ERR_INVALID_MAGIC = -3,
        TEE_DATA_ERR_INVALID_VERSION = -4,
        TEE_DATA_ERR_CRC_MISMATCH = -5,
        TEE_DATA_ERR_TOO_LARGE = -6,
        TEE_DATA_ERR_FLASH_READ = -7,
        TEE_DATA_ERR_FLASH_WRITE = -8,
        TEE_DATA_ERR_FLASH_ERASE = -9,
        TEE_DATA_ERR_NOT_PROVISIONED = -10,
        TEE_DATA_ERR_NO_SPACE = -11,
        TEE_DATA_ERR_TAG_TOO_LONG = -12,
        TEE_DATA_ERR_SLOTS_FULL = -13,
        TEE_DATA_ERR_BOTH_SLOTS_INVALID = -14,
        TEE_DATA_ERR_DS_INDEX_INVALID = -15,
        TEE_DATA_ERR_KEY_POOL_FULL = -16,
        TEE_DATA_ERR_LOCKED = -17,
    } tee_data_err_t;

    /* ========== Handle ========== */

    typedef struct {
        tee_data_header_t header;
        uint32_t partition_offset;
        bool valid;
    } tee_data_handle_t;

    /* ========== Flash Abstraction ========== */

    /**
     * @brief Flash read function pointer type
     * @param offset Offset within partition
     * @param buf Buffer to read into
     * @param len Number of bytes to read
     * @return 0 on success, non-zero on error
     */
    typedef int (*tee_flash_read_fn)(uint32_t offset, void* buf, size_t len);

    /**
     * @brief Flash write function pointer type
     * @param offset Offset within partition
     * @param buf Buffer to write from
     * @param len Number of bytes to write
     * @return 0 on success, non-zero on error
     */
    typedef int (*tee_flash_write_fn)(uint32_t offset, const void* buf, size_t len);

    /**
     * @brief Flash erase function pointer type
     * @param offset Offset within partition
     * @param len Number of bytes to erase
     * @return 0 on success, non-zero on error
     */
    typedef int (*tee_flash_erase_fn)(uint32_t offset, size_t len);

    /* ========== Initialization ========== */

    /**
     * @brief Setup tee_data with flash operations and buffer
     *
     * Must be called before any other tee_data functions.
     * Bootloader and app each call this with their own flash ops.
     *
     * @param flash_read Flash read function
     * @param flash_write Flash write function
     * @param flash_erase Flash erase function
     * @param partition_buf Caller-provided buffer (must be TEE_DATA_PARTITION_SIZE)
     * @param partition_buf_size Size of buffer (must be >= TEE_DATA_PARTITION_SIZE)
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_setup(
        tee_flash_read_fn flash_read,
        tee_flash_write_fn flash_write,
        tee_flash_erase_fn flash_erase,
        uint8_t* partition_buf,
        uint32_t partition_buf_size
    );

    /**
     * @brief Initialize/erase TEE data partition
     */
    tee_data_err_t tee_data_init(uint32_t partition_offset);

    /**
     * @brief Open TEE data partition for reading
     */
    tee_data_err_t tee_data_open(uint32_t partition_offset, tee_data_handle_t* handle);

    /* ========== DS Block Operations ========== */

    /**
     * @brief Check if DS block is present
     *
     * @param handle Opened handle
     * @param index DS block index (0-2)
     */
    bool tee_data_has_ds(const tee_data_handle_t* handle, uint8_t index);

    /**
     * @brief Read DS block
     *
     * @param handle Opened handle
     * @param index DS block index (0-2)
     * @param hmac_key_id Output: eFuse key block ID
     * @param ds_data Output: DS encrypted parameters
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_read_ds(const tee_data_handle_t* handle,
        uint8_t index,
        uint8_t* hmac_key_id,
        tee_ds_data_t* ds_data);

    /**
     * @brief Write DS block
     *
     * @param partition_offset Flash offset
     * @param index DS block index (0-2)
     * @param hmac_key_id eFuse key block ID (0-5)
     * @param ds_data DS encrypted parameters
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_write_ds(uint32_t partition_offset,
        uint8_t index,
        uint8_t hmac_key_id,
        const tee_ds_data_t* ds_data);

    /**
     * @brief Lock DS block (prevent further writes)
     */
    tee_data_err_t tee_data_lock_ds(uint32_t partition_offset, uint8_t index);

    /* ========== Certificate Operations ========== */

    /**
     * @brief Certificate query structure
     */
    typedef struct {
        const char* tag;              /* NULL = match any */
        tee_cert_position_t position; /* TEE_CERT_POS_NONE = match any */
    } tee_cert_query_t;

    /**
     * @brief Find certificate entry
     */
    tee_data_err_t tee_data_find_cert(const tee_data_handle_t* handle,
        const tee_cert_query_t* query,
        tee_cert_entry_t* entry,
        uint8_t* index);

    /**
     * @brief Read certificate data (tries active slot, falls back to inactive)
     */
    tee_data_err_t tee_data_read_cert(const tee_data_handle_t* handle,
        uint8_t index,
        uint8_t* buf, size_t buf_len,
        size_t* out_len);

    /**
     * @brief Read certificate by query (convenience)
     */
    tee_data_err_t tee_data_read_cert_by_query(const tee_data_handle_t* handle,
        const tee_cert_query_t* query,
        uint8_t* buf, size_t buf_len,
        size_t* out_len);

    /**
     * @brief Read complete cert chain for a tag
     *
     * Returns certs in order: LEAF → INTR_1 → INTR_2 → INTR_3 → CA
     */
    tee_data_err_t tee_data_read_cert_chain(const tee_data_handle_t* handle,
        const char* tag,
        uint8_t* buf, size_t buf_len,
        size_t* out_len,
        uint8_t* cert_count);

    /**
     * @brief Write certificate with A/B rotation
     *
     * @param partition_offset Flash offset
     * @param tag Purpose tag (max 15 chars)
     * @param position Chain position
     * @param flags TEE_CERT_FLAG_*
     * @param cert_der DER-encoded certificate
     * @param cert_len Certificate length
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_write_cert(uint32_t partition_offset,
        const char* tag,
        tee_cert_position_t position,
        uint8_t flags,
        const uint8_t* cert_der, size_t cert_len);

    /**
     * @brief Remove certificate (clears both A/B slots)
     */
    tee_data_err_t tee_data_remove_cert(uint32_t partition_offset,
        const char* tag,
        tee_cert_position_t position);

    /**
     * @brief Remove all certificates with a given tag
     */
    tee_data_err_t tee_data_remove_cert_chain(uint32_t partition_offset,
        const char* tag);

    /* ========== Private Key Operations ========== */

    /**
     * @brief Associate DS block with certificate
     *
     * Links an existing cert entry to a DS block for signing operations.
     *
     * @param partition_offset Flash offset
     * @param tag Cert tag
     * @param position Cert position (usually LEAF)
     * @param ds_index DS block index (0-2)
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_set_cert_ds(uint32_t partition_offset,
        const char* tag,
        tee_cert_position_t position,
        uint8_t ds_index);

    /**
     * @brief Store raw private key for certificate (non-DS devices)
     *
     * @param partition_offset Flash offset
     * @param tag Cert tag
     * @param position Cert position (usually LEAF)
     * @param key_type Key algorithm type
     * @param key_der DER-encoded private key
     * @param key_len Key length
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_write_cert_key(uint32_t partition_offset,
        const char* tag,
        tee_cert_position_t position,
        tee_key_type_t key_type,
        const uint8_t* key_der, size_t key_len);

    /**
     * @brief Read raw private key
     *
     * @param handle Opened handle
     * @param tag Cert tag
     * @param position Cert position
     * @param key_type Output: key type
     * @param buf Output buffer
     * @param buf_len Buffer size
     * @param out_len Actual key length
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_read_cert_key(const tee_data_handle_t* handle,
        const char* tag,
        tee_cert_position_t position,
        tee_key_type_t* key_type,
        uint8_t* buf, size_t buf_len,
        size_t* out_len);

    /**
     * @brief Get key info for certificate
     *
     * @param handle Opened handle
     * @param tag Cert tag
     * @param position Cert position
     * @param key_ref Output: key reference info
     * @return tee_data_err_t
     */
    tee_data_err_t tee_data_get_cert_key_info(const tee_data_handle_t* handle,
        const char* tag,
        tee_cert_position_t position,
        tee_key_ref_t* key_ref);

    /* ========== Slot Management ========== */

    /**
     * @brief Get slot info for certificate
     */
    tee_data_err_t tee_data_get_slot_info(const tee_data_handle_t* handle,
        uint8_t index,
        tee_slot_t* active_slot,
        tee_slot_info_t* active_info,
        tee_slot_info_t* inactive_info);

    /**
     * @brief Rollback certificate to previous slot
     */
    tee_data_err_t tee_data_rollback_cert(uint32_t partition_offset,
        const char* tag,
        tee_cert_position_t position);

    /* ========== Provisioning State ========== */

    bool tee_data_is_provisioned(const tee_data_handle_t* handle);
    tee_data_err_t tee_data_set_provisioned(uint32_t partition_offset);

    bool tee_data_is_locked(const tee_data_handle_t* handle);
    tee_data_err_t tee_data_set_locked(uint32_t partition_offset);

    /* ========== Iteration ========== */

    typedef bool (*tee_cert_iter_cb)(const tee_cert_entry_t* entry, uint8_t index, void* user_data);

    /**
     * @brief Iterate over all valid certificates
     */
    uint8_t tee_data_iter_certs(const tee_data_handle_t* handle,
        tee_cert_iter_cb callback,
        void* user_data);

    /**
     * @brief Iterate over certificates matching a tag
     */
    uint8_t tee_data_iter_certs_by_tag(const tee_data_handle_t* handle,
        const char* tag,
        tee_cert_iter_cb callback,
        void* user_data);

    /* ========== Utilities ========== */

    const char* tee_data_err_to_str(tee_data_err_t err);
    const char* tee_cert_position_to_str(tee_cert_position_t position);
    const char* tee_key_type_to_str(tee_key_type_t key_type);

    /**
     * @brief Get available space in pools
     */
    size_t tee_data_pool_a_available(const tee_data_handle_t* handle);
    size_t tee_data_pool_b_available(const tee_data_handle_t* handle);
    size_t tee_data_key_pool_available(const tee_data_handle_t* handle);

    /**
     * @brief Get number of free cert directory slots
     */
    uint8_t tee_data_cert_slots_available(const tee_data_handle_t* handle);

    /**
     * @brief Compact pools (defragment after removals)
     *
     * Call periodically if doing many add/remove cycles.
     */
    tee_data_err_t tee_data_compact(uint32_t partition_offset);

#ifdef __cplusplus
}
#endif