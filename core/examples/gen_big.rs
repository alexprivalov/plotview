//! Generates samples/big.plt: a 26 x 20 grid of circles, 100 segments each (52,000 pen-down
//! segments). Run: `cargo run --example gen_big [output path]`.

use std::f64::consts::TAU;
use std::fmt::Write;

const COLS: usize = 26;
const ROWS: usize = 20;
const SEGMENTS: usize = 100; // per circle
const PITCH: f64 = 400.0; // plotter units between centres (10 mm)

fn main() -> std::io::Result<()> {
    let default = concat!(env!("CARGO_MANIFEST_DIR"), "/../samples/big.plt");
    let path = std::env::args()
        .nth(1)
        .unwrap_or_else(|| default.to_string());

    let mut hpgl = String::from("IN;SP1;\n");
    for row in 0..ROWS {
        for col in 0..COLS {
            let (cx, cy) = ((col + 1) as f64 * PITCH, (row + 1) as f64 * PITCH);
            let radius = PITCH * (0.15 + 0.3 * ((col + row) as f64 * 0.3).sin().abs()); // 1.5..4.5 mm
            let point = |i: usize| {
                let a = TAU * i as f64 / SEGMENTS as f64;
                (
                    (cx + radius * a.cos()).round() as i32,
                    (cy + radius * a.sin()).round() as i32,
                )
            };
            let (x, y) = point(0);
            write!(hpgl, "PU{x},{y};PD").unwrap();
            for i in 1..=SEGMENTS {
                let (x, y) = point(i);
                let sep = if i > 1 { "," } else { "" };
                write!(hpgl, "{sep}{x},{y}").unwrap();
            }
            hpgl.push_str(";\n");
        }
    }
    hpgl.push_str("PU0,0;\n");
    std::fs::write(&path, hpgl)?;
    println!("wrote {path}: {} pen-down segments", COLS * ROWS * SEGMENTS);
    Ok(())
}
