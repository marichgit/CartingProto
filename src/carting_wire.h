/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_WIRE_H
#define CARTING_WIRE_H

/* Includes ----------------------------------------------------------------- */

#include <stdint.h>

/* Little-endian readers ---------------------------------------------------- */

static inline uint16_t cp_read16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] * 256u));
}

/* -------------------------------------------------------------------------- */

static inline uint32_t cp_read32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Signed wire conversions -------------------------------------------------- */

static inline int16_t cp_signed16(uint16_t x) {
    return x <= 32767u ? (int16_t)x : (int16_t)((int32_t)x - 65536);
}

/* -------------------------------------------------------------------------- */

static inline int32_t cp_signed32(uint32_t x) {
    return x <= INT32_MAX ? (int32_t)x : -1 - (int32_t)(UINT32_MAX - x);
}

/* Little-endian writers ---------------------------------------------------- */

static inline void cp_write16(uint8_t *p, uint16_t x) {
    p[0] = (uint8_t)x;
    p[1] = (uint8_t)(x >> 8);
}

/* -------------------------------------------------------------------------- */

static inline void cp_write32(uint8_t *p, uint32_t x) {
    p[0] = (uint8_t)x;
    p[1] = (uint8_t)(x >> 8);
    p[2] = (uint8_t)(x >> 16);
    p[3] = (uint8_t)(x >> 24);
}

#endif
