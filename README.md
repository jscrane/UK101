# UK101

[UK101](https://en.wikipedia.org/wiki/Compukit_UK101) Hardware emulator on 
ESP8266 / ESP32 / Pico with Arduino.

See blog [article](http://programmablehardware.blogspot.ie/2014/08/retrocomputer-resurrection.html).

## Software

- [6502 Emulation](https://github.com/jscrane/r65emu) library
- [uC-Makefile](https://github.com/jscrane/uC-Makefile)
- [PS2KeyRaw](https://github.com/techpaul/PS2KeyRaw)

## Hardware

- See the [6502 Emulation](https://github.com/jscrane/r65emu) library's
  hardware requirements and wiring.
- See _config.h_ for configuration options.
- This emulation requires a PS/2 keyboard.

## Firmware

Some of the function keys on the PS/2 keyboard control the machine's inner workings:
- F1: full reset (cpu, keyboard, SD card, etc.)
- F2: advance to next file on current device
- Ctrl-F2: rewind current device
- F4: select device for current file (`Tape`, `A:`, `B:`, `C:`, `D:`)
- F5: change display resolution: 
  - 40x30, 40x15, 45x30, 45x32, 45x16 (on UK101)
  - 32x30, 32x32 (on Superboard)
- F6: checkpoint to existing file (default `xxx.chk`)
- Shift-F6: checkpoint to new file
- F7: restore from checkpoint (select image with F2)
- F8: toggle monitor rom
- F9: toggle ACIA "sound"
- F10: toggle CPU speed (1<->2MHz)
- Shift-F10: display current estimate of CPU speed
- Ctrl-F10: toggle CPU debugging on serial port (if compiled to enable it)

Filename filtering:
- `Tape` reports only `.bas`, `.ceg` and `.m02` files
- `A:`, `B:`, `C:`, `D:` report only `.img` and `.65d` disk images

## Keyboard

- Some keys on the Numeric Keypad have special mappings:
  - NUM: ^E, 0: ^Q
  - 2: ^F, 4: ^A, 6: ^D, 8: ^S
  - /, *, -, +
