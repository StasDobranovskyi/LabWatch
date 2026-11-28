#include "board.h"
#include "main.h"
#include "runtime.h"
#include "app.h"
#include <stdio.h>
#include <string.h>

static Instrument meter;
static Mpu6050 imu;
static bool online, adc_ok, alarm, discard;
static uint32_t sequence, last_imu, last_adc, last_report, retry_at;
static int adc_code;
static ImuSample sample;
static char line[36];
static size_t used;

static void record(uint32_t t, Mode mode, const char *source, const char *event, const char *level, int value) {
    printf("E %lu %lu %s %s %s %s %d\r\n", (unsigned long)++sequence,
           (unsigned long)t, mode_name(mode), source, event, level, value);
    if (!strcmp(level, "ALARM")) alarm = true;
}

static void bus_status(uint32_t now, BusResult result) {
    online = result == BUS_OK;
    if (!online) {
        lost_frame(&meter, now);
        retry_at = now + 1000;
    }
    record(now, meter.mode, "imu", online ? "identified" : "sensor_error", online ? "INFO" : "ERROR", result);
}

static void snapshot(uint32_t now) {
    printf("S %lu %s imu=%u a_mg=%ld,%ld,%ld g_mdps=%ld,%ld,%ld adc_ok=%u adc=%d pir=%u\r\n",
           (unsigned long)now, mode_name(meter.mode), online,
           (long)sample.accel_mg[0], (long)sample.accel_mg[1], (long)sample.accel_mg[2],
           (long)sample.gyro_mdps[0], (long)sample.gyro_mdps[1], (long)sample.gyro_mdps[2],
           adc_ok, adc_code, meter.pir);
}

static void handle(uint32_t now) {
    if (!strcmp(line, "status")) { snapshot(now); return; }
    if (!strcmp(line, "clear")) { alarm = false; record(now, meter.mode, "led", "clear", "INFO", 0); return; }
    if (!strcmp(line, "address 69") || !strcmp(line, "address 68")) {
        imu.address = line[9] == '9' ? 0x69 : 0x68;
        lost_frame(&meter, now);
        bus_status(now, mpu6050_init(&imu));
        return;
    }
    command(&meter, now, line);
}

static void serial(uint32_t now) {
    if (board_rx_overflow()) { discard = true; record(now, meter.mode, "uart", "overrun", "ERROR", 1); }
    for (int n = 0; n < 32; ++n) {
        int ch = board_get_char();
        if (ch < 0) break;
        if (ch == '\n' || ch == '\r') {
            if (used && !discard) { line[used] = 0; handle(now); }
            used = 0;
            discard = false;
        } else if (used < sizeof line - 1 && !discard) line[used++] = (char)ch;
        else discard = true;
    }
}

void runtime_init(void) {
    board_init();
    meter = (Instrument){.record = record};
    imu = (Mpu6050){board_sensor_bus(), 0x68};
    uint32_t t = HAL_GetTick();
    bool pir = board_motion();
    uint16_t initial_code;
    adc_ok = board_read_light(&initial_code);
    if (adc_ok) adc_code = initial_code;
    record(t, IDLE, "pir", "input", "INFO", pir);
    record(t, IDLE, "adc", "selftest", adc_ok ? "INFO" : "ERROR", adc_ok);
    bus_status(t, mpu6050_init(&imu));
    record(t, IDLE, "imu", "calibration_required", "INFO", 0);
}

void runtime_poll(void) {
    uint32_t t = HAL_GetTick();
    serial(t);
    motion_pin(&meter, t, board_motion());
    if (t - last_adc >= 50) {
        last_adc = t;
        uint16_t code;
        bool valid = board_read_light(&code);
        if (valid != adc_ok) record(t, meter.mode, "adc", valid ? "recovered" : "sensor_error", valid ? "INFO" : "ERROR", valid);
        adc_ok = valid;
        if (valid) { adc_code = code; cover(&meter, t, code); }
        else meter.pending_light = false;
    }
    if (!online && (int32_t)(t - retry_at) >= 0) bus_status(t, mpu6050_init(&imu));
    if (online && t - last_imu >= 20) {
        last_imu = t;
        BusResult rc = mpu6050_read(&imu, &sample);
        if (rc == BUS_OK) movement(&meter, t, &sample);
        else bus_status(t, rc);
    }
    if (t - last_report >= 1000) { last_report = t; snapshot(t); }
    if (board_tx_overflow()) record(t, meter.mode, "uart", "tx_full", "ERROR", 1);
    board_led(alarm);
}
