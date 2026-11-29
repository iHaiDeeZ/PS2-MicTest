<p align="center">
  <img src="docs/images/banner.png" alt="Mic Test, a USB microphone tester for the PlayStation 2" width="100%">
</p>

<p align="center">
  <a href="https://github.com/iHaiDeeZ/PS2-MicTest/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/iHaiDeeZ/PS2-MicTest?label=release&color=9b7bff"></a>
  <img alt="PS2 homebrew" src="https://img.shields.io/badge/PS2-homebrew-1f5fd6">
  <img alt="USB audio" src="https://img.shields.io/badge/USB-audio%20class-48e0ff">
  <a href="LICENSE"><img alt="MIT" src="https://img.shields.io/badge/license-MIT-ff8ad4"></a>
</p>

<h3 align="center">Is your microphone reaching the game? Plug it in and find out.</h3>

<p align="center">
  <a href="https://github.com/iHaiDeeZ/PS2-MicTest/releases/latest"><b>⬇ Get the latest release</b></a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#the-screen">The screen</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="#thanks">Thanks</a>
</p>

---

## Overview

Mic Test is a small PlayStation 2 program that checks a USB microphone the way PS2 games use one:
SingStar's microphones, the Logitech USB headset of *Life Line* and *SOCOM*, karaoke mics, or the
emulated microphone of an emulator. It finds the microphone, sets it up like a game does, shows how
loud the sound coming in is and draws its waveform, and plays it back through the TV so you can hear
exactly what the game would get.

