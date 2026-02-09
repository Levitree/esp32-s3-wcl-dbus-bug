#include "tee_impl.h"
#include "string.h"

#include "wcl_impl.h"
#include "tee_lib.h"
#include "tee_data.h"
#include "bootloader_flash_priv.h"
#include "soc/world_controller_struct.h"
#include "esp_ds.h"

static tee_attestation_level_t tee_attestation_level = TEE_ATTESTATION_LEVEL_UNKNOWN;

__attribute__((section(".lib_tee.text")))
void lib_tee_set_attestation_level_impl(tee_attestation_level_t attestation_level) {
    if (tee_attestation_level != TEE_ATTESTATION_LEVEL_UNKNOWN) {
        //forbidden, trigger crash!
        __asm__ __volatile__(
            "ill\n"
        );
        return;
    }

    tee_attestation_level = attestation_level;
}

/* Hardcoded msgbox addresses - must be RTC SLOW (0x50000000) like ESP-IDF uses */
#define MSGBOX_ADDR_CORE0  0x3FC9FFFC
#define MSGBOX_ADDR_CORE1  0x50000004

__attribute__((section(".lib_tee.text")))
void lib_tee_test_impl(tee_test_result_t* result) {
    /* OLD: Used function-call dispatcher
     * tee_dispatcher(TEE_OP_TEST, NULL, 0, result, sizeof(tee_test_result_t));
     *
     * NOW: Apps should use tee_syscall(TEE_OP_TEST, NULL, result) directly.
     * This function is kept for jump table compatibility but does nothing.
     */
    (void)result;
}

/* ========== TEE Data Wrapper Functions ========== */
/* OLD: These wrappers called the dispatcher to execute in secure world.
 * NOW: Apps should use tee_syscall() directly.
 * Commented out to save space - kept for reference.
 */
#if 0  /* OLD_TEE_WRAPPERS - replaced by syscall interface */

#define TEE_WRAPPER __attribute__((section(".lib_tee.text")))

 /* Setup & Init */
