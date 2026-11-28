#include "orbit/diagnostic.hpp"
#include "orbit/lexer.hpp"
#include "orbit/parser.hpp"
#include "orbit/semantic.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

// Optional libFuzzer entry point. Keep each input bounded so fuzzing explores
// parser behaviour rather than spending its time allocating enormous buffers.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    constexpr std::size_t maxInputBytes = 1024u * 1024u;
    if (size > maxInputBytes) return 0;

    const std::string source(reinterpret_cast<const char*>(data), size);
    orbit::DiagnosticEngine diagnostics;
    orbit::Lexer lexer(source, diagnostics);
    const auto tokens = lexer.scanTokens();
    orbit::Parser parser(tokens, diagnostics);
    if (parser.parse() && !diagnostics.hasErrors()) {
        orbit::SemanticAnalyzer semantic(tokens, diagnostics);
        (void)semantic.analyze();
    }
    return 0;
}
