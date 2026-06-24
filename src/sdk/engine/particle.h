/**
 * @file    particle.h
 * @brief   Lightweight particle generator for the 32Blit engine.
 */

#ifndef BLIT_PARTICLE_H
#define BLIT_PARTICLE_H

#include <stdint.h>
#include <stdbool.h>
#include "engine/types/vec2.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    blit_vec2_t pos;
    blit_vec2_t vel;
    float age;
    uint32_t age_ms;
    bool active;
} blit_particle_t;

typedef void (*blit_particle_generate_cb)(blit_particle_t *p);

typedef struct {
    uint32_t max_particles;
    uint32_t lifetime_ms;
    uint32_t generate_per_ms;
    uint32_t remaining_ms;
    blit_vec2_t force;
    
    blit_particle_generate_cb generate;
    
    blit_particle_t *particles; // Allocated array of max_particles
} blit_particle_generator_t;

void blit_particle_generator_init(blit_particle_generator_t *pg, uint32_t count, uint32_t lifetime_ms, blit_particle_generate_cb generate);
void blit_particle_generator_deinit(blit_particle_generator_t *pg);
void blit_particle_generator_update(blit_particle_generator_t *pg, uint32_t step_ms);

#ifdef __cplusplus
}
#endif

#endif // BLIT_PARTICLE_H
