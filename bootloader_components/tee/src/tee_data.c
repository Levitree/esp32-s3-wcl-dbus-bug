/**
 * @file tee_data.c
 * @brief TEE Data Partition Implementation
 *
 * All functions are placed in .lib_tee.text section for RTC FAST placement.
 * Flash operations use function pointers set via tee_data_setup().
 *
 * IMPORTANT: World switching is only needed for WRITES to RTC FAST data.
 * Most functions only READ from s_ctx, which WORLD_1 can do.
 * We must NOT be in WORLD_0 when calling external functions (memset, flash ops)
 * because WORLD_0 may not have execute permission for app code.
 */

#include "tee_data.h"
#include "esp_cpu.h"
#include <string.h>
#include <stdlib.h>

 /* Section attribute for RTC FAST placement */
#define TEE_FUNC __attribute__((section(".lib_tee.text")))

/* ========== Runtime Context ========== */

typedef struct {
    tee_flash_read_fn  flash_read;
    tee_flash_write_fn flash_write;
    tee_flash_erase_fn flash_erase;
    uint8_t* partition_buf;
    uint32_t           partition_buf_size;
    bool               initialized;
} tee_data_ctx_t;

static tee_data_ctx_t s_ctx = { 0 };

/* Flash access via context - these run in WORLD_1 */
#define flash_read(off, buf, len)   s_ctx.flash_read(off, buf, len)
#define flash_write(off, buf, len)  s_ctx.flash_write(off, buf, len)
#define flash_erase(off, len)       s_ctx.flash_erase(off, len)

/* ========== CRC32 ========== */
static uint32_t crc32_table[256];
static bool crc32_init_done = false;

/*
 * Initialize CRC32 table - MUST be called from WORLD_0 since it writes to RTC FAST.
 * This is called once during tee_data_setup().
 */
TEE_FUNC
static void crc32_init_in_secure_world(void) {
    /* Caller must already be in WORLD_0 */
    if (crc32_init_done) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int j = 0; j < 8; j++) {
            c = (c >> 1) ^ ((c & 1) ? 0xEDB88320 : 0);
        }
        crc32_table[i] = c;
    }
    crc32_init_done = true;
}

TEE_FUNC
static uint32_t crc32(const void* data, size_t len) {
    /* Table is read-only after init, so WORLD_1 can use it */
    const uint8_t* p = (const uint8_t*)data;
    uint32_t crc = 0xFFFFFFFF;
    while (len--) {
        crc = (crc >> 8) ^ crc32_table[(crc ^ *p++) & 0xFF];
    }
    return crc ^ 0xFFFFFFFF;
}

/* ========== Internal: Partition Buffer ========== */

TEE_FUNC
static uint8_t* get_partition_buf(void) {
    return s_ctx.partition_buf;
}

/* ========== Internal: Header Operations ========== */

TEE_FUNC
static tee_data_err_t read_header(uint32_t offset, tee_data_header_t* hdr) {
    if (flash_read(offset + TEE_DATA_HEADER_OFFSET, hdr, sizeof(*hdr)) != 0) {
        return TEE_DATA_ERR_FLASH_READ;
    }
    return TEE_DATA_OK;
}

TEE_FUNC
static tee_data_err_t validate_header(const tee_data_header_t* hdr) {
    if (hdr->magic != TEE_DATA_MAGIC) {
        return TEE_DATA_ERR_INVALID_MAGIC;
    }
    if (hdr->version > TEE_DATA_VERSION) {
        return TEE_DATA_ERR_INVALID_VERSION;
    }
    uint32_t calc = crc32(hdr, offsetof(tee_data_header_t, header_crc));
    if (calc != hdr->header_crc) {
        return TEE_DATA_ERR_CRC_MISMATCH;
    }
    return TEE_DATA_OK;
}

TEE_FUNC
static void update_header_crc(tee_data_header_t* hdr) {
    hdr->header_crc = crc32(hdr, offsetof(tee_data_header_t, header_crc));
}

/* ========== Internal: Cert Directory Operations ========== */

TEE_FUNC
static tee_data_err_t read_cert_entry(uint32_t partition_offset, uint8_t index,
    tee_cert_entry_t* entry) {
    if (index >= TEE_DATA_MAX_CERTS) {
        return TEE_DATA_ERR_INVALID_ARG;
    }
    uint32_t off = partition_offset + TEE_DATA_CERT_DIR_OFFSET +
        (index * TEE_DATA_CERT_ENTRY_SIZE);
    if (flash_read(off, entry, sizeof(*entry)) != 0) {
        return TEE_DATA_ERR_FLASH_READ;
    }
    return TEE_DATA_OK;
}

