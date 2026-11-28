PLATFORM := $(shell uname -s)-$(shell uname -m)
BUILD ?= build/$(PLATFORM)/host
CFLAGS ?= -std=c11 -O0 -g -Wall -Wextra -Werror
CPPFLAGS += -I../firmware/App -I../firmware/Devices
.PHONY: test sanitize clean
test: $(BUILD)/registers $(BUILD)/inspection $(BUILD)/combined
	$(BUILD)/registers
	$(BUILD)/inspection
	$(BUILD)/combined > $(BUILD)/combined-uart.txt
	python3 check_combined.py $(BUILD)/combined-uart.txt
$(BUILD):
	mkdir -p "$@"
$(BUILD)/registers: test_registers.c ../firmware/Devices/mpu6050.c ../firmware/Devices/mpu6050.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) -o $@
$(BUILD)/inspection: test_inspection.c ../firmware/App/app.c ../firmware/App/app.h ../firmware/Devices/mpu6050.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) -o $@
sanitize:
	$(MAKE) test BUILD=build/$(PLATFORM)/sanitize CFLAGS='$(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer'
clean:
	rm -rf build

$(BUILD)/combined: test_combined.c ../firmware/Platform/runtime.c ../firmware/App/app.c ../firmware/Devices/mpu6050.c $(wildcard ../firmware/App/*.h ../firmware/Devices/*.h ../firmware/Platform/*.h fakes/*.h) | $(BUILD)
	$(CC) $(CPPFLAGS) -I../firmware/Platform -Ifakes $(CFLAGS) $(filter %.c,$^) -o $@
