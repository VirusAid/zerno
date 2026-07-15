// Token counter: the "wc -w" of the LLM era.
//
//   01_count <vocab.tiktoken> [text...]      (reads stdin if no text given)
//
// Vocabulary files:
//   curl -LO https://openaipublic.blob.core.windows.net/encodings/cl100k_base.tiktoken
//   curl -LO https://openaipublic.blob.core.windows.net/encodings/o200k_base.tiktoken
#include <zerno/zerno.hpp>

#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: 01_count <vocab.tiktoken> [text...]\n";
        return 2;
    }
    std::string path = argv[1];
    bool o200k = path.find("o200k") != std::string::npos;

    std::string text;
    if (argc > 2) {
        for (int i = 2; i < argc; ++i) {
            if (i > 2) text += ' ';
            text += argv[i];
        }
    } else {
        std::ostringstream ss;
        ss << std::cin.rdbuf();
        text = ss.str();
    }

    try {
        auto tok = o200k ? zerno::Tokenizer::o200k_base(path)
                         : zerno::Tokenizer::cl100k_base(path);
        auto ids = tok.encode(text);
        std::cout << ids.size() << " tokens, " << text.size() << " bytes ("
                  << (ids.empty() ? 0.0 : double(text.size()) / ids.size())
                  << " bytes/token)\n";
        std::cout << "first ids:";
        for (std::size_t i = 0; i < ids.size() && i < 16; ++i) std::cout << ' ' << ids[i];
        std::cout << "\n";
    } catch (const zerno::Error& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
