/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_MOTOR_MESSAGES_H
#define CARTING_MOTOR_MESSAGES_H
#include <carting/common/endpoint.h>
#include <carting/devices/motor/parameters.h>
#include <carting/devices/motor/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CP_CONTROL_HZ 80u
#define CP_STATUS_PERIOD_MS 200u
#define CP_MOTOR_SCHEMA_VERSION 2u
enum { CP_MOTOR_SET_CONTROL = 64, CP_MOTOR_GET_STATUS = 65, CP_MOTOR_SET_BUZZER = 66,
       CP_MOTOR_SET_CONFIG = 67, CP_MOTOR_STATUS_RESPONSE = 193 };
enum { CP_MOTOR_CAP_MODES_MASK = 0x0e, CP_MOTOR_CAP_CHANNELS_SHIFT = 8, CP_MOTOR_CAP_REGENERATIVE_BRAKE = 1u << 17 };
enum { CP_MOTOR_ENABLE = 1u, CP_MOTOR_ACK_REQUESTED = 2u };
bool cp_pack_control(CpFrame *, uint16_t, const CpMotorControl *);
bool cp_unpack_control(const CpFrame *, CpMotorControl *);
void cp_pack_motor_config(CpFrame *, uint16_t seq, uint32_t session, const CpMotorConfig *);
void cp_pack_motor_buzzer(CpFrame *, uint16_t seq, uint32_t session, bool enabled);
void cp_pack_status(CpFrame *, uint16_t, const CpMotorStatus *);
bool cp_unpack_status(const CpFrame *, CpMotorStatus *);
typedef struct {
    void *context;
    void (*get_status)(void *, CpMotorStatus *);
    CpResult (*enable)(void *, uint8_t mode);
    CpResult (*stop)(void *);
    CpResult (*control)(void *, const CpMotorControl *);
    CpResult (*set_buzzer)(void *, bool enabled);
    CpResult (*set_config)(void *, const CpMotorConfig *);
} CpMotorHooks;
typedef struct {
    CpEndpoint *endpoint;
    CpMotorHooks hooks;
    uint32_t session;
    bool neutral_seen, enabled;
    uint8_t mode;
} CpMotorService;
void cp_motor_service_init(CpMotorService *, CpEndpoint *, const CpMotorHooks *);
uint8_t cp_motor_service_flags(void *, const CpFrame *);
CpResult cp_motor_service_dispatch(void *, const CpFrame *, CpFrame *);
#ifdef __cplusplus
}
#endif
#endif