TEE_FUNC
static bool cert_entry_matches(const tee_cert_entry_t* entry, const tee_cert_query_t* query) {
    if (!(entry->flags & TEE_CERT_FLAG_PRESENT)) {
        return false;
    }
    if (query->tag && strncmp(entry->tag, query->tag, TEE_DATA_CERT_TAG_MAX_LEN) != 0) {
        return false;
    }
    if (query->position != TEE_CERT_POS_NONE && entry->position != query->position) {
        return false;
    }
    return true;
}

/* ========== Internal: Read-Modify-Write ========== */

typedef void (*modify_fn_t)(uint8_t* buf, void* arg);

TEE_FUNC
static tee_data_err_t read_modify_write(uint32_t partition_offset,
    modify_fn_t modify, void* arg) {
    uint8_t* buf = get_partition_buf();
    if (!buf) {
        return TEE_DATA_ERR_NO_SPACE;
    }

    /* Read entire partition */
    if (flash_read(partition_offset, buf, TEE_DATA_PARTITION_SIZE) != 0) {
        return TEE_DATA_ERR_FLASH_READ;
    }

    /* Apply modification */
    modify(buf, arg);

    /* Update header CRC */
    tee_data_header_t* hdr = (tee_data_header_t*)buf;
    update_header_crc(hdr);

    /* Erase and write */
    if (flash_erase(partition_offset, TEE_DATA_PARTITION_SIZE) != 0) {
        return TEE_DATA_ERR_FLASH_ERASE;
    }
    if (flash_write(partition_offset, buf, TEE_DATA_PARTITION_SIZE) != 0) {
        return TEE_DATA_ERR_FLASH_WRITE;
    }

    return TEE_DATA_OK;
}

/* ========== Public: Setup & Initialization ========== */

TEE_FUNC
tee_data_err_t tee_data_setup(
    tee_flash_read_fn flash_read_fn,
    tee_flash_write_fn flash_write_fn,
    tee_flash_erase_fn flash_erase_fn,
    uint8_t* partition_buf,
    uint32_t partition_buf_size
) {
    /* Validate args before world switch */
    if (!flash_read_fn || !flash_write_fn || !flash_erase_fn) {
        return TEE_DATA_ERR_INVALID_ARG;
    }
    if (!partition_buf || partition_buf_size < TEE_DATA_PARTITION_SIZE) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    /* TEE functions only allowed on Core 0 */
    uint8_t core = esp_cpu_get_core_id();
    if (core != 0) {
        abort();
    }

    s_ctx.flash_read = flash_read_fn;
    s_ctx.flash_write = flash_write_fn;
    s_ctx.flash_erase = flash_erase_fn;
    s_ctx.partition_buf = partition_buf;
    s_ctx.partition_buf_size = partition_buf_size;
    s_ctx.initialized = true;

    /* Initialize CRC table while in secure world */
    crc32_init_in_secure_world();

    return TEE_DATA_OK;
}

TEE_FUNC
tee_data_err_t tee_data_init(uint32_t partition_offset) {
    /* No world switch needed - only reads s_ctx and calls flash ops */
    uint8_t* buf = get_partition_buf();
    if (!buf) {
        return TEE_DATA_ERR_NO_SPACE;
    }

    /* Clear buffer */
    memset(buf, 0xFF, TEE_DATA_PARTITION_SIZE);

    /* Initialize header */
    tee_data_header_t* hdr = (tee_data_header_t*)buf;
    memset(hdr, 0, sizeof(*hdr));
    hdr->magic = TEE_DATA_MAGIC;
    hdr->version = TEE_DATA_VERSION;
    hdr->flags = 0;
    hdr->cert_count = 0;
    hdr->ds_block_count = 0;
    hdr->pool_a_used = 0;
    hdr->pool_b_used = 0;
    hdr->key_pool_used = 0;
    update_header_crc(hdr);

    /* Erase and write */
    if (flash_erase(partition_offset, TEE_DATA_PARTITION_SIZE) != 0) {
        return TEE_DATA_ERR_FLASH_ERASE;
    }
    if (flash_write(partition_offset, buf, TEE_DATA_PARTITION_SIZE) != 0) {
        return TEE_DATA_ERR_FLASH_WRITE;
    }

    return TEE_DATA_OK;
}

TEE_FUNC
tee_data_err_t tee_data_open(uint32_t partition_offset, tee_data_handle_t* handle) {
    /* No world switch needed - only reads s_ctx and calls flash ops */
    if (!handle) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    memset(handle, 0, sizeof(*handle));
    handle->partition_offset = partition_offset;

    tee_data_err_t err = read_header(partition_offset, &handle->header);
    if (err != TEE_DATA_OK) {
        return err;
    }

    err = validate_header(&handle->header);
    if (err != TEE_DATA_OK) {
        return err;
    }

    handle->valid = true;
    return TEE_DATA_OK;
}

/* ========== Public: DS Block Operations ========== */

