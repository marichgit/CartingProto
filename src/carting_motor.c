#include <carting/devices/motor/messages.h>
#include "carting_wire.h"
#include <string.h>
/* Status telemetry codec --------------------------------------------------- */

void cp_pack_status(CpFrame *f, uint16_t sequence, const CpMotorStatus *v) {
    *f = cp_request(CP_MOTOR_STATUS_RESPONSE, sequence);
    f->length = 54;
    cp_write32(f->payload + 0, (uint32_t)v->session_id);
    cp_write32(f->payload + 4, (uint32_t)v->uptime_ms);
    cp_write32(f->payload + 8, (uint32_t)v->flags);
    cp_write32(f->payload + 12, (uint32_t)v->battery_mv);
    cp_write32(f->payload + 16, (uint32_t)v->dc_left_ma);
    cp_write32(f->payload + 20, (uint32_t)v->dc_right_ma);
    cp_write16(f->payload + 24, (uint16_t)v->speed_left_rpm);
    cp_write16(f->payload + 26, (uint16_t)v->speed_right_rpm);
    cp_write32(f->payload + 28, (uint32_t)v->iq_left_ma);
    cp_write32(f->payload + 32, (uint32_t)v->iq_right_ma);
    cp_write16(f->payload + 36, (uint16_t)v->temperature_deci_c);
    cp_write16(f->payload + 38, (uint16_t)v->target_left);
    cp_write16(f->payload + 40, (uint16_t)v->target_right);
    cp_write16(f->payload + 42, (uint16_t)v->brake_requested);
    cp_write16(f->payload + 44, (uint16_t)v->brake_applied);
    cp_write16(f->payload + 46, (uint16_t)v->last_control_sequence);
    cp_write16(f->payload + 48, (uint16_t)v->command_age_ms);
    f->payload[50] = v->state;
    f->payload[51] = v->mode;
    f->payload[52] = v->motor_error_left;
    f->payload[53] = v->motor_error_right;
}

/* -------------------------------------------------------------------------- */

bool cp_unpack_status(const CpFrame *f, CpMotorStatus *v) {
    if (!f || !v || f->type != CP_MOTOR_STATUS_RESPONSE || f->length != 54u)
        return false;

    v->session_id = cp_read32(f->payload + 0);
    v->uptime_ms = cp_read32(f->payload + 4);
    v->flags = cp_read32(f->payload + 8);
    v->battery_mv = cp_read32(f->payload + 12);
    v->dc_left_ma = cp_signed32(cp_read32(f->payload + 16));
    v->dc_right_ma = cp_signed32(cp_read32(f->payload + 20));
    v->speed_left_rpm = cp_signed16(cp_read16(f->payload + 24));
    v->speed_right_rpm = cp_signed16(cp_read16(f->payload + 26));
    v->iq_left_ma = cp_signed32(cp_read32(f->payload + 28));
    v->iq_right_ma = cp_signed32(cp_read32(f->payload + 32));
    v->temperature_deci_c = cp_signed16(cp_read16(f->payload + 36));
    v->target_left = cp_signed16(cp_read16(f->payload + 38));
    v->target_right = cp_signed16(cp_read16(f->payload + 40));
    v->brake_requested = cp_read16(f->payload + 42);
    v->brake_applied = cp_read16(f->payload + 44);
    v->last_control_sequence = cp_read16(f->payload + 46);
    v->command_age_ms = cp_read16(f->payload + 48);
    v->state = f->payload[50];
    v->mode = f->payload[51];
    v->motor_error_left = f->payload[52];
    v->motor_error_right = f->payload[53];

    return true;
}

bool cp_pack_control(CpFrame *f, uint16_t seq, const CpMotorControl *v) {
    if (!f || !v || !v->session_id || v->left < -1000 || v->left > 1000 ||
        v->right < -1000 || v->right > 1000 || v->brake > 1000u ||
        v->mode < CP_VOLTAGE || v->mode > CP_TORQUE || (v->flags & ~(CP_MOTOR_ENABLE | CP_MOTOR_ACK_REQUESTED))) return false;
    *f = cp_request(CP_MOTOR_SET_CONTROL, seq); f->length = 12;
    cp_write32(f->payload, v->session_id); cp_write16(f->payload + 4, (uint16_t)v->left);
    cp_write16(f->payload + 6, (uint16_t)v->right); cp_write16(f->payload + 8, v->brake);
    f->payload[10] = v->mode; f->payload[11] = v->flags; return true;
}
bool cp_unpack_control(const CpFrame *f, CpMotorControl *v) {
    if (!f || !v || f->type != CP_MOTOR_SET_CONTROL || f->length != 12u) return false;
    CpMotorControl c = {cp_read32(f->payload), cp_signed16(cp_read16(f->payload + 4)),
        cp_signed16(cp_read16(f->payload + 6)), cp_read16(f->payload + 8), f->payload[10], f->payload[11]};
    CpFrame check;
    if (!cp_pack_control(&check, f->sequence, &c)) return false;
    if (c.brake) c.left = c.right = 0;
    *v = c; return true;
}
enum { MOTOR_CONFIG_LENGTH = 4 + 2 * CP_MOTOR_PARAMETER_COUNT };
_Static_assert(MOTOR_CONFIG_LENGTH <= CP_MAX_PAYLOAD, "Motor config exceeds frame size");

