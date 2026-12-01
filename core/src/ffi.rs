//! The C++ boundary. This bridge block is the whole interface; cxx generates
//! the matching C++ header from it.

#[cxx::bridge(namespace = "pv")]
mod bridge {
    extern "Rust" {
        /// Crate version, e.g. "0.1.0".
        fn version() -> &'static str;
    }
}

fn version() -> &'static str {
    env!("CARGO_PKG_VERSION")
}