It was made to test the microphone in **[DawnStation](https://github.com/iHaiDeeZ/DawnStation)**'s
PCSX2 core on the PS4, where the PS4's own microphone (a headset on the controller, or a USB mic)
stands in for the PS2's USB one. It runs on anything that runs PS2 discs: a real PS2, PCSX2, or
DawnStation.

## Highlights

**Finds the microphone**
- Its own USB driver looks for any USB audio device with a sound input and shows its vendor and
  product IDs, the sample rates it offers, its channels and its packet size.
- It sets the device up the way a game does: picks the mono input, then asks for 48 kHz (or 16 kHz,
  or the device's first rate).
- Unplug the mic and plug it back in: the program notices and sets it up again.

**Shows what comes in**
- A level meter in dB with a peak hold, the peak and RMS values, and a waveform of the newest
  samples, updated ten times a second.
- Counters for USB transfers, errors and empty transfers, so a microphone that is set up but sends
  silence is easy to tell apart from one that isn't there.

**Lets you hear it**
- Loopback: everything the microphone captures plays on the TV, about 0.1-0.2 s late.
- **Cross** turns the loopback off and on, for when the mic can hear the TV.

## Getting started

**You need:** a PS2 with a USB microphone, PCSX2, or DawnStation on a jailbroken PS4. The release
has a disc image ready to boot.

1. Download **`MicTest-v00.03.zip`** from the [latest release](https://github.com/iHaiDeeZ/PS2-MicTest/releases/latest) and unzip it:
   **`Mic Test.iso`** (the disc), **`Mic Test.ini`** (DawnStation's settings for it) and **`mictest.elf`**
   (the program on its own).
2. Start it the way you start any PS2 disc image:
   - **DawnStation (PS4):** copy it to `/data/dawn/games/` and start it on **Core 77 (PCSX2)**.
     Copy **`Mic Test.ini`** to `/data/PCSX2/settings/`: it plugs the emulated
     SingStar microphone into USB port 1 for this disc, on the PS4's microphone.
   - **PCSX2:** in the game's settings, set **USB Port 1** to **Singstar** (or **Logitech USB
     Headset**) and choose your microphone.
   - **A real PS2:** burn it to a CD or load **`mictest.elf`** from a launcher, with the
     microphone in a USB port.
3. Talk, sing or play some music into the microphone. The level bar and the waveform should move,
   and you should hear the sound on the TV.

> **Tip:** the PS4's microphone captures at 16 kHz, so in DawnStation the loopback sounds like a
> phone call: clear voice, no high treble. That's the PS4's microphone, not a fault.

## Controls

| Button | What it does |
| --- | --- |
| **Cross** | Loopback on / off (it starts on) |

The program has no menu: it just runs. Reset the console or close the emulator to leave it.

## The screen

| Line | What it tells you |
| --- | --- |
| **State** | *waiting for a USB microphone*, *setting the microphone up*, *STREAMING*, *SET UP FAILED* or *unplugged* |
| **USB devices seen** | How many USB devices the driver was offered, and how many had a sound input |
| **Device** | The microphone's vendor:product IDs, the interface and setting in use, channels, bits, endpoint |
| **Rates** | The rates the device offers, the one asked for, and the size of its packets |
| **Set-up step** | Only when a step failed: 1 configuration, 2 interface, 3 sample rate, 4 pipe, 5 transfer |
| **Transfers** | USB transfers finished, errors, and empty ones (no sound data) |
| **Samples** | Sound samples received so far, and since the last update |
| **LEVEL** | The loudest sample of the last tenth of a second, in dB; the bar's `|` is the 1.5 s peak hold |
| **LOOPBACK** | Whether playback is on, and how many samples were played or dropped |
| **audsrv** | The playback side: bytes waiting to be played, the last chunk accepted, the rate |

In PCSX2 and DawnStation, turning on the EE and IOP console logs puts the program's own messages
(`mictest:` and `mictest-ee:` lines) in the emulator's log as well. The DawnStation settings file in
the release turns them on.

## FAQ

**The state stays at "waiting for a USB microphone".**
No USB audio device was found. On a PS2, check the microphone is in a USB port before the program
starts. In PCSX2, check USB Port 1 has a microphone device. In DawnStation, check `Mic Test.ini` is
in `/data/PCSX2/settings/` and that the disc is started on Core 77: the PS2 cores DawnStation
borrows from Sony's PS2 Classics have no USB emulation.

**It's streaming and the transfers go up, but the level bar doesn't move.**
The microphone is set up but sends silence. "Empty" going up means it isn't sending any data at
all. In an emulator, check the right input device is chosen and that the host lets the emulator use
the microphone.

**I see the level move but hear nothing.**
Check the TV volume and that LOOPBACK says ON (press Cross). The **audsrv** line shows whether the
PS2's sound output took the audio.

**Will my game work if this works?**
This program asks for the microphone the same way games do, so if it streams here, the USB path is
working. Some games only accept certain microphones (SingStar wants SingStar's own, for example);
in an emulator, pick the device type the game expects.

## Good to know

- Tested in DawnStation's Core 77 (PCSX2) on a PS4 Pro, with the controller's headset and a USB
  microphone, minutes at a time with nothing dropped. Not yet tested on a real PS2 or on PCSX2 for
  the PC: reports are welcome.
- Only the first USB audio device found is used.
- Stereo microphones are read from their left channel.

## Building

With the [ps2dev](https://github.com/ps2dev/ps2dev) toolchain (v2.0.0) installed and
[pycdlib](https://github.com/clalancette/pycdlib) for the disc image:

```sh
MICTEST_VERSION=00.03 ./build.sh
```

`iop/` is the USB driver (an IOP module), `ee/` the program, and `make-iso.py` writes
`out/Mic Test.iso`. `build.sh` looks for the toolchain in `~/ps2dev` and for pycdlib in
`~/ps2dev/isovenv`; set `PS2DEV` and `PS2SDK` if yours is elsewhere.

## Thanks

- **[ps2dev / ps2sdk](https://github.com/ps2dev/ps2sdk)**: the toolchain, the USB driver (`usbd`),
  the sound server (`audsrv`) and the pad library this program is built on.
- **[PCSX2](https://github.com/PCSX2/pcsx2)**: its emulated SingStar microphone made it possible
  to test without a PS2.

## License and disclaimer

Mic Test is released under the [MIT License](LICENSE). The ps2sdk modules built into it (`usbd.irx`,
`audsrv.irx`) are under ps2sdk's own license (AFL 2.0).

This project is not affiliated with, endorsed by or connected to Sony Interactive Entertainment,
Logitech or any game publisher. "PlayStation" and "PS2" are trademarks of Sony Interactive
Entertainment; SingStar, Life Line and SOCOM are trademarks of their owners. Nothing copyrighted is
included: no BIOS, games or game files.
