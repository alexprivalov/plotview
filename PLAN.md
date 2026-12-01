# plotview — plan

## Decisions

| Topic | Decision |
|---|---|
| HPGL parser | Hand-written, no deps. Evaluated `nom-hpgl`, `hpgl`, `plotter-tools`, `document-svg`: all lenient (skip unknown commands / bad numbers), none report byte offsets. |
| Leniency (doesn't contradict spec) | Accept empty commands (`;;`), whitespace around numbers and between commands, lowercase mnemonics. Integer range ±2^30 (HP-GL/2 documented range). Unknown commands (incl. `SC`, `IP`, `DF`) are errors, never skipped. |
| Extra error kind | `Syntax` (e.g. `PD4000,,0`, `PDx`), beyond the spec's four. |
| Internal model | Integer plotter units kept internally (exact round-trip on send); mm at the API surface. |
| Rust/C++ boundary | **cxx** (opaque Rust types, `rust::Box` ownership, `Result` ↔ exceptions, C++ `Sink` class for write/progress/cancel). Built via Corrosion `corrosion_add_cxxbridge`. |
| Writer across boundary | C++ `Sink` with `write()` callback; C++ owns the file (QFile now, QSerialPort later). Document in NOTES.md. |
| Build | CMake + Corrosion v0.6.1 (FetchContent), cxx 1.0.x. C++23 (for `std::expected`; Apple clang 17 / MSVC 19.44). |
| Parse errors in C++ | Bridge returns `ParseResult{job, error}`; one C++ wrapper converts it to `std::expected<rust::Box<Job>, ParseError>` — the rest of the app never sees the raw struct. |
| big.plt generator | `cargo run --example gen_big` — nothing beyond the Rust toolchain. Output committed. |
| Qt | Homebrew `qt` on macOS; Windows box: install via winget/aqt; CI: `jurplel/install-qt-action`. |
| Windows | Real Windows box over Tailscale (`windows-17dsek7`, VS 2022) + GitHub Actions for both OSes. |
| Real-world fixtures | VK2BEA/HPGL-Plotter samples (Apache-2.0, notice kept) in `core/tests/fixtures/vk2bea/`. |

## Boundary (cxx bridge)

```rust
#[cxx::bridge(namespace = "pv")]
mod ffi {
    struct Point { x: f64, y: f64 }            // millimetres
    struct Rect  { min: Point, max: Point }
    enum ErrorKind { None, UnknownCommand, OddCoordinates, OutOfRange, MissingTerminator, Syntax }
    struct ParseError  { kind: ErrorKind, offset: usize, message: String }
    struct ParseResult { job: Box<Job>, error: ParseError }

    extern "Rust" {
        type Job;                               // C++: rust::Box<pv::Job>, move-only, RAII
        // Bridge enum IS the parser's error kind (no conversion layer).
        // ParseResult.job is an empty Job when error.kind != None.
        // C++ never calls this directly: app wrapper `plotview::parse()` turns it into
        // std::expected<rust::Box<pv::Job>, ParseError> (C++23).
        fn parse(hpgl: &[u8]) -> ParseResult;
        fn cut_count(self: &Job) -> usize;
        fn cut(self: &Job, i: usize) -> &[Point];    // borrowed from Job; empty if out of range
        fn travel(self: &Job) -> &[Point];           // pen-up segments as (from, to) pairs
        fn bbox(self: &Job) -> Rect;                 // valid only if cut_count() > 0
        fn send(self: &Job, sink: Pin<&mut Sink>, chunk_delay_ms: u32) -> Result<bool>; // false = cancelled
    }
    unsafe extern "C++" {
        include!("sink.h");
        type Sink;                              // C++ class, called on the send() thread
        fn write(self: Pin<&mut Sink>, chunk: &[u8]) -> Result<()>;
        fn progress(self: Pin<&mut Sink>, sent: usize, total: usize);
        fn cancelled(self: &Sink) -> bool;      // std::atomic set from UI thread
    }
}
```

## Layout

```
CMakeLists.txt
core/   Cargo.toml, src/{lib,parse,send,ffi}.rs, examples/gen_big.rs, tests/fixtures/
app/    main.cpp, MainWindow, PlotView, ViewTransform.h, SendWorker, sink.h, tests/
samples/  square.plt two-shapes.plt broken.plt big.plt
.github/workflows/ci.yml   README.md   NOTES.md
```

## Key designs

- **Send**: re-serialize ops; cap points per PD/PA so every command ≤ 256 B; pack whole commands into ≤ 256 B chunks; after each chunk sleep → progress → check cancel; on cancel write `PU;`.
- **Rendering**: ViewTransform (px/mm + offset, Y flipped). Cuts + travel cached in a QImage at devicePixelRatio; pan blits the cache with an offset, re-renders on release; zoom re-renders with per-path bbox culling. Grid, rulers, bbox label drawn live. Cosmetic pens. Measure with QBENCHMARK before optimising further.
- **Send UI**: SendWorker on QThread, QFile-backed Sink, queued progress signals, Cancel sets atomic.
- **Errors**: in-window banner with the message (contains offset).

## Tests

| Area | Tests |
|---|---|
| Parser | spec samples; each error kind + exact offset; VK2BEA files fail cleanly; Cassini minus `DF` parses; random bytes never panic |
| Send | chunks ≤ 256 B; command boundaries; giant PD split; cancel → ends with `PU;`; concatenated chunks re-parse to same job |
| Bridge | C++ smoke test: parse → views; error message has offset; Sink exception → Err |
| ViewTransform | round-trip; zoom keeps cursor point fixed; fit |
| App (offscreen) | open broken.plt → banner with offset; send to temp file → progress, cancel works |

## Milestones

1. Skeleton: crate, CMake + Corrosion + cxx bridge, empty window, CI on macOS + Windows, Windows box set up
2. Parser (TDD)
3. Send / chunking (TDD)
4. Bridge + Sink + C++ smoke test
5. ViewTransform (TDD)
6. PlotView: draw, grid, rulers, bbox, zoom/pan/fit
7. Open + error banner + app test
8. SendWorker + progress/cancel + test
9. Samples, gen_big example, fixtures
10. Perf pass on big.plt
11. README, NOTES, recording
