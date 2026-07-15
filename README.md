# zerno

**A single-header, zero-dependency BPE tokenizer for LLMs in C++17 — byte-exact with OpenAI's tiktoken.**

[![CI](https://github.com/VirusAid/zerno/actions/workflows/ci.yml/badge.svg)](https://github.com/VirusAid/zerno/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Header only](https://img.shields.io/badge/header--only-yes-green.svg)

*Zerno* (зерно) is the Russian word for "grain" — tokens are the grains of text.

```cpp
#include <zerno/zerno.hpp>

auto tok = zerno::Tokenizer::cl100k_base("cl100k_base.tiktoken");

std::size_t n = tok.count("How many tokens will this prompt cost me?");
std::vector<std::uint32_t> ids = tok.encode("hello world");   // {15339, 1917}
std::string text = tok.decode(ids);                            // "hello world"
```

Counting tokens in C++ today means shelling out to Python, embedding a Rust
crate, or trusting an unverified port. zerno is one header that produces
**exactly** the ids the reference implementation produces — and proves it in
CI on every commit.

## Supported encodings

| Encoding | Models | Preset |
|---|---|---|
| `cl100k_base` | GPT-4, GPT-3.5-turbo, text-embedding-3-* | `Tokenizer::cl100k_base(path)` |
| `o200k_base` | GPT-4o, o-series | `Tokenizer::o200k_base(path)` |
| `r50k_base` / gpt2 pattern | GPT-2/GPT-3 era, many fine-tunes | `Tokenizer::r50k_base(path)` |
| any `.tiktoken` file | custom / self-trained vocabularies | `Tokenizer::from_tiktoken_file(path, pattern, specials)` |

Vocabulary files are the official ones:

```sh
curl -LO https://openaipublic.blob.core.windows.net/encodings/cl100k_base.tiktoken
curl -LO https://openaipublic.blob.core.windows.net/encodings/o200k_base.tiktoken
```

## How it stays byte-exact

The hard part of a tiktoken-compatible tokenizer is not BPE — it is the
**pre-tokenization regex**, full of Unicode categories, possessive
quantifiers and lookaheads. zerno does not embed a regex engine; each
pattern is hand-compiled into a scanner that reproduces the reference
semantics (alternation order, greediness, possessiveness, backtracking,
`(?!\S)` lookahead) over embedded Unicode 16 category tables.

The proof is in [`tests/vectors/`](tests/vectors): **2,980 test vectors
generated with the reference tiktoken** — curated edge cases (contractions
in mixed case, CRLF runs, trailing whitespace, titlecase digraphs, U+017F,
combining marks, emoji ZWJ sequences, ideographic spaces, 17 scripts) plus
1,400 randomized multilingual strings per encoding. CI re-verifies
`encode` and `decode` against all of them on Linux, macOS and Windows.

```
parity cl100k_base           1483 vectors, 0 mismatches
parity o200k_base            1483 vectors, 0 mismatches
5984 checks, 0 failures
```

## Install

**Option 1 — copy the header.** It's one file:
[`include/zerno/zerno.hpp`](include/zerno/zerno.hpp) (Unicode tables
included).

**Option 2 — CMake FetchContent:**

```cmake
include(FetchContent)
FetchContent_Declare(zerno
    GIT_REPOSITORY https://github.com/VirusAid/zerno.git
    GIT_TAG v0.1.0)
FetchContent_MakeAvailable(zerno)
target_link_libraries(your_app PRIVATE zerno::zerno)
```

## API tour

```cpp
using zerno::Tokenizer;

auto tok = Tokenizer::o200k_base("o200k_base.tiktoken");

// encode / decode / count
auto ids = tok.encode("Don't panic — 42 tokens await.");
std::string back = tok.decode(ids);            // exact round-trip, always
std::size_t n = tok.count(prompt);             // budget check before an API call

// special tokens: inert by default (prompt-injection safe),
// explicit when you want them
tok.encode("<|endoftext|>");                // ordinary text -> several tokens
tok.encode_with_specials("<|endoftext|>");  // -> {199999}

// introspection
tok.vocab_size();                    // 199998
tok.token_id("hello");               // optional<uint32_t>
tok.token_bytes(15339);              // string_view of the token's bytes
tok.special_id("<|endoftext|>");     // 199999

// custom vocabularies
auto custom = Tokenizer::from_tiktoken_file("my.tiktoken", zerno::Pattern::cl100k,
                                            {{"<|myspecial|>", 100257}});
```

Errors throw `zerno::Error`. Invalid UTF-8 input is tolerated (bytes pass
through BPE losslessly; parity is guaranteed for valid UTF-8, which is all
the reference accepts).

## Performance

Single thread, MinGW GCC 14 `-O2`, mixed English/Russian prose:

```
cl100k: ~5M tokens/s   o200k: ~4M tokens/s
```

Enough to count tokens for a 100-page document in about 20 ms. (Run
`zerno_tests` to benchmark on your machine.)

## Use cases

- **Cost estimation & context budgeting** before calling an API
- **Token-aware chunking** for RAG — see [`examples/02_chunk.cpp`](examples/02_chunk.cpp)
- **Prompt truncation** that never cuts a token in half
- **Offline dataset processing** at native speed, no Python in the loop

## Building the tests

```sh
mkdir -p data && cd data
curl -LO https://openaipublic.blob.core.windows.net/encodings/cl100k_base.tiktoken
curl -LO https://openaipublic.blob.core.windows.net/encodings/o200k_base.tiktoken
cd ..
cmake -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

Without the vocabulary files the parity tests skip and only the synthetic
unit tests run. Test vectors are regenerated with
[`tools/gen_vectors.py`](tools/gen_vectors.py); Unicode tables with
[`tools/gen_unicode_tables.py`](tools/gen_unicode_tables.py).

## Roadmap

- [ ] Llama 3 tokenizer preset (tiktoken-format vocabulary, its own pattern)
- [ ] HuggingFace `tokenizer.json` loader (BPE subset)
- [ ] Streaming decoder (partial UTF-8 across token boundaries)
- [ ] Vocabulary embedding tool (compile a vocab into your binary)
- [ ] vcpkg / Conan packaging

Contributions welcome — see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

[MIT](LICENSE) © 2026 D3F0LT (VirusAid). Test vectors are generated with
[tiktoken](https://github.com/openai/tiktoken) (MIT); vocabulary files are
downloaded from OpenAI's public storage and are not redistributed here.
