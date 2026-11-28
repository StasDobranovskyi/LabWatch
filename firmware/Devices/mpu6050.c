#include "mpu6050.h"

static int milli(const uint8_t *p, int sensitivity) {
    int counts = p[0] * 256 + p[1];
    if (counts >= 32768) counts -= 65536;
    int numerator = counts * 1000;
    return (numerator + (counts < 0 ? -sensitivity / 2 : sensitivity / 2)) / sensitivity;
}

BusResult mpu6050_init(Mpu6050 *d) {
    uint8_t id, wake = 1;
    BusResult rc = d->bus.read(d->bus.context, d->address, 0x75, &id, 1);
    if (rc != BUS_OK) return rc;
    if (id != 0x68) return BUS_BAD_ID;
    rc = d->bus.write(d->bus.context, d->address, 0x6b, &wake, 1);
    if (rc != BUS_OK) return rc;
    /* Consecutive registers 0x19..0x1c: 1 kHz / 20, DLPF=3, both ranges zero. */
    const uint8_t settings[] = {19, 3, 0, 0};
    return d->bus.write(d->bus.context, d->address, 0x19, settings, sizeof settings);
}

BusResult mpu6050_read(Mpu6050 *d, ImuSample *s) {
    uint8_t packet[14];
    BusResult rc = d->bus.read(d->bus.context, d->address, 0x3b, packet, sizeof packet);
    if (rc == BUS_OK) {
        for (int n = 0; n < 3; ++n) {
            s->accel_mg[n] = milli(&packet[2*n], 16384);
            s->gyro_mdps[n] = milli(&packet[8+2*n], 131);
        }
        s->temperature_mc = 36530 + milli(&packet[6], 340);
    }
    return rc;
}