TEE_WRAPPER
tee_data_err_t lib_tee_data_setup(tee_flash_read_fn r, tee_flash_write_fn w, tee_flash_erase_fn e, uint8_t* buf, uint32_t sz) {
    struct { tee_flash_read_fn r; tee_flash_write_fn w; tee_flash_erase_fn e; uint8_t* buf; uint32_t sz; } args = { r, w, e, buf, sz };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_SETUP, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_init(uint32_t partition_offset) {
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_INIT, &partition_offset, sizeof(partition_offset), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_open(uint32_t partition_offset, tee_data_handle_t* handle) {
    struct { uint32_t off; tee_data_handle_t* h; } args = { partition_offset, handle };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_OPEN, &args, sizeof(args), &result, sizeof(result));
    return result;
}

/* DS Block Operations */
TEE_WRAPPER
bool lib_tee_data_has_ds(const tee_data_handle_t* handle, uint8_t index) {
    struct { const tee_data_handle_t* h; uint8_t idx; } args = { handle, index };
    bool result;
    tee_dispatcher(TEE_OP_DATA_HAS_DS, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_read_ds(const tee_data_handle_t* handle, uint8_t index, uint8_t* hmac_key_id, tee_ds_data_t* ds_data) {
    struct { const tee_data_handle_t* h; uint8_t idx; uint8_t* hmac; tee_ds_data_t* ds; } args = { handle, index, hmac_key_id, ds_data };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_READ_DS, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_write_ds(uint32_t partition_offset, uint8_t index, uint8_t hmac_key_id, const tee_ds_data_t* ds_data) {
    struct { uint32_t off; uint8_t idx; uint8_t hmac; const tee_ds_data_t* ds; } args = { partition_offset, index, hmac_key_id, ds_data };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_WRITE_DS, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_lock_ds(uint32_t partition_offset, uint8_t index) {
    struct { uint32_t off; uint8_t idx; } args = { partition_offset, index };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_LOCK_DS, &args, sizeof(args), &result, sizeof(result));
    return result;
}

/* Certificate Operations */
TEE_WRAPPER
tee_data_err_t lib_tee_data_find_cert(const tee_data_handle_t* handle, const tee_cert_query_t* query, tee_cert_entry_t* entry, uint8_t* index) {
    struct { const tee_data_handle_t* h; const tee_cert_query_t* q; tee_cert_entry_t* e; uint8_t* idx; } args = { handle, query, entry, index };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_FIND_CERT, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_read_cert(const tee_data_handle_t* handle, uint8_t index, uint8_t* buf, size_t buf_len, size_t* out_len) {
    struct { const tee_data_handle_t* h; uint8_t idx; uint8_t* buf; size_t len; size_t* out; } args = { handle, index, buf, buf_len, out_len };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_READ_CERT, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_read_cert_by_query(const tee_data_handle_t* handle, const tee_cert_query_t* query, uint8_t* buf, size_t buf_len, size_t* out_len) {
    struct { const tee_data_handle_t* h; const tee_cert_query_t* q; uint8_t* buf; size_t len; size_t* out; } args = { handle, query, buf, buf_len, out_len };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_READ_CERT_BY_QUERY, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_read_cert_chain(const tee_data_handle_t* handle, const char* tag, uint8_t* buf, size_t buf_len, size_t* out_len, uint8_t* cert_count) {
    struct { const tee_data_handle_t* h; const char* tag; uint8_t* buf; size_t len; size_t* out; uint8_t* cnt; } args = { handle, tag, buf, buf_len, out_len, cert_count };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_READ_CERT_CHAIN, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_write_cert(uint32_t partition_offset, const char* tag, tee_cert_position_t position, uint8_t flags, const uint8_t* cert_der, size_t cert_len) {
    struct { uint32_t off; const char* tag; tee_cert_position_t pos; uint8_t flags; const uint8_t* der; size_t len; } args = { partition_offset, tag, position, flags, cert_der, cert_len };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_WRITE_CERT, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_remove_cert(uint32_t partition_offset, const char* tag, tee_cert_position_t position) {
    struct { uint32_t off; const char* tag; tee_cert_position_t pos; } args = { partition_offset, tag, position };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_REMOVE_CERT, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_remove_cert_chain(uint32_t partition_offset, const char* tag) {
    struct { uint32_t off; const char* tag; } args = { partition_offset, tag };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_REMOVE_CERT_CHAIN, &args, sizeof(args), &result, sizeof(result));
    return result;
}

/* Private Key Operations */
TEE_WRAPPER
tee_data_err_t lib_tee_data_set_cert_ds(uint32_t partition_offset, const char* tag, tee_cert_position_t position, uint8_t ds_index) {
    struct { uint32_t off; const char* tag; tee_cert_position_t pos; uint8_t ds_idx; } args = { partition_offset, tag, position, ds_index };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_SET_CERT_DS, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_write_cert_key(uint32_t partition_offset, const char* tag, tee_cert_position_t position, tee_key_type_t key_type, const uint8_t* key_der, size_t key_len) {
    struct { uint32_t off; const char* tag; tee_cert_position_t pos; tee_key_type_t kt; const uint8_t* der; size_t len; } args = { partition_offset, tag, position, key_type, key_der, key_len };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_WRITE_CERT_KEY, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_read_cert_key(const tee_data_handle_t* handle, const char* tag, tee_cert_position_t position, tee_key_type_t* key_type, uint8_t* buf, size_t buf_len, size_t* out_len) {
    struct { const tee_data_handle_t* h; const char* tag; tee_cert_position_t pos; tee_key_type_t* kt; uint8_t* buf; size_t len; size_t* out; } args = { handle, tag, position, key_type, buf, buf_len, out_len };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_READ_CERT_KEY, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_get_cert_key_info(const tee_data_handle_t* handle, const char* tag, tee_cert_position_t position, tee_key_ref_t* key_ref) {
    struct { const tee_data_handle_t* h; const char* tag; tee_cert_position_t pos; tee_key_ref_t* ref; } args = { handle, tag, position, key_ref };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_GET_CERT_KEY_INFO, &args, sizeof(args), &result, sizeof(result));
    return result;
}

/* Slot Management */
TEE_WRAPPER
tee_data_err_t lib_tee_data_get_slot_info(const tee_data_handle_t* handle, uint8_t index, tee_slot_t* active_slot, tee_slot_info_t* active_info, tee_slot_info_t* inactive_info) {
    struct { const tee_data_handle_t* h; uint8_t idx; tee_slot_t* slot; tee_slot_info_t* act; tee_slot_info_t* inact; } args = { handle, index, active_slot, active_info, inactive_info };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_GET_SLOT_INFO, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_rollback_cert(uint32_t partition_offset, const char* tag, tee_cert_position_t position) {
    struct { uint32_t off; const char* tag; tee_cert_position_t pos; } args = { partition_offset, tag, position };
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_ROLLBACK_CERT, &args, sizeof(args), &result, sizeof(result));
    return result;
}

/* Provisioning State */
TEE_WRAPPER
bool lib_tee_data_is_provisioned(const tee_data_handle_t* handle) {
    bool result;
    tee_dispatcher(TEE_OP_DATA_IS_PROVISIONED, (void*)handle, sizeof(*handle), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_set_provisioned(uint32_t partition_offset) {
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_SET_PROVISIONED, &partition_offset, sizeof(partition_offset), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
bool lib_tee_data_is_locked(const tee_data_handle_t* handle) {
    bool result;
    tee_dispatcher(TEE_OP_DATA_IS_LOCKED, (void*)handle, sizeof(*handle), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_set_locked(uint32_t partition_offset) {
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_SET_LOCKED, &partition_offset, sizeof(partition_offset), &result, sizeof(result));
    return result;
}

/* Iteration */
TEE_WRAPPER
uint8_t lib_tee_data_iter_certs(const tee_data_handle_t* handle, tee_cert_iter_cb callback, void* user_data) {
    struct { const tee_data_handle_t* h; tee_cert_iter_cb cb; void* ud; } args = { handle, callback, user_data };
    uint8_t result;
    tee_dispatcher(TEE_OP_DATA_ITER_CERTS, &args, sizeof(args), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
uint8_t lib_tee_data_iter_certs_by_tag(const tee_data_handle_t* handle, const char* tag, tee_cert_iter_cb callback, void* user_data) {
    struct { const tee_data_handle_t* h; const char* tag; tee_cert_iter_cb cb; void* ud; } args = { handle, tag, callback, user_data };
    uint8_t result;
    tee_dispatcher(TEE_OP_DATA_ITER_CERTS_BY_TAG, &args, sizeof(args), &result, sizeof(result));
    return result;
}

/* Utilities */
TEE_WRAPPER
const char* lib_tee_data_err_to_str(tee_data_err_t err) {
    const char* result;
    tee_dispatcher(TEE_OP_DATA_ERR_TO_STR, &err, sizeof(err), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
const char* lib_tee_cert_position_to_str(tee_cert_position_t position) {
    const char* result;
    tee_dispatcher(TEE_OP_DATA_CERT_POSITION_TO_STR, &position, sizeof(position), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
const char* lib_tee_key_type_to_str(tee_key_type_t key_type) {
    const char* result;
    tee_dispatcher(TEE_OP_DATA_KEY_TYPE_TO_STR, &key_type, sizeof(key_type), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
size_t lib_tee_data_pool_a_available(const tee_data_handle_t* handle) {
    size_t result;
    tee_dispatcher(TEE_OP_DATA_POOL_A_AVAILABLE, (void*)handle, sizeof(*handle), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
size_t lib_tee_data_pool_b_available(const tee_data_handle_t* handle) {
    size_t result;
    tee_dispatcher(TEE_OP_DATA_POOL_B_AVAILABLE, (void*)handle, sizeof(*handle), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
size_t lib_tee_data_key_pool_available(const tee_data_handle_t* handle) {
    size_t result;
    tee_dispatcher(TEE_OP_DATA_KEY_POOL_AVAILABLE, (void*)handle, sizeof(*handle), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
uint8_t lib_tee_data_cert_slots_available(const tee_data_handle_t* handle) {
    uint8_t result;
    tee_dispatcher(TEE_OP_DATA_CERT_SLOTS_AVAILABLE, (void*)handle, sizeof(*handle), &result, sizeof(result));
    return result;
}

TEE_WRAPPER
tee_data_err_t lib_tee_data_compact(uint32_t partition_offset) {
    tee_data_err_t result;
    tee_dispatcher(TEE_OP_DATA_COMPACT, &partition_offset, sizeof(partition_offset), &result, sizeof(result));
    return result;
}

#endif  /* OLD_TEE_WRAPPERS */

/* Stub functions for jump table - return error to indicate syscall should be used */
#define TEE_STUB __attribute__((section(".lib_tee.text")))

TEE_STUB tee_data_err_t lib_tee_data_setup_stub(tee_flash_read_fn r, tee_flash_write_fn w, tee_flash_erase_fn e, uint8_t* buf, uint32_t sz) { (void)r; (void)w; (void)e; (void)buf; (void)sz; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_init_stub(uint32_t o) { (void)o; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_open_stub(uint32_t o, tee_data_handle_t* h) { (void)o; (void)h; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB bool lib_tee_data_has_ds_stub(const tee_data_handle_t* h, uint8_t i) { (void)h; (void)i; return false; }
TEE_STUB tee_data_err_t lib_tee_data_read_ds_stub(const tee_data_handle_t* h, uint8_t i, uint8_t* k, tee_ds_data_t* d) { (void)h; (void)i; (void)k; (void)d; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_write_ds_stub(uint32_t o, uint8_t i, uint8_t k, const tee_ds_data_t* d) { (void)o; (void)i; (void)k; (void)d; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_lock_ds_stub(uint32_t o, uint8_t i) { (void)o; (void)i; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_find_cert_stub(const tee_data_handle_t* h, const tee_cert_query_t* q, tee_cert_entry_t* e, uint8_t* i) { (void)h; (void)q; (void)e; (void)i; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_read_cert_stub(const tee_data_handle_t* h, uint8_t i, uint8_t* b, size_t l, size_t* o) { (void)h; (void)i; (void)b; (void)l; (void)o; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_read_cert_by_query_stub(const tee_data_handle_t* h, const tee_cert_query_t* q, uint8_t* b, size_t l, size_t* o) { (void)h; (void)q; (void)b; (void)l; (void)o; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_read_cert_chain_stub(const tee_data_handle_t* h, const char* t, uint8_t* b, size_t l, size_t* o, uint8_t* c) { (void)h; (void)t; (void)b; (void)l; (void)o; (void)c; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_write_cert_stub(uint32_t o, const char* t, tee_cert_position_t p, uint8_t f, const uint8_t* d, size_t l) { (void)o; (void)t; (void)p; (void)f; (void)d; (void)l; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_remove_cert_stub(uint32_t o, const char* t, tee_cert_position_t p) { (void)o; (void)t; (void)p; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_remove_cert_chain_stub(uint32_t o, const char* t) { (void)o; (void)t; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_set_cert_ds_stub(uint32_t o, const char* t, tee_cert_position_t p, uint8_t d) { (void)o; (void)t; (void)p; (void)d; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_write_cert_key_stub(uint32_t o, const char* t, tee_cert_position_t p, tee_key_type_t k, const uint8_t* d, size_t l) { (void)o; (void)t; (void)p; (void)k; (void)d; (void)l; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_read_cert_key_stub(const tee_data_handle_t* h, const char* t, tee_cert_position_t p, tee_key_type_t* k, uint8_t* b, size_t l, size_t* o) { (void)h; (void)t; (void)p; (void)k; (void)b; (void)l; (void)o; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_get_cert_key_info_stub(const tee_data_handle_t* h, const char* t, tee_cert_position_t p, tee_key_ref_t* r) { (void)h; (void)t; (void)p; (void)r; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_get_slot_info_stub(const tee_data_handle_t* h, uint8_t i, tee_slot_t* s, tee_slot_info_t* a, tee_slot_info_t* n) { (void)h; (void)i; (void)s; (void)a; (void)n; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB tee_data_err_t lib_tee_data_rollback_cert_stub(uint32_t o, const char* t, tee_cert_position_t p) { (void)o; (void)t; (void)p; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB bool lib_tee_data_is_provisioned_stub(const tee_data_handle_t* h) { (void)h; return false; }
TEE_STUB tee_data_err_t lib_tee_data_set_provisioned_stub(uint32_t o) { (void)o; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB bool lib_tee_data_is_locked_stub(const tee_data_handle_t* h) { (void)h; return false; }
TEE_STUB tee_data_err_t lib_tee_data_set_locked_stub(uint32_t o) { (void)o; return TEE_DATA_ERR_INVALID_ARG; }
TEE_STUB uint8_t lib_tee_data_iter_certs_stub(const tee_data_handle_t* h, tee_cert_iter_cb c, void* u) { (void)h; (void)c; (void)u; return 0; }
TEE_STUB uint8_t lib_tee_data_iter_certs_by_tag_stub(const tee_data_handle_t* h, const char* t, tee_cert_iter_cb c, void* u) { (void)h; (void)t; (void)c; (void)u; return 0; }
TEE_STUB const char* lib_tee_data_err_to_str_stub(tee_data_err_t e) { (void)e; return "STUB"; }
TEE_STUB const char* lib_tee_cert_position_to_str_stub(tee_cert_position_t p) { (void)p; return "STUB"; }
TEE_STUB const char* lib_tee_key_type_to_str_stub(tee_key_type_t k) { (void)k; return "STUB"; }
TEE_STUB size_t lib_tee_data_pool_a_available_stub(const tee_data_handle_t* h) { (void)h; return 0; }
TEE_STUB size_t lib_tee_data_pool_b_available_stub(const tee_data_handle_t* h) { (void)h; return 0; }
TEE_STUB size_t lib_tee_data_key_pool_available_stub(const tee_data_handle_t* h) { (void)h; return 0; }
TEE_STUB uint8_t lib_tee_data_cert_slots_available_stub(const tee_data_handle_t* h) { (void)h; return 0; }
TEE_STUB tee_data_err_t lib_tee_data_compact_stub(uint32_t o) { (void)o; return TEE_DATA_ERR_INVALID_ARG; }

// Jump table - MUST be first in section (at LIB_TEE_BASE)
__attribute__((section(".lib_tee.data.00_table")))
const lib_tee_table_t lib_tee_source = {
    .magic = LIB_TEE_MAGIC,
    .version = 3,  // Version 3: dispatcher-based architecture
    .set_attestation_level = lib_tee_set_attestation_level_impl,
    .test = lib_tee_test_impl,

    /* Jump table now uses stubs - apps should use tee_syscall() directly */
    .tee_data_manager = {

        /* TEE Data - Setup & Init */
        .tee_data_setup = lib_tee_data_setup_stub,
        .tee_data_init = lib_tee_data_init_stub,
        .tee_data_open = lib_tee_data_open_stub,

        /* DS Block Operations */
        .tee_data_has_ds = lib_tee_data_has_ds_stub,
        .tee_data_read_ds = lib_tee_data_read_ds_stub,
        .tee_data_write_ds = lib_tee_data_write_ds_stub,
        .tee_data_lock_ds = lib_tee_data_lock_ds_stub,

        /* Certificate Operations */
        .tee_data_find_cert = lib_tee_data_find_cert_stub,
        .tee_data_read_cert = lib_tee_data_read_cert_stub,
        .tee_data_read_cert_by_query = lib_tee_data_read_cert_by_query_stub,
        .tee_data_read_cert_chain = lib_tee_data_read_cert_chain_stub,
        .tee_data_write_cert = lib_tee_data_write_cert_stub,
        .tee_data_remove_cert = lib_tee_data_remove_cert_stub,
        .tee_data_remove_cert_chain = lib_tee_data_remove_cert_chain_stub,

        /* Private Key Operations */
        .tee_data_set_cert_ds = lib_tee_data_set_cert_ds_stub,
        .tee_data_write_cert_key = lib_tee_data_write_cert_key_stub,
        .tee_data_read_cert_key = lib_tee_data_read_cert_key_stub,
        .tee_data_get_cert_key_info = lib_tee_data_get_cert_key_info_stub,

        /* Slot Management */
        .tee_data_get_slot_info = lib_tee_data_get_slot_info_stub,
        .tee_data_rollback_cert = lib_tee_data_rollback_cert_stub,

        /* Provisioning State */
        .tee_data_is_provisioned = lib_tee_data_is_provisioned_stub,
        .tee_data_set_provisioned = lib_tee_data_set_provisioned_stub,
        .tee_data_is_locked = lib_tee_data_is_locked_stub,
        .tee_data_set_locked = lib_tee_data_set_locked_stub,

        /* Iteration */
        .tee_data_iter_certs = lib_tee_data_iter_certs_stub,
        .tee_data_iter_certs_by_tag = lib_tee_data_iter_certs_by_tag_stub,

        /* Utilities */
        .tee_data_err_to_str = lib_tee_data_err_to_str_stub,
        .tee_cert_position_to_str = lib_tee_cert_position_to_str_stub,
        .tee_key_type_to_str = lib_tee_key_type_to_str_stub,
        .tee_data_pool_a_available = lib_tee_data_pool_a_available_stub,
        .tee_data_pool_b_available = lib_tee_data_pool_b_available_stub,
        .tee_data_key_pool_available = lib_tee_data_key_pool_available_stub,
        .tee_data_cert_slots_available = lib_tee_data_cert_slots_available_stub,
        .tee_data_compact = lib_tee_data_compact_stub,
        }
};