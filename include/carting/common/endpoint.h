/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_COMMON_ENDPOINT_H
#define CARTING_COMMON_ENDPOINT_H
#include <carting/common/connection.h>
#include <carting/common/fault.h>
#include <carting/common/parameter.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { CP_SERVICE_SESSION = 1u, CP_SERVICE_STREAM = 2u };
typedef struct {
    void *context;
    bool (*send)(void *, const uint8_t *, size_t);
    void (*get_info)(void *, CpInfo *);
    void (*get_descriptor)(void *, CpDescriptor *);
    CpResult (*clear_fault)(void *, uint32_t);
    CpResult (*get_parameter)(void *, CpParameter *);
    CpResult (*get_parameter_info)(void *, CpParameterInfo *);
    /* Successful persistent SET must have committed and verified storage. */
    CpResult (*set_parameter)(void *, const CpParameter *);
    void (*disconnected)(void *);
    void *service_context;
    uint8_t (*service_flags)(void *, const CpFrame *);
    CpResult (*service)(void *, const CpFrame *, CpFrame *);
} CpHooks;
typedef struct {
    CpParser parser;
    CpHooks hooks;
    uint32_t challenge, client_nonce, pending_nonce, session_id, now_ms, heartbeat_ms, pending_ms;
    uint16_t last_sequence, last_keepalive_sequence, last_control_sequence;
    bool have_sequence, have_keepalive, pending_connect, have_cache;
    CpFrame cached_request, cached_response;
    uint32_t rejected_controls, tx_dropped;
} CpEndpoint;
void cp_endpoint_init(CpEndpoint *, const CpHooks *, uint32_t boot_challenge);
/* Call tick before feeding bytes, even while the transport is silent. Wrap-safe. */
void cp_endpoint_tick(CpEndpoint *, uint32_t now_ms);
void cp_endpoint_invalidate(CpEndpoint *);
void cp_endpoint_feed(CpEndpoint *, const uint8_t *, size_t);
#ifdef __cplusplus
}
#endif
#endif
