/* SPDX-License-Identifier: GPL-3.0-or-later */

/* Includes ----------------------------------------------------------------- */

#include <carting/core/frame.h>
#include "carting_wire.h"
#include <string.h>

/* CRC and frame helpers ---------------------------------------------------- */

uint16_t cp_crc16(const uint8_t *bytes, size_t length) {
    uint16_t crc = 0xffffu;

    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)((uint16_t)bytes[i] * 256u);
        for (unsigned bit = 0; bit < 8u; ++bit)
            crc = (uint16_t)((uint32_t)crc * 2u ^ ((crc & 0x8000u) ? 0x1021u : 0u));
    }

    return crc;
}

/* -------------------------------------------------------------------------- */

CpFrame cp_request(uint8_t type, uint16_t sequence) {
    CpFrame f = {0};

    f.type = type;
    f.sequence = sequence;

    return f;
}

/* -------------------------------------------------------------------------- */

bool cp_sequence_newer(uint16_t candidate, uint16_t previous) {
    uint16_t delta = (uint16_t)(candidate - previous);

    return delta != 0u && delta < 32768u;
}

/* Frame encoding ----------------------------------------------------------- */

size_t cp_encode(const CpFrame *f, uint8_t *out, size_t capacity) {
    if (!f || !out || f->length > CP_MAX_PAYLOAD || capacity < (size_t)f->length + 9u)
        return 0;

    cp_write16(out, CP_SOF);
    out[2] = CP_VERSION;
    out[3] = f->type;
    out[4] = f->length;
    cp_write16(out + 5, f->sequence);
    memcpy(out + 7, f->payload, f->length);
    cp_write16(out + 7u + f->length, cp_crc16(out + 2, (size_t)f->length + 5u));

    return (size_t)f->length + 9u;
}

/* Streaming frame parser --------------------------------------------------- */

void cp_parser_init(CpParser *p) {
    memset(p, 0, sizeof(*p));
}

/* -------------------------------------------------------------------------- */

static void discard(CpParser *p, size_t n) {
    p->used -= n;
    memmove(p->bytes, p->bytes + n, p->used);
}

/* -------------------------------------------------------------------------- */

void cp_parser_feed(CpParser *p, const uint8_t *bytes, size_t length, CpFrameHandler handler,
                    void *context) {
    if (!p || (!bytes && length != 0u) || !handler)
        return;

    for (size_t i = 0; i < length; ++i) {
        if (p->used == CP_MAX_FRAME)
            discard(p, 1);
        p->bytes[p->used++] = bytes[i];
        while (p->used != 0u) {
            if (p->bytes[0] != (uint8_t)CP_SOF ||
                (p->used >= 2u && p->bytes[1] != (uint8_t)(CP_SOF >> 8))) {
                discard(p, 1);
                continue;
            }
            if (p->used < 7u)
                break;
            if (p->bytes[2] != CP_VERSION || p->bytes[4] > CP_MAX_PAYLOAD) {
                ++p->format_errors;
                discard(p, 1);
                continue;
            }
            size_t total = (size_t)p->bytes[4] + 9u;
            if (p->used < total)
                break;
            if (cp_crc16(p->bytes + 2, total - 4u) != cp_read16(p->bytes + total - 2u)) {
                ++p->crc_errors;
                discard(p, 1);
                continue;
            }
            CpFrame f = cp_request(p->bytes[3], cp_read16(p->bytes + 5));
            f.length = p->bytes[4];
            memcpy(f.payload, p->bytes + 7, f.length);
            discard(p, total);
            handler(context, &f);
        }
    }
}
