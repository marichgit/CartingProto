/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_MOTOR_PARAMETERS_H
#define CARTING_MOTOR_PARAMETERS_H
#include <stdint.h>

/* Preserve existing wire IDs. Removed IDs stay reserved. This order also
 * defines the uint16_t values in MOTOR_SET_CONFIG. */
#define CP_MOTOR_PARAMETERS(X)                       \
    X(PHASE_LIMIT_MA, phase_limit_ma, 1)              \
    X(DC_LIMIT_MA, dc_limit_ma, 2)                    \
    X(SPEED_LIMIT_RPM, speed_limit_rpm, 3)            \
    X(BRAKE_PHASE_MA, brake_phase_ma, 4)              \
    X(REGEN_LIMIT_MA, regen_limit_ma, 5)              \
    X(FIELD_WEAK_ENABLE, field_weak_enable, 25)       \
    X(FIELD_WEAK_HIGH, field_weak_high, 26)           \
    X(FIELD_WEAK_LOW, field_weak_low, 27)             \
    X(FIELD_WEAK_MA, field_weak_ma, 28)               \
    X(TRACTION_RAMP_PER_S, traction_ramp_per_s, 34)   \
    X(BRAKE_RAMP_PER_S, brake_ramp_per_s, 35)         \
    X(DISCHARGE_LIMIT_MA, discharge_limit_ma, 36)     \
    X(DEFAULT_MODE, default_mode, 38)                \
    X(BUZZER_VOLUME, buzzer_volume, 39)

enum {
#define CP_MOTOR_ID(name, field, id) CP_MOTOR_PARAM_##name = id,
    CP_MOTOR_PARAMETERS(CP_MOTOR_ID)
#undef CP_MOTOR_ID
#define CP_MOTOR_COUNT(name, field, id) + 1
    CP_MOTOR_PARAMETER_COUNT = 0 CP_MOTOR_PARAMETERS(CP_MOTOR_COUNT)
#undef CP_MOTOR_COUNT
};

typedef struct {
#define CP_MOTOR_FIELD(name, field, id) uint16_t field;
    CP_MOTOR_PARAMETERS(CP_MOTOR_FIELD)
#undef CP_MOTOR_FIELD
} CpMotorConfig;
#endif
