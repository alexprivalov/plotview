# Notes

## Finished / next

Everything in the task; builds and tests pass on macOS, Windows and CI. Strict parser (unknown
commands are errors, never skipped; offsets in every error), chunked send with cancel, C++ tests
down to pixels. On `big.plt` a pan/zoom frame takes 2–10 ms: cuts are cached in an image and
re-rendered only after the view stops moving.

What would I do next: a `QSerialPort` sink, full re-render off the UI thread, `PR`/`SC`/`IP`/`LB`, packaging&&signing.

## Rust/C++ boundary: cxx

One bridge block (`core/src/ffi.rs`) generates the header, so the sides can't drift. Ownership is in
the types: C++ owns `rust::Box<pv::Job>`; slices borrow from it. Parse errors are data, wrapped once
as `std::expected<rust::Box<Job>, ParseError>` (kind, offset, message). Send calls back into a C++
`pv::Sink`: `onWrite` is the writer (throwing aborts the send and returns as `rust::Error`),
`onProgress`, and an atomic `cancel` set by the UI. Rust owns the loop and the `PU;` on cancel.
Plain `extern "C"` would mean raw pointers, free functions and error codes. Wart: on MSVC
`cargo test` can't link the C++ half, so `Job::send` is stubbed under `cfg(test)`.

## AI tools

Claude Code (Claude Opus 5.5 default mode) for research, design discussion, code and tests
(TDD&&E2E first approach) and builds on macOS and a Windows PC over SSH; I reviewed every change
and reshaped many. Plugins: Context7, web search, superpowers, ponytail, claude-mem, code-graph MCP.

Where it was wrong:

- **HPGL integer range**: wrote −2³⁰…2³⁰−1 from memory, plus a test asserting it; HP's manual says
  ±(2³⁰−1). Caught by asking where the constants came from.
- **Grid vs ruler steps**: fixed the major step in the grid but not the rulers, so labels and bold
  lines could disagree. Caught reviewing the duplicated ruler code.
- **Bounding box over cuts**: drawn last, hiding the outer cut lines. Caught by a pixel test.
- **Line endings**: didn't foresee git's `autocrlf` on Windows rewriting `\n` to `\r\n` in sample
  files, which shifts byte offsets. Caught by CI on Windows (the local Windows build used `tar`);
  fixed with `.gitattributes`.
