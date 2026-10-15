#ifndef BLIT_APP_CALLBACKS_H
#define BLIT_APP_CALLBACKS_H

#include <stdint.h>

/* Standalone user callbacks. A nonzero update result requests app exit.
 * Keep these declarations visible to user code so a legacy void update
 * cannot silently supply an undefined exit status to the bridge. */
void init(uint32_t time);
int update(uint32_t time);
void render(uint32_t time);

#endif
