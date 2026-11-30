# MSU-1 soundtrack packs

The audio-pack mixer reads standard MSU-1 `.pcm` recordings directly. No WAV
conversion or patched ROM is required. This is soundtrack-file compatibility,
not emulation of MSU-1 registers or the `.msu` data/video device.

## Import an existing pack

Unpack your own recordings into a directory, then run on the development computer:

```sh
python3 game/ct/tools/import_msu1.py /path/to/chrono-pack
```

If several filename prefixes exist, select one with `--prefix chrono_msu1`.
For example, `chrono_msu1-24.pcm` maps to game song 24 (hexadecimal `0x18`).
The importer writes `pack.toml` next to the recordings, validates the files before
writing, and refuses to overwrite an existing manifest. It does not copy audio.
Enable this directory through the normal asset-pack settings; see
[ASSET-PACKS.md](ASSET-PACKS.md#music-audio-packs).

The default `chrono-trigger` profile maps tracks 1-83 to the same game song IDs.
It disables looping for the one-shot tracks identified by the
[Chrono Trigger MSU music driver](https://github.com/qwertymodo/ChronoTrigger-MSU1/blob/master/chrono_msu1_music.asm).
Track 84 is a patch-specific attract theme, and tracks 100 onward may contain video
audio. They are excluded: the unpatched game's audio events do not implement those
patch-specific triggers. The original game's theme continues to map to track 24.
Custom packs may require manual `[[music]]` mapping. The explicit `--profile identity`
option maps tracks 1-255 directly and loops them all; use it only when those IDs and
loop policies are appropriate for the game.

## Manual mapping and loop overrides

```toml
[[music]]
song = 0x18
file = "chrono_msu1-24.pcm"
loop = true
# Omit loop_start to use the PCM header; an explicit 0 overrides it.
# loop_start = 0
volume = 0.8
```

`loop = false` plays a jingle once. Fades, pack priority, streaming resampling and
music/SFX separation use the existing audio-pack pipeline. Missing or invalid files
leave the console soundtrack enabled. The loader requires the eight-byte `MSU1`
header, complete nonempty stereo frames, and a loop position inside the recording.
Headerless raw PCM is rejected. The on-disk layout follows the
[bsnes implementation](https://github.com/devinacker/bsnes-plus/blob/master/bsnes/snes/chip/msu1/msu1.cpp):
44.1 kHz signed 16-bit little-endian stereo, with a 32-bit loop position in frames.

The existing pack limitations still apply: loading a save state stops replacement
audio until the next game song event; mixed SPC echo is disabled while replacement
music plays; script timing still follows the original game. Long replacement songs
may not align with original ending/cutscene timing. No ending synchronization,
video playback, or patch-specific pause/resume semantics are added here.

## Native PS5 installation and validation

Synthetic tests cover intro-versus-loop playback, explicit loop override, one-shot
playback, stereo polarity, fades, a one-frame loop, bad headers, truncated data,
invalid loop offsets, missing files, and unchanged original audio on failure.
The importer has independent temporary-directory tests. Audio recordings and ROMs
are not included in the repository.

This integration is based on the existing native `ps5/v1.0` port. Its HD-2D
title is **PPSA28361**; build instructions are in [PS5.md](PS5.md). The published
CT5 1.0 binary predates these changes and does **not** acquire PCM support merely
by copying a pack. A newly compiled executable from this branch is required.

For a pack with a manifest, copy its `pack.toml` and all `.pcm` tracks into
the `MSU` folder beside the game's `eboot.bin`:

```
PPSA28361/
  eboot.bin
  MSU/
    pack.toml
    chrono_msu1-1.pcm
    chrono_msu1-2.pcm
    ...
```

The native PS5 build detects `MSU/` at startup. If it contains
`chrono_msu-N.pcm` or `chrono_msu1-N.pcm` files, the game maps tracks 1-83 automatically; a
`pack.toml` is optional. There is no need to enable it in **Packs**. You can
extract the ZIP on the PS5 with a homebrew file manager that supports ZIP
archives. If the installed title folder is writable, use `PPSA28361/MSU/`;
for a mounted read-only image, use `/data/ct-recomp/MSU/` or
`/mnt/usb0/ct-recomp/MSU/`. No PC-side converter, ROM patch or `.msu` file is
required. The writable `/data/ct-recomp/MSU/` folder is created by the game
on its first launch if it does not already exist.

The `ChronoTrigger_MSU1.zip` patch archive previously provided is not a
ready-to-play music pack. It contains IPS patches and Windows conversion
tools, but no PCM tracks or source FLAC album. The separate near-1-GB archive
was not attached here, so its filenames and contents have not been inspected.
The screenshot supplied later confirms `chrono_msu-N.pcm` names, also supported.
The actual PCM headers and contents have not been provided for validation.

PCM streaming uses the title's existing `fseek`/`ftell` imports, with a compile-time
check for 64-bit offsets. This avoids introducing additional libc imports just
for MSU-1. The native executable and real audio timing still require validation;
see [PS5-INTEGRATION.md](PS5-INTEGRATION.md) for the native build and hardware-test status.
After producing a runnable build, validate:

1. Boot and ordinary gameplay with no pack, then with the same save and a pack.
2. Song IDs in `--music-log`, room changes, battle music, victory jingles and fades.
3. Effects during music playback, repeated loops, pause, load and resume behavior.
4. Missing tracks reverting to original music without losing effects.
5. Intro, bed scene, dialogue opening, room transitions and world flyover with HD-2D.
6. Stable audio and frame pacing during an extended gameplay session.

Real Chrono Trigger recordings, event timing, and PS5 performance remain to be
verified with the user's ROM, pack and device.

## MSU-CAM-r5 update (2026-11-28)

The PS5 loader scans all roots, in order: `/data/ct-recomp/MSU`, the program's
`MSU`, `/app0/MSU`, `/mnt/usb0/ct-recomp/MSU`, `/mnt/usb1/ct-recomp/MSU`.
Duplicate paths are removed; earlier roots win duplicate song IDs, while later
roots fill gaps. Empty folders and empty/art-only manifests no longer hide PCM
files. Common `chrono_msu-N.pcm` and `chrono_msu1-N.pcm` names are opened directly
as well as through directory enumeration; other PREFIX-N names use enumeration.
This is a fallback for native enumeration failures, not a confirmed diagnosis
of the user's device. Files must be extracted, directly inside MSU.

The Audio menu shows loaded/rejected counts and the first automatically loaded
PCM directory. Decoder failure details go to `ct-recomp.log`. Rescanning stops
current replacement audio; it resumes at the next game song event. Without an
available replacement, original console music remains enabled.

The Look menu now has **Ativar diorama 3D**. It saves the HD-2D renderer and the
3D preset, enabling camera controls immediately if GL is already active, or
after restarting from the original renderer. The renderer status distinguishes
plain/HD-2D/3D, a pending restart and OpenGL initialization failure. The scene
safety fallback to 2D remains active. A failure on the actual PS5 still needs
its `ct-recomp.log`; this package does not claim hardware validation.

Regression tests include discovery with opendir forcibly failing, the exact
screenshot filenames, generic prefixes/uppercase extension, empty earlier root,
art-only manifest, root priority, malformed PCM diagnostics, looping, one-shots,
and clearing diagnostics on unload/reload.