TEE_FUNC
bool tee_data_has_ds(const tee_data_handle_t* handle, uint8_t index) {
    if (!handle || !handle->valid || index >= TEE_DATA_DS_BLOCK_COUNT) {
        return false;
    }

    tee_ds_block_t block;
    uint32_t off = handle->partition_offset + TEE_DATA_DS_ARRAY_OFFSET +
        (index * TEE_DATA_DS_BLOCK_SIZE);
    if (flash_read(off, &block, sizeof(block)) != 0) {
        return false;
    }

    if (!(block.flags & TEE_DS_FLAG_PRESENT)) {
        return false;
    }

    /* Validate CRC to distinguish real data from erased flash (0xFF) */
    uint32_t calc = crc32(&block, offsetof(tee_ds_block_t, crc));
    return calc == block.crc;
}

TEE_FUNC
tee_data_err_t tee_data_read_ds(const tee_data_handle_t* handle,
    uint8_t index,
    uint8_t* hmac_key_id,
    tee_ds_data_t* ds_data) {
    if (!handle || !handle->valid || index >= TEE_DATA_DS_BLOCK_COUNT) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    tee_ds_block_t block;
    uint32_t off = handle->partition_offset + TEE_DATA_DS_ARRAY_OFFSET +
        (index * TEE_DATA_DS_BLOCK_SIZE);
    if (flash_read(off, &block, sizeof(block)) != 0) {
        return TEE_DATA_ERR_FLASH_READ;
    }

    if (!(block.flags & TEE_DS_FLAG_PRESENT)) {
        return TEE_DATA_ERR_NOT_FOUND;
    }

    /* Verify CRC */
    uint32_t calc = crc32(&block, offsetof(tee_ds_block_t, crc));
    if (calc != block.crc) {
        return TEE_DATA_ERR_CRC_MISMATCH;
    }

    if (hmac_key_id) *hmac_key_id = block.hmac_key_id;
    if (ds_data) memcpy(ds_data, &block.ds_data, sizeof(*ds_data));

    return TEE_DATA_OK;
}

typedef struct {
    uint8_t index;
    uint8_t hmac_key_id;
    const tee_ds_data_t* ds_data;
} write_ds_arg_t;

TEE_FUNC
static void modify_write_ds(uint8_t* buf, void* arg) {
    write_ds_arg_t* a = (write_ds_arg_t*)arg;
    tee_data_header_t* hdr = (tee_data_header_t*)buf;
    tee_ds_block_t* block = (tee_ds_block_t*)(buf + TEE_DATA_DS_ARRAY_OFFSET +
        (a->index * TEE_DATA_DS_BLOCK_SIZE));

    /* Check if already present */
    bool was_present = (block->flags & TEE_DS_FLAG_PRESENT) != 0;

    /* Write block */
    memset(block, 0, sizeof(*block));
    block->hmac_key_id = a->hmac_key_id;
    block->flags = TEE_DS_FLAG_PRESENT;
    memcpy(&block->ds_data, a->ds_data, sizeof(block->ds_data));
    block->crc = crc32(block, offsetof(tee_ds_block_t, crc));

    /* Update header */
    if (!was_present) {
        hdr->ds_block_count++;
    }
    hdr->flags |= TEE_DATA_FLAG_HAS_DS;
}

TEE_FUNC
tee_data_err_t tee_data_write_ds(uint32_t partition_offset,
    uint8_t index,
    uint8_t hmac_key_id,
    const tee_ds_data_t* ds_data) {
    if (index >= TEE_DATA_DS_BLOCK_COUNT || !ds_data) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    write_ds_arg_t arg = {
        .index = index,
        .hmac_key_id = hmac_key_id,
        .ds_data = ds_data,
    };

    return read_modify_write(partition_offset, modify_write_ds, &arg);
}

/* ========== Public: Certificate Operations ========== */

TEE_FUNC
tee_data_err_t tee_data_find_cert(const tee_data_handle_t* handle,
    const tee_cert_query_t* query,
    tee_cert_entry_t* entry,
    uint8_t* index) {
    if (!handle || !handle->valid || !query) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    tee_cert_entry_t e;
    for (uint8_t i = 0; i < TEE_DATA_MAX_CERTS; i++) {
        tee_data_err_t err = read_cert_entry(handle->partition_offset, i, &e);
        if (err != TEE_DATA_OK) continue;

        if (cert_entry_matches(&e, query)) {
            if (entry) memcpy(entry, &e, sizeof(e));
            if (index) *index = i;
            return TEE_DATA_OK;
        }
    }

    return TEE_DATA_ERR_NOT_FOUND;
}

