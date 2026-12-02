/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <carting/common/connection.h>
#include <carting/common/fault.h>
#include "carting_wire.h"
#include <string.h>

static size_t bounded_length(const char *s, size_t max) {
    size_t n = 0;
    while (n < max && s[n]) ++n;
    return n;
}
void cp_pack_ack(CpFrame *f, uint16_t seq, uint8_t type, CpResult result) {
    *f = cp_request(CP_ACK, seq); f->length = 2;
    f->payload[0] = type; f->payload[1] = (uint8_t)result;
}
bool cp_unpack_ack(const CpFrame *f, uint8_t *type, CpResult *result) {
    if (!f || !type || !result || f->type != CP_ACK || f->length != 2u || f->payload[1] > CP_READ_ONLY) return false;
    *type = f->payload[0]; *result = (CpResult)f->payload[1]; return true;
}
void cp_pack_info(CpFrame *f, uint16_t seq, const CpInfo *v) {
    *f = cp_request(CP_INFO_RESPONSE, seq);
    const size_t n = bounded_length(v->name, CP_DEVICE_NAME_MAX);
    memcpy(f->payload, v->uid, 12);
    cp_write16(f->payload + 12, v->device_class); cp_write16(f->payload + 14, v->model);
    cp_write16(f->payload + 16, v->hardware_revision);
    cp_write32(f->payload + 18, v->firmware_version); cp_write32(f->payload + 22, v->firmware_build);
    cp_write32(f->payload + 26, v->descriptor_hash); f->payload[30] = (uint8_t)n;
    memcpy(f->payload + 31, v->name, n); f->length = (uint8_t)(31u + n);
}
bool cp_unpack_info(const CpFrame *f, CpInfo *v) {
    if (!f || !v || f->type != CP_INFO_RESPONSE || f->length < 31u ||
        f->payload[30] > CP_DEVICE_NAME_MAX || (size_t)f->length != 31u + f->payload[30]) return false;
    memset(v, 0, sizeof(*v)); memcpy(v->uid, f->payload, 12);
    v->device_class = cp_read16(f->payload + 12); v->model = cp_read16(f->payload + 14);
    v->hardware_revision = cp_read16(f->payload + 16);
    v->firmware_version = cp_read32(f->payload + 18); v->firmware_build = cp_read32(f->payload + 22);
    v->descriptor_hash = cp_read32(f->payload + 26); memcpy(v->name, f->payload + 31, f->payload[30]); return true;
}
void cp_pack_descriptor(CpFrame *f, uint16_t seq, const CpDescriptor *v) {
    *f = cp_request(CP_DESCRIPTOR_RESPONSE, seq); f->length = 10;
    cp_write16(f->payload, v->schema_version); cp_write32(f->payload + 2, v->profiles); cp_write32(f->payload + 6, v->capabilities);
}
bool cp_unpack_descriptor(const CpFrame *f, CpDescriptor *v) {
    if (!f || !v || f->type != CP_DESCRIPTOR_RESPONSE || f->length != 10u) return false;
    v->schema_version = cp_read16(f->payload); v->profiles = cp_read32(f->payload + 2); v->capabilities = cp_read32(f->payload + 6); return true;
}
void cp_pack_clear_fault(CpFrame *f, uint16_t seq, uint32_t session, uint32_t mask) {
    *f = cp_request(CP_CLEAR_FAULT, seq); f->length = 8; cp_write32(f->payload, session); cp_write32(f->payload + 4, mask);
}
bool cp_pack_connect(CpFrame *f, uint16_t seq, const CpConnect *v) {
    if (!f || !v || !v->client_nonce) return false;
    *f = cp_request(CP_CONNECT, seq); f->length = 8; cp_write32(f->payload, v->client_nonce); cp_write32(f->payload + 4, v->challenge); return true;
}
bool cp_unpack_connect(const CpFrame *f, CpConnect *v) {
    if (!f || !v || f->type != CP_CONNECT || f->length != 8u) return false;
    v->client_nonce = cp_read32(f->payload); v->challenge = cp_read32(f->payload + 4); return v->client_nonce != 0u;
}
void cp_pack_connect_response(CpFrame *f, uint16_t seq, const CpConnectResponse *v) {
    *f = cp_request(CP_CONNECT_RESPONSE, seq); f->length = 14;
    cp_write32(f->payload, v->client_nonce); cp_write32(f->payload + 4, v->challenge);
    cp_write32(f->payload + 8, v->session_id); cp_write16(f->payload + 12, v->timeout_ms);
}
bool cp_unpack_connect_response(const CpFrame *f, CpConnectResponse *v) {
    if (!f || !v || f->type != CP_CONNECT_RESPONSE || f->length != 14u) return false;
    v->client_nonce = cp_read32(f->payload); v->challenge = cp_read32(f->payload + 4);
    v->session_id = cp_read32(f->payload + 8); v->timeout_ms = cp_read16(f->payload + 12);
    return v->client_nonce && v->challenge && v->timeout_ms == CP_CONNECTION_TIMEOUT_MS;
}
void cp_pack_session(CpFrame *f, uint8_t type, uint16_t seq, uint32_t session) {
    *f = cp_request(type, seq); f->length = 4; cp_write32(f->payload, session);
}
bool cp_unpack_session(const CpFrame *f, uint32_t *session) {
    if (!f || !session || f->length != 4u) return false;
    *session = cp_read32(f->payload); return *session != 0u;
}
