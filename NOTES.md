# Notes

## Where AI output was wrong

- **HPGL integer range** (`core/src/parse.rs`): the model wrote the HP-GL/2 range from memory as −2³⁰…2³⁰−1 and a test asserting −2³⁰ parses. HP's reference says ±(2³⁰−1). Caught by asking where the constants came from; fixed against the manual.
- **Cassini fixture test**: the model assumed the real-world file fits an A3 sheet at the origin; it has negative coordinates. Caught by the failing test; now checked against the file's actual range.
