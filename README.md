# PS2 Virtual Keyboard

A native virtual Keyboard for the **Sony PlayStation 2**, developed in C using PS2SDK.

An interactive on-screen keyboard featuring a Liquid Glass-inspired visual design, controlled entirely through a DualShock controller.

## Screenshot

<p align="center">
  <img src="screenshots/virtual-keyboard-ps2.png" alt="PS2 Virtual Keyboard" width="850">
</p>

## Features

- 57 virtual keys.
- Complete alphanumeric keyboard layout.
- CAPS, SHIFT, CTRL, ALT, WIN, TAB, SPACE, BACKSPACE and ENTER.
- On-screen text input.
- D-Pad navigation.
- Visual feedback for selected keys.
- Liquid Glass-inspired interface.
- Native PlayStation 2 graphics rendering.
- 640 × 448 internal screen resolution.

## Controls

| DualShock Controller | Action |
|---|---|
| D-Pad | Navigate between keys |
| X | Select a key |
| O | Delete the last character |

## Requirements

- PlayStation 2 SDK (PS2SDK).
- MIPS R5900 PS2 toolchain.
- GNU Make.

## Build

Clone the repository:

```bash
git clone YOUR_REPOSITORY_URL
cd ps2-virtual-keyboard
```

Compile:

```bash
make
```

Clean rebuild:

```bash
make clean
make -B
```

Generated executable: `teclado-virtual-test.elf`.

## Project Status

This is an independent PlayStation 2 virtual keyboard prototype.

Currently implemented:
- Keyboard rendering.
- Controller navigation.
- Key selection.
- Local text input and deletion.
- Visual feedback for selected keys.

CTRL, ALT and WIN currently provide visual state feedback only.

Communication with a PC and remote keyboard input are not implemented yet.

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE).
