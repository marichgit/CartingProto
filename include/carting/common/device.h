/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_COMMON_DEVICE_H
#define CARTING_COMMON_DEVICE_H
#include <carting/core/frame.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
    CP_GET_INFO = 1, CP_CONNECT = 2, CP_DISCONNECT = 3, CP_KEEPALIVE = 4,
    CP_GET_DESCRIPTOR = 5, CP_CLEAR_FAULT = 6,
    CP_GET_PARAMETER = 16, CP_SET_PARAMETER = 17, CP_GET_PARAMETER_INFO = 18,
    CP_ACK = 128, CP_INFO_RESPONSE = 129, CP_CONNECT_RESPONSE = 130,
    CP_KEEPALIVE_RESPONSE = 132, CP_DESCRIPTOR_RESPONSE = 133,
    CP_PARAMETER_RESPONSE = 144, CP_PARAMETER_INFO_RESPONSE = 146
} CpMessage;
enum { CP_DEVICE_UNKNOWN = 0, CP_DEVICE_MOTOR = 1, CP_DEVICE_DASHBOARD = 2, CP_DEVICE_CART = 3 };
#define CP_DEVICE_NAME_MAX 22u
typedef struct {
    uint8_t uid[12];
    uint16_t device_class, model, hardware_revision;
    uint32_t firmware_version, firmware_build, descriptor_hash;
    char name[CP_DEVICE_NAME_MAX + 1u];
} CpInfo;
typedef struct { uint16_t schema_version; uint32_t profiles, capabilities; } CpDescriptor;
enum { CP_PROFILE_MOTOR = 1u, CP_PROFILE_DASHBOARD = 2u };
void cp_pack_info(CpFrame *, uint16_t, const CpInfo *);
bool cp_unpack_info(const CpFrame *, CpInfo *);
void cp_pack_descriptor(CpFrame *, uint16_t, const CpDescriptor *);
bool cp_unpack_descriptor(const CpFrame *, CpDescriptor *);
void cp_pack_ack(CpFrame *, uint16_t, uint8_t, CpResult);
bool cp_unpack_ack(const CpFrame *, uint8_t *, CpResult *);
#ifdef __cplusplus
}
#endif
#endif
