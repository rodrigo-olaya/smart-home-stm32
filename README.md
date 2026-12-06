# smart-home-stm32
Smart Home on a WeAct Black Pill V3.1 (STM32F411CEU6).

## Build and flash

Needs `arm-none-eabi-gcc` and `dfu-util`. Flashing is over USB-C, no ST-Link needed.

Put the board in bootloader mode: hold BOOT0, tap NRST, release BOOT0. Then:

```
make clean && make flash-dfu
```

## Run tests

Host tests that run on the Mac, no board needed. Requires CppUTest:

```
brew install cpputest
make test
```

Tests are in `spec/`. If CppUTest isn't under `/usr/local/opt/cpputest`, pass its path:

```
make test CPPUTEST="$(brew --prefix cpputest)"
```

`make test` fails until `src/scanner/scanner.h` and `scanner.c` exist.