TEE_FUNC
static tee_data_err_t read_cert_from_slot(const tee_data_handle_t* handle,
    const tee_slot_info_t* slot,
    tee_slot_t which,
    uint8_t* buf, size_t buf_len,
    size_t* out_len) {
    if (!(slot->flags & TEE_SLOT_FLAG_VALID)) {
        return TEE_DATA_ERR_NOT_FOUND;
    }

    if (buf_len < slot->length) {
        return TEE_DATA_ERR_TOO_LARGE;
    }

    uint32_t pool_offset = (which == TEE_SLOT_A) ?
        TEE_DATA_POOL_A_OFFSET : TEE_DATA_POOL_B_OFFSET;
    uint32_t off = handle->partition_offset + pool_offset + slot->offset;

    if (flash_read(off, buf, slot->length) != 0) {
        return TEE_DATA_ERR_FLASH_READ;
    }

    /* Verify CRC */
    uint32_t calc = crc32(buf, slot->length);
    if (calc != slot->crc) {
        return TEE_DATA_ERR_CRC_MISMATCH;
    }

    if (out_len) *out_len = slot->length;
    return TEE_DATA_OK;
}

TEE_FUNC
tee_data_err_t tee_data_read_cert(const tee_data_handle_t* handle,
    uint8_t index,
    uint8_t* buf, size_t buf_len,
    size_t* out_len) {
    if (!handle || !handle->valid || !buf || index >= TEE_DATA_MAX_CERTS) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    tee_cert_entry_t entry;
    tee_data_err_t err = read_cert_entry(handle->partition_offset, index, &entry);
    if (err != TEE_DATA_OK) {
        return err;
    }

    if (!(entry.flags & TEE_CERT_FLAG_PRESENT)) {
        return TEE_DATA_ERR_NOT_FOUND;
    }

    /* Try active slot first */
    tee_slot_t active = (tee_slot_t)entry.active_slot;
    const tee_slot_info_t* active_slot = (active == TEE_SLOT_A) ?
        &entry.slot_a : &entry.slot_b;
    const tee_slot_info_t* inactive_slot = (active == TEE_SLOT_A) ?
        &entry.slot_b : &entry.slot_a;
    tee_slot_t inactive = (active == TEE_SLOT_A) ? TEE_SLOT_B : TEE_SLOT_A;

    err = read_cert_from_slot(handle, active_slot, active, buf, buf_len, out_len);
    if (err == TEE_DATA_OK) {
        return TEE_DATA_OK;
    }

    /* Fallback to inactive slot */
    err = read_cert_from_slot(handle, inactive_slot, inactive, buf, buf_len, out_len);
    return (err == TEE_DATA_OK) ? TEE_DATA_OK : TEE_DATA_ERR_BOTH_SLOTS_INVALID;
}

TEE_FUNC
tee_data_err_t tee_data_read_cert_by_query(const tee_data_handle_t* handle,
    const tee_cert_query_t* query,
    uint8_t* buf, size_t buf_len,
    size_t* out_len) {
    uint8_t index;
    tee_data_err_t err = tee_data_find_cert(handle, query, NULL, &index);
    if (err != TEE_DATA_OK) {
        return err;
    }
    return tee_data_read_cert(handle, index, buf, buf_len, out_len);
}

TEE_FUNC
tee_data_err_t tee_data_read_cert_chain(const tee_data_handle_t* handle,
    const char* tag,
    uint8_t* buf, size_t buf_len,
    size_t* out_len,
    uint8_t* cert_count) {
    if (!handle || !handle->valid || !tag || !buf) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    /* Chain order: LEAF, INTR_1, INTR_2, INTR_3, CA */
    static const tee_cert_position_t order[] = {
        TEE_CERT_POS_LEAF,
        TEE_CERT_POS_INTR_1,
        TEE_CERT_POS_INTR_2,
        TEE_CERT_POS_INTR_3,
        TEE_CERT_POS_CA,
    };

    size_t total = 0;
    uint8_t count = 0;

    for (size_t i = 0; i < sizeof(order) / sizeof(order[0]); i++) {
        tee_cert_query_t q = { .tag = tag, .position = order[i] };
        size_t len;
        tee_data_err_t err = tee_data_read_cert_by_query(
            handle, &q, buf + total, buf_len - total, &len);

        if (err == TEE_DATA_OK) {
            total += len;
            count++;
        }
        else if (err != TEE_DATA_ERR_NOT_FOUND) {
            /* Real error */
            return err;
        }
        /* NOT_FOUND is fine - position doesn't exist in chain */
    }

    if (count == 0) {
        return TEE_DATA_ERR_NOT_FOUND;
    }

    if (out_len) *out_len = total;
    if (cert_count) *cert_count = count;
    return TEE_DATA_OK;
}

/* ========== Public: Write Certificate ========== */

typedef struct {
    const char* tag;
    tee_cert_position_t position;
    uint8_t flags;
    const uint8_t* cert_der;
    size_t cert_len;
} write_cert_arg_t;

TEE_FUNC
static int find_free_cert_slot(const uint8_t* buf) {
    const uint8_t* dir = buf + TEE_DATA_CERT_DIR_OFFSET;
    for (int i = 0; i < TEE_DATA_MAX_CERTS; i++) {
        const tee_cert_entry_t* e = (const tee_cert_entry_t*)(dir + i * TEE_DATA_CERT_ENTRY_SIZE);
        if (!(e->flags & TEE_CERT_FLAG_PRESENT)) {
            return i;
        }
    }
    return -1;
}

