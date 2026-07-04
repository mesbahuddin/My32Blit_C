# 05. SDK API Reference Manual

This manual provides an exhaustive reference for the `My32Blit_C` software development kit. It documents public structures, function signatures, subsystem parameters, and common coding patterns.

---

## 1. Graphics API Subsystem

The graphics module manages screen configurations, custom draw coordinates, sprite rendering, and alpha-blending modes.

### 1.1 Structural Types

#### `blit_pen_t`
Defines color channels for drawing operations:
```c
typedef struct {
    uint8_t r; // Red channel (0 - 255)
    uint8_t g; // Green channel (0 - 255)
    uint8_t b; // Blue channel (0 - 255)
    uint8_t a; // Alpha opacity channel (0 - 255)
} blit_pen_t;
```

#### `blit_surface_t`
The primary canvas mapping structure:
```c
struct blit_surface_t {
    uint8_t *data;               // Pointer to raw pixel memory
    blit_size_t bounds;          // Width and height of canvas
    blit_rect_t clip;            // Active clipping rectangle boundary
    uint8_t alpha;               // Master opacity multiplier
    blit_pen_t pen;              // Active drawing color pen
    blit_pixel_format_t format;  // Format (e.g. BLIT_PIXEL_FORMAT_RGB565, L8)
    uint8_t pixel_stride;        // Bytes per pixel
    uint16_t row_stride;         // Bytes per row scanline
    blit_pen_t *palette;         // Color palette array (for L8 modes)
    blit_surface_t *sprites;     // Bound spritesheet surface reference
    uint8_t transparent_index;   // Palette index to ignore on blits
    uint8_t sprite_size;         // Size of sprites in pixels (default 8 or 16)
};
```

### 1.2 Core Functions

#### Screen Configuration
```c
void blit_set_screen_mode(blit_screen_mode_t mode);
```
Sets the display layout. Supported parameters:
- `BLIT_SCREEN_MODE_LORES`: 160x120 resolution (RGB565, 16-bit color).
- `BLIT_SCREEN_MODE_HIRES`: 320x240 resolution (RGB565, 16-bit color).
- `BLIT_SCREEN_MODE_HIRES_PALETTE`: 320x240 resolution (L8, 8-bit index color).

#### Surface Loading & Manipulation
```c
void blit_surface_init(blit_surface_t *s, uint8_t *data, blit_pixel_format_t format, blit_size_t bounds);
```
Initializes a surface wrapper manually.

```c
void blit_surface_load(blit_surface_t *s, const uint8_t *data);
```
Loads a surface from a packed binary asset (SPRITE format).

```c
void blit_surface_clear(blit_surface_t *s);
```
Clears the entire surface with the color assigned to `s->pen`.

```c
void blit_surface_pixel(blit_surface_t *s, blit_point_t p);
```
Draws a single pixel at point `p` using `s->pen`.

#### Sprite & Blit Rendering
```c
void blit_surface_blit(blit_surface_t *dest, blit_surface_t *src, blit_rect_t src_r, blit_point_t dst_p, uint8_t transform);
```
Copies rectangular region `src_r` from surface `src` onto surface `dest` at coordinate `dst_p`.

```c
void blit_surface_sprite(blit_surface_t *dest, uint16_t index, blit_point_t position, uint8_t transform);
```
Draws the sprite index `index` from the spritesheet bound to surface `dest` at coordinate `position`.

---

## 2. Audio Synthesis API Subsystem

The audio module controls synthesized waveforms, envelopes, and mixer channel routing.

### 2.1 Waveforms & ADSR Contours
Supported Waveforms:
- `BLIT_AUDIO_WAVEFORM_SINE`: Smooth audio tones.
- `BLIT_AUDIO_WAVEFORM_SQUARE`: Retro chiptune sound.
- `BLIT_AUDIO_WAVEFORM_SAW`: Buzzing synthesizer output.
- `BLIT_AUDIO_WAVEFORM_TRIANGLE`: Clean, hollow tones.
- `BLIT_AUDIO_WAVEFORM_NOISE`: White noise for percussion or SFX.

### 2.2 Synthesizer API Functions

