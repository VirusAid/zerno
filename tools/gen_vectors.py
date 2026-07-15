#!/usr/bin/env python3
"""Generates byte-exact parity test vectors with the reference tiktoken.

Each output line:  <hex of UTF-8 bytes>\t<comma-separated token ids>
Files: tests/vectors/<encoding>.txt and <encoding>_special.txt (the latter
encoded with allowed_special="all").

Run from repo root with vocab files present in ./data:
    python tools/gen_vectors.py
"""
import os
import random
import sys
import unicodedata

sys.path.insert(0, os.path.join(os.path.dirname(__file__)))
import tiktoken

random.seed(20260715)

CURATED = [
    "",
    " ",
    "  ",
    "hello world",
    "Hello, World!",
    "HELLO WORLD",
    "Hello    world   ",
    "   leading spaces",
    "trailing spaces   ",
    "I'm can't won't they'll we've you're he's it'd I'M CAN'T WON'T THEY'LL",
    "don’t (curly apostrophe) vs don't",
    "x'S y'LL z'Ve mIxEd'Re",
    "1 22 333 4444 55555 666666 7777777",
    "3.14159265358979 and 2,718,281 and 1e-7 and 0xDEADBEEF",
    "版本2024年12月31日",
    "func main() {\n\tfmt.Println(\"hi\")\n}\n",
    "def f(x):\n    return x*2  # comment\n",
    "if (a<=b && c!=d) { e+=f; }",
    "https://example.com/path?query=value&x=1#fragment",
    "user@example.com",
    "C:\\Users\\test\\file.txt",
    "line1\nline2\r\nline3\rline4",
    "\n",
    "\r\n",
    "\n\n\n",
    "\r\n\r\n",
    "tab\there",
    "\t\t\t",
    "end with newline\n",
    "end with crlf\r\n",
    "spaces before newline   \n   and after",
    "привет мир",
    "ПРИВЕТ МИР",
    "Привет, как дела? Всё хорошо!",
    "русскийِ текст с пробелами и   отступами",
    "中文文本没有空格但是很长",
    "日本語のテキストです。トークン化をテストします。",
    "한국어 텍스트 토큰화 테스트",
    "مرحبا بالعالم",
    "שלום עולם",
    "Ελληνικά κείμενο",
    "हिन्दी पाठ",
    "ไทยข้อความ",
    "emoji 😀 😃 😄 test",
    "👨‍👩‍👧‍👦 family and 🏳️‍🌈 flag",
    "café naïve résumé Zürich",
    "combining: é à ñ",
    "ĲĳǅǆǈǉǋǌǱǲǳ titlecase digraphs",
    "ǅungla Ǆungla ǆungla",
    "ſtrange long s and 'ſ contraction",
    "Kelvin K sign",
    "①②③ Ⅷ Ⅸ ½ ¾ ² ³ superscripts",
    "٠١٢٣٤٥٦٧٨٩ arabic digits ๐๑๒ thai",
    "mixed: hello мир 中文 🎉 123 !!!",
    "!!!???...,,,;;;:::",
    "((()))[[[]]]{{{}}}",
    "a-b a_b a.b a/b a\\b a|b",
    "-->> <<-- ==> <=> :: ->",
    "\"quoted\" 'single' «guillemets» „low“",
    "non breaking space",
    "ideographic　space",
    "zero​width and thin space",
    " line sep para sep",
    "em—dash en–dash minus−sign",
    "math: ∑∏∫ ≤≥≠ ∈∉⊆",
    "currency: $100 €50 ¥1000 £25 ₽500 ₿0.1",
    "<html><body attr=\"x\">text</body></html>",
    "SELECT * FROM users WHERE id = 42;",
    "ls -la | grep '\\.txt$' > out.log 2>&1",
    "  индент\n    больше\n      ещё\n",
    "word" * 50,
    "a" * 300,
    " " * 100,
    "ab " * 100,
    "汉" * 200,
    "🎉" * 50,
    "supercalifragilisticexpialidocious antidisestablishmentarianism",
    "MixedCaseWordsLikeThisOne andCamelCase and snake_case and SCREAMING_SNAKE",
    "v2.0.1-beta.3+build.456",
    "128.0.0.1:8080 ::1 2001:db8::ff00:42:8329",
    "\x00\x01\x02 control chars \x1f\x7f",
    "text with \x0b vertical tab and \x0c form feed",
    " next line NEL ",
]