TEE_FUNC
static int find_cert_by_tag_pos(const uint8_t* buf, const char* tag, tee_cert_position_t pos) {
    const uint8_t* dir = buf + TEE_DATA_CERT_DIR_OFFSET;
    for (int i = 0; i < TEE_DATA_MAX_CERTS; i++) {
        const tee_cert_entry_t* e = (const tee_cert_entry_t*)(dir + i * TEE_DATA_CERT_ENTRY_SIZE);
        if ((e->flags & TEE_CERT_FLAG_PRESENT) &&
            strncmp(e->tag, tag, TEE_DATA_CERT_TAG_MAX_LEN) == 0 &&
            e->position == pos) {
            return i;
        }
    }
    return -1;
}

TEE_FUNC
static void modify_write_cert(uint8_t* buf, void* arg) {
    write_cert_arg_t* a = (write_cert_arg_t*)arg;
    tee_data_header_t* hdr = (tee_data_header_t*)buf;

    /* Find existing or allocate new */
    int idx = find_cert_by_tag_pos(buf, a->tag, a->position);
    bool is_new = (idx < 0);

    if (is_new) {
        idx = find_free_cert_slot(buf);
        if (idx < 0) {
            /* No space - caller should check first */
            return;
        }
    }

    tee_cert_entry_t* entry = (tee_cert_entry_t*)(buf + TEE_DATA_CERT_DIR_OFFSET +
        idx * TEE_DATA_CERT_ENTRY_SIZE);

    /* Determine target slot (inactive) and pool offset */
    tee_slot_t target;
    uint16_t pool_used;
    uint32_t pool_offset;
    tee_slot_info_t* target_slot;

    if (is_new) {
        /* New entry - use slot A */
        target = TEE_SLOT_A;
        target_slot = &entry->slot_a;
        pool_used = hdr->pool_a_used;
        pool_offset = TEE_DATA_POOL_A_OFFSET;

        /* Initialize entry */
        memset(entry, 0, sizeof(*entry));
        strncpy(entry->tag, a->tag, TEE_DATA_CERT_TAG_MAX_LEN);
        entry->tag[TEE_DATA_CERT_TAG_MAX_LEN] = '\0';
        entry->position = a->position;
        entry->flags = TEE_CERT_FLAG_PRESENT | a->flags;
        entry->active_slot = TEE_SLOT_A;
        entry->key_ref.ds_block_index = TEE_DS_INDEX_NONE;
    }
    else {
        /* Existing - write to inactive slot */
        target = (entry->active_slot == TEE_SLOT_A) ? TEE_SLOT_B : TEE_SLOT_A;
        target_slot = (target == TEE_SLOT_A) ? &entry->slot_a : &entry->slot_b;
        pool_used = (target == TEE_SLOT_A) ? hdr->pool_a_used : hdr->pool_b_used;
        pool_offset = (target == TEE_SLOT_A) ? TEE_DATA_POOL_A_OFFSET : TEE_DATA_POOL_B_OFFSET;
    }

    /* Write cert data to pool */
    uint16_t offset = pool_used;
    memcpy(buf + pool_offset + offset, a->cert_der, a->cert_len);

    /* Update slot info */
    target_slot->offset = offset;
    target_slot->length = a->cert_len;
    target_slot->crc = crc32(a->cert_der, a->cert_len);
    target_slot->flags = TEE_SLOT_FLAG_VALID | TEE_SLOT_FLAG_VERIFIED;

    /* Update pool usage */
    pool_used += a->cert_len;
    if (target == TEE_SLOT_A) {
        hdr->pool_a_used = pool_used;
    }
    else {
        hdr->pool_b_used = pool_used;
    }

    /* Flip active slot */
    entry->active_slot = target;

    /* Update header */
    if (is_new) {
        hdr->cert_count++;
    }
}

TEE_FUNC
tee_data_err_t tee_data_write_cert(uint32_t partition_offset,
    const char* tag,
    tee_cert_position_t position,
    uint8_t flags,
    const uint8_t* cert_der, size_t cert_len) {
    if (!tag || !cert_der || cert_len == 0) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    if (strlen(tag) > TEE_DATA_CERT_TAG_MAX_LEN) {
        return TEE_DATA_ERR_TAG_TOO_LONG;
    }

    if (cert_len > TEE_DATA_POOL_A_SIZE) {
        return TEE_DATA_ERR_TOO_LARGE;
    }

    write_cert_arg_t arg = {
        .tag = tag,
        .position = position,
        .flags = flags,
        .cert_der = cert_der,
        .cert_len = cert_len,
    };

    return read_modify_write(partition_offset, modify_write_cert, &arg);
}

/* ========== Public: Private Key Operations ========== */

typedef struct {
    const char* tag;
    tee_cert_position_t position;
    uint8_t ds_index;
} set_ds_arg_t;

