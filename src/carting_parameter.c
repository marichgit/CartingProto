/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <carting/common/parameter.h>
#include "carting_wire.h"
#include <float.h>
#include <math.h>
#include <string.h>
typedef char cp_float_must_be_binary32[(sizeof(float) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24) ? 1 : -1];

static bool value_valid(uint8_t type, uint8_t n) {
    switch (type) {
        case CP_PARAMETER_UNDEFINED: return n == 0u;
        case CP_PARAMETER_BOOL: return n == 1u;
        case CP_PARAMETER_INT32: case CP_PARAMETER_UINT32: case CP_PARAMETER_FLOAT32: return n == 4u;
        case CP_PARAMETER_STRING: return n <= CP_PARAMETER_BYTES_MAX;
        default: return false;
    }
}
static void pack_value(uint8_t *out, uint8_t type, uint8_t n, const CpParameterValue *v) {
    if (type == CP_PARAMETER_INT32) cp_write32(out, (uint32_t)v->i32);
    else if (type == CP_PARAMETER_UINT32) cp_write32(out, v->u32);
    else if (type == CP_PARAMETER_FLOAT32) { uint32_t bits; memcpy(&bits, &v->f32, 4); cp_write32(out, bits); }
    else memcpy(out, v->bytes, n);
}
static void unpack_value(const uint8_t *in, uint8_t type, uint8_t n, CpParameterValue *v) {
    memset(v, 0, sizeof(*v));
    if (type == CP_PARAMETER_INT32) v->i32 = cp_signed32(cp_read32(in));
    else if (type == CP_PARAMETER_UINT32) v->u32 = cp_read32(in);
    else if (type == CP_PARAMETER_FLOAT32) { uint32_t bits = cp_read32(in); memcpy(&v->f32, &bits, 4); }
    else memcpy(v->bytes, in, n);
}
CpParameter cp_parameter_i32(uint16_t id, int32_t value) {
    CpParameter p = {0}; p.id = id; p.type = CP_PARAMETER_INT32; p.length = 4; p.value.i32 = value; return p;
}
bool cp_pack_parameter(CpFrame *f, uint8_t type, uint16_t seq, const CpParameter *v) {
    if (!f || !v) return false;
    *f = cp_request(type, seq);
    if (type == CP_GET_PARAMETER) { f->length = 2; cp_write16(f->payload, v->id); return true; }
    if ((type != CP_PARAMETER_RESPONSE && type != CP_SET_PARAMETER) || !value_valid(v->type, v->length) ||
        (type == CP_SET_PARAMETER && (!v->session_id || v->type == CP_PARAMETER_UNDEFINED)) ||
        (v->type == CP_PARAMETER_BOOL && v->value.bytes[0] > 1u)) return false;
    const size_t offset = type == CP_SET_PARAMETER ? 4u : 0u;
    if (offset) cp_write32(f->payload, v->session_id);
    cp_write16(f->payload + offset, v->id); f->payload[offset + 2] = v->type; f->payload[offset + 3] = v->length;
    pack_value(f->payload + offset + 4, v->type, v->length, &v->value); f->length = (uint8_t)(offset + 4u + v->length); return true;
}
bool cp_unpack_parameter(const CpFrame *f, CpParameter *v) {
    if (!f || !v) return false;
    memset(v, 0, sizeof(*v));
    if (f->type == CP_GET_PARAMETER && f->length == 2u) { v->id = cp_read16(f->payload); return true; }
    if (f->type != CP_PARAMETER_RESPONSE && f->type != CP_SET_PARAMETER) return false;
    const size_t offset = f->type == CP_SET_PARAMETER ? 4u : 0u;
    if (f->length < offset + 4u) return false;
    v->id = cp_read16(f->payload + offset); v->type = f->payload[offset + 2]; v->length = f->payload[offset + 3];
    if (!value_valid(v->type, v->length) || f->length != offset + 4u + v->length) return false;
    if (offset) { v->session_id = cp_read32(f->payload); if (!v->session_id || v->type == CP_PARAMETER_UNDEFINED) return false; }
    unpack_value(f->payload + offset + 4, v->type, v->length, &v->value);
    return v->type != CP_PARAMETER_BOOL || v->value.bytes[0] <= 1u;
}
void cp_pack_parameter_info_request(CpFrame *f, uint16_t seq, uint16_t id) {
    *f = cp_request(CP_GET_PARAMETER_INFO, seq); f->length = 2; cp_write16(f->payload, id);
}
bool cp_pack_parameter_info(CpFrame *f, uint16_t seq, const CpParameterInfo *v) {
    if (!f || !v || v->type > CP_PARAMETER_STRING || v->capacity > CP_PARAMETER_BYTES_MAX) return false;
    size_t name = 0, unit = 0;
    while (name < CP_PARAMETER_NAME_MAX && v->name[name]) ++name;
    while (unit < CP_PARAMETER_UNIT_MAX && v->unit[unit]) ++unit;
    *f = cp_request(CP_PARAMETER_INFO_RESPONSE, seq); cp_write16(f->payload, v->id);
    f->payload[2] = v->type; f->payload[3] = v->flags; f->payload[4] = v->capacity; f->payload[5] = (uint8_t)v->scale;
    if (v->type >= CP_PARAMETER_INT32 && v->type <= CP_PARAMETER_FLOAT32) {
        pack_value(f->payload + 6, v->type, 4, &v->min); pack_value(f->payload + 10, v->type, 4, &v->max);
        pack_value(f->payload + 14, v->type, 4, &v->default_value);
    } else if (v->type == CP_PARAMETER_BOOL) {
        f->payload[6] = v->min.bytes[0]; f->payload[10] = v->max.bytes[0]; f->payload[14] = v->default_value.bytes[0];
    }
    f->payload[18] = (uint8_t)name; f->payload[19] = (uint8_t)unit;
    memcpy(f->payload + 20, v->name, name); memcpy(f->payload + 20 + name, v->unit, unit);
    f->length = (uint8_t)(20u + name + unit); return true;
}
bool cp_unpack_parameter_info(const CpFrame *f, CpParameterInfo *v) {
    if (!f || !v || f->type != CP_PARAMETER_INFO_RESPONSE || f->length < 20u ||
        f->payload[2] > CP_PARAMETER_STRING || f->payload[4] > CP_PARAMETER_BYTES_MAX ||
        f->payload[18] > CP_PARAMETER_NAME_MAX || f->payload[19] > CP_PARAMETER_UNIT_MAX ||
        f->length != 20u + f->payload[18] + f->payload[19]) return false;
    memset(v, 0, sizeof(*v)); v->id = cp_read16(f->payload); v->type = f->payload[2]; v->flags = f->payload[3];
    v->capacity = f->payload[4]; v->scale = f->payload[5] <= 127u ? (int8_t)f->payload[5] : (int8_t)((int)f->payload[5] - 256);
    const uint8_t size = v->type == CP_PARAMETER_BOOL ? 1u : v->type >= CP_PARAMETER_INT32 && v->type <= CP_PARAMETER_FLOAT32 ? 4u : 0u;
    unpack_value(f->payload + 6, v->type, size, &v->min); unpack_value(f->payload + 10, v->type, size, &v->max);
    unpack_value(f->payload + 14, v->type, size, &v->default_value);
    memcpy(v->name, f->payload + 20, f->payload[18]); memcpy(v->unit, f->payload + 20 + f->payload[18], f->payload[19]); return true;
}
CpResult cp_parameter_validate(const CpParameterInfo *info, const CpParameter *p) {
    if (!info || !p || info->id != p->id || info->type == CP_PARAMETER_UNDEFINED) return CP_NOT_FOUND;
    if (!(info->flags & CP_PARAMETER_WRITABLE)) return CP_READ_ONLY;
    if (p->type != info->type) return CP_TYPE_ERROR;
    if (!value_valid(p->type, p->length) || p->length > info->capacity) return CP_BAD_LENGTH;
    switch (p->type) {
        case CP_PARAMETER_INT32: if (p->value.i32 < info->min.i32 || p->value.i32 > info->max.i32) return CP_BAD_VALUE; break;
        case CP_PARAMETER_UINT32: if (p->value.u32 < info->min.u32 || p->value.u32 > info->max.u32) return CP_BAD_VALUE; break;
        case CP_PARAMETER_FLOAT32: if (!isfinite(p->value.f32) || p->value.f32 < info->min.f32 || p->value.f32 > info->max.f32) return CP_BAD_VALUE; break;
        case CP_PARAMETER_BOOL: if (p->value.bytes[0] > 1u) return CP_BAD_VALUE; break;
        default: break;
    }
    return CP_OK;
}
