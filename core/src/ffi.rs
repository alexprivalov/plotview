//! The C++ boundary. This bridge block is the whole interface; cxx generates
//! the matching C++ header from it.

#[cxx::bridge(namespace = "pv")]
mod bridge {
    /// Millimetres.
    #[derive(Debug, Clone, Copy, PartialEq)]
    struct Point {
        x: f64,
        y: f64,
    }

    #[derive(Debug, Clone, Copy, PartialEq)]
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

    extern "Rust" {
        /// Crate version, e.g. "0.1.0".
        fn version() -> &'static str;
    }
}

pub use bridge::{ErrorKind, ParseError, Point, Rect};

fn version() -> &'static str {
    env!("CARGO_PKG_VERSION")
}
