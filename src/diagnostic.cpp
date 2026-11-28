#include "orbit/diagnostic.hpp"
#include <iostream>

namespace orbit {
void DiagnosticEngine::registerSource(const std::string& filename, const std::string& source) {
    if (!filename.empty()) sources_.insert_or_assign(filename, source);
}
void DiagnosticEngine::report(SourceLocation location, std::string message) {
    diagnostics_.push_back({std::move(message), location, "ORB0001", "error"});
}
namespace {
void writeJsonString(std::ostream& out, const std::string& value) {
    out << '"';
    for (unsigned char c : value) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default: if (c < 0x20) out << ' '; else out << static_cast<char>(c);
        }
    }
    out << '"';
}
}
void DiagnosticEngine::writeJson(std::ostream& out) const {
    out << "[";
    for (std::size_t i = 0; i < diagnostics_.size(); ++i) {
        const auto& d = diagnostics_[i];
        if (i) out << ",";
        out << "{\"code\":"; writeJsonString(out, d.code);
        out << ",\"severity\":"; writeJsonString(out, d.severity);
        out << ",\"message\":"; writeJsonString(out, d.message);
        out << ",\"file\":"; writeJsonString(out, d.location.sourceFile);
        out << ",\"line\":" << d.location.line << ",\"column\":" << d.location.column << "}";
    }
    out << "]\n";
}
void DiagnosticEngine::print(std::ostream& out, const std::string& filename) const {
    for (const auto& d : diagnostics_) {
        const auto& source = d.location.sourceFile.empty() ? filename : d.location.sourceFile;
        out << source << ":" << d.location.line << ":" << d.location.column
            << ": error: " << d.message << "\n";
        const auto sourceText = sources_.find(source);
        if (sourceText != sources_.end() && d.location.line > 0) {
            std::size_t lineStart = 0;
            std::size_t currentLine = 1;
            while (currentLine < d.location.line && lineStart < sourceText->second.size()) {
                const auto newline = sourceText->second.find('\n', lineStart);
                if (newline == std::string::npos) { lineStart = sourceText->second.size(); break; }
                lineStart = newline + 1; ++currentLine;
            }
            if (lineStart <= sourceText->second.size()) {
                auto lineEnd = sourceText->second.find('\n', lineStart);
                if (lineEnd == std::string::npos) lineEnd = sourceText->second.size();
                std::string line = sourceText->second.substr(lineStart, lineEnd - lineStart);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                out << "  " << line << "\n  "
                    << std::string(d.location.column > 0 ? d.location.column - 1 : 0, ' ') << "^\n";
            }
        }
    }
}
}
