# Contributing to zerno

Thanks for your interest!

## Ground rules

- The library stays **single-header** and **zero-dependency**. No regex
  engines, no ICU — the whole point is that the scanners and Unicode
  tables are self-contained.
- C++17, no compiler extensions. CI builds with GCC, Clang and MSVC at
  `-Wall -Wextra` / `/W4` — warnings are treated as bugs.
- **Byte-exact parity is the contract.** Any change to scanners, tables or
  BPE must keep all reference vectors passing. If you find an input where
  zerno disagrees with tiktoken, that is a bug — please open an issue with
  the exact string (hex-encoded) and both outputs; it becomes a new vector.

## Regenerating generated artifacts

- Unicode tables: `python tools/gen_unicode_tables.py` (bump the Unicode
  version note in the README when the tables change).
- Test vectors: `pip install tiktoken && python tools/gen_vectors.py`
  (vocabulary files must be in `./data`).

## Workflow

1. Fork, branch from `main`.
2. Download the vocabularies (see README), then
   `cmake -B build && cmake --build build && ctest --test-dir build`
3. Open a PR with a clear description of the problem and the fix.
