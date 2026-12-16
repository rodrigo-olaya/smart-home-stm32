CC = arm-none-eabi-gcc

CFLAGS = -mcpu=cortex-m4 \
-mthumb \
-ffreestanding \
-nostdlib \
-nostartfiles \
-T stm32f411ce.ld \
-g

oled.elf: main.c startup.s stm32f411ce.ld
	$(CC) $(CFLAGS) main.c startup.s -o oled.elf

# ST-Link V2 wired to the Black Pill's SWD header (3V3, GND, SWDIO, SWCLK)
flash: oled.elf
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program oled.elf verify reset exit"

oled.bin: oled.elf
	arm-none-eabi-objcopy -O binary oled.elf oled.bin

# USB DFU, no ST-Link needed. First put the pill in bootloader mode:
# hold BOOT0, tap NRST, release BOOT0 (or hold BOOT0 while plugging in USB).
flash-dfu: oled.bin
	dfu-util -a 0 -s 0x08000000:leave -D oled.bin

clean:
	rm -f oled.elf oled.bin
