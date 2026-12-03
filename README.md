# processing.h — Processing in C (Sokol + WebAssembly)

Transpile `.pde` Processing sketches to plain C and run them natively on
**Sokol** (default backend, OpenGL Core, zero Raylib dependency) or in the
browser via **Emscripten / WebAssembly (WebGL2)** — without Java. **Raylib**
is kept as the optional B-variant (`--raylib` / `-DPROCESSING_BACKEND_RAYLIB`).
`pde2c` does the transpiling, `processing.h` + `backends/sokol_backend.h`
provide the single-header runtime API, `pdeweb` + `web/template.html` export
classic WebAssembly applet pages, `libraries/` supplies drop-in C replacements
for common Processing libraries, and `pdeide` is a small editor wrapping the
chain.

Live WebAssembly demo: [pešek.com/processing/](https://xn--peek-h6a.com/processing/)
(running the unmodified `flock_live2.pde` sketch — 512 boids driven by live
50 Hz European grid drift, Lagrange planetary positions, and Prague wind).

![pdeide — Processing sketch editor](screenshot.png)

> ALPHA quality: useful, honest, incomplete.

**Currently supported features:**
-   **Backends**: **Sokol** (`backends/sokol_backend.h` + vendored `backends/stb/`) as the default main backend (`SOKOL_GLCORE` on desktop, `SOKOL_GLES3` / WebGL2 in browsers); **Raylib** preserved as optional B-variant (`--raylib` / `PROCESSING_BACKEND=raylib`)
-   **WebAssembly export**: one-shot `./pdeweb` (`./pdecc --web`) with classic Processing web-applet template (`web/template.html`), source links (`.pde` + `.c`), zero-FreeType built-in 8×8 bitmap font, and `--live-json` virtual FS mounts
-   **Core drawing**: shapes, transforms, text, images, persistent offscreen canvas (`PGraphics` / FBO with alpha fade)
-   **Key APIs**: G1-G11 reference-audit stubs, `min()/max()` (3-arg + arrays), `delay()/cursor()/noCursor()`
-   **JSON shim**: `loadJSONObject()` with `.getFloat()`, `.getString()`, and `.getJSONObject()` backed by a 64-slot ring pool
-   **Data conversion/manipulation**: `binary()/unbinary()`, `trim()`, `byte()` (clamped 0-255), `boolean()`
-   **Style management**: `pushStyle()/popStyle()`
-   **Object model**: user classes with constructors/methods, `ArrayList`, class-typed globals
-   **Libraries**: ten `import`-compatible headers in [libraries/](#libraries), wired in automatically

**Limitations:**
-   No inheritance, generics, or external Java libraries.
-   `try/catch` not implemented.
-   Most `String` methods are not yet supported. Supported: `.charAt(i)`, `.indexOf()`, `.substring()`, `.toLowerCase()`, `.toUpperCase()`, `.replace()`, `.equals()`, `.length()`, `.trim()`, plus `+=` concatenation and `==`/`!=` operators.

## Quick start

```sh
./run                           # run the sketch in the current directory (Sokol)
./pdecc ~/my/sketch.pde         # build + run an optimized native binary (Sokol default)
./pdecc --raylib ~/my/sketch.pde  # build + run against Raylib (B-variant)
./pdeweb ~/my/sketch.pde        # export WebAssembly + HTML demo via Emscripten
./pdecc --web ~/my/sketch.pde   # alias for ./pdeweb
./build/pdeide                  # launch the editor
```

## Backends (Sokol default, Raylib B-variant)

By default (`#ifndef PROCESSING_BACKEND_RAYLIB`), `processing.h` targets
`backends/sokol_backend.h` (`sokol_app.h`, `sokol_gfx.h`, `sokol_gl.h`,
`sokol_glue.h`, `sokol_time.h`, plus vendored `backends/stb/`). `pdedeps` and
`pdeweb` automatically locate Sokol headers from `$SOKOL_DIR`,
`third_party/sokol`, or `../sokol`, linking `-lGL -lX11 -lXi -lXcursor -lm -lpthread -ldl`
with zero dependency on `libraylib`.

To compile against Raylib instead:

```sh
./pdecc --raylib ~/my/sketch.pde
# or: PROCESSING_BACKEND=raylib ./run
# or directly: gcc sketch.c -DPROCESSING_BACKEND_RAYLIB ...
```

`make test` compiles `sketch.c` against both Sokol and Raylib on every run.

## WebAssembly (Emscripten)

`./pdeweb` transpiles any `.pde` sketch (including multi-tab directories and
`JSONObject` / `#RRGGBB` sketches), compiles it with `emcc` against Sokol's
`SOKOL_GLES3` WebGL2 backend (`-DPROCESSING_NO_FREETYPE`, using the built-in
8×8 Sokol bitmap font so bundles stay around ~200–260 KB), and renders a
minimal classic Processing applet page (`web/template.html`):

```sh
# Basic WebAssembly export -> demos/web/harmonic/web-export/
./pdeweb demos/web/harmonic/harmonic.pde

# Custom output directory, title/controls, and live JSON telemetry mounted into Emscripten VFS
./pdeweb ~/src/2026/12-prosinec/flock_live2/flock_live2.pde \
  -o /tmp/processing-web-flock2 \
  --title "flock_live2 — Processing.h + Sokol" \
  --desc "512 boids · 6 planetary patrons · live 50 Hz grid · Prague wind" \
  --live-json live/grid50.json=/dev/shm/grid50.json
```

Each export writes `index.html`, `<name>.js`, `<name>.wasm`, a byte-identical
copy of `<name>.pde`, and the transpiled `<name>.c`, with `Built with
Processing.h and Sokol` links and an inline expandable `.pde` source view.
When `--live-json <url>=<vfs_path>` is specified, `web/template.html` fetches
those JSON feeds and syncs them into `Module.FS` every 2 seconds so unmodified
desktop sketches using `loadJSONObject("<vfs_path>")` work live in the browser.

Live example: [pešek.com/processing/](https://xn--peek-h6a.com/processing/)

## Build

```sh
cmake -S . -B build            # submodules (raylib, freetype) bootstrapped automatically
cmake --build build -j
ctest --test-dir build         # headless unit tests (no window/GPU needed)
cmake --build build --target release   # -> build/pdeide-linux.tar.gz
```

## Libraries

`pde2c` drops the Java `import` lines and emits `#include`s for every header
in `libraries/` instead, so sketches using these libraries transpile, compile
and link with no extra flags. The transpiler also knows the library types, so
`new Capture(this, 640, 480)`, `minim.loadFile(...)` or `cam.read()` are
rewritten into the right C constructor/method call.

| Header | Processing import | Status |
| :----------------- | :-------------------------- | :--- |
| `libraries/io.h` | `processing.data` file I/O | **real** — `createReader`, `BufferedReader.readLine`, `createWriter`, `PrintWriter` |
| `libraries/serial.h` | `processing.serial.*` | **real** — POSIX `termios` ports, `Serial.list()` from `/dev` |
| `libraries/arduino.h` | `processing.serial.Arduino` | pin-state model over the serial layer (no Firmata wire protocol yet) |
| `libraries/net.h` | `processing.net.*` | **real** — non-blocking TCP `Client`/`Server` sockets |
| `libraries/osc.h` | `oscP5.*` | **real** — UDP socket, `OscP5`, `NetAddress`, `OscMessage` |
| `libraries/xml.h` | `processing.data.XML` | **real** — self-contained parser: elements, attributes, children, entity unescaping |
| `libraries/minim.h` | `ddf.minim.*` | **real (Raylib)** — audio backend on Raylib (stubs on Sokol until `sokol_audio` wiring), FFT with `getBand()`/`specSize()`, `SineWave`, `FadeIn`/`FadeOut` |
| `libraries/video.h` | `processing.video.*` | API + state machine only — `Capture`/`Movie`, `Capture.list()` from `/dev/video*`; no frame decoding yet |
| `libraries/midi.h` | `themiddlespike.*` | API surface, no-ops |
| `libraries/geomerative.h` | `geomerative.*` | API surface, no-ops (`RShape`, `RFont`) |

Each header is self-contained and guarded, so it can be included directly from
your own C sources as well.

## Android (Termux)

Sketches can be built and run directly on an Android phone inside **Termux**:
the whole pipeline (pde2c → gcc → raylib) runs on-device, no Android NDK or
host cross-compiler needed. The window appears through **Termux:X11**.

**One-time setup** (in a Termux session):

```sh
# Termux:X11 is an Android app — install that APK from its GitHub releases first.
./android-setup.sh      # enables x11-repo, installs termux-x11-nightly, openbox, freetype, raylib
```

**Build + run a sketch** (open the Termux:X11 app, then in Termux):

```sh
./runAndroid.sh                # build+run the sketch in the current directory
./runAndroid.sh ~/my/sketch    # build+run a sketch elsewhere
```

`pdedeps` detects Termux (bionic libc / `$PREFIX` under `/data/data`) and links
against the on-device `raylib` + `freetype` from `pkg`, dropping the
Linux-only `-lrt` and using `$PREFIX` include/ lib paths — so `./run`,
`wildtest` and `corpus.sh` work identically on the phone.

## Tests & health checks

**Unit tests** verify the `pde2c` transpiler, the `processing.h` runtime and
the library headers.
-   `make test` runs four suites: 45 editor checks, 116 runtime checks,
    58 library data checks and 63 library media checks — 282 checks total.
-   `ctest --test-dir build` runs the editor and runtime suites (no window, no GPU, no audio needed).

**Real-world corpus tests** run a batch of Processing sketches through the
transpiler. There are three stages, each a strictly harder question:

| Stage | Flag | Question it answers |
| :----- | :---- | :------------------- |
| transpile | (default) | does `pde2c` emit C, and does it parse? |
| link | `--link` | do all symbols resolve against the native libs? |
| run | `--run` | does the binary survive a few seconds headless? |

```sh
./wildtest ~/src/2010                # transpile + gcc -fsyntax-only, per-sketch pass/fail
./wildtest --link -j8 ~/src/2010     # also link, so PASS means runnable
./wildtest --run -j8 ~/src/2010      # also run each sketch headless (own Xvfb)
./wildtest --save base.tsv ~/src/2010     # record a baseline
./wildtest --baseline base.tsv ~/src/2010 # A/B it, exit 1 on any regression
./wildtest --json out.json ~/src/2010     # machine-readable results
./corpus.sh ../2010                  # transpile + full link, summary to corpus-results.txt
```

Every run prints one line per sketch, a tally, and a histogram of failure
buckets (`api-missing`, `lib-nameclash`, `lib-arity`, `pde2c-gap`,
`source-broken`, `class-order`, `lib-pollution`) so the next fix can be
chosen by size rather than by anecdote. Diagnostics are normalized against
the rotating temp path, so two runs of the same tree diff byte-for-byte.

Two harness details are worth knowing. Sketch directories named `applet/`
are skipped by default: archived Processing folders usually carry a pre-IDE-2
copy under `applet/` that would otherwise double the denominator. And every
script that compiles against `processing.h` shares `pdecommon.sh`, which
invalidates the `.gch` when *any* header it nests changes — `gcc` does not
revalidate headers inside a precompiled header, so a stale `.gch` silently
compiles the old library API.

**Current corpus status** (`~/src/2010`, 151 sketches after skipping
`applet/` snapshots — 168 with them):

| Stage | Result |
| :---- | :----- |
| transpile + compile | 62/151 (41%) |
| ... plus link | 62/151 |
| ... plus 3 s headless run | 60/151 (40%), 2 SIGSEGV |

Largest buckets: `api-missing` 37, `pde2c-gap` 30, `lib-nameclash` 9,
`lib-arity` 7. Failures typically stem from Processing API that is still
missing (`beginRaw`, `Capture.start()`, `Client.readStringUntil`, custom
`Thread` subclasses), from library types colliding with sketch symbols, or
from classic Applet-era sketches that call `setup()`/`draw()` by hand
instead of letting the framework do it. The native library headers above
lifted both corpora substantially (previously 21/168 and 122/428).
See [TODO.md](TODO.md) for the roadmap.


Author: Kof, 2026 — community software, provided as-is.
