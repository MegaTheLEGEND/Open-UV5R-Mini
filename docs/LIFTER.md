# The lifter: reading the stock code as C

`tools/lift/` turns the whole stock app into compilable C, checked against the stock code, so that it is quicker to read what the
hardware needs. **The C is derived from Baofeng's firmware: it stays in `build/`, is never committed, and none of it goes into our
firmware**, rewritten or not. Read it, write down the facts ([RE-NOTES](RE-NOTES.md)), then write your own code.

| File | What it does |
| --- | --- |
| `tools/lift/lift.py` | Every instruction as one C statement on a CPU state (`S.r[0..15]`, `S.sp`, `S.rets`) through memory accessors; one C function per stock function. Decodes are cached: a second run takes seconds |
| `tools/lift/runtime.c` | Host runtime: memory and ROM calls go to the caller; shifts, saturation, divide by zero and NaN as the hardware does them |
| `tools/lift/insn_test.py` | Every instruction form, on random states, against pi32v2-isa's models |
| `tools/lift/func_test.py` | Every function the emulated boot reaches, in lockstep with the stock code |
| `tools/lift/local_rewrite.py` | Optional: asks a local model (Ollama) for a readable version of each function and tests it on 300 random states; those that pass go to `build/readable/` |

```
python tools/setup.py                           # check and unpack your stock file(s) into build/
python tools/disasm.py build/stock/unpacked/app.bin --isa ../pi32v2-isa   # build/app.dis
python tools/lift/lift.py                       # build/lift/lifted.c (+ lift.h)
python tools/lift/insn_test.py                  # 0 must disagree
python tools/lift/func_test.py --steps 3000000  # all must match
```

NRFB (stock V0.04), into `build/nrfb/`:

```
python tools/disasm.py build/stock-nrfb/unpacked/app.bin --isa ../pi32v2-isa -o build/nrfb/app.dis --xrefs build/nrfb/xrefs.txt
python tools/lift/lift.py --variant nrfb        # build/nrfb/lift/lifted.c
```

The tests are NRF only.

## What is covered

- All code reached from the entry point through calls, jumps and function pointers: 2,032 functions, 75,630 instructions (NRF).
- 641 of the 646 instruction forms agree with the models; the other 5 have none here (host-defined special registers). `copex`, `swi`
  and float compare-branches are unverified (`tools/lift/special.py`).
- The 129 functions the emulated boot reaches match on every recorded call.

Hardware facts this settled: shift amounts use the low 8 bits of the register; `<<<` and `abs(INT_MIN)` saturate; a divide by zero
gives 0; `(s)` pair shifts saturate to 32 bits; any float NaN becomes `0x7F800001`.