void cp_pack_motor_config(CpFrame *f, uint16_t seq, uint32_t session, const CpMotorConfig *config) {
    cp_pack_session(f, CP_MOTOR_SET_CONFIG, seq, session);
    f->length = MOTOR_CONFIG_LENGTH;
    uint8_t *out = f->payload + 4;
#define CP_WRITE_SETTING(name, field, id) cp_write16(out, config->field); out += 2;
    CP_MOTOR_PARAMETERS(CP_WRITE_SETTING)
#undef CP_WRITE_SETTING
}

void cp_pack_motor_buzzer(CpFrame *f, uint16_t seq, uint32_t session, bool enabled) {
    cp_pack_session(f, CP_MOTOR_SET_BUZZER, seq, session);
    f->length = 5;
    f->payload[4] = enabled;
}

void cp_motor_service_init(CpMotorService *s, CpEndpoint *e, const CpMotorHooks *h) {
    memset(s, 0, sizeof(*s)); s->endpoint = e; s->hooks = *h;
}
uint8_t cp_motor_service_flags(void *context, const CpFrame *f) {
    (void)context;
    if (f->type == CP_MOTOR_SET_BUZZER || f->type == CP_MOTOR_SET_CONFIG) return CP_SERVICE_SESSION;
    if (f->type != CP_MOTOR_SET_CONTROL) return 0;
    return (uint8_t)(CP_SERVICE_SESSION | ((f->length == 12u && (f->payload[11] & CP_MOTOR_ACK_REQUESTED)) ? 0u : CP_SERVICE_STREAM));
}
CpResult cp_motor_service_dispatch(void *context, const CpFrame *f, CpFrame *response) {
    CpMotorService *s = context; CpMotorHooks *h = &s->hooks;
    if (s->session != s->endpoint->session_id) {
        s->session = s->endpoint->session_id; s->neutral_seen = s->enabled = false;
    }
    if (f->type == CP_MOTOR_GET_STATUS) {
        if (f->length) return CP_BAD_LENGTH;
        if (!h->get_status) return CP_UNSUPPORTED;
        CpMotorStatus status = {0}; h->get_status(h->context, &status);
        status.session_id = s->endpoint->session_id;
        status.last_control_sequence = s->endpoint->last_control_sequence;
        cp_pack_status(response, f->sequence, &status); return CP_OK;
    }
    if (f->type == CP_MOTOR_SET_BUZZER) {
        if (f->length != 5u) return CP_BAD_LENGTH;
        if (f->payload[4] > 1u) return CP_BAD_VALUE;
        return h->set_buzzer ? h->set_buzzer(h->context, f->payload[4] != 0u) : CP_UNSUPPORTED;
    }
    if (f->type == CP_MOTOR_SET_CONFIG) {
        if (f->length != MOTOR_CONFIG_LENGTH) return CP_BAD_LENGTH;
        if (!h->set_config) return CP_UNSUPPORTED;
        CpMotorConfig config;
        const uint8_t *in = f->payload + 4;
#define CP_READ_SETTING(name, field, id) config.field = cp_read16(in); in += 2;
        CP_MOTOR_PARAMETERS(CP_READ_SETTING)
#undef CP_READ_SETTING
        return h->set_config(h->context, &config);
    }
    if (f->type != CP_MOTOR_SET_CONTROL) return CP_UNSUPPORTED;
    CpMotorControl c;
    if (!cp_unpack_control(f, &c)) return CP_BAD_VALUE;
    if (!(c.flags & CP_MOTOR_ENABLE)) {
        if (c.left || c.right || c.brake) return CP_BAD_VALUE;
        /* Repeated stop commands must not restart the application's braking ramp. */
        if (!s->enabled && s->neutral_seen) return CP_OK;
        const CpResult result = h->stop ? h->stop(h->context) : CP_UNSUPPORTED;
        if (result == CP_OK) { s->enabled = false; s->neutral_seen = true; }
        return result;
    }
    if (!s->enabled) {
        if (!s->neutral_seen || c.left || c.right || c.brake) return CP_BAD_STATE;
        const CpResult result = h->enable ? h->enable(h->context, c.mode) : CP_UNSUPPORTED;
        if (result != CP_OK) return result;
        s->enabled = true; s->neutral_seen = false; s->mode = c.mode;
    }
    if (c.mode != s->mode) return CP_BAD_STATE;
    const CpResult result = h->control ? h->control(h->context, &c) : CP_UNSUPPORTED;
    if (result == CP_OK) s->endpoint->last_control_sequence = f->sequence;
    return result;
}
