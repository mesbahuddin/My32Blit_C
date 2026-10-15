#pragma once
#include <stdint.h>
extern uint32_t safety_ipsr;
static inline uint32_t __get_IPSR(void) { return safety_ipsr; }
