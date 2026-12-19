# PS2 Virtual Keyboard

A standalone virtual keyboard developed in C for the PlayStation 2.

The project uses PS2SDK and renders an interactive on-screen keyboard controlled with a DualShock controller.

## Features

- 57 virtual keys.
- Four rows of alphanumeric keys.
- CAPS, SHIFT, CTRL, ALT, WIN, TAB, SPACE, BKSP and ENTER.
- Navigation using the D-Pad.
- Text input displayed on screen.
- Backspace support.
- Visual feedback for selected and active keys.
- 640x448 screen resolution.
- Native PlayStation 2 graphics rendering.

## Controls

| Controller | Action |
|------------|--------|
| D-Pad | Navigate between keys |
| X | Select a key |
| O | Delete the last character |

## Requirements

- PlayStation 2 SDK (PS2SDK)
- MIPS64R5900 PS2 toolchain
- GNU Make

## Build

Compile the project:

    make

Force a complete rebuild:

    make clean
    make -B

The generated executable is `teclado-virtual-test.elf`.

## Current Status

This is an independent virtual keyboard prototype.

Text input is currently handled locally on the PS2.

CTRL, ALT and WIN provide visual state feedback only.
Communication with a PC and remote keyboard input are not implemented yet.

## License

License to be defined.