TEE_FUNC
static void modify_set_cert_ds(uint8_t* buf, void* arg) {
    set_ds_arg_t* a = (set_ds_arg_t*)arg;

    int idx = find_cert_by_tag_pos(buf, a->tag, a->position);
    if (idx < 0) return;

    tee_cert_entry_t* entry = (tee_cert_entry_t*)(buf + TEE_DATA_CERT_DIR_OFFSET +
        idx * TEE_DATA_CERT_ENTRY_SIZE);

    entry->key_ref.key_type = TEE_KEY_TYPE_NONE;  /* DS handles this */
    entry->key_ref.ds_block_index = a->ds_index;
    entry->key_ref.key_offset = 0;
    entry->key_ref.key_length = 0;
    entry->flags |= TEE_CERT_FLAG_HAS_KEY;
}

TEE_FUNC
tee_data_err_t tee_data_set_cert_ds(uint32_t partition_offset,
    const char* tag,
    tee_cert_position_t position,
    uint8_t ds_index) {
    if (!tag || ds_index >= TEE_DATA_DS_BLOCK_COUNT) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    set_ds_arg_t arg = {
        .tag = tag,
        .position = position,
        .ds_index = ds_index,
    };

    return read_modify_write(partition_offset, modify_set_cert_ds, &arg);
}

typedef struct {
    const char* tag;
    tee_cert_position_t position;
    tee_key_type_t key_type;
    const uint8_t* key_der;
    size_t key_len;
} write_key_arg_t;

TEE_FUNC
static void modify_write_cert_key(uint8_t* buf, void* arg) {
    write_key_arg_t* a = (write_key_arg_t*)arg;
    tee_data_header_t* hdr = (tee_data_header_t*)buf;

    int idx = find_cert_by_tag_pos(buf, a->tag, a->position);
    if (idx < 0) return;

    tee_cert_entry_t* entry = (tee_cert_entry_t*)(buf + TEE_DATA_CERT_DIR_OFFSET +
        idx * TEE_DATA_CERT_ENTRY_SIZE);

    /* Write key to key pool */
    uint16_t offset = hdr->key_pool_used;
    memcpy(buf + TEE_DATA_KEY_POOL_OFFSET + offset, a->key_der, a->key_len);

    /* Update key ref */
    entry->key_ref.key_type = a->key_type;
    entry->key_ref.ds_block_index = TEE_DS_INDEX_NONE;
    entry->key_ref.key_offset = offset;
    entry->key_ref.key_length = a->key_len;
    entry->flags |= TEE_CERT_FLAG_HAS_KEY;

    /* Update pool usage */
    hdr->key_pool_used += a->key_len;
}

TEE_FUNC
tee_data_err_t tee_data_write_cert_key(uint32_t partition_offset,
    const char* tag,
    tee_cert_position_t position,
    tee_key_type_t key_type,
    const uint8_t* key_der, size_t key_len) {
    if (!tag || !key_der || key_len == 0) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    if (key_len > TEE_DATA_KEY_POOL_SIZE) {
        return TEE_DATA_ERR_TOO_LARGE;
    }

    write_key_arg_t arg = {
        .tag = tag,
        .position = position,
        .key_type = key_type,
        .key_der = key_der,
        .key_len = key_len,
    };

    return read_modify_write(partition_offset, modify_write_cert_key, &arg);
}

TEE_FUNC
tee_data_err_t tee_data_read_cert_key(const tee_data_handle_t* handle,
    const char* tag,
    tee_cert_position_t position,
    tee_key_type_t* key_type,
    uint8_t* buf, size_t buf_len,
    size_t* out_len) {
    if (!handle || !handle->valid || !tag || !buf) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    tee_cert_query_t q = { .tag = tag, .position = position };
    tee_cert_entry_t entry;
    tee_data_err_t err = tee_data_find_cert(handle, &q, &entry, NULL);
    if (err != TEE_DATA_OK) {
        return err;
    }

    if (!(entry.flags & TEE_CERT_FLAG_HAS_KEY)) {
        return TEE_DATA_ERR_NOT_FOUND;
    }

    if (entry.key_ref.ds_block_index != TEE_DS_INDEX_NONE) {
        /* Key is in DS peripheral, not raw */
        return TEE_DATA_ERR_INVALID_ARG;
    }

    if (buf_len < entry.key_ref.key_length) {
        return TEE_DATA_ERR_TOO_LARGE;
    }

    uint32_t off = handle->partition_offset + TEE_DATA_KEY_POOL_OFFSET +
        entry.key_ref.key_offset;
    if (flash_read(off, buf, entry.key_ref.key_length) != 0) {
        return TEE_DATA_ERR_FLASH_READ;
    }

    if (key_type) *key_type = (tee_key_type_t)entry.key_ref.key_type;
    if (out_len) *out_len = entry.key_ref.key_length;
    return TEE_DATA_OK;
}

