//! Parser for the HPGL subset: IN, SP, PU, PD, PA.

use crate::ffi::{ParseError, Point, Rect};

/// A parsed command, kept for re-serialization on send. Coordinates in plotter units.
#[derive(Debug, Clone, PartialEq)]
pub struct Cmd {
    pub name: &'static str,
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

pub fn parse(_src: &[u8]) -> Result<Job, ParseError> {
    todo!()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ffi::ErrorKind;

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
        let names: Vec<_> = j.cmds.iter().map(|c| c.name).collect();
        assert_eq!(names, ["IN", "SP", "PD"]);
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
        ok("PD1073741823,-1073741824;");
        assert_eq!(err("PD1073741824,0;"), (ErrorKind::OutOfRange, 2));
        assert_eq!(err("PD0,-1073741825;"), (ErrorKind::OutOfRange, 4));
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
        assert!(b.min.x >= 0. && b.min.y >= 0. && b.max.x < 420. && b.max.y < 300.);
        // fits A3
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
