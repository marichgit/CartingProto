/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_MOTOR_TYPES_H
#define CARTING_MOTOR_TYPES_H
#include <carting/core/frame.h>
/* Motor modes and drive states --------------------------------------------- */

typedef enum {
    CP_OPEN = 0,
    CP_VOLTAGE = 1,
    CP_SPEED = 2,
    CP_TORQUE = 3
} CpMotorMode;

typedef enum {
    CP_DISARMED = 0,
    CP_ARMED,
    CP_DRIVING,
    CP_BRAKING,
    CP_STOPPING,
    CP_FAULT
} CpMotorState;

/* Status flags ------------------------------------------------------------- */

enum {
    CP_FAULT_TIMEOUT = 1u,
    CP_FAULT_MOTOR = 2u,
    CP_FAULT_UNDERVOLTAGE = 4u,
    CP_FAULT_OVERVOLTAGE = 8u,
    CP_FAULT_TEMPERATURE = 16u,
    CP_FAULT_ADC = 32u,
    CP_FAULT_CONFIG = 64u,
    CP_FAULT_MAIN_STALL = 128u,
    CP_FAULT_OVERCURRENT = 256u,
    CP_FAULT_INPUT = 512u,
    CP_BRAKE_LIMITED = 1u << 16,
    CP_TEMPERATURE_UNCALIBRATED = 1u << 17,
    CP_CHARGER_CONNECTED = 1u << 18
};

typedef struct {
    uint32_t session_id;
    int16_t left, right;
    uint16_t brake;
    uint8_t mode, flags;
} CpMotorControl;

typedef struct {
    uint32_t session_id, uptime_ms, flags, battery_mv;
    int32_t dc_left_ma, dc_right_ma;
    int16_t speed_left_rpm, speed_right_rpm;
    int32_t iq_left_ma, iq_right_ma;
    int16_t temperature_deci_c, target_left, target_right;
    uint16_t brake_requested, brake_applied, last_control_sequence, command_age_ms;
    uint8_t state, mode, motor_error_left, motor_error_right;
} CpMotorStatus;


#endif