TEE_FUNC
tee_data_err_t tee_data_get_cert_key_info(const tee_data_handle_t* handle,
    const char* tag,
    tee_cert_position_t position,
    tee_key_ref_t* key_ref) {
    if (!handle || !handle->valid || !tag || !key_ref) {
        return TEE_DATA_ERR_INVALID_ARG;
    }

    tee_cert_query_t q = { .tag = tag, .position = position };
    tee_cert_entry_t entry;
    tee_data_err_t err = tee_data_find_cert(handle, &q, &entry, NULL);
    if (err != TEE_DATA_OK) {
        return err;
    }

    if (!(entry.flags & TEE_CERT_FLAG_HAS_KEY)) {
        return TEE_DATA_ERR_NOT_FOUND;
    }

    memcpy(key_ref, &entry.key_ref, sizeof(*key_ref));
    return TEE_DATA_OK;
}

/* ========== Public: Provisioning State ========== */

TEE_FUNC
bool tee_data_is_provisioned(const tee_data_handle_t* handle) {
    if (!handle || !handle->valid) return false;
    return (handle->header.flags & TEE_DATA_FLAG_PROVISIONED) != 0;
}

TEE_FUNC
static void modify_set_flag(uint8_t* buf, void* arg) {
    uint16_t flag = *(uint16_t*)arg;
    tee_data_header_t* hdr = (tee_data_header_t*)buf;
    hdr->flags |= flag;
}

TEE_FUNC
tee_data_err_t tee_data_set_provisioned(uint32_t partition_offset) {
    uint16_t flag = TEE_DATA_FLAG_PROVISIONED;
    return read_modify_write(partition_offset, modify_set_flag, &flag);
}

TEE_FUNC
bool tee_data_is_locked(const tee_data_handle_t* handle) {
    if (!handle || !handle->valid) return false;
    return (handle->header.flags & TEE_DATA_FLAG_LOCKED) != 0;
}

TEE_FUNC
tee_data_err_t tee_data_set_locked(uint32_t partition_offset) {
    uint16_t flag = TEE_DATA_FLAG_LOCKED;
    return read_modify_write(partition_offset, modify_set_flag, &flag);
}

/* ========== Public: Iteration ========== */

TEE_FUNC
uint8_t tee_data_iter_certs(const tee_data_handle_t* handle,
    tee_cert_iter_cb callback,
    void* user_data) {
    if (!handle || !handle->valid || !callback) return 0;

    uint8_t count = 0;
    tee_cert_entry_t entry;

    for (uint8_t i = 0; i < TEE_DATA_MAX_CERTS; i++) {
        if (read_cert_entry(handle->partition_offset, i, &entry) != TEE_DATA_OK) {
            continue;
        }
        if (!(entry.flags & TEE_CERT_FLAG_PRESENT)) {
            continue;
        }
        count++;
        if (!callback(&entry, i, user_data)) {
            break;
        }
    }

    return count;
}

TEE_FUNC
uint8_t tee_data_iter_certs_by_tag(const tee_data_handle_t* handle,
    const char* tag,
    tee_cert_iter_cb callback,
    void* user_data) {
    if (!handle || !handle->valid || !tag || !callback) return 0;

    uint8_t count = 0;
    tee_cert_entry_t entry;

    for (uint8_t i = 0; i < TEE_DATA_MAX_CERTS; i++) {
        if (read_cert_entry(handle->partition_offset, i, &entry) != TEE_DATA_OK) {
            continue;
        }
        if (!(entry.flags & TEE_CERT_FLAG_PRESENT)) {
            continue;
        }
        if (strncmp(entry.tag, tag, TEE_DATA_CERT_TAG_MAX_LEN) != 0) {
            continue;
        }
        count++;
        if (!callback(&entry, i, user_data)) {
            break;
        }
    }

    return count;
}

/* ========== Public: Utilities ========== */

TEE_FUNC
const char* tee_data_err_to_str(tee_data_err_t err) {
    switch (err) {
    case TEE_DATA_OK:                    return "OK";
    case TEE_DATA_ERR_INVALID_ARG:       return "Invalid argument";
    case TEE_DATA_ERR_NOT_FOUND:         return "Not found";
    case TEE_DATA_ERR_INVALID_MAGIC:     return "Invalid magic";
    case TEE_DATA_ERR_INVALID_VERSION:   return "Invalid version";
    case TEE_DATA_ERR_CRC_MISMATCH:      return "CRC mismatch";
    case TEE_DATA_ERR_TOO_LARGE:         return "Too large";
    case TEE_DATA_ERR_FLASH_READ:        return "Flash read error";
    case TEE_DATA_ERR_FLASH_WRITE:       return "Flash write error";
    case TEE_DATA_ERR_FLASH_ERASE:       return "Flash erase error";
    case TEE_DATA_ERR_NOT_PROVISIONED:   return "Not provisioned";
    case TEE_DATA_ERR_NO_SPACE:          return "No space";
    case TEE_DATA_ERR_TAG_TOO_LONG:      return "Tag too long";
    case TEE_DATA_ERR_SLOTS_FULL:        return "Slots full";
    case TEE_DATA_ERR_BOTH_SLOTS_INVALID: return "Both slots invalid";
    case TEE_DATA_ERR_DS_INDEX_INVALID:  return "DS index invalid";
    case TEE_DATA_ERR_KEY_POOL_FULL:     return "Key pool full";
    case TEE_DATA_ERR_LOCKED:            return "Locked";
    default:                             return "Unknown error";
    }
}

