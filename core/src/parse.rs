//! Parser for the HPGL subset: IN, SP, PU, PD, PA.

use std::fmt::{self, Display};

use crate::ffi::{ErrorKind, ParseError, Point, Rect};

impl Display for ParseError {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        f.write_str(&self.message)
    }
}

impl std::error::Error for ParseError {}

/// Supported commands; `Display`/`FromStr` use the HPGL mnemonic ("PD").
#[derive(Debug, Clone, Copy, PartialEq, strum::Display, strum::EnumString)]
#[strum(serialize_all = "UPPERCASE", ascii_case_insensitive)]
pub enum Op {
    In,
    Sp,
    Pu,
    Pd,
    Pa,
}

/// A parsed command, kept for re-serialization on send. Coordinates in plotter units.
#[derive(Debug, Clone, PartialEq)]
pub struct Cmd {
    pub op: Op,
    pub params: Vec<i32>,
}

#[derive(Debug, Default)]
pub struct Job {
    pub cmds: Vec<Cmd>,
    /// Pen-down polylines, mm.
    pub cuts: Vec<Vec<Point>>,
    /// Pen-up moves as consecutive (from, to) pairs, mm.
    pub travel: Vec<Point>,
    /// Bounding box of `cuts`; `None` if there are none.
    pub bbox: Option<Rect>,
}

pub fn parse(src: &[u8]) -> Result<Job, ParseError> {
    let cmds = Scanner { src, pos: 0 }.commands()?;
    Ok(Job::from_cmds(cmds))
}

const UNITS_PER_MM: f64 = 40.0;
/// HP-GL/2 integer range is symmetric: ±(2^30 - 1).
const MAX: i32 = (1 << 30) - 1;
pub(crate) const TERMINATOR: u8 = b';';
pub(crate) const SEPARATOR: u8 = b',';

struct Scanner<'a> {
    src: &'a [u8],
    pos: usize,
}

