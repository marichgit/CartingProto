/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <carting_proto.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    CpEndpoint endpoint; CpMotorService motor; CpParser parser; CpFrame response;
    unsigned replies, enabled, stops, controls, writes;
    int32_t parameter; bool fail_write;
} Fixture;
static void capture(void *p, const CpFrame *f) { Fixture *m = p; m->response = *f; ++m->replies; }
static bool send(void *p, const uint8_t *b, size_t n) { Fixture *m = p; cp_parser_feed(&m->parser, b, n, capture, p); return true; }
static void info(void *p, CpInfo *v) { (void)p; v->device_class = CP_DEVICE_MOTOR; v->firmware_version = 2; strcpy(v->name, "test motor"); }
static void descriptor(void *p, CpDescriptor *d) { (void)p; *d = (CpDescriptor){1, CP_PROFILE_MOTOR, 0x2020e}; }
static CpResult get(void *p, CpParameter *v) {
    Fixture *m = p; if (v->id != 1u) return CP_NOT_FOUND;
    *v = cp_parameter_i32(1, m->parameter); return CP_OK;
}
static CpResult parameter_info(void *p, CpParameterInfo *v) {
    (void)p; if (v->id != 1u) return CP_NOT_FOUND;
    v->type = CP_PARAMETER_INT32; v->flags = CP_PARAMETER_READABLE | CP_PARAMETER_WRITABLE | CP_PARAMETER_PERSISTENT;
    v->capacity = 4; v->min.i32 = -10; v->max.i32 = 10; strcpy(v->name, "test"); return CP_OK;
}
static CpResult set(void *p, const CpParameter *v) {
    Fixture *m = p; ++m->writes; if (m->fail_write) return CP_IO_ERROR; m->parameter = v->value.i32; return CP_OK;
}
static CpResult clear(void *p, uint32_t mask) { (void)p; return mask ? CP_OK : CP_BAD_VALUE; }
static void disconnected(void *p) { Fixture *m = p; m->enabled = 0; ++m->stops; }
static CpResult enable(void *p, uint8_t mode) { Fixture *m = p; assert(mode >= CP_VOLTAGE && mode <= CP_TORQUE); ++m->enabled; return CP_OK; }
static CpResult stop(void *p) { Fixture *m = p; m->enabled = 0; ++m->stops; return CP_OK; }
static CpResult control(void *p, const CpMotorControl *v) { Fixture *m = p; assert(v->brake == 0 || (!v->left && !v->right)); ++m->controls; return CP_OK; }
static void status(void *p, CpMotorStatus *s) { Fixture *m = p; s->state = m->enabled ? CP_ARMED : CP_DISARMED; }
static void init(Fixture *m) {
    memset(m, 0, sizeof(*m));
    CpHooks h = {0}; h.context = m; h.send = send; h.get_info = info; h.get_descriptor = descriptor;
    h.get_parameter = get; h.get_parameter_info = parameter_info; h.set_parameter = set; h.clear_fault = clear; h.disconnected = disconnected;
    h.service_context = &m->motor; h.service_flags = cp_motor_service_flags; h.service = cp_motor_service_dispatch;
    cp_endpoint_init(&m->endpoint, &h, 123);
    CpMotorHooks motor = {m, status, enable, stop, control, NULL, NULL}; cp_motor_service_init(&m->motor, &m->endpoint, &motor);
}
static void deliver(Fixture *m, const CpFrame *f) {
    uint8_t bytes[CP_MAX_FRAME]; const size_t n = cp_encode(f, bytes, sizeof(bytes)); assert(n);
    for (size_t j = 0; j < n; ++j) cp_endpoint_feed(&m->endpoint, bytes + j, 1);
}
static CpResult ack(Fixture *m, uint8_t request) {
    uint8_t type; CpResult result; assert(cp_unpack_ack(&m->response, &type, &result)); assert(type == request); return result;
}
static uint32_t connect(Fixture *m, uint16_t *seq) {
    CpConnect v = {456, 0}; CpFrame f; assert(cp_pack_connect(&f, (*seq)++, &v)); deliver(m, &f);
    CpConnectResponse response; assert(cp_unpack_connect_response(&m->response, &response)); assert(!response.session_id);
    v.challenge = response.challenge; assert(cp_pack_connect(&f, (*seq)++, &v)); deliver(m, &f);
    assert(cp_unpack_connect_response(&m->response, &response)); assert(response.session_id && !m->enabled);
    return response.session_id;
}
static void framing(void) {
    Fixture m; init(&m); CpFrame f = cp_request(CP_GET_INFO, 0x1234), decoded;
    uint8_t bytes[CP_MAX_FRAME]; size_t n = cp_encode(&f, bytes, sizeof(bytes));
    assert(n == 9 && bytes[0] == 0x72 && bytes[1] == 0xca && bytes[2] == 2 && bytes[3] == 1 && bytes[5] == 0x34 && bytes[6] == 0x12);
    const uint8_t golden[] = {0x72, 0xca, 2, 1, 0, 0x34, 0x12, 0x19, 0xd8};
    assert(!memcmp(bytes, golden, sizeof(golden)));
    assert(cp_crc16((const uint8_t *)"123456789", 9) == 0x29b1);
    for (size_t split = 0; split <= n; ++split) {
        CpParser p; cp_parser_init(&p); const unsigned before = m.replies;
        cp_parser_feed(&p, bytes, split, capture, &m); cp_parser_feed(&p, bytes + split, n - split, capture, &m);
        assert(m.replies == before + 1u && m.response.sequence == f.sequence);
    }
    CpParser p; cp_parser_init(&p); uint8_t damaged[CP_MAX_FRAME]; memcpy(damaged, bytes, n); damaged[n - 1] ^= 1;
    cp_parser_feed(&p, damaged, n, capture, &m); cp_parser_feed(&p, bytes, n, capture, &m); assert(p.crc_errors == 1 && !p.used);
    bytes[2] = 1; cp_parser_feed(&p, bytes, n, capture, &m); assert(p.format_errors);
    f.length = CP_MAX_PAYLOAD; memset(f.payload, 0xab, sizeof(f.payload)); assert(cp_encode(&f, bytes, sizeof(bytes)) == CP_MAX_FRAME);
    cp_parser_init(&p); cp_parser_feed(&p, bytes, sizeof(bytes), capture, &m); decoded = m.response; assert(decoded.length == CP_MAX_PAYLOAD);
    assert(cp_sequence_newer(1, 65535) && !cp_sequence_newer(65535, 1) && !cp_sequence_newer(1, 1));
    uint32_t random = 17;
    for (unsigned j = 0; j < 10000; ++j) { random = random * 1664525u + 1013904223u; uint8_t b = (uint8_t)(random >> 24); cp_parser_feed(&p, &b, 1, capture, &m); assert(p.used < CP_MAX_FRAME); }
    cp_parser_feed(&p, bytes, sizeof(bytes), capture, &m); assert(m.response.length == CP_MAX_PAYLOAD);
}
static void codecs(void) {
    CpInfo i = {0}, out; i.device_class = CP_DEVICE_DASHBOARD; memset(i.uid, 0xab, 12); strcpy(i.name, "dashboard"); i.descriptor_hash = 0xdeadbeef;
    CpFrame f; cp_pack_info(&f, 4, &i); assert(cp_unpack_info(&f, &out)); assert(!strcmp(i.name, out.name) && out.descriptor_hash == i.descriptor_hash);
    f.payload[30] = 255; assert(!cp_unpack_info(&f, &out));
    CpParameter p = cp_parameter_i32(1, INT32_MIN), q; p.session_id = 42;
    assert(cp_pack_parameter(&f, CP_SET_PARAMETER, 1, &p)); assert(cp_unpack_parameter(&f, &q) && q.value.i32 == INT32_MIN && q.session_id == 42);
    f.length--; assert(!cp_unpack_parameter(&f, &q));
    p.type = CP_PARAMETER_STRING; p.length = CP_PARAMETER_BYTES_MAX; memset(p.value.bytes, 'x', p.length);
    assert(cp_pack_parameter(&f, CP_SET_PARAMETER, 2, &p)); assert(cp_unpack_parameter(&f, &q) && !memcmp(q.value.bytes, p.value.bytes, p.length));
    p.type = CP_PARAMETER_BOOL; p.length = 1; p.value.bytes[0] = 2; assert(!cp_pack_parameter(&f, CP_PARAMETER_RESPONSE, 1, &p));
    p.type = CP_PARAMETER_FLOAT32; p.length = 4; p.value.f32 = 1.25f;
    assert(cp_pack_parameter(&f, CP_PARAMETER_RESPONSE, 1, &p)); assert(cp_unpack_parameter(&f, &q) && q.value.f32 == 1.25f);
    CpParameterInfo pi = {0}, qi; pi.id = 1; pi.type = CP_PARAMETER_FLOAT32; pi.flags = CP_PARAMETER_WRITABLE; pi.capacity = 4; pi.min.f32 = -1; pi.max.f32 = 2;
    strcpy(pi.name, "float"); strcpy(pi.unit, "V"); assert(cp_pack_parameter_info(&f, 2, &pi)); assert(cp_unpack_parameter_info(&f, &qi)); assert(qi.max.f32 == 2 && !strcmp(qi.unit, "V"));
    assert(cp_parameter_validate(&pi, &p) == CP_OK); p.value.f32 = NAN; assert(cp_parameter_validate(&pi, &p) == CP_BAD_VALUE);
    CpMotorStatus s = {0}, t; s.dc_left_ma = INT32_MIN; s.speed_left_rpm = INT16_MIN; s.temperature_deci_c = -123; s.flags = UINT32_MAX;
    cp_pack_status(&f, 3, &s); assert(cp_unpack_status(&f, &t) && t.dc_left_ma == s.dc_left_ma && t.temperature_deci_c == -123);
}
static void parameters(void) {
    Fixture m; init(&m); uint16_t seq = 1; const uint32_t session = connect(&m, &seq); CpFrame f;
    for (uint16_t id = 1; id <= 2; ++id) {
        CpParameter p = {0}, out; p.id = id; assert(cp_pack_parameter(&f, CP_GET_PARAMETER, seq++, &p)); deliver(&m, &f);
        assert(cp_unpack_parameter(&m.response, &out) && out.id == id); assert(out.type == (id == 1 ? CP_PARAMETER_INT32 : CP_PARAMETER_UNDEFINED));
    }
    CpParameter p = cp_parameter_i32(1, 5); p.session_id = session;
    assert(cp_pack_parameter(&f, CP_SET_PARAMETER, seq++, &p)); deliver(&m, &f); assert(ack(&m, CP_SET_PARAMETER) == CP_OK && m.writes == 1 && m.parameter == 5);
    deliver(&m, &f); assert(ack(&m, CP_SET_PARAMETER) == CP_OK && m.writes == 1);
    p.value.i32 = 6; assert(cp_pack_parameter(&f, CP_SET_PARAMETER, (uint16_t)(seq - 1u), &p)); deliver(&m, &f); assert(ack(&m, CP_SET_PARAMETER) == CP_OLD_SEQUENCE && m.writes == 1);
    p.type = CP_PARAMETER_UINT32; assert(cp_pack_parameter(&f, CP_SET_PARAMETER, seq++, &p)); deliver(&m, &f); assert(ack(&m, CP_SET_PARAMETER) == CP_TYPE_ERROR);
    p.type = CP_PARAMETER_INT32; p.value.i32 = 11; assert(cp_pack_parameter(&f, CP_SET_PARAMETER, seq++, &p)); deliver(&m, &f); assert(ack(&m, CP_SET_PARAMETER) == CP_BAD_VALUE);
    p.value.i32 = 7; m.fail_write = true; assert(cp_pack_parameter(&f, CP_SET_PARAMETER, seq++, &p)); deliver(&m, &f); assert(ack(&m, CP_SET_PARAMETER) == CP_IO_ERROR && m.parameter == 5);
    cp_pack_parameter_info_request(&f, seq++, 1); deliver(&m, &f); CpParameterInfo pi; assert(cp_unpack_parameter_info(&m.response, &pi) && !strcmp(pi.name, "test"));
    p.session_id = session + 1; assert(cp_pack_parameter(&f, CP_SET_PARAMETER, seq++, &p)); deliver(&m, &f); assert(ack(&m, CP_SET_PARAMETER) == CP_BAD_SESSION);
}
static void sessions_and_drive(void) {
    Fixture m; init(&m); uint16_t seq = 1; uint32_t session = connect(&m, &seq); CpFrame f;
    /* A lost confirmation response is replayable without creating/replacing the session. */
    deliver(&m, &m.endpoint.cached_request); assert(m.endpoint.session_id == session);
    CpConnect other = {999, 0}; assert(cp_pack_connect(&f, seq++, &other)); deliver(&m, &f); assert(ack(&m, CP_CONNECT) == CP_BAD_SESSION && m.endpoint.session_id == session);
    CpMotorControl c = {session, 500, 500, 0, CP_TORQUE, CP_MOTOR_ENABLE | CP_MOTOR_ACK_REQUESTED};
    assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(ack(&m, CP_MOTOR_SET_CONTROL) == CP_BAD_STATE && !m.enabled);
    c.left = c.right = 0; c.flags = CP_MOTOR_ACK_REQUESTED;
    assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(ack(&m, CP_MOTOR_SET_CONTROL) == CP_OK && !m.enabled);
    c.flags |= CP_MOTOR_ENABLE; assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(ack(&m, CP_MOTOR_SET_CONTROL) == CP_OK && m.enabled == 1);
    deliver(&m, &f); assert(m.enabled == 1 && m.controls == 1);
    c.left = c.right = 500; c.brake = 700; c.flags = CP_MOTOR_ENABLE;
    assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(m.controls == 2); deliver(&m, &f); assert(m.controls == 2 && m.endpoint.rejected_controls == 1);
    /* Read requests and duplicate heartbeats cannot extend the connection lease. */
    cp_endpoint_tick(&m.endpoint, 50); cp_pack_session(&f, CP_KEEPALIVE, seq++, session); deliver(&m, &f);
    assert(m.response.type == CP_KEEPALIVE_RESPONSE); CpFrame heartbeat = f;
    cp_endpoint_tick(&m.endpoint, 200); deliver(&m, &heartbeat); assert(ack(&m, CP_KEEPALIVE) == CP_OLD_SEQUENCE);
    f = cp_request(CP_GET_INFO, seq++); deliver(&m, &f);
    cp_endpoint_tick(&m.endpoint, 350); assert(!m.endpoint.session_id && !m.enabled);
    assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(m.controls == 2);
    session = connect(&m, &seq); assert(session && !m.enabled);
    cp_pack_session(&f, CP_DISCONNECT, seq++, session); deliver(&m, &f); assert(ack(&m, CP_DISCONNECT) == CP_OK && !m.endpoint.session_id);
    const unsigned stops = m.stops; deliver(&m, &f); assert(ack(&m, CP_DISCONNECT) == CP_OK && m.stops == stops);
    /* Expired challenge confirmations and stale confirmations from old sessions fail. */
    CpConnect v = {123, 0}; assert(cp_pack_connect(&f, seq++, &v)); deliver(&m, &f); CpConnectResponse r; assert(cp_unpack_connect_response(&m.response, &r));
    v.challenge = r.challenge; cp_endpoint_tick(&m.endpoint, 650); assert(cp_pack_connect(&f, seq++, &v)); deliver(&m, &f); assert(ack(&m, CP_CONNECT) == CP_BAD_SESSION);
    cp_endpoint_tick(&m.endpoint, UINT32_MAX - 100u); session = connect(&m, &seq); cp_endpoint_tick(&m.endpoint, 198); assert(m.endpoint.session_id == session); cp_endpoint_tick(&m.endpoint, 199); assert(!m.endpoint.session_id);
}
static void repeated_stops(void) {
    Fixture m; init(&m); uint16_t seq = 1; uint32_t session = connect(&m, &seq); CpFrame f;
    CpMotorControl c = {session, 0, 0, 0, CP_TORQUE, CP_MOTOR_ACK_REQUESTED};
    assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(m.stops == 1);
    for (unsigned i = 0; i < 10; ++i) { assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); }
    assert(m.stops == 1);
    c.flags |= CP_MOTOR_ENABLE; assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(m.enabled == 1);
    c.flags = CP_MOTOR_ACK_REQUESTED; assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(!m.enabled && m.stops == 2);
    assert(cp_pack_control(&f, seq++, &c)); deliver(&m, &f); assert(m.stops == 2);
}
static void session_identity(void) {
    Fixture m; init(&m); uint16_t seq = 1;
    const uint32_t previous = connect(&m, &seq);
    cp_endpoint_invalidate(&m.endpoint);
    /* A different caller nonce must never cancel out the changed server token. */
    const uint32_t next_challenge = m.endpoint.challenge + 1u;
    CpConnect v = {previous ^ next_challenge, 0}; CpFrame f; CpConnectResponse response;
    assert(v.client_nonce && cp_pack_connect(&f, seq++, &v)); deliver(&m, &f);
    assert(cp_unpack_connect_response(&m.response, &response));
    v.challenge = response.challenge;
    assert(cp_pack_connect(&f, seq++, &v)); deliver(&m, &f);
    assert(cp_unpack_connect_response(&m.response, &response) && response.session_id != previous);
    CpMotorControl old = {previous, 0, 0, 0, CP_TORQUE, CP_MOTOR_ACK_REQUESTED};
    assert(cp_pack_control(&f, seq++, &old)); deliver(&m, &f);
    assert(ack(&m, CP_MOTOR_SET_CONTROL) == CP_BAD_SESSION);
}
int main(void) { framing(); codecs(); parameters(); sessions_and_drive(); repeated_stops(); session_identity(); puts("CartingProto v2: framing, typed parameters, retries, connection lease and motor gating passed"); return 0; }
