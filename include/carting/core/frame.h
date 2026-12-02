/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_CORE_FRAME_H
#define CARTING_CORE_FRAME_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CP_VERSION 2u
#define CP_SOF 0xCA72u
#define CP_MAX_FRAME 64u
#define CP_MAX_PAYLOAD 55u
#define CP_RESPONSE_BIT 0x80u
typedef enum {
    CP_OK = 0, CP_BAD_LENGTH, CP_BAD_VALUE, CP_BAD_STATE, CP_BAD_SESSION,
    CP_OLD_SEQUENCE, CP_UNSUPPORTED, CP_IO_ERROR, CP_NOT_FOUND, CP_TYPE_ERROR, CP_READ_ONLY
} CpResult;
typedef struct { uint8_t type, length; uint16_t sequence; uint8_t payload[CP_MAX_PAYLOAD]; } CpFrame;
typedef struct { uint8_t bytes[CP_MAX_FRAME]; size_t used; uint32_t crc_errors, format_errors; } CpParser;
typedef void (*CpFrameHandler)(void *, const CpFrame *);
uint16_t cp_crc16(const uint8_t *, size_t);
void cp_parser_init(CpParser *);
/* One parser per link. The callback must not re-enter the same parser. */
void cp_parser_feed(CpParser *, const uint8_t *, size_t, CpFrameHandler, void *);
size_t cp_encode(const CpFrame *, uint8_t *, size_t);
bool cp_sequence_newer(uint16_t, uint16_t);
CpFrame cp_request(uint8_t, uint16_t);
#ifdef __cplusplus
}
#endif
#endif
