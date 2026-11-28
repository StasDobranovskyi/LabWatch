#include "app.h"
#include <stdlib.h>
#include <string.h>

const char *mode_name(Mode mode) {
    static const char *const names[] = {"idle", "work", "service"};
    return names[mode];
}

static const char *severity(const Instrument *i) {
    return i->mode == SERVICE ? "INFO" : "ALARM";
}

void command(Instrument *i, uint32_t now, const char *line) {
    if (!strcmp(line, "calibrate")) {
        i->began = now;
        i->samples = 0;
        i->peak_rotation_mdps = 0;
        i->learning = true;
        i->ref[i->mode].valid = false;
        i->impact = i->pending_tilt = i->tilted = false;
        i->record(now, i->mode, "imu", "learning", "INFO", 10000);
        return;
    }
    for (Mode next = IDLE; next <= SERVICE; ++next) {
        if (!strncmp(line, "mode ", 5) && !strcmp(line + 5, mode_name(next))) {
            Mode old = i->mode;
            if (next != old) {
                if (old == SERVICE) {
                    memset(i->ref, 0, sizeof i->ref);
                }
                i->mode = next;
                i->learning = i->impact = i->pending_tilt = i->tilted = false;
            }
            i->record(now, next, "mode", "previous", "INFO", old);
            if (!i->ref[next].valid) i->record(now, next, "imu", "calibration_required", "INFO", 0);
            return;
        }
    }
    i->record(now, i->mode, "uart", "unknown_command", "ERROR", 0);
}

void motion_pin(Instrument *i, uint32_t now, bool high) {
    if (high && !i->pir) i->record(now, i->mode, "pir", "operator_motion", "INFO", 1);
    i->pir = high;
}

void cover(Instrument *i, uint32_t now, int code) {
    bool requested = i->light ? code < 2250 : code <= 1450;
    if (requested == i->light) {
        i->pending_light = false;
    } else if (!i->pending_light) {
        i->light_since = now;
        i->pending_light = true;
    } else if (now - i->light_since >= 200) {
        i->light = requested;
        i->pending_light = false;
        i->record(now, i->mode, "cover", requested ? "light_enter" : "light_leave",
                  requested ? severity(i) : "INFO", code);
    }
}

void lost_frame(Instrument *i, uint32_t now) {
    if (i->learning) i->record(now, i->mode, "imu", "calibration_required", "INFO", i->samples);
    i->learning = i->pending_tilt = i->impact = i->tilted = false;
}

static void learn(Instrument *i, uint32_t now, const ImuSample *s) {
    Reference *r = &i->ref[i->mode];
    int radius = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
        int x = s->accel_mg[axis];
        int rotation = abs(s->gyro_mdps[axis]);
        if (rotation > i->peak_rotation_mdps) i->peak_rotation_mdps = rotation;
        if (!i->samples || x < i->low[axis]) i->low[axis] = x;
        if (!i->samples || x > i->high[axis]) i->high[axis] = x;
        r->centre[axis] = (i->high[axis] + i->low[axis]) / 2;
        int half = (i->high[axis] - i->low[axis] + 1) / 2;
        if (half > radius) radius = half;
    }
    ++i->samples;
    if (now - i->began < 10000) return;
    int norm2 = 0;
    for (unsigned axis = 0; axis < 3; ++axis) norm2 += r->centre[axis] * r->centre[axis];
    r->valid = i->samples >= 450 && radius <= (i->mode == WORK ? 250 : 80)
        && (i->mode == WORK || i->peak_rotation_mdps <= 5000)
        && norm2 >= 750 * 750 && norm2 <= 1250 * 1250;
    r->radius = radius + 180;
    i->learning = false;
    i->record(now, i->mode, "imu", r->valid ? "reference_mg" : "calibration_required",
              "INFO", r->radius);
}

void movement(Instrument *i, uint32_t now, const ImuSample *s) {
    if (i->learning) {
        learn(i, now, s);
        return;
    }
    const Reference *r = &i->ref[i->mode];
    if (!r->valid) return;
    int delta = 0;
    int32_t dot = 0, ref2 = 0, mag2 = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
        int a = s->accel_mg[axis], b = r->centre[axis];
        int gap = abs(a - b);
        if (gap > delta) delta = gap;
        dot += a * b;
        ref2 += b * b;
        mag2 += a * a;
    }
    bool impact = delta > r->radius;
    if (impact && !i->impact) i->record(now, i->mode, "imu", "impact_mg", severity(i), delta);
    i->impact = impact;
    /* cos²(10 degrees) ~= 0.969846. Reject free-fall and large dynamic loads. */
    bool tilt = mag2 >= 750 * 750 && mag2 <= 1250 * 1250 &&
        (dot <= 0 || (int64_t)dot * dot < ((int64_t)ref2 * mag2 / 10000) * 9698);
    if (!tilt) {
        i->tilted = i->pending_tilt = false;
    } else if (!i->pending_tilt) {
        i->pending_tilt = true;
        i->tilt_since = now;
    } else if (!i->tilted && now - i->tilt_since >= 500) {
        i->tilted = true;
        i->record(now, i->mode, "imu", "instrument_motion", severity(i), now - i->tilt_since);
    }
}