TEE_FUNC
const char* tee_cert_position_to_str(tee_cert_position_t position) {
    switch (position) {
    case TEE_CERT_POS_NONE:   return "NONE";
    case TEE_CERT_POS_LEAF:   return "LEAF";
    case TEE_CERT_POS_INTR_1: return "INTR_1";
    case TEE_CERT_POS_INTR_2: return "INTR_2";
    case TEE_CERT_POS_INTR_3: return "INTR_3";
    case TEE_CERT_POS_CA:     return "CA";
    default:                  return "UNKNOWN";
    }
}

TEE_FUNC
const char* tee_key_type_to_str(tee_key_type_t key_type) {
    switch (key_type) {
    case TEE_KEY_TYPE_NONE:       return "NONE";
    case TEE_KEY_TYPE_RSA_1024:   return "RSA-1024";
    case TEE_KEY_TYPE_RSA_2048:   return "RSA-2048";
    case TEE_KEY_TYPE_RSA_3072:   return "RSA-3072";
    case TEE_KEY_TYPE_RSA_4096:   return "RSA-4096";
    case TEE_KEY_TYPE_ECC_P256:   return "ECC-P256";
    case TEE_KEY_TYPE_ECC_P384:   return "ECC-P384";
    case TEE_KEY_TYPE_ECC_P521:   return "ECC-P521";
    case TEE_KEY_TYPE_ECC_ED25519: return "Ed25519";
    default:                      return "UNKNOWN";
    }
}

TEE_FUNC
size_t tee_data_pool_a_available(const tee_data_handle_t* handle) {
    if (!handle || !handle->valid) return 0;
    return TEE_DATA_POOL_A_SIZE - handle->header.pool_a_used;
}

TEE_FUNC
size_t tee_data_pool_b_available(const tee_data_handle_t* handle) {
    if (!handle || !handle->valid) return 0;
    return TEE_DATA_POOL_B_SIZE - handle->header.pool_b_used;
}

TEE_FUNC
size_t tee_data_key_pool_available(const tee_data_handle_t* handle) {
    if (!handle || !handle->valid) return 0;
    return TEE_DATA_KEY_POOL_SIZE - handle->header.key_pool_used;
}

TEE_FUNC
uint8_t tee_data_cert_slots_available(const tee_data_handle_t* handle) {
    if (!handle || !handle->valid) return 0;
    return TEE_DATA_MAX_CERTS - handle->header.cert_count;
}

/* ========== Stub Implementations (TODO) ========== */

TEE_FUNC
tee_data_err_t tee_data_lock_ds(uint32_t partition_offset, uint8_t index) {
    (void)partition_offset;
    (void)index;
    return TEE_DATA_ERR_INVALID_ARG;  /* Not implemented */
}

TEE_FUNC
tee_data_err_t tee_data_remove_cert(uint32_t partition_offset,
    const char* tag, tee_cert_position_t position) {
    (void)partition_offset;
    (void)tag;
    (void)position;
    return TEE_DATA_ERR_INVALID_ARG;  /* Not implemented */
}

TEE_FUNC
tee_data_err_t tee_data_remove_cert_chain(uint32_t partition_offset, const char* tag) {
    (void)partition_offset;
    (void)tag;
    return TEE_DATA_ERR_INVALID_ARG;  /* Not implemented */
}

TEE_FUNC
tee_data_err_t tee_data_get_slot_info(const tee_data_handle_t* handle,
    uint8_t index, tee_slot_t* active_slot,
    tee_slot_info_t* active_info, tee_slot_info_t* inactive_info) {
    (void)handle;
    (void)index;
    (void)active_slot;
    (void)active_info;
    (void)inactive_info;
    return TEE_DATA_ERR_INVALID_ARG;  /* Not implemented */
}

TEE_FUNC
tee_data_err_t tee_data_rollback_cert(uint32_t partition_offset,
    const char* tag, tee_cert_position_t position) {
    (void)partition_offset;
    (void)tag;
    (void)position;
    return TEE_DATA_ERR_INVALID_ARG;  /* Not implemented */
}

TEE_FUNC
tee_data_err_t tee_data_compact(uint32_t partition_offset) {
    (void)partition_offset;
    return TEE_DATA_ERR_INVALID_ARG;  /* Not implemented */
}
