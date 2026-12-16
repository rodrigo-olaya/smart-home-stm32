CC = arm-none-eabi-gcc

CFLAGS = -mcpu=cortex-m4 \
-mthumb \
-ffreestanding \
-nostdlib \
-nostartfiles \
-T stm32f411ce.ld \
-g

encoder.elf: main.c startup.s stm32f411ce.ld
	$(CC) $(CFLAGS) main.c startup.s -o encoder.elf

# ST-Link V2 wired to the Black Pill's SWD header (3V3, GND, SWDIO, SWCLK)
flash: encoder.elf
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program encoder.elf verify reset exit"

encoder.bin: encoder.elf
	arm-none-eabi-objcopy -O binary encoder.elf encoder.bin

# USB DFU, no ST-Link needed. First put the pill in bootloader mode:
# hold BOOT0, tap NRST, release BOOT0 (or hold BOOT0 while plugging in USB).
flash-dfu: encoder.bin
	dfu-util -a 0 -s 0x08000000:leave -D encoder.bin

clean:
	rm -f encoder.elf encoder.bin