#### Triggering Sound Effects
```c
void blit_audio_play_sfx(const uint16_t *sfx_data);
```
Triggers a formatted sound effect stream.

#### Channel Control
```c
void blit_audio_trigger_frequency(uint8_t channel, float frequency, uint16_t duration);
```
Triggers a tone on a specific channel (`0` to `7`) at a given frequency (Hz) for a duration (ms).

```c
void blit_audio_set_volume(uint8_t channel, uint16_t volume);
```
Sets the volume (`0` to `65535`) of the specified channel.

---

## 3. Input API Subsystem

Provides methods to query buttons, read analog joystick values, and inspect accelerometer states.

### 3.1 Digital Button Bitmasks
Inspect physical buttons using bitwise operators against the return value of `blit_buttons()` or `blit_buttons_pressed()`:

| Constant | Button Mapping |
| :--- | :--- |
| `BLIT_BUTTON_DPAD_UP` | D-pad Up |
| `BLIT_BUTTON_DPAD_DOWN` | D-pad Down |
| `BLIT_BUTTON_DPAD_LEFT` | D-pad Left |
| `BLIT_BUTTON_DPAD_RIGHT`| D-pad Right |
| `BLIT_BUTTON_A` | Button A |
| `BLIT_BUTTON_B` | Button B |
| `BLIT_BUTTON_X` | Button X |
| `BLIT_BUTTON_Y` | Button Y |
| `BLIT_BUTTON_MENU` | Menu / Home Button |

### 3.2 Reading inputs
```c
uint32_t blit_buttons(void);
```
Returns a bitmask of all currently held buttons.

```c
uint32_t blit_buttons_pressed(void);
```
Returns a bitmask of buttons pressed during the current frame update.

```c
blit_vec2_t blit_joystick(void);
```
Returns the analog joystick's position coordinates as a vector, with values ranging from `-1.0f` to `1.0f` on both axes.

---

## 4. Filesystem API Subsystem

Provides standard directory navigation and file reading/writing wrapper APIs.

### 4.1 API Functions

#### Directory Management
```c
void* blit_open_directory(const char *path);
```
Opens a directory. Returns a directory handle pointer on success, or `NULL` on failure.

```c
bool blit_read_directory(void *dir_handle, blit_file_info_t *info);
```
Reads the next file entry within the directory. Writes file metadata to the `info` structure.

```c
void blit_close_directory(void *dir_handle);
```
Closes an open directory handle.

#### File I/O
```c
void* blit_open_file(const char *path, uint8_t mode);
```
Opens a file. Modes:
- `BLIT_FILE_READ`: Open file for reading.
- `BLIT_FILE_WRITE`: Open or create file for writing.

```c
int32_t blit_read_file(void *file_handle, uint32_t offset, uint32_t length, void *buffer);
```
Reads `length` bytes starting at `offset` into `buffer`.

```c
int32_t blit_write_file(void *file_handle, uint32_t offset, uint32_t length, const void *buffer);
```
Writes `length` bytes from `buffer` to the file starting at `offset`.

```c
void blit_close_file(void *file_handle);
```
Closes an open file handle.

---

## 5. Utility Services API

### 5.1 High-Resolution Timers
```c
typedef struct blit_timer_t blit_timer_t;

struct blit_timer_t {
    uint32_t start_time;        // Time the timer was started
    uint32_t duration;          // Duration of the timer in ms
    bool     loop;              // True if the timer should restart automatically
    void     (*callback)(void); // Callback function executed upon timeout
};
```
Initialize and start timers inside `init()` using:
```c
void blit_timer_init(blit_timer_t *timer, void (*callback)(void), uint32_t duration, bool loop);
void blit_timer_start(blit_timer_t *timer);
```

### 5.2 Vector Math Helpers
```c
typedef struct {
    float x;
    float y;
} blit_vec2_t;

typedef struct {
    float x;
    float y;
    float z;
} blit_vec3_t;
```

#### Vector Utility Functions
```c
float blit_vec2_length(const blit_vec2_t *v);
void blit_vec2_normalize(blit_vec2_t *v);
float blit_vec2_dot(const blit_vec2_t *v1, const blit_vec2_t *v2);
```
Provides vector math operations used for physics and movement calculations.
