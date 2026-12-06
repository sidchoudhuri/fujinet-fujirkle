# Fujirkle

Fujirkle is a FujiNet-enabled push-your-luck dice game built with the MekkoGX retro build system. It runs on the Tandy Color Computer, MS-DOS, Atari 8-bit, Apple II, Coleco Adam, TRS-80 Model II, Intellivision, and the
Commodore 64 Ultimate.

## Features

- Launches from the FujiNet lobby into a table, or picks one itself
- Lobby username and last table kept in FujiNet appkeys
- Up to four local players sharing one system
- The same tune set on every platform, matched to the CoCo 3 reference; the
  Model II has only its bell

## Supported platforms

| Platform | Screen | Output |
| --- | --- | --- |
| CoCo 1/2 | 32x24 | `r2r/coco/fujirkle.dsk` (combined) |
| CoCo 3 | 40x25 | `r2r/coco/fujirkle.dsk` (combined) |
| MS-DOS | 40x25 | `r2r/msdos/fujirkle.img` |
| Atari 8-bit | 40x26 | `r2r/atari/fujirkle.atr` |
| Apple II | 40x24 | `r2r/apple2/fujirkle.po` |
| Coleco Adam | 32x24 | `r2r/adam/fujirkle.ddp` |
| TRS-80 Model II | 80x24 | `r2r/model2/fujirkle.imd` |
| Intellivision | 20x12 | `intv/fujirkle.rom` |
| C64 Ultimate / Ultimate 64 | 40x25 | `r2r/c64/fujirkle.prg` |

The game board uses one of two layouts, chosen by screen width rather than by
model. Forty or more columns get the split dice strip with button tiles (the
Model II spreads it across 80 with 7x3 dice); 32 columns get a tighter strip
with vertical button words.

## Requirements

- GNU Make
- `cmoc` and `decb` for CoCo
- Open Watcom (`wcc`) and `mtools` for MS-DOS
- `cl65` (cc65) for Atari, Apple II and the C64 (cc65 from git for the C64)
- z88dk (`zcc`) for Coleco Adam and TRS-80 Model II
- cpmtools and `raw2imd` for the Model II disk
- IntyBASIC and `as1600` for Intellivision
- `git`: the build clones and builds `fujinet-lib`

## Build commands

From the repository root:

```sh
make clean
make coco-dist
make msdos
make atari
make apple2
make adam
make model2
make -C intv
```

`coco-dist` builds both CoCo binaries onto one disk. It runs `make clean` first,
which removes the other platforms' output - build it before the others, or
rebuild them afterwards.

### Commodore 64 Ultimate

```sh
make c64 C64U=1               # -> r2r/c64/fujirkle.prg
make c64 C64U=1 C64U_DEBUG=1  # each request's result on the bottom row
```

For the Commodore 64 Ultimate and the Ultimate 64 / Ultimate-II+, with no
FujiNet: the game reaches the server through the Ultimate Command Interface's
network target (turn the Command Interface on in the Ultimate menu; on the C64
Ultimate it is under Memory & ROMs, on the others under C64 and Cartridge
Settings). On first start it asks for the server, or for a relay such as
[fujinet-uci-relay](https://github.com/sidchoudhuri/fujinet-uci-relay), which
also takes the game's HTTPS server, and keeps the answer, like the app keys,
in files on the disk it was loaded from. Copy `fujirkle.prg` to a disk image
(`c1541 -format fujirkle,fk d64 fujirkle.d64 -write r2r/c64/fujirkle.prg fujirkle`).

The board is the Atari's, drawn with its character set in multicolour text
mode (the Atari's 4 colour characters are the C64's multicolour ones), on the
25 row layout the 40 column screens share; the Atari's sounds play on the SID.
Joystick in port 2, or the cursor keys, SPACE or RETURN; RUN/STOP for the menu.
A build for a C64 with a real FujiNet (`make c64` alone) is not tested.

## Running the game

Boot the generated disk image on the target system. The combined CoCo disk
contains a loader that auto-detects the model and runs the correct binary. The
MS-DOS image carries an `AUTOEXEC.BAT` that launches the game. On the Model II,
run `FUJIRKLE` from the image's drive under Pickles & Trout CP/M.

## Local development

The client uses `https://fujirkle.carr-designs.com/` unless the lobby supplies a
server. Setting the debug flag in its prefs appkey to `0xFF` switches it to
`http://127.0.0.1:8080/`, where a local server can be started from the server
repository:

```sh
cd ~/servers/fujinet-game-system/fujirkle/server
go run .
```

`support/host/` compiles the shared game logic natively against stub graphics
that log every draw call, so a scripted sequence of polls can be inspected
without an emulator or a server:

```sh
./support/host/build.sh && ./support/host/fujirkle-host
```

## Server / Api details

### Endianness

The server defaults to little-endian values for 16 bit values. To request
big-endian from the server, define `QUERY_SUFFIX` as follows in
`src/[platform]/vars.h`:

```c
#define QUERY_SUFFIX "&be=1"
```

Only the CoCo is big-endian. Scores are carried as byte pairs and recombined
through `WIRE_WORD` in `src/misc.h`, which keys off `WIRE_BIG_ENDIAN` - asking
for the wrong order reads every score byte-swapped.

Please visit the server page for more information:

https://github.com/FujiNetWIFI/servers/tree/main/fujinet-game-system/fujirkle/server#readme

## License

This project is licensed under GPL v3.
