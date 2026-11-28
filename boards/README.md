# Board revisions

Waveshare sells two incompatible boards as "ESP32-S3-Touch-AMOLED-1.8". Each
one needs a different major version of Waveshare's board support package
(BSP), and one build can't include both. So you pick the revision when you
build:

| | Display | Touch (I²C) | BSP | Build dir | sdkconfig | Lock file |
|---|---|---|---|---|---|---|
| **v1** (default) | SH8601 | FT3168 (`0x38`) | `^1.1.4` | `build/` | `sdkconfig` | `dependencies.lock` |
| **v2** | CO5300 | CST816 (`0x15`) | `^2.0.3` | `build-v2/` | `sdkconfig.v2` | `dependencies.v2.lock` |

```sh
tools/idf.sh build                        # V1
TAPTALK_BOARD=v2 tools/idf.sh build       # V2
TAPTALK_BOARD=v2 tools/flash.sh           # flash the V2 build
```

With plain `idf.py`, use `idf.py -B build-v2 -DTAPTALK_BOARD=v2 build`.

## How the selection works

The top-level `CMakeLists.txt` adds `boards/<rev>/` to `EXTRA_COMPONENT_DIRS`.
Only that revision's `taptalk_board` component is visible to the build. Its
`idf_component.yml` is the only place the BSP is required, and it requires it
`public`, which is how `main` gets `bsp/esp-bsp.h`. Its `taptalk_board.h`
holds everything else that differs between the revisions: the touch
controller's address and its measured coordinate range.

Both builds share one `managed_components/` folder, because the component
manager always uses that path. So when you switch revisions, the BSP and its
drivers are fetched again. If a build dir then complains about a missing
managed component, run `reconfigure` in it.

## What differs at runtime

The BSP API is the same in 1.x and 2.x. 2.x swaps the panel driver to CO5300.
It also picks the touch driver at boot: CST816S if `0x15` answers, otherwise
FT5x06. When it finds the CST816S, it shifts the panel by a 16 px X gap. The
application code is shared between both boards.

An image flashed onto the wrong revision boots to a black screen. If the boot
log shows the other revision's touch controller answering and not this image's,
`app_main` says so in one `E` line.
