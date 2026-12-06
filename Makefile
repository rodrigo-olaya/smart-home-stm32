CC = arm-none-eabi-gcc

CFLAGS = -mcpu=cortex-m4 \
-mthumb \
-ffreestanding \
-nostdlib \
-nostartfiles \
-T linker/stm32f411ce.ld \
-g \

firmware.elf: src/main.c startup/startup_stm32f407xx.s src/drivers/uart/uart.c src/drivers/timers/timer.c src/drivers/gpio/gpio.c src/drivers/sonar/sonar.c src/drivers/exti/exti.c src/drivers/pwm/pwm.c src/heartbeatHandler/heartbeatHandler.c src/positionHandler/positionHandler.c src/scanner/scanner.c src/scanner/scanner_io.c src/frame/frame.c src/presence/presence.c
	$(CC) $(CFLAGS) src/main.c startup/startup_stm32f407xx.s src/drivers/uart/uart.c src/drivers/timers/timer.c src/drivers/gpio/gpio.c src/drivers/sonar/sonar.c src/drivers/exti/exti.c src/drivers/pwm/pwm.c src/heartbeatHandler/heartbeatHandler.c src/positionHandler/positionHandler.c src/scanner/scanner.c src/scanner/scanner_io.c src/frame/frame.c src/presence/presence.c -o firmware.elf

# Host tests: built with the Mac's compiler, not the ARM one (needs CppUTest).
HOST_CC = cc
HOST_CXX = c++
CPPUTEST = /usr/local/opt/cpputest

# Firmware modules with no register access, so they build and run on the Mac
TEST_SRCS = src/scanner/scanner.c src/frame/frame.c src/presence/presence.c
TEST_OBJS = $(patsubst src/%.c,build/%.o,$(TEST_SRCS))

build/%.o: src/%.c
	mkdir -p $(@D)
	$(HOST_CC) -Wall -MMD -MP -Isrc -c $< -o $@

# Rebuild an object when a header it includes changes (macros like SCANNER_*_MS live in headers)
-include $(TEST_OBJS:.o=.d)

test: $(TEST_OBJS)
	$(HOST_CXX) -std=c++17 -Wall -Isrc -I$(CPPUTEST)/include spec/*.cpp $(TEST_OBJS) -L$(CPPUTEST)/lib -lCppUTest -lCppUTestExt -o build/tests
	./build/tests

.PHONY: test

firmware.bin: firmware.elf
	arm-none-eabi-objcopy -O binary firmware.elf firmware.bin

# USB DFU, no ST-Link needed. First put the pill in bootloader mode:
# hold BOOT0, tap NRST, release BOOT0.
flash-dfu: firmware.bin
	dfu-util -a 0 -s 0x08000000:leave -D firmware.bin

clean:
	rm -f firmware.elf firmware.bin
	rm -rf build