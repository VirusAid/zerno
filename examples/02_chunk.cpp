// Token-aware text chunking for RAG pipelines: split a document into
// chunks of at most N tokens (never mid-token, always decodable).
//
//   02_chunk <vocab.tiktoken> <max_tokens> < document.txt
#include <zerno/zerno.hpp>

#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: 02_chunk <vocab.tiktoken> <max_tokens> < document.txt\n";
        return 2;
    }
    std::size_t max_tokens = std::stoul(argv[2]);
    std::ostringstream ss;
    ss << std::cin.rdbuf();
    std::string text = ss.str();

    try {
        std::string path = argv[1];
        auto tok = path.find("o200k") != std::string::npos
                       ? zerno::Tokenizer::o200k_base(path)
                       : zerno::Tokenizer::cl100k_base(path);

        auto ids = tok.encode(text);
        std::size_t chunk_no = 0;
        for (std::size_t i = 0; i < ids.size(); i += max_tokens) {
            std::size_t n = std::min(max_tokens, ids.size() - i);
            std::string chunk = tok.decode(ids.data() + i, n);
            std::cout << "--- chunk " << ++chunk_no << " (" << n << " tokens) ---\n"
                      << chunk << "\n";
        }
    } catch (const zerno::Error& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
