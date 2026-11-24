#ifndef LABWATCH_COVER_LIGHT_H
#define LABWATCH_COVER_LIGHT_H
#include <stdbool.h>
#include <stdint.h>

/* ADC sample is published only after the entire conversion has succeeded.
 * Filtering, fault events and the 1 s retry policy belong to Instrument/runtime. */
bool cover_light_prepare(void);
bool cover_light_sample(uint16_t *sample);
#endif