SPECIAL_TEXTS = [
    "<|endoftext|>",
    "hello <|endoftext|> world",
    "<|endoftext|><|endoftext|>",
    "prefix<|fim_prefix|>mid<|fim_middle|>suf<|fim_suffix|>",
    "no specials here",
    "almost <|endoftext but not",
    "<|endofprompt|> and <|endoftext|>\n",
]

SCRIPT_RANGES = [
    (0x0020, 0x007E), (0x00A1, 0x024F), (0x0370, 0x03FF), (0x0400, 0x04FF),
    (0x0530, 0x058F), (0x0590, 0x05F4), (0x0600, 0x06FF), (0x0900, 0x097F),
    (0x0E00, 0x0E7F), (0x1E00, 0x1EFF), (0x2000, 0x206F), (0x20A0, 0x20BF),
    (0x2190, 0x21FF), (0x2200, 0x22FF), (0x3040, 0x30FF), (0x4E00, 0x9FFF),
    (0xAC00, 0xD7A3), (0x1F300, 0x1F64F),
]

WHITESPACE = [" ", "\t", "\n", "\r\n", "\r", "  ", "   ", " ", "　", ""]


def random_codepoint() -> str:
    lo, hi = random.choice(SCRIPT_RANGES)
    for _ in range(50):
        cp = random.randint(lo, hi)
        ch = chr(cp)
        if unicodedata.category(ch) not in ("Cn", "Cs", "Co"):
            return ch
    return "x"


def random_string() -> str:
    parts = []
    for _ in range(random.randint(1, 25)):
        kind = random.random()
        if kind < 0.35:
            parts.append("".join(random_codepoint() for _ in range(random.randint(1, 8))))
        elif kind < 0.55:
            parts.append("".join(random.choice("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") for _ in range(random.randint(1, 12))))
        elif kind < 0.7:
            parts.append("".join(random.choice("0123456789") for _ in range(random.randint(1, 7))))
        elif kind < 0.85:
            parts.append("".join(random.choice("!@#$%^&*()-=+[]{};:'\",.<>/?\\|`~") for _ in range(random.randint(1, 6))))
        else:
            parts.append(random.choice(["'s", "'t", "'re", "'ve", "'m", "'ll", "'d", "'S", "'LL", "'"]))
        parts.append(random.choice(WHITESPACE))
    return "".join(parts)


def emit(path: str, enc, texts, allowed_special=None) -> None:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        for t in texts:
            if allowed_special is None:
                ids = enc.encode(t)
            else:
                ids = enc.encode(t, allowed_special=allowed_special)
            f.write(t.encode("utf-8").hex() + "\t" + ",".join(map(str, ids)) + "\n")
    print(f"{path}: {len(texts)} vectors")


def main() -> None:
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    vec_dir = os.path.join(root, "tests", "vectors")
    os.makedirs(vec_dir, exist_ok=True)

    texts = list(CURATED) + [random_string() for _ in range(1400)]

    for name in ("cl100k_base", "o200k_base"):
        vocab = os.path.join(root, "data", name + ".tiktoken")
        if not os.path.exists(vocab):
            sys.exit(f"missing {vocab}")
        enc = tiktoken.get_encoding(name)
        emit(os.path.join(vec_dir, name + ".txt"), enc, texts)
        emit(os.path.join(vec_dir, name + "_special.txt"), enc, SPECIAL_TEXTS,
             allowed_special="all")


if __name__ == "__main__":
    main()
