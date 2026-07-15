// Test suite for zerno.
//
// Two layers:
//   1. Offline unit tests with a synthetic vocabulary (always run).
//   2. Parity tests against reference vectors generated with tiktoken
//      (tests/vectors/*.txt) — these need the real vocabulary files and are
//      skipped with a warning if the files are absent.
//
// Vocabulary file locations are taken from argv[1] (a directory) or the
// ZERNO_DATA_DIR environment variable, defaulting to "data".
#include <zerno/zerno.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failures;                                                    \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                    \
    } while (0)

#define CHECK_EQ(a, b)                                                       \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!((a) == (b))) {                                                 \
            ++g_failures;                                                    \
            std::printf("FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); \
        }                                                                    \
    } while (0)

using Ids = std::vector<std::uint32_t>;

// ---------------------------------------------------------------------------
//  Unit tests: synthetic byte-level vocabulary
// ---------------------------------------------------------------------------

static zerno::Tokenizer make_toy() {
    // 256 single bytes with ranks 0..255, then merges in priority order.
    std::vector<std::pair<std::string, std::uint32_t>> ranks;
    for (int b = 0; b < 256; ++b)
        ranks.emplace_back(std::string(1, static_cast<char>(b)), static_cast<std::uint32_t>(b));
    std::uint32_t next = 256;
    for (const char* m : {"he", "ll", "llo", "hello", " w", "or", "ld", " world",
                          "ab", "abab", "12", "123"})
        ranks.emplace_back(m, next++);
    return zerno::Tokenizer(std::move(ranks), zerno::Pattern::cl100k,
                            {{"<|eot|>", 999}});
}

static void test_bpe_merges() {
    auto tok = make_toy();

    // "hello" exists whole -> single token
    Ids ids = tok.encode("hello");
    CHECK_EQ(ids.size(), 1u);
    CHECK_EQ(ids[0], tok.token_id("hello").value());

    // "hell" -> merges: he + ll (ranks 256, 257 beat everything else)
    ids = tok.encode("hell");
    CHECK_EQ(ids.size(), 2u);
    CHECK_EQ(ids[0], tok.token_id("he").value());
    CHECK_EQ(ids[1], tok.token_id("ll").value());

    // lowest-rank-first: "llo" (rank 258) requires ll+o merge before l+lo
    ids = tok.encode("llo");
    CHECK_EQ(ids.size(), 1u);

    // leftmost tie-break: "abab" with only "ab" merge (rank 264) available
    // twice -> ab, ab -> then "abab" (rank 265) if pair merged
    ids = tok.encode("abab");
    CHECK_EQ(ids.size(), 1u);
    CHECK_EQ(ids[0], tok.token_id("abab").value());

    // unknown pieces fall back to bytes
    ids = tok.encode("xyz");
    CHECK_EQ(ids.size(), 3u);
    CHECK_EQ(ids[0], static_cast<std::uint32_t>('x'));

    // decode inverts encode, including raw bytes
    std::string round = tok.decode(tok.encode("hello world, xyz!"));
    CHECK_EQ(round, "hello world, xyz!");

    // count == encode size
    CHECK_EQ(tok.count("hello world"), tok.encode("hello world").size());
}

static void test_specials() {
    auto tok = make_toy();

    // by default specials are plain text
    Ids plain = tok.encode("<|eot|>");
    CHECK(plain.size() > 1);

    Ids with = tok.encode_with_specials("hello<|eot|>hello");
    CHECK_EQ(with.size(), 3u);
    CHECK_EQ(with[1], 999u);

    CHECK_EQ(tok.decode(with), "hello<|eot|>hello");
    CHECK_EQ(tok.special_id("<|eot|>").value(), 999u);
    CHECK(!tok.special_id("<|nope|>").has_value());

    // unknown id throws
    bool thrown = false;
    try {
        tok.decode(Ids{77777});
    } catch (const zerno::Error&) {
        thrown = true;
    }
    CHECK(thrown);
}

static void test_move_semantics() {
    auto a = make_toy();
    Ids before = a.encode("hello world");
    zerno::Tokenizer b = std::move(a);
    CHECK(b.encode("hello world") == before);
}

// ---------------------------------------------------------------------------
//  Parity tests against reference tiktoken vectors
// ---------------------------------------------------------------------------

static bool hex_decode(const std::string& hex, std::string& out) {
    if (hex.size() % 2) return false;
    out.clear();
    out.reserve(hex.size() / 2);
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        int hi = nib(hex[i]), lo = nib(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out += static_cast<char>((hi << 4) | lo);
    }
    return true;
}

struct Vector {
    std::string text;
    Ids ids;
};

static bool load_vectors(const std::string& path, std::vector<Vector>& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::size_t tab = line.find('\t');
        Vector v;
        if (tab == std::string::npos || !hex_decode(line.substr(0, tab), v.text)) return false;
        const char* p = line.c_str() + tab + 1;
        while (*p) {
            char* end = nullptr;
            v.ids.push_back(static_cast<std::uint32_t>(std::strtoul(p, &end, 10)));
            p = (*end == ',') ? end + 1 : end;
        }
        if (v.ids.size() == 1 && line.back() == '\t') v.ids.clear();
        out.push_back(std::move(v));
    }
    return true;
}

