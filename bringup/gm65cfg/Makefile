CC = arm-none-eabi-gcc

CFLAGS = -mcpu=cortex-m4 \
-mthumb \
-ffreestanding \
-nostdlib \
-nostartfiles \
-T stm32f411ce.ld \
-g

gm65cfg.elf: main.c startup.s stm32f411ce.ld
	$(CC) $(CFLAGS) main.c startup.s -o gm65cfg.elf

# ST-Link V2 wired to the Black Pill's SWD header (3V3, GND, SWDIO, SWCLK)
flash: gm65cfg.elf
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program gm65cfg.elf verify reset exit"

gm65cfg.bin: gm65cfg.elf
	arm-none-eabi-objcopy -O binary gm65cfg.elf gm65cfg.bin

# USB DFU, no ST-Link needed. First put the pill in bootloader mode:
# hold BOOT0, tap NRST, release BOOT0 (or hold BOOT0 while plugging in USB).
flash-dfu: gm65cfg.bin
	dfu-util -a 0 -s 0x08000000:leave -D gm65cfg.bin

clean:
	rm -f gm65cfg.elf gm65cfg.bin
