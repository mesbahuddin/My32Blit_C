#pragma once
#include <stdint.h>
extern uint32_t safety_ipsr;
static inline uint32_t __get_IPSR(void) { return safety_ipsr; }

static inline uint32_t __get_PRIMASK(void) { return 0; }
static inline void __disable_irq(void) {}
static inline void __enable_irq(void) {}
