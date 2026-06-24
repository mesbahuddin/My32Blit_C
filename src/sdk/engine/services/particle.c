/**
 * @file    particle.c
 * @brief   Lightweight particle generator for the 32Blit engine.
 */
#include "particle.h"
#include <stdlib.h>

/**
 * @brief  Initializes a particle generator.
 * @param  pg           Pointer to the particle generator structure.
 * @param  count        Maximum number of simultaneous active particles.
 * @param  lifetime_ms  How long each particle lives in milliseconds.
 * @param  generate     Callback function invoked when a new particle spawns to set its initial state.
 */
void blit_particle_generator_init(blit_particle_generator_t *pg, uint32_t count, uint32_t lifetime_ms, blit_particle_generate_cb generate) {
    pg->max_particles = count;
    pg->lifetime_ms = lifetime_ms;
    pg->generate_per_ms = 0;
    pg->remaining_ms = 0;
    pg->force = blit_vec2_init(0, 0);
    pg->generate = generate;
    pg->particles = calloc(count, sizeof(blit_particle_t));
}

void blit_particle_generator_deinit(blit_particle_generator_t *pg) {
    if (pg->particles) {
        free(pg->particles);
        pg->particles = NULL;
    }
}

/**
 * @brief  Updates the particle generator, spawning new particles and moving existing ones.
 *         Uses simple Euler integration for physics (velocity and forces like gravity).
 * @param  pg       Pointer to the particle generator.
 * @param  step_ms  Delta time in milliseconds since the last update.
 */
void blit_particle_generator_update(blit_particle_generator_t *pg, uint32_t step_ms) {
    if (!pg->particles) return;

    // Generate new particles
    uint32_t to_generate = (pg->generate_per_ms * step_ms) + pg->remaining_ms;
    
    // Attempt to spawn
    while (to_generate >= 1000) { // Assuming generate_per_ms is effectively multiplied by 1000 for precision, or just loop
        bool spawned = false;
        for (uint32_t i = 0; i < pg->max_particles; i++) {
            if (!pg->particles[i].active) {
                pg->particles[i].active = true;
                pg->particles[i].age_ms = 0;
                pg->particles[i].age = 0.0f;
                if (pg->generate) {
                    pg->generate(&pg->particles[i]);
                }
                spawned = true;
                break;
            }
        }
        if (!spawned) break; // Array full
        to_generate -= 1000;
    }
    pg->remaining_ms = to_generate;

    // Update existing particles
    float step_s = step_ms / 1000.0f;
    for (uint32_t i = 0; i < pg->max_particles; i++) {
        if (pg->particles[i].active) {
            pg->particles[i].age_ms += step_ms;
            if (pg->particles[i].age_ms >= pg->lifetime_ms) {
                pg->particles[i].active = false;
            } else {
                pg->particles[i].age = (float)pg->particles[i].age_ms / (float)pg->lifetime_ms;
                
                // Apply force
                blit_vec2_t force_step = pg->force;
                blit_vec2_mul_scalar(&force_step, step_s);
                blit_vec2_add(&pg->particles[i].vel, &force_step);
                
                // Apply velocity
                blit_vec2_t vel_step = pg->particles[i].vel;
                blit_vec2_mul_scalar(&vel_step, step_s);
                blit_vec2_add(&pg->particles[i].pos, &vel_step);
            }
        }
    }
}