impl Scanner<'_> {
    fn peek(&self) -> Option<u8> {
        self.src.get(self.pos).copied()
    }

    fn skip_while(&mut self, f: impl Fn(u8) -> bool) {
        while self.peek().is_some_and(&f) {
            self.pos += 1;
        }
    }

    fn skip_whitespace(&mut self) {
        self.skip_while(|c| c.is_ascii_whitespace());
    }

    /// Whitespace and empty commands (lone ';') between commands.
    fn skip_separators(&mut self) {
        self.skip_while(|c| c.is_ascii_whitespace() || c == TERMINATOR);
    }

    fn error(&self, kind: ErrorKind, offset: usize, what: impl Display) -> ParseError {
        let message = format!("{what} at byte {offset}");
        ParseError {
            kind,
            offset,
            message,
        }
    }

    fn unexpected(&self) -> ParseError {
        let what = match self.peek() {
            None => "unexpected end of input".to_string(),
            Some(c) if c.is_ascii_graphic() => format!("unexpected '{}'", c as char),
            Some(c) => format!("unexpected byte 0x{c:02x}"),
        };
        self.error(ErrorKind::Syntax, self.pos, what)
    }

    /// Two letters: the start of a command.
    fn at_mnemonic(&self) -> bool {
        let next = self.src.get(self.pos..self.pos + 2);
        next.is_some_and(|m| m.iter().all(u8::is_ascii_alphabetic))
    }

    fn missing_terminator(&self) -> ParseError {
        let what = format!("missing '{}'", TERMINATOR as char);
        self.error(ErrorKind::MissingTerminator, self.pos, what)
    }

    fn commands(mut self) -> Result<Vec<Cmd>, ParseError> {
        let mut cmds = Vec::new();
        loop {
            self.skip_separators();
            if self.peek().is_none() {
                return Ok(cmds);
            }
            cmds.push(self.command()?);
        }
    }

    fn command(&mut self) -> Result<Cmd, ParseError> {
        let start = self.pos;
        if !self.at_mnemonic() {
            return Err(self.error(ErrorKind::Syntax, start, "expected a command"));
        }
        // Two ASCII letters (checked above), so always valid UTF-8.
        let mnemonic = std::str::from_utf8(&self.src[start..start + 2]).unwrap_or_default();
        let Ok(op) = mnemonic.parse::<Op>() else {
            let what = format!("unknown command '{mnemonic}'");
            return Err(self.error(ErrorKind::UnknownCommand, start, what));
        };
        self.pos += 2;
        let params = self.params()?;
        let n = params.len();
        match op {
            Op::In if n > 0 => Err(self.error(ErrorKind::Syntax, start, "IN takes no parameters")),
            Op::Sp if n > 1 => Err(self.error(ErrorKind::Syntax, start, "SP takes one parameter")),
            Op::Sp if params.first().is_some_and(|&p| p < 0) => {
                Err(self.error(ErrorKind::OutOfRange, start, "negative pen number"))
            }
            Op::Pu | Op::Pd | Op::Pa if n % 2 == 1 => {
                let what = format!("{op} has an odd number of coordinates ({n})");
                Err(self.error(ErrorKind::OddCoordinates, start, what))
            }
            _ => Ok(Cmd { op, params }),
        }
    }

    /// Comma-separated integers up to and including ';'.
    fn params(&mut self) -> Result<Vec<i32>, ParseError> {
        let mut params = Vec::new();
        self.skip_whitespace();
        loop {
            match self.peek() {
                Some(TERMINATOR) => {
                    self.pos += 1;
                    return Ok(params);
                }
                None => return Err(self.missing_terminator()),
                Some(_) if self.at_mnemonic() => return Err(self.missing_terminator()),
                Some(SEPARATOR) if !params.is_empty() => {
                    self.pos += 1;
                    self.skip_whitespace();
                    params.push(self.number()?);
                }
                _ if params.is_empty() => params.push(self.number()?),
                _ => return Err(self.unexpected()),
            }
            self.skip_whitespace();
        }
    }

    fn number(&mut self) -> Result<i32, ParseError> {
        let start = self.pos;
        if matches!(self.peek(), Some(b'-' | b'+')) {
            self.pos += 1;
        }
        let digits = self.pos;
        self.skip_while(|c| c.is_ascii_digit());
        if self.pos == digits {
            return Err(self.unexpected());
        }
        // Sign and ASCII digits only: valid UTF-8, and parse fails only on i32 overflow.
        let text = std::str::from_utf8(&self.src[start..self.pos]).unwrap_or_default();
        text.parse::<i32>()
            .ok()
            .filter(|v| (-MAX..=MAX).contains(v))
            .ok_or_else(|| self.error(ErrorKind::OutOfRange, start, "number out of range"))
    }
}

impl Job {
    fn from_cmds(cmds: Vec<Cmd>) -> Job {
        let mut job = Job::default();
        let mut cut = Vec::new();
        let mut pos = (0, 0);
        let mut pen_down = false;
        for cmd in &cmds {
            match cmd.op {
                Op::In => (pos, pen_down) = ((0, 0), false),
                Op::Pu => pen_down = false,
                Op::Pd => pen_down = true,
                Op::Pa => {}        // keeps the pen state
                Op::Sp => continue, // only recorded
            }
            if !pen_down {
                job.end_cut(std::mem::take(&mut cut));
            }
            for xy in cmd.params.chunks_exact(2) {
                let to = (xy[0], xy[1]);
                if pen_down {
                    if cut.is_empty() {
                        cut.push(mm(pos));
                    }
                    cut.push(mm(to));
                } else if to != pos {
                    job.travel.extend([mm(pos), mm(to)]);
                }
                pos = to;
            }
        }
        job.end_cut(cut);
        job.bbox = job.cuts.iter().flatten().fold(None, |b: Option<Rect>, p| {
            let b = b.unwrap_or(Rect { min: *p, max: *p });
            Some(Rect {
                min: Point {
                    x: b.min.x.min(p.x),
                    y: b.min.y.min(p.y),
                },
                max: Point {
                    x: b.max.x.max(p.x),
                    y: b.max.y.max(p.y),
                },
            })
        });
        job.cmds = cmds;
        job
    }

