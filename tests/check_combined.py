import sys
from pathlib import Path
rows = Path(sys.argv[1]).read_text().splitlines()
events = [row.split() for row in rows if row.startswith("E ")]
expected = [
    (1060, "imu", "sensor_error", "ERROR", 2),
    (1400, "cover", "light_enter", "INFO", 900),
    (1647, "pir", "operator_motion", "INFO", 1),
    (2000, "adc", "sensor_error", "ERROR", 0),
    (2050, "adc", "recovered", "INFO", 1),
    (2060, "imu", "sensor_error", "ERROR", 2),
    (3060, "imu", "identified", "INFO", 0),
]
for t, channel, event, level, value in expected:
    assert any(row[2:] == [str(t), "service", channel, event, level, str(value)] for row in events), (t, event)
assert any(row.startswith("S 2000 service imu=0") and "adc_ok=0" in row for row in rows)
assert any(row.startswith("S 4000 service imu=1") and "adc_ok=1" in row for row in rows)
print("combined UART: seven timed transitions and two validity snapshots passed")
