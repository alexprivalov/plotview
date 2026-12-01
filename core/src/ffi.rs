//! The C++ boundary. This bridge block is the whole interface; cxx generates
//! the matching C++ header (`plotview_bridge/ffi.h`) from it.
//!
//! Ownership: `parse_result` hands C++ a `rust::Box<Job>` (owned, freed by its destructor).
//! Every slice a `Job` returns borrows from it and is valid while the `Job` lives.
//! Errors: parse errors are data (`ParseError`); I/O errors in `send` are `rust::Error` exceptions,
//! and a C++ exception thrown by `Sink::write` becomes that error.

use std::io;
use std::pin::Pin;

use crate::parse::Job;
use bridge::Sink;

#[cfg_attr(test, allow(dead_code))] // Sink is unused in Rust unit tests (see Job::send)
#[cxx::bridge(namespace = "pv")]
mod bridge {
    /// Millimetres.
    #[derive(Debug, Default, Clone, Copy, PartialEq)]
    struct Point {
        x: f64,
        y: f64,
    }

    #[derive(Debug, Default, Clone, Copy, PartialEq)]
    struct Rect {
        min: Point,
        max: Point,
    }

    #[derive(Debug)]
    enum ErrorKind {
        None,
        UnknownCommand,
        OddCoordinates,
        OutOfRange,
        MissingTerminator,
        Syntax,
    }

    /// `message` is complete and includes the offset, e.g. "unknown command 'ZZ' at byte 24".
    #[derive(Debug, Clone, PartialEq)]
    struct ParseError {
        kind: ErrorKind,
        /// Byte offset into the input.
        offset: usize,
        message: String,
    }

    /// `job` is empty when `error.kind != None`. C++ uses `pv::parse()` instead (plotview.h).
    struct ParseResult {
        job: Box<Job>,
        error: ParseError,
    }

    extern "Rust" {
        type Job;

        fn parse_result(hpgl: &[u8]) -> ParseResult;
        fn cut_count(self: &Job) -> usize;
        /// Pen-down polyline `i`; empty if out of range.
        fn cut(self: &Job, i: usize) -> &[Point];
        /// Pen-up moves as consecutive (from, to) pairs.
        fn travel(self: &Job) -> &[Point];
        /// Bounding box of the cuts; all zero if `cut_count() == 0`.
        fn bbox(self: &Job) -> Rect;
        /// Blocks until done; call from a worker thread. Returns false if cancelled.
        fn send(self: &Job, sink: Pin<&mut Sink>, chunk_delay_ms: u32) -> Result<bool>;

        /// Crate version, e.g. "0.1.0".
        fn version() -> &'static str;
    }

    unsafe extern "C++" {
        include!("plotview/sink.h");

        type Sink;
        fn write(self: Pin<&mut Sink>, chunk: &[u8]) -> Result<()>;
        fn progress(self: Pin<&mut Sink>, sent: usize, total: usize);
        fn cancelled(self: &Sink) -> bool;
    }
}

pub use bridge::{ErrorKind, ParseError, Point, Rect};

fn parse_result(hpgl: &[u8]) -> bridge::ParseResult {
    let ok = ParseError {
        kind: ErrorKind::None,
        offset: 0,
        message: String::new(),
    };
    match crate::parse(hpgl) {
        Ok(job) => bridge::ParseResult {
            job: Box::new(job),
            error: ok,
        },
        Err(error) => bridge::ParseResult {
            job: Box::default(),
            error,
        },
    }
}

impl Job {
    fn cut_count(&self) -> usize {
        self.cuts.len()
    }

    fn cut(&self, i: usize) -> &[Point] {
        self.cuts.get(i).map_or(&[], Vec::as_slice)
    }

    fn travel(&self) -> &[Point] {
        &self.travel
    }

    fn bbox(&self) -> Rect {
        self.bbox.unwrap_or_default()
    }

    // Sink's C++ methods are compiled by CMake only, so `cargo test` can't link calls to them.
    // This path is covered by app/tests/tst_bridge.cpp.
    #[cfg(test)]
    fn send(&self, _: Pin<&mut Sink>, _: u32) -> io::Result<bool> {
        unreachable!("C++ only")
    }

    #[cfg(not(test))]
    fn send(&self, sink: Pin<&mut Sink>, chunk_delay_ms: u32) -> io::Result<bool> {
        // write, progress and cancelled all need the sink, but never at the same time.
        let sink = std::cell::RefCell::new(sink);
        crate::send(
            self,
            &mut SinkWriter(&sink),
            std::time::Duration::from_millis(chunk_delay_ms.into()),
            || sink.borrow().cancelled(),
            |sent, total| sink.borrow_mut().as_mut().progress(sent, total),
        )
    }
}

#[cfg(not(test))]
struct SinkWriter<'a, 'b>(&'a std::cell::RefCell<Pin<&'b mut Sink>>);

#[cfg(not(test))]
impl io::Write for SinkWriter<'_, '_> {
    fn write(&mut self, buf: &[u8]) -> io::Result<usize> {
        self.0
            .borrow_mut()
            .as_mut()
            .write(buf)
            .map_err(io::Error::other)?;
        Ok(buf.len())
    }

    fn flush(&mut self) -> io::Result<()> {
        Ok(())
    }
}

fn version() -> &'static str {
    env!("CARGO_PKG_VERSION")
}