    /// A single point draws nothing.
    fn end_cut(&mut self, cut: Vec<Point>) {
        if cut.len() >= 2 {
            self.cuts.push(cut);
        }
    }
}

fn mm((x, y): (i32, i32)) -> Point {
    Point {
        x: f64::from(x) / UNITS_PER_MM,
        y: f64::from(y) / UNITS_PER_MM,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn p(x: f64, y: f64) -> Point {
        Point { x, y }
    }

    fn ok(src: &str) -> Job {
        parse(src.as_bytes()).unwrap_or_else(|e| panic!("{}", e.message))
    }

    fn err(src: &str) -> (ErrorKind, usize) {
        let e = parse(src.as_bytes()).expect_err("should fail");
        (e.kind, e.offset)
    }

    #[test]
    fn square() {
        let j = ok("IN;SP1;PU0,0;PD4000,0,4000,4000,0,4000,0,0;PU;");
        let sq = vec![
            p(0., 0.),
            p(100., 0.),
            p(100., 100.),
            p(0., 100.),
            p(0., 0.),
        ];
        assert_eq!(j.cuts, vec![sq]);
        assert!(j.travel.is_empty(), "PU0,0 from the origin is not a move");
        assert_eq!(
            j.bbox,
            Some(Rect {
                min: p(0., 0.),
                max: p(100., 100.)
            })
        );
    }

    #[test]
    fn two_shapes() {
        let j = ok("IN;SP1;\nPU400,400;PD2400,400,1400,2132,400,400;\n\
                    PU3000,400;PD5000,400,5000,2400,3000,2400,3000,400;PU0,0;");
        assert_eq!(j.cuts.len(), 2);
        assert_eq!(
            j.cuts[0],
            vec![p(10., 10.), p(60., 10.), p(35., 53.3), p(10., 10.)]
        );
        assert_eq!(j.cuts[1].len(), 5);
        assert_eq!(
            j.travel,
            vec![
                p(0., 0.),
                p(10., 10.),
                p(10., 10.),
                p(75., 10.),
                p(75., 10.),
                p(0., 0.)
            ]
        );
        assert_eq!(
            j.bbox,
            Some(Rect {
                min: p(10., 10.),
                max: p(125., 60.)
            })
        );
    }

    #[test]
    fn pa_uses_current_pen_state() {
        let j = ok("PD;PA40,0;PU;PA80,0;");
        assert_eq!(j.cuts, vec![vec![p(0., 0.), p(1., 0.)]]);
        assert_eq!(j.travel, vec![p(1., 0.), p(2., 0.)]);
    }

    #[test]
    fn in_lifts_pen_and_homes() {
        let j = ok("PD40,0;IN;PA40,40;");
        assert_eq!(j.cuts, vec![vec![p(0., 0.), p(1., 0.)]]);
        assert_eq!(j.travel, vec![p(0., 0.), p(1., 1.)]);
    }

    #[test]
    fn lenient_whitespace_case_and_empty_commands() {
        let j = ok(" in ;\r\n pu 0 , 0 ;; pd40,0 ;\n");
        assert_eq!(j.cuts, vec![vec![p(0., 0.), p(1., 0.)]]);
    }

    #[test]
    fn keeps_commands_for_sending() {
        let j = ok("IN;SP2;PD40,-40;");
        let ops: Vec<_> = j.cmds.iter().map(|c| c.op).collect();
        assert_eq!(ops, [Op::In, Op::Sp, Op::Pd]);
        assert_eq!(j.cmds[1].params, [2]);
        assert_eq!(j.cmds[2].params, [40, -40]);
    }

    #[test]
    fn empty_and_pen_only() {
        for src in ["", " \n ", ";;", "PD;PU;", "SP;"] {
            let j = ok(src);
            assert!(
                j.cuts.is_empty() && j.travel.is_empty() && j.bbox.is_none(),
                "{src:?}"
            );
        }
    }

    #[test]
    fn range_limits() {
        ok("PD1073741823,-1073741823;");
        assert_eq!(err("PD0,-1073741824;"), (ErrorKind::OutOfRange, 4));
        assert_eq!(err("PD1073741824,0;"), (ErrorKind::OutOfRange, 2));
        assert_eq!(
            err("PD99999999999999999999999,0;"),
            (ErrorKind::OutOfRange, 2)
        );
        assert_eq!(err("SP-1;"), (ErrorKind::OutOfRange, 0));
    }

    #[test]
    fn errors_with_offsets() {
        type K = ErrorKind;
        let cases = [
            ("IN;PU0,0;PD4000,0,4000;ZZ12;", K::OddCoordinates, 9), // broken.plt
            ("IN;ZZ12;", K::UnknownCommand, 3),
            ("PD1,2", K::MissingTerminator, 5),
            ("PD1,2PU;", K::MissingTerminator, 5),
            ("INPU;", K::MissingTerminator, 2),
            ("PD", K::MissingTerminator, 2),
            ("PD1,,2;", K::Syntax, 4),
            ("PDx;", K::Syntax, 2),
            ("PD1.5,2;", K::Syntax, 3),
            ("PD1,", K::Syntax, 4),
            ("1;", K::Syntax, 0),
            ("P", K::Syntax, 0),
            ("IN1;", K::Syntax, 0),
            ("SP1,2;", K::Syntax, 0),
        ];
        for (src, kind, offset) in cases {
            assert_eq!(err(src), (kind, offset), "{src:?}");
        }
    }

    #[test]
    fn message_names_the_offset() {
        let e = parse(b"IN;ZZ12;").unwrap_err();
        assert_eq!(e.message, "unknown command 'ZZ' at byte 3");
    }

    #[test]
    fn real_files() {
        let cassini = include_str!("../tests/fixtures/vk2bea/Cassini.hpgl");
        assert_eq!(err(cassini), (ErrorKind::UnknownCommand, 4)); // "IN; DF;"
        let fm = include_str!("../tests/fixtures/vk2bea/HP8595E-FM.hpgl");
        assert_eq!(err(fm), (ErrorKind::UnknownCommand, 0)); // "OP;"

        let j = ok(&cassini.replacen("DF;", "", 1));
        assert!(j.cuts.len() > 1000);
        let b = j.bbox.unwrap();
        let (lo, hi) = (-430. / 40., 15281. / 40.); // min/max number in the file
        assert!(b.min.x >= lo && b.min.y >= lo && b.max.x <= hi && b.max.y <= hi);
    }

    #[test]
    fn samples() {
        let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../samples");
        let files = [
            "square.plt",
            "two-shapes.plt",
            "vk2bea/cassini.plt",
            "vk2bea/dsn-antenna.plt",
        ];
        let more = [
            "vk2bea/space-shuttle.plt",
            "vk2bea/hp-logo.plt",
            "vk2bea/tektronix.plt",
        ];
        for name in files.iter().chain(&more) {
            let job = parse(&std::fs::read(dir.join(name)).unwrap())
                .unwrap_or_else(|e| panic!("{name}: {e}"));
            assert!(!job.cuts.is_empty(), "{name}");
        }
        let big = parse(&std::fs::read(dir.join("big.plt")).unwrap()).unwrap();
        let segments: usize = big.cuts.iter().map(|c| c.len() - 1).sum();
        assert!(segments >= 50_000, "big.plt has {segments} segments");

        let broken = std::fs::read(dir.join("broken.plt")).unwrap();
        assert_eq!(parse(&broken).unwrap_err().offset, 9);
    }

    #[test]
    fn random_bytes_never_panic() {
        let alphabet = b"INSPUDAZ0123456789-+,; \n.x";
        let mut seed = 0x2545_f491_4f6c_dd1du64;
        for _ in 0..20_000 {
            let len = (seed % 24) as usize;
            let src: Vec<u8> = (0..len)
                .map(|_| {
                    seed ^= seed << 13;
                    seed ^= seed >> 7;
                    seed ^= seed << 17;
                    alphabet[(seed % alphabet.len() as u64) as usize]
                })
                .collect();
            let _ = parse(&src);
        }
    }
}
