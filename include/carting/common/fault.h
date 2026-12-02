/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CARTING_COMMON_FAULT_H
#define CARTING_COMMON_FAULT_H
#include <carting/common/device.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Masks are defined by the device profile. Clearing never enables outputs. */
void cp_pack_clear_fault(CpFrame *, uint16_t, uint32_t session_id, uint32_t mask);
#ifdef __cplusplus
}
#endif
#endif
