# CHIP-8 Emulator (Classic)

A classic CHIP-8 emulator in C++ with a terminal renderer. The core is designed to be frontend-agnostic so you can swap the renderer for SDL2 later.

## Build

```bash
make
```

## Run

```bash
./chip8 /home/sunay/chip8-emu/roms/IBM.ch8
```

## How It Works

### Architecture Overview
The emulator is split into two layers:

1. **Core CPU + memory** (`Chip8` class): fetches, decodes, and executes opcodes, owns memory, registers, timers, and the framebuffer.
2. **Frontend loop** (main): drives timing, renders the framebuffer, and later will provide keyboard input.

This separation keeps CPU logic independent of any specific renderer or input system.

### Memory Map and State
The core stores classic CHIP-8 state:

- **Memory**: 4096 bytes
- **Registers**: V0 to VF
- **Index register**: I
- **Program counter**: PC (starts at 0x200)
- **Stack**: 16 entries, with stack pointer SP
- **Timers**: delay and sound (60 Hz)
- **Display**: 64x32 framebuffer
- **Keypad**: 16 keys

The fontset (sprites for digits 0-F) is loaded at address 0x000. ROMs are loaded at 0x200.

### CPU Cycle
Each CPU cycle does three steps:

1. **Fetch**: read 2 bytes from memory at PC
2. **Decode**: split opcode into fields (nnn, kk, x, y, n)
3. **Execute**: run the instruction and update state

After fetch, the PC advances by 2 bytes. Some instructions (jumps, calls, skips) adjust PC further.

### Timers
The delay and sound timers tick at 60 Hz regardless of CPU speed. The main loop runs them on a separate time interval so timing stays stable.

### Display
The framebuffer is a 64x32 array of 0/1 pixels. The draw opcode (`Dxyn`) XORs sprite bits onto the buffer and sets VF on collision. The frontend renders the buffer when the CPU sets a draw flag.

### Input
Key input is represented by a 16-key keypad. The core exposes `set_key()` to update key state. The current frontend does not wire keyboard input yet, so key-driven games will wait for input.

### Known Quirks and Config
CHIP-8 has historical differences between interpreters. The emulator exposes a small config:

- `shift_uses_vy`: if true, `8xy6` and `8xyE` use Vy as the source (legacy behavior)
- `increment_i_on_fx55_fx65`: if true, `Fx55` and `Fx65` increment I after the copy

These are disabled by default to match common modern behavior.

## Project Layout

- [include/chip8.h](include/chip8.h): core CPU interface and config
- [src/chip8.cpp](src/chip8.cpp): opcode implementation
- [src/main.cpp](src/main.cpp): terminal renderer and timing loop

## Current Limitations

- No SDL2 frontend yet
- No keyboard input in the terminal renderer
- No audio output (sound timer is updated but not played)

## Next Steps

- Add keyboard input and map keys to the CHIP-8 keypad
- Replace the terminal renderer with SDL2
- Add a debug mode for stepping or opcode tracing
