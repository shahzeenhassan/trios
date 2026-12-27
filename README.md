# TriOS

A small 64-bit operating system written from scratch that opens Windows `.exe`, Android `.apk` and macOS `.dmg` files. It contains no Wine, Linux, Android or emulator code: the boot loader, kernel, desktop, file-format readers, Dalvik interpreter and the Windows/Android/Mac functions are all in this folder.

## Download

Ready-to-use disc images are in [`release/`](release/): `trios.iso` for 64-bit machines, `trios-32.iso` for 32-bit ones.

## Two versions

| File | For | Runs |
|---|---|---|
| `trios.iso` | 64-bit PCs and virtual machines | 64-bit `.exe`, `.apk`, `.dmg` with 64-bit Intel Mac programs |
| `trios-32.iso` | 32-bit ones (Pentium 4 or newer); also starts on 64-bit ones | 32-bit `.exe`, `.apk`; opens `.dmg` files but cannot run the Mac programs inside |

Both have the browser. An `.exe` must match the version: 32-bit programs on 32-bit TriOS, 64-bit on 64-bit. The table further down describes the 64-bit version.

## Start it

- **QEMU:** `qemu-system-x86_64 -m 512 -cdrom trios.iso`
- **VirtualBox:** new machine, type *Other/Unknown (64-bit)*, 512 MB memory, EFI off, pointing device *PS/2 Mouse*, network attached to *NAT* (for the browser), `trios.iso` as the CD. For `trios.iso` the version must say 64-bit; for `trios-32.iso` choose *Other/Unknown*.
- **A real PC:** write `trios.iso` to a USB stick as a raw image. The PC needs legacy BIOS boot (CSM). There are no USB drivers, so keyboard and mouse only work if the BIOS emulates PS/2.

It needs at least 128 MB of memory (512 MB is better) and a screen mode of at least 800x600 in 24 or 32-bit colour. Tested in QEMU only.

## Add your own programs

Put them in `files/` (64-bit) or `files32/` (32-bit), then run one of these (Python 3 only, works on any system):

    python3 tools/mkiso.py build/64/boot.bin build/64/kernel.bin release/trios.iso files
    python3 tools/mkiso.py build/32/boot.bin build/32/kernel.bin release/trios-32.iso files32

`./build.sh` rebuilds everything from source on Linux (needs gcc with 32-bit support, nasm, binutils, python3).

## What runs

Programs run only if every system function they call exists in TriOS. When one is missing, TriOS says which.

| | Works | Does not |
|---|---|---|
| `.exe` | 64-bit console and simple window programs (C runtime, kernel32, user32, gdi32 subsets) | 32-bit, .NET, DirectX/OpenGL, installers, threads, C++ exceptions, networking, sound |
| `.apk` | Java apps: XML layouts, lists, grids, spinners, dialogs, menus, settings screens, fragments, Canvas drawing, pictures, threads, timers, reflection, SQLite databases (including Room), content providers, zip and gzip files. 24 of 30 tested F-Droid apps open | Native `.so` code (most big games, e.g. Geometry Dash), OpenGL, WebView, full-text search and window functions in SQL, annotations, AppCompat/Compose/Play Services, sound, networking |
| `.dmg` | HFS+ images (raw, zlib, bzip2, ADC); Intel command-line programs and simple AppKit apps built in code | APFS, LZFSE/LZMA images, Apple Silicon-only programs, `.nib`/storyboard interfaces, Swift, most frameworks |

Files are held in memory: anything a program saves is gone after power-off.

## Browser

Handles http and https (TLS 1.2 and 1.3), HTML with CSS (blocks, floats, flex, grid, tables), PNG/JPEG/GIF pictures, forms, cookies, logins, redirects, compressed pages and downloads to the desktop. Site certificates are checked against Mozilla's authority list (`kernel/roots.bin`, made by `tools/mkroots.py`); a site that fails the check cannot be opened. Revoked certificates are not detected.

Not supported: JavaScript, video, sound, WebP/SVG pictures, web fonts, Arabic/Hebrew/Asian text, page encodings other than UTF-8 and Latin-1, file uploads. Cookies and downloads are lost at power-off.

Network cards that work: Intel PRO/1000, AMD PCnet, Realtek 8139, NE2000 (Realtek 8029) and legacy virtio.

## Layout

| Path | Contents |
|---|---|
| `boot/boot.asm` | Boot loader for CD and USB/disk |
| `kernel/cpu.c`, `entry.asm`, `entry32.asm` | Memory protection, tasks, interrupts, keyboard, mouse, clock |
| `kernel/wm.c`, `gfx.c` | Desktop, windows, consoles, drawing |
| `kernel/net.c`, `tls.c`, `crypto.c` | Network cards, TCP/IP, TLS, certificate checking |
| `kernel/browser.c`, `image.c` | Web browser and picture decoders |
| `kernel/libc.c` | C library used by `.exe` and Mac programs |
| `kernel/exe.c` | PE loader and Windows functions |
| `kernel/dmg.c`, `mac.c` | Disk images, HFS+, Mach-O loader, Objective-C runtime, AppKit subset |
| `kernel/apk.c`, `dex.c`, `android.c` | APK reader, Dalvik interpreter, core Java and Android classes in C |
| `framework/*.txt` | TriOS's own Java and Android library (built into `kernel/framework.dex` by `framework/build.sh`) |
| `framework/sql_engine.txt` | TriOS's own SQL database engine, used by Android's `SQLiteDatabase`; it also reads database files made by SQLite |
| `samples/`, `tests/` | Source of the demo apps and the conformance programs |

To support more programs, add functions to the tables at the end of `exe.c`, `mac.c` and `android.c`, or to the Java library in `framework/`. `python3 -I tools/apkcheck.py app.apk` lists what an app needs that TriOS lacks.

Rebuilding `kernel/framework.dex` needs a JDK, Android's `android.jar` and `r8.jar`: `ANDROID_JAR=... R8_JAR=... framework/build.sh`. The built file is checked in, so `build.sh` alone does not need them.
