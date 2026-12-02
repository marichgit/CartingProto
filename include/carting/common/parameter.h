/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_COMMON_PARAMETER_H
#define CARTING_COMMON_PARAMETER_H
#include <carting/common/device.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CP_PARAMETER_BYTES_MAX 32u
#define CP_PARAMETER_NAME_MAX 24u
#define CP_PARAMETER_UNIT_MAX 8u
typedef enum { CP_PARAMETER_UNDEFINED = 0, CP_PARAMETER_BOOL, CP_PARAMETER_INT32,
    CP_PARAMETER_UINT32, CP_PARAMETER_FLOAT32, CP_PARAMETER_STRING } CpParameterType;
enum { CP_PARAMETER_READABLE = 1u, CP_PARAMETER_WRITABLE = 2u, CP_PARAMETER_PERSISTENT = 4u };
typedef union { int32_t i32; uint32_t u32; float f32; uint8_t bytes[CP_PARAMETER_BYTES_MAX]; } CpParameterValue;
typedef struct { uint16_t id; uint8_t type, length; CpParameterValue value; uint32_t session_id; } CpParameter;
typedef struct {
    uint16_t id;
    uint8_t type, flags, capacity;
    int8_t scale;
    CpParameterValue min, max, default_value;
    char name[CP_PARAMETER_NAME_MAX + 1u], unit[CP_PARAMETER_UNIT_MAX + 1u];
} CpParameterInfo;
/* GET IDs are contiguous from 1. The first UNDEFINED response ends enumeration. */
bool cp_pack_parameter(CpFrame *, uint8_t type, uint16_t, const CpParameter *);
bool cp_unpack_parameter(const CpFrame *, CpParameter *);
void cp_pack_parameter_info_request(CpFrame *, uint16_t, uint16_t id);
bool cp_pack_parameter_info(CpFrame *, uint16_t, const CpParameterInfo *);
bool cp_unpack_parameter_info(const CpFrame *, CpParameterInfo *);
CpResult cp_parameter_validate(const CpParameterInfo *, const CpParameter *);
CpParameter cp_parameter_i32(uint16_t id, int32_t value);
#ifdef __cplusplus
}
#endif
#endif
