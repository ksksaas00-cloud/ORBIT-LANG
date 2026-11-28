#pragma once
#include "orbit/token.hpp"
#include <string>
#include <vector>
#include <iostream>
#include <unordered_map>

namespace orbit {
struct Diagnostic {
    std::string message;
    SourceLocation location;
    std::string code{"ORB0001"};
    std::string severity{"error"};
};
class DiagnosticEngine {
public:
    void report(SourceLocation location, std::string message);
    void registerSource(const std::string& filename, const std::string& source);
    bool hasErrors() const { return !diagnostics_.empty(); }
    const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }
    void print(std::ostream& out, const std::string& filename) const;
    void writeJson(std::ostream& out) const;
private:
    std::vector<Diagnostic> diagnostics_;
    std::unordered_map<std::string, std::string> sources_;
};
}
