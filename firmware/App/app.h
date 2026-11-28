#ifndef LABWATCH_INSPECTION_H
#define LABWATCH_INSPECTION_H
#include "mpu6050.h"
#include <stdbool.h>
typedef enum { IDLE, WORK, SERVICE } Mode;
typedef void (*Record)(uint32_t, Mode, const char *, const char *, const char *, int);
typedef struct {
    int centre[3], radius;
    bool valid;
} Reference;
typedef struct {
    Record record;
    Mode mode;
    Reference ref[3];
    int low[3], high[3], samples, peak_rotation_mdps;
    uint32_t began, light_since, tilt_since;
    bool learning, pir, light, pending_light, tilted, pending_tilt, impact;
} Instrument;
const char *mode_name(Mode mode);
void command(Instrument *i, uint32_t now, const char *line);
void motion_pin(Instrument *i, uint32_t now, bool high);
void cover(Instrument *i, uint32_t now, int code);
void movement(Instrument *i, uint32_t now, const ImuSample *frame);
void lost_frame(Instrument *i, uint32_t now);
#endif
