#pragma once

#include "orbit/token.hpp"
#include <cstddef>
#include <string>
#include <iosfwd>
#include <vector>

namespace orbit {

enum class AstNodeKind { Program, ImportDeclaration, FunctionDeclaration, StructDeclaration,
                          EnumDeclaration, Block, Statement, Expression };

struct AstNode {
    AstNodeKind kind{AstNodeKind::Program};
    std::string name;
    SourceLocation location;
    std::size_t firstToken{0};
    std::size_t lastToken{0}; // inclusive; Program may include EOF
    std::vector<AstNode> children;
};

class AstBuilder {
public:
    explicit AstBuilder(const std::vector<Token>& tokens) : tokens_(tokens) {}
    AstNode build() const;
private:
    const std::vector<Token>& tokens_;
};

const char* astNodeKindName(AstNodeKind kind) noexcept;
void writeAstJson(const AstNode& node, const std::vector<Token>& tokens, std::ostream& out, unsigned indent = 0);

} // namespace orbit
