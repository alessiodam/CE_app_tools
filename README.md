# CE_app_tools

Installers for TI-84 Plus CE flash apps built with the [CE C toolchain](https://github.com/CE-Programming/toolchain). A user sends the installer program, and its appvar parts when the app is too big for one program, runs it once, and the app is in the apps menu. Running it again says the app is already installed, and a newer installer replaces the old app.

The flash unlock comes from [CE-Programming/app_tools](https://github.com/CE-Programming/app_tools), which installs an app from a program plus uncompressed appvar parts.

## Use it in an app

Add CE_app_tools to your app's repository as a submodule named `app_tools`, so the version you build with is pinned in your repository:

```sh
git submodule add https://github.com/alessiodam/CE_app_tools app_tools
```

Clone with `git clone --recursive`, or run `git submodule update --init` after cloning. In GitHub Actions, set `submodules: true` on `actions/checkout`.

Build the app with `APPLICATION = YES`, name the installer program with `PROGRAM`, and include `app.mk` after the toolchain makefile:

```make
NAME = Brainfck
PROGRAM = BRAINFCK
APPLICATION = YES
APPLICATION_DESCRIPTION = "Brainfuck IDE"
APP_TOOLS ?= app_tools

include $(shell cedev-config --makefile)
include $(APP_TOOLS)/app.mk
```

`make` builds `bin/NAME.8ek`, the installer `bin/PROGRAM.8xp`, and when the packed app doesn't fit in the program, the parts `bin/PARTS0.8xv`, `bin/PARTS1.8xv` and so on. Publish the `.8xp` and every part.

| Variable | Default | Meaning |
| --- | --- | --- |
| `APP_PARTS` | the first 6 characters of `PROGRAM` | Name of the parts, followed by the part number |
| `APP_INLINE_MAX` | 60000 | Bytes of packed app the program itself may hold. `0` puts everything in parts |

The build needs `python3`, and its files go to `installer/obj/PROGRAM/` in this folder.

## Format

`installer/pack.py` takes the app out of the `.8ek` and cuts the zeroed BSS that convbin pads it with: `.data` and `.bss` share one load segment, so the image would carry every BSS byte. It fixes the header sizes and the init data size to match. The image is then cut into chunks of 65536 bytes (the last one shorter), and each chunk is zx7 compressed on its own. The packed chunks form one byte stream that fills the program up to `APP_INLINE_MAX` and then parts of 65500 bytes, so the number of files only depends on the packed size, not on the chunk size. zx7 is used because the stock v15 convbin hangs on zx0 at these sizes.

The installer program holds its code, then the payload. All numbers are little endian.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 8 | `APPINST` and the format, `01` |
| 8 | 3 | Image size: the app in flash without its 3 byte size |
| 11 | 3 | Chunk size, `10000h` (older builds `8000h`; readers take any value up to 76800, the unpack buffer) |
| 14 | 1 | Number of parts, 0 to 99. 0 means one file |
| 15 | 8 | Part name prefix, padded with `00` (empty when there are no parts) |
| 23 | 3 | Bytes of the chunk stream that follow in the program |
| 26 | | The start of the chunk stream |

A part is an appvar named the prefix (at most 6 characters) plus its number in decimal: `ONEAPP0`, `ONEAPP1`, ... `ONEAPP98`. Its data is `APPPART`, the part number as one byte, then the next bytes of the chunk stream, at most 65500 bytes in all.

The chunk stream is the program's bytes, then part 0's, part 1's and so on. A chunk is its packed size (3 bytes), then the zx7 data, and it may be cut anywhere by the end of the program or of a part: readers read the stream byte by byte across those boundaries. Unpacked, every chunk is the chunk size except the last, and together they are the image size; nothing may follow the last chunk. The 8 byte magic occurs once in an installer (the installer code compares it in two pieces); a reader takes the first occurrence whose inline length fits. The first chunk starts with the app header `81 0F`, whose length field plus 266 is the image size; the app name is at image offset `103h` and the code starts at `100h` plus the 3 byte value at `112h`. The relocation table runs from `12Ah` to the code in 6 byte entries: an offset into the code and a value; the installer writes the value plus the code's flash address at that offset.

## Installing

`appinst_install` in `src/install.c`:

1. Unpacks every chunk once, with a bounded zx7 decoder that refuses broken or hostile data, to check the whole app and find every part before touching flash.
2. Checks the boot code's flash unlock. Calculators where it doesn't match get a message instead.
3. Relocates each chunk for the address of an installed copy and compares. The same bytes means already installed.
4. Places the app below the last app in the chain, refuses when an archived variable sits in those pages or the page below, and erases them.
5. Unpacks, relocates, writes and reads back each chunk in the bottom half of VRAM, then writes the 3 byte size.
6. Deletes the older copy with `_DeleteApp`, only after the new one is verified. The OS marks it and frees the space when it garbage collects.

The installer program first switches the LCD to 8 bits per pixel and converts the top half of the screen (the status bar and "Installing...") into it, so the bottom half of VRAM, where it unpacks, is never shown. It switches back before it prints the result. A program that installs apps itself, like a package manager, has to keep that half of VRAM off the screen in its own way (graphx's back buffer is there).

`appinst_find_app` finds a live app by name. The OS routine at `0x021100` also returns deleted apps.

## Installing from another program

A program such as a package manager can install apps from installers it downloaded. Add `src/image.c`, `src/install.c` and `src/flash.s` to its sources and `-I$(APP_TOOLS)/src` to `CFLAGS`, then call `appinst_find` on the installer's bytes and `appinst_install` on the result. It overwrites the bottom half of VRAM, so redraw after. An app may replace itself this way if it quits right after, before anything can garbage collect.

## Tests

```sh
make -C tests/host
```

It needs `clang`, `python3` and `convbin`, and runs the format, decoder and relocation tests with ASan and UBSan on `tests/fixtures`: `ONEAPP.8xp` (one file) and `multi/ONEAPP.8xp` with `multi/ONEAPP0.8xv` (`APP_INLINE_MAX=300`, so the chunk is cut between the program and the part), both built from `tests/fixtures/oneapp`.

## License

GPL-3.0. See `LICENSE`.
