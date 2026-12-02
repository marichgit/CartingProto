/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <carting/common/endpoint.h>
#include "carting_wire.h"
#include <string.h>

static void send_frame(CpEndpoint *e, const CpFrame *f) {
    uint8_t bytes[CP_MAX_FRAME];
    const size_t n = cp_encode(f, bytes, sizeof(bytes));
    if (!n || !e->hooks.send || !e->hooks.send(e->hooks.context, bytes, n)) ++e->tx_dropped;
}
void cp_endpoint_init(CpEndpoint *e, const CpHooks *h, uint32_t challenge) {
    memset(e, 0, sizeof(*e)); e->hooks = *h; e->challenge = challenge ? challenge : 1u;
}
void cp_endpoint_invalidate(CpEndpoint *e) {
    const bool active = e->session_id != 0u;
    e->session_id = e->client_nonce = e->pending_nonce = 0;
    e->have_sequence = e->have_keepalive = e->pending_connect = e->have_cache = false;
    if (++e->challenge == 0u) ++e->challenge;
    if (active && e->hooks.disconnected) e->hooks.disconnected(e->hooks.context);
}
void cp_endpoint_tick(CpEndpoint *e, uint32_t now) {
    e->now_ms = now;
    if (e->session_id && now - e->heartbeat_ms >= CP_CONNECTION_TIMEOUT_MS) cp_endpoint_invalidate(e);
    if (e->pending_connect && now - e->pending_ms >= CP_CONNECTION_TIMEOUT_MS) {
        e->pending_connect = e->have_cache = false;
        if (++e->challenge == 0u) ++e->challenge;
    }
}
static bool identical(const CpFrame *a, const CpFrame *b) {
    return a->type == b->type && a->sequence == b->sequence && a->length == b->length && !memcmp(a->payload, b->payload, a->length);
}
static CpResult connect_request(CpEndpoint *e, const CpFrame *f, CpFrame *response) {
    CpConnect v;
    if (!cp_unpack_connect(f, &v)) return CP_BAD_LENGTH;
    if (e->session_id) return CP_BAD_SESSION;
    if (!v.challenge) {
        if (!e->pending_connect || e->pending_nonce != v.client_nonce) {
            if (++e->challenge == 0u) ++e->challenge;
            e->pending_nonce = v.client_nonce; e->pending_ms = e->now_ms; e->pending_connect = true;
        }
    } else {
        if (!e->pending_connect || v.client_nonce != e->pending_nonce || v.challenge != e->challenge) return CP_BAD_SESSION;
        e->client_nonce = v.client_nonce;
        /* The server owns session identity. Combining it with a caller nonce can
         * recreate an old token even when both handshake inputs have changed. */
        e->session_id = e->challenge;
        e->pending_connect = false; e->heartbeat_ms = e->now_ms;
        e->last_sequence = f->sequence; e->have_sequence = true;
        e->have_keepalive = false; e->last_control_sequence = 0;
    }
    const CpConnectResponse vresponse = {v.client_nonce, e->challenge, e->session_id, CP_CONNECTION_TIMEOUT_MS};
    cp_pack_connect_response(response, f->sequence, &vresponse); return CP_OK;
}
static void dispatch(void *context, const CpFrame *f) {
    CpEndpoint *e = context; CpHooks *h = &e->hooks; void *u = h->context;
    if (f->type & CP_RESPONSE_BIT) return;
    CpFrame response = cp_request(0, f->sequence);
    CpResult result = CP_UNSUPPORTED;
    bool mutation = false, stream = false, cache = false;
    /* Cached retries never execute callbacks or refresh liveness. */
    if (e->have_cache && identical(f, &e->cached_request)) { send_frame(e, &e->cached_response); return; }
    switch (f->type) {
        case CP_GET_INFO:
            if (f->length) result = CP_BAD_LENGTH;
            else if (h->get_info) { CpInfo v = {0}; h->get_info(u, &v); cp_pack_info(&response, f->sequence, &v); result = CP_OK; }
            break;
        case CP_GET_DESCRIPTOR:
            if (f->length) result = CP_BAD_LENGTH;
            else if (h->get_descriptor) { CpDescriptor v = {0}; h->get_descriptor(u, &v); cp_pack_descriptor(&response, f->sequence, &v); result = CP_OK; }
            break;
        case CP_GET_PARAMETER: {
            CpParameter p;
            if (!cp_unpack_parameter(f, &p)) { result = CP_BAD_LENGTH; break; }
            result = h->get_parameter ? h->get_parameter(u, &p) : CP_NOT_FOUND;
            if (result == CP_NOT_FOUND) { memset(&p, 0, sizeof(p)); p.id = cp_read16(f->payload); result = CP_OK; }
            if (result == CP_OK && !cp_pack_parameter(&response, CP_PARAMETER_RESPONSE, f->sequence, &p)) result = CP_BAD_VALUE;
            break;
        }
        case CP_GET_PARAMETER_INFO: {
            if (f->length != 2u) { result = CP_BAD_LENGTH; break; }
            CpParameterInfo p = {0}; p.id = cp_read16(f->payload);
            result = h->get_parameter_info ? h->get_parameter_info(u, &p) : CP_NOT_FOUND;
            if (result == CP_NOT_FOUND) { memset(&p, 0, sizeof(p)); p.id = cp_read16(f->payload); result = CP_OK; }
            if (result == CP_OK && !cp_pack_parameter_info(&response, f->sequence, &p)) result = CP_BAD_VALUE;
            break;
        }
        case CP_CONNECT: result = connect_request(e, f, &response); cache = result == CP_OK; break;
        case CP_KEEPALIVE: {
            uint32_t session;
            if (!cp_unpack_session(f, &session)) result = CP_BAD_LENGTH;
            else if (!e->session_id || session != e->session_id) result = CP_BAD_SESSION;
            else if (e->have_keepalive && !cp_sequence_newer(f->sequence, e->last_keepalive_sequence)) result = CP_OLD_SEQUENCE;
            else {
                e->have_keepalive = true; e->last_keepalive_sequence = f->sequence; e->heartbeat_ms = e->now_ms;
                cp_pack_session(&response, CP_KEEPALIVE_RESPONSE, f->sequence, session); result = CP_OK;
            }
            break;
        }
        default: {
            const uint8_t flags = h->service_flags ? h->service_flags(h->service_context, f) : 0u;
            mutation = f->type == CP_DISCONNECT || f->type == CP_CLEAR_FAULT || f->type == CP_SET_PARAMETER || (flags & CP_SERVICE_SESSION);
            stream = (flags & CP_SERVICE_STREAM) != 0u;
            if (mutation) {
                if (f->length < 4u) result = CP_BAD_LENGTH;
                else if (!e->session_id || cp_read32(f->payload) != e->session_id) result = CP_BAD_SESSION;
                else if (e->have_sequence && !cp_sequence_newer(f->sequence, e->last_sequence)) result = CP_OLD_SEQUENCE;
                else result = CP_OK;
                if (result != CP_OK) break;
            }
            switch (f->type) {
                case CP_DISCONNECT:
                    if (f->length != 4u) result = CP_BAD_LENGTH;
                    else { cp_endpoint_invalidate(e); result = CP_OK; }
                    break;
                case CP_CLEAR_FAULT:
                    result = f->length != 8u ? CP_BAD_LENGTH : h->clear_fault ? h->clear_fault(u, cp_read32(f->payload + 4)) : CP_UNSUPPORTED;
                    break;
                case CP_SET_PARAMETER: {
                    CpParameter p; CpParameterInfo info = {0};
                    if (!cp_unpack_parameter(f, &p)) { result = CP_BAD_LENGTH; break; }
                    info.id = p.id;
                    result = h->get_parameter_info ? h->get_parameter_info(u, &info) : CP_UNSUPPORTED;
                    if (result == CP_OK) result = cp_parameter_validate(&info, &p);
                    if (result == CP_OK) result = h->set_parameter ? h->set_parameter(u, &p) : CP_UNSUPPORTED;
                    break;
                }
                default: result = h->service ? h->service(h->service_context, f, &response) : CP_UNSUPPORTED; break;
            }
            if (mutation && result == CP_OK) {
                /* DISCONNECT must leave a revoked endpoint with no sequence state. */
                if (e->session_id) { e->last_sequence = f->sequence; e->have_sequence = true; }
                cache = !stream;
            }
            break;
        }
    }
    if (stream) { if (result != CP_OK) ++e->rejected_controls; return; }
    if (result != CP_OK || !response.type) cp_pack_ack(&response, f->sequence, f->type, result);
    if (cache) { e->cached_request = *f; e->cached_response = response; e->have_cache = true; }
    send_frame(e, &response);
}
void cp_endpoint_feed(CpEndpoint *e, const uint8_t *bytes, size_t length) {
    cp_parser_feed(&e->parser, bytes, length, dispatch, e);
}