static std::string preview(const std::string& text) {
    std::string s;
    for (unsigned char c : text.substr(0, 60)) {
        if (c >= 0x20 && c < 0x7F) s += static_cast<char>(c);
        else {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\x%02x", c);
            s += buf;
        }
    }
    return s;
}

static void run_parity(const std::string& name, const zerno::Tokenizer& tok,
                       const std::string& vec_path, bool with_specials) {
    std::vector<Vector> vectors;
    if (!load_vectors(vec_path, vectors)) {
        std::printf("SKIP parity %s: cannot read %s\n", name.c_str(), vec_path.c_str());
        return;
    }
    int bad = 0;
    for (const auto& v : vectors) {
        Ids got = with_specials ? tok.encode_with_specials(v.text) : tok.encode(v.text);
        ++g_checks;
        if (got != v.ids) {
            ++g_failures;
            if (++bad <= 5) {
                std::printf("PARITY FAIL %s: text '%s'\n  expected:", name.c_str(),
                            preview(v.text).c_str());
                for (auto id : v.ids) std::printf(" %u", id);
                std::printf("\n  got:     ");
                for (auto id : got) std::printf(" %u", id);
                std::printf("\n");
            }
        }
        // decode must invert encode
        ++g_checks;
        if (tok.decode(got) != v.text) {
            ++g_failures;
            std::printf("DECODE FAIL %s: '%s'\n", name.c_str(), preview(v.text).c_str());
        }
    }
    std::printf("parity %-22s %zu vectors, %d mismatches\n", name.c_str(), vectors.size(), bad);
}

static void bench(const zerno::Tokenizer& tok, const char* name) {
    std::string text;
    for (int i = 0; i < 2000; ++i)
        text += "The quick brown fox jumps over the lazy dog. Съешь ещё этих мягких булок. ";
    auto t0 = std::chrono::steady_clock::now();
    std::size_t tokens = 0;
    for (int r = 0; r < 5; ++r) tokens += tok.count(text);
    auto dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("bench %s: %.1f MB/s, %.2fM tokens/s\n", name,
                5.0 * text.size() / dt / 1e6, tokens / dt / 1e6);
}

int main(int argc, char** argv) {
    test_bpe_merges();
    test_specials();
    test_move_semantics();

    std::string data_dir = "data";
    if (const char* env = std::getenv("ZERNO_DATA_DIR")) data_dir = env;
    if (argc > 1) data_dir = argv[1];
    std::string vec_dir = "tests/vectors";
    if (argc > 2) vec_dir = argv[2];

    std::ifstream probe(data_dir + "/cl100k_base.tiktoken");
    if (!probe) {
        std::printf("SKIP all parity tests: no vocabularies in '%s'\n", data_dir.c_str());
    } else {
        auto cl = zerno::Tokenizer::cl100k_base(data_dir + "/cl100k_base.tiktoken");
        CHECK_EQ(cl.vocab_size(), 100256u);
        run_parity("cl100k_base", cl, vec_dir + "/cl100k_base.txt", false);
        run_parity("cl100k_base_special", cl, vec_dir + "/cl100k_base_special.txt", true);

        auto o2 = zerno::Tokenizer::o200k_base(data_dir + "/o200k_base.tiktoken");
        CHECK_EQ(o2.vocab_size(), 199998u);
        run_parity("o200k_base", o2, vec_dir + "/o200k_base.txt", false);
        run_parity("o200k_base_special", o2, vec_dir + "/o200k_base_special.txt", true);

        // sanity anchors from the tiktoken README
        CHECK(cl.encode("hello world") == (Ids{15339, 1917}));
        CHECK(cl.decode({15339, 1917}) == "hello world");

        bench(cl, "cl100k");
        bench(o2, "o200k");
    }

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
