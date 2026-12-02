# CE_app_tools

One-file installers for TI-84 Plus CE flash apps built with the [CE C toolchain](https://github.com/CE-Programming/toolchain). A user sends one program, runs it once, and the app is in the apps menu. Running it again says the app is already installed, and a newer installer replaces the old app.

The flash unlock comes from [CE-Programming/app_tools](https://github.com/CE-Programming/app_tools), which installs an app from a program plus appvar parts.

## Use it in an app

Build the app with `APPLICATION = YES`, name the installer program with `PROGRAM`, and include `app.mk` after the toolchain makefile:

```make
NAME = Brainfck
PROGRAM = BRAINFCK
APPLICATION = YES
APPLICATION_DESCRIPTION = "Brainfuck IDE"
APP_TOOLS ?= ../CE_app_tools

include $(shell cedev-config --makefile)
include $(APP_TOOLS)/app.mk
```

`make` then builds `bin/NAME.8ek` and the installer `bin/PROGRAM.8xp`. Publish only the `.8xp`. The build needs `python3`, and its files go to `installer/obj/PROGRAM/` in this folder.

## What the installer holds

| Part | What it is |
| --- | --- |
| Installer code | About 3 KB: unpack, relocate, flash write |
| `APPINST` header | `APPINST`, format byte `1`, packed size (3 bytes, little endian) |
| Packed app | The app from the `.8ek`, zx7 compressed |

`installer/pack.py` takes the app out of the `.8ek` and cuts the zeroed BSS that convbin pads it with: `.data` and `.bss` share one load segment, so the image would carry every BSS byte. It also fixes the header sizes and the init data size. The app must fit in 76,797 bytes, the bottom half of VRAM, where the installer unpacks it. zx7 is used because the stock v15 convbin hangs on zx0 at this size.

## Installing

`appinst_install` in `src/install.c`:

1. Unpacks the app into VRAM with a bounded zx7 decoder that refuses broken or hostile data.
2. Checks the boot code's flash unlock. Calculators where it doesn't match get a message instead.
3. Relocates the app for the address of an installed copy and compares. The same bytes means already installed.
4. Places the app below the last app in the chain, refuses when an archived variable sits in those pages or the page below, relocates it, writes it with its 3 byte size and reads it back.
5. Deletes the older copy with `_DeleteApp`, only after the new one is verified. The OS marks it and frees the space when it garbage collects.

`appinst_find_app` finds a live app by name. The OS routine at `0x021100` also returns deleted apps.

## Installing from another program

A program such as a package manager can install apps from installers it downloaded. Add `src/image.c`, `src/install.c` and `src/flash.s` to its sources and `-I$(APP_TOOLS)/src` to `CFLAGS`, then call `appinst_find` on the installer's bytes and `appinst_install` on the result. It overwrites the bottom half of VRAM, so redraw after. An app may replace itself this way if it quits right after, before anything can garbage collect.

## Tests

```sh
make -C tests/host
```

It needs `clang`, `python3` and `convbin`, and runs the decoder, header and relocation tests with ASan and UBSan.

## License

GPL-3.0. See `LICENSE`.
