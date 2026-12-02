/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_COMMON_CONNECTION_H
#define CARTING_COMMON_CONNECTION_H
#include <carting/common/device.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CP_KEEPALIVE_PERIOD_MS 50u
#define CP_CONNECTION_TIMEOUT_MS 300u
typedef struct { uint32_t client_nonce, challenge; } CpConnect;
typedef struct { uint32_t client_nonce, challenge, session_id; uint16_t timeout_ms; } CpConnectResponse;
bool cp_pack_connect(CpFrame *, uint16_t, const CpConnect *);
bool cp_unpack_connect(const CpFrame *, CpConnect *);
void cp_pack_connect_response(CpFrame *, uint16_t, const CpConnectResponse *);
bool cp_unpack_connect_response(const CpFrame *, CpConnectResponse *);
void cp_pack_session(CpFrame *, uint8_t type, uint16_t, uint32_t session_id);
bool cp_unpack_session(const CpFrame *, uint32_t *);
#ifdef __cplusplus
}
#endif
#endif
