# plotview

Opens an HPGL plotter file, draws it, and "sends" it to a simulated vinyl cutter.

- **Rust core** (`core/`): strict parser for the HPGL subset `IN SP PU PD PA` (errors carry a byte
  offset) and a sender that writes whole commands in ≤256-byte chunks with progress and cancel.
- **cxx bridge** (`core/src/ffi.rs`): the whole C++ interface in one block; see NOTES.md.
- **Qt 6 Widgets app** (`app/`): QPainter view with mm grid, rulers, bounding box, zoom to cursor,
  pan, fit; send on a worker thread with a progress bar and Cancel.

## Requirements

| | macOS | Windows |
|---|---|---|
| C++23 compiler | Xcode 16+ (Apple clang 17 tested) | Visual Studio 2022 Build Tools (MSVC 19.44 tested) |
| Rust | rustup | rustup (MSVC toolchain) |
| CMake ≥ 3.24, Ninja | Homebrew | winget |
| Qt 6 (Widgets, Concurrent, Test) | Homebrew (6.11 tested) | aqtinstall (6.10.1 tested) |

The Rust version is pinned in `rust-toolchain.toml`; rustup installs it on first use. Corrosion and
cxx are fetched by the build; the first build also compiles `cxxbridge` (~1 min).

## macOS

```sh
xcode-select --install                        # or install Xcode
brew install cmake ninja qt
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y && . "$HOME/.cargo/env"

git clone https://github.com/alexprivalov/plotview.git && cd plotview
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build
ctest --test-dir build --output-on-failure
build/app/plotview samples/two-shapes.plt
```

## Windows

In PowerShell, then open a **new** terminal so PATH changes apply:

```powershell
winget install Kitware.CMake Ninja-build.Ninja Rustlang.Rustup Python.Python.3.13 Git.Git
winget install Microsoft.VisualStudio.2022.BuildTools --override "--passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
pip install aqtinstall
aqt install-qt windows desktop 6.10.1 win64_msvc2022_64 -O C:\Qt --archives qtbase
```

(aqtinstall can't install Qt 6.11+ yet; for newer Qt use the official online installer.)

In **"x64 Native Tools Command Prompt for VS 2022"**:

```bat
git clone https://github.com/alexprivalov/plotview.git && cd plotview
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:\Qt\6.10.1\msvc2022_64
cmake --build build
set PATH=C:\Qt\6.10.1\msvc2022_64\bin;%PATH%
ctest --test-dir build --output-on-failure
build\app\plotview.exe samples\two-shapes.plt
```

Release is the default build type: Rust links the release C runtime, so a Debug build would mix
it with Qt's debug runtime. Use `-DCMAKE_BUILD_TYPE=RelWithDebInfo` for debugging.

## Using it

- **File > Open…** a `.plt`/`.hpgl` file (or pass it on the command line). Parse errors appear in a
  red banner, e.g. `broken.plt: PD has an odd number of coordinates (3) at byte 9`.
- Mouse wheel zooms at the cursor, drag pans, **F** (or View > Fit to window) fits.
- **View > Show travel moves** toggles the dashed pen-up moves.
- **File > Send…** writes the job to a file standing in for the serial port: 256-byte chunks,
  10 ms apart, with a progress bar. **Cancel** stops after the current chunk and writes `PU;`.

## Tests and samples

`ctest` runs the Rust tests (`cargo test`: parser, chunking, cancel, samples) and four Qt Test
suites (bridge, view maths, the view widget, the main window incl. send/cancel), offscreen.

`samples/`: `square.plt`, `two-shapes.plt`, `broken.plt` from the task; `big.plt` (52,000
segments) from `cargo run --manifest-path core/Cargo.toml --example gen_big`; `vk2bea/` real plots
(Apache-2.0, see its README).

Benchmarks on `big.plt` (not in ctest): `build/app/tests/bench_plotview` (Windows:
`build\app\bench_plotview.exe`).

CI (`.github/workflows/ci.yml`) builds and tests on macOS and Windows.
