# UI preview

Draws firmware screens on the host (used on Linux so far) and saves them as PNG files. It compiles the real activities, themes,
fonts and FreeInkUI against small stubs of the hardware, so a picture matches the 1-bit panel pixel for pixel. Use it to
judge a layout, and to show it to someone, without a device.

It needs Python with the packages from `scripts/requirements.txt`, a C++20 compiler, `make`, and the
`freeink-sdk` submodule with its nested submodules.

```sh
python3 scripts/ui_preview/preview.py                      # every screen, German, Lyra, portrait
python3 scripts/ui_preview/preview.py reading-book         # only the screens whose name contains this
python3 scripts/ui_preview/preview.py --landscape --english
python3 scripts/ui_preview/preview.py --buttons            # X4 Classic: button hints, no touch
python3 scripts/ui_preview/preview.py --empty              # no recorded data; see also --no-clock and --theme
```

Pictures and a contact sheet (`sheet.png`) go to `scripts/ui_preview/build/out`, or to the directory given with `-o`.
The build directory is ignored by Git.

## Adding a screen

1. Add its source files to `APP_SRCS` in `Makefile`.
2. Add a `shot<...>()` line to `main()` in `main.cpp`. The optional function changes the state of the open screen, for
   example its scroll position.
3. Provide its data. `sample_data.cpp` replaces the session logs; add made-up data there, never a real log.
4. If it uses a part of the firmware that has no stub yet, add the few functions it calls to `stubs/`. A header there
   takes the place of the firmware header with the same path.

`stubs/CrossPointSettings.h` repeats some enums from `src/CrossPointSettings.h`; keep their values equal.

## Limits

The preview shows layout only. It does not run input handling, refresh modes, grayscale, memory limits or timing; those
still need the device.
