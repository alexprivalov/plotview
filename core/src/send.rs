//! Sending a job to a (simulated) cutter in small chunks.

use std::io::{self, Write};
use std::time::Duration;

use crate::parse::{Cmd, Job};

/// Largest single write. Commands are never split across chunks.
pub const CHUNK_SIZE: usize = 256;

/// Writes `job` to `out` in chunks of at most [`CHUNK_SIZE`] bytes with `delay` between them.
///
/// `progress(sent, total)` (bytes) is called after each chunk. `cancelled()` is checked before
/// each chunk; on cancel "PU;" is written so the knife lifts, and `Ok(false)` is returned.
pub fn send(
    _job: &Job,
    _out: &mut impl Write,
    _delay: Duration,
    _cancelled: impl Fn() -> bool,
    _progress: impl FnMut(usize, usize),
) -> io::Result<bool> {
    todo!()
}

fn chunks(_cmds: &[Cmd]) -> Vec<Vec<u8>> {
    todo!()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::parse;
    use std::cell::Cell;
    use std::sync::atomic::{AtomicBool, Ordering};
    use std::sync::Arc;
    use std::thread;

    fn job(src: &str) -> Job {
        parse(src.as_bytes()).unwrap()
    }

    fn send_all(j: &Job) -> Vec<u8> {
        let mut out = Vec::new();
        assert!(send(j, &mut out, Duration::ZERO, || false, |_, _| {}).unwrap());
        out
    }

    /// One PD with 2000 points: far longer than a chunk.
    fn big() -> String {
        let pts: Vec<_> = (0..2000)
            .map(|i| format!("{},{}", i * 10, -i * 7))
            .collect();
        format!("IN;SP1;PU0,0;PD{};PU;", pts.join(","))
    }

    #[test]
    fn small_job_is_one_canonical_chunk() {
        let j = job(" in; sp1;\n pu0,0; pd4000,0,4000,4000;pu;");
        assert_eq!(
            chunks(&j.cmds),
            [b"IN;SP1;PU0,0;PD4000,0,4000,4000;PU;".to_vec()]
        );
    }

    #[test]
    fn chunks_fit_and_hold_whole_commands() {
        let cs = chunks(&job(&big()).cmds);
        assert!(cs.len() > 10);
        for c in &cs {
            assert!(c.len() <= CHUNK_SIZE, "{} bytes", c.len());
            assert_eq!(c.last(), Some(&b';'));
            parse(c).expect("each chunk parses on its own");
        }
    }

    #[test]
    fn sent_stream_reparses_to_same_geometry() {
        let two_shapes =
            "IN;SP1;PU400,400;PD2400,400,1400,2132,400,400;PU3000,400;PD5000,400;PU0,0;";
        for src in [big().as_str(), two_shapes] {
            let (j, k) = (job(src), parse(&send_all(&job(src))).unwrap());
            assert_eq!((k.cuts, k.travel), (j.cuts, j.travel));
        }
    }

    #[test]
    fn progress_reaches_total() {
        let j = job(&big());
        let mut calls = Vec::new();
        send(
            &j,
            &mut Vec::new(),
            Duration::ZERO,
            || false,
            |s, t| calls.push((s, t)),
        )
        .unwrap();
        assert_eq!(calls.len(), chunks(&j.cmds).len());
        assert!(calls.windows(2).all(|w| w[0].0 < w[1].0));
        let (sent, total) = calls[calls.len() - 1];
        assert_eq!(sent, total);
    }

    #[test]
    fn cancel_stops_after_current_chunk_and_lifts_knife() {
        let j = job(&big());
        let cancel = Cell::new(false);
        let mut out = Vec::new();
        let done = send(
            &j,
            &mut out,
            Duration::ZERO,
            || cancel.get(),
            |sent, _| {
                cancel.set(sent > 0) // cancel right after the first chunk
            },
        )
        .unwrap();
        assert!(!done);
        assert_eq!(out, [chunks(&j.cmds)[0].as_slice(), b"PU;"].concat());
    }

    #[test]
    fn cancel_from_another_thread() {
        let j = job(&big());
        let cancel = Arc::new(AtomicBool::new(false));
        let flag = Arc::clone(&cancel);
        let canceller = thread::spawn(move || {
            thread::sleep(Duration::from_millis(30));
            flag.store(true, Ordering::Relaxed);
        });
        let mut out = Vec::new();
        let delay = Duration::from_millis(5);
        let done = send(
            &j,
            &mut out,
            delay,
            || cancel.load(Ordering::Relaxed),
            |_, _| {},
        )
        .unwrap();
        canceller.join().unwrap();
        assert!(!done);
        assert!(out.ends_with(b"PU;"));
        assert!(out.len() < send_all(&j).len());
    }

    #[test]
    fn write_error_is_returned() {
        struct Unplugged;
        impl Write for Unplugged {
            fn write(&mut self, _: &[u8]) -> io::Result<usize> {
                Err(io::Error::other("unplugged"))
            }
            fn flush(&mut self) -> io::Result<()> {
                Ok(())
            }
        }
        let r = send(
            &job("PD40,0;"),
            &mut Unplugged,
            Duration::ZERO,
            || false,
            |_, _| {},
        );
        assert!(r.is_err());
    }

    #[test]
    fn empty_job_sends_nothing() {
        assert!(send_all(&job("")).is_empty());
    }
}
