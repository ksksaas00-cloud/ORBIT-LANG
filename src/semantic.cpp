#include "orbit/semantic.hpp"
#include <algorithm>

namespace orbit {
namespace {
struct BuiltinInfo { std::size_t arity; const char* returnType; };

struct CallArgumentScan {
    std::vector<std::pair<std::size_t, std::size_t>> ranges;
    std::size_t closingParen{0};
};

// Split a call's arguments only at commas belonging to the call itself.
// Structure and array literals may contain commas and nested calls of their own.
CallArgumentScan scanCallArguments(const std::vector<Token>& tokens,
                                   std::size_t openParen,
                                   std::size_t end) {
    CallArgumentScan result;
    std::size_t argumentBegin = openParen + 1;
    int parenDepth = 0;
    int braceDepth = 0;
    int bracketDepth = 0;

    for (std::size_t i = argumentBegin; i < end; ++i) {
        const auto kind = tokens[i].kind;
        if (kind == TokenKind::RightParen && parenDepth == 0 &&
            braceDepth == 0 && bracketDepth == 0) {
            if (argumentBegin < i) result.ranges.emplace_back(argumentBegin, i);
            result.closingParen = i;
            return result;
        }

        if (kind == TokenKind::LeftParen) ++parenDepth;
        else if (kind == TokenKind::RightParen && parenDepth > 0) --parenDepth;
        else if (kind == TokenKind::LeftBrace) ++braceDepth;
        else if (kind == TokenKind::RightBrace && braceDepth > 0) --braceDepth;
        else if (kind == TokenKind::LeftBracket) ++bracketDepth;
        else if (kind == TokenKind::RightBracket && bracketDepth > 0) --bracketDepth;
        else if (kind == TokenKind::Comma && parenDepth == 0 &&
                 braceDepth == 0 && bracketDepth == 0) {
            result.ranges.emplace_back(argumentBegin, i);
            argumentBegin = i + 1;
        }
    }

    result.closingParen = end;
    if (argumentBegin < end) result.ranges.emplace_back(argumentBegin, end);
    return result;
}
const std::unordered_map<std::string, BuiltinInfo>& standardBuiltins() {
    static const std::unordered_map<std::string, BuiltinInfo> builtins = {
        {"abs", {1, "float"}}, {"sqrt", {1, "float"}}, {"pow", {2, "float"}},
        {"sin", {1, "float"}}, {"cos", {1, "float"}}, {"tan", {1, "float"}},
        {"asin", {1, "float"}}, {"acos", {1, "float"}}, {"atan", {1, "float"}},
        {"atan2", {2, "float"}}, {"log", {1, "float"}}, {"log10", {1, "float"}},
        {"exp", {1, "float"}}, {"hypot", {2, "float"}}, {"degrees", {1, "float"}}, {"radians", {1, "float"}},
        {"floor", {1, "int"}}, {"ceil", {1, "int"}}, {"round", {1, "int"}},
        {"min", {2, "float"}}, {"max", {2, "float"}},
        {"len", {1, "int"}}, {"upper", {1, "string"}}, {"lower", {1, "string"}},
        {"contains", {2, "bool"}}, {"starts_with", {2, "bool"}}, {"ends_with", {2, "bool"}},
        {"is_ascii", {1, "bool"}}, {"is_alpha", {1, "bool"}}, {"is_digit", {1, "bool"}}, {"is_alnum", {1, "bool"}}, {"is_whitespace", {1, "bool"}},
        {"replace", {3, "string"}}, {"to_int", {1, "int"}}, {"to_float", {1, "float"}},
        {"to_string", {1, "string"}}, {"random_int", {2, "int"}}, {"clock_ms", {0, "int"}},
        {"json_escape", {1, "string"}}, {"json_get_string", {2, "string"}},
        {"olje_parse", {1, "string"}}, {"olje_valid", {1, "bool"}}, {"olje_stringify", {1, "string"}},
        {"olje_get_string", {2, "string"}}, {"olje_get_number", {2, "float"}}, {"olje_get_bool", {2, "bool"}},
        {"olje_get_array", {2, "string"}}, {"olje_get_object", {2, "string"}}, {"olje_set", {3, "string"}}, {"olje_remove", {2, "string"}},
        {"http_get", {1, "string"}}, {"http_post", {2, "string"}},
        {"file_exists", {1, "bool"}}, {"read_text", {1, "string"}},
        {"write_text", {2, "bool"}}, {"append_text", {2, "bool"}},
        {"current_dir", {0, "string"}}, {"sleep_ms", {1, "int"}},
        {"str", {1, "string"}}, {"type_of", {1, "string"}},
        {"is_number", {1, "bool"}}, {"is_string", {1, "bool"}}, {"is_bool", {1, "bool"}},
        {"trim", {1, "string"}}, {"trim_start", {1, "string"}}, {"trim_end", {1, "string"}},
        {"reverse", {1, "any"}}, {"index_of", {2, "int"}}, {"last_index_of", {2, "int"}},
        {"repeat", {2, "string"}}, {"substring", {3, "string"}}, {"char_at", {2, "string"}},
        {"split", {2, "array"}}, {"join", {2, "string"}}, {"array_slice", {3, "array"}}, {"array_concat", {2, "array"}}, {"array_sort", {1, "array"}}, {"array_find", {2, "int"}}, {"array_map", {2, "array"}}, {"array_filter", {2, "array"}},
        {"array", {0, "array"}}, {"array_reserve", {2, "int"}}, {"array_capacity", {1, "int"}}, {"array_shrink_to_fit", {1, "int"}}, {"push", {2, "int"}}, {"pop", {1, "any"}}, {"get", {2, "any"}}, {"set", {3, "bool"}}, {"remove", {2, "any"}}, {"has", {2, "bool"}}, {"has_index", {2, "bool"}}, {"clear", {1, "int"}}, {"insert", {3, "int"}}, {"clamp", {3, "float"}}, {"random_float", {2, "float"}},
        {"is_empty", {1, "bool"}}, {"is_finite", {1, "bool"}},
        {"is_even", {1, "bool"}}, {"is_odd", {1, "bool"}}, {"is_nan", {1, "bool"}}, {"is_infinite", {1, "bool"}}, {"sign", {1, "int"}},
        {"sin1000", {1, "int"}}, {"cos1000", {1, "int"}},
        {"lerp", {3, "float"}}, {"map_range", {5, "float"}},
        {"assert", {2, "bool"}}, {"count", {2, "int"}},
        {"pad_left", {3, "string"}}, {"pad_right", {3, "string"}},
        {"file_size", {1, "int"}}, {"file_delete", {1, "bool"}},
        {"make_dir", {1, "bool"}}, {"is_dir", {1, "bool"}}, {"is_file", {1, "bool"}},
        {"list_dir", {1, "array"}}, {"read_lines", {1, "array"}}, {"write_lines", {2, "bool"}},
        {"path_join", {2, "string"}}, {"path_absolute", {1, "string"}}, {"path_normalize", {1, "string"}},
        {"path_filename", {1, "string"}}, {"path_stem", {1, "string"}}, {"path_extension", {1, "string"}},
        {"path_parent", {1, "string"}}, {"path_is_absolute", {1, "bool"}},
        {"copy_file", {2, "bool"}}, {"rename_path", {2, "bool"}}
    };
    return builtins;
}
}
SemanticAnalyzer::SemanticAnalyzer(const std::vector<Token>& tokens, DiagnosticEngine& diagnostics)
    : tokens_(tokens), diagnostics_(diagnostics) { scopes_.emplace_back(); }
const Token& SemanticAnalyzer::peek(std::size_t n) const {
    const auto i = std::min(current_ + n, tokens_.size() - 1);
    return tokens_[i];
}
bool SemanticAnalyzer::atEnd() const { return peek().kind == TokenKind::EndOfFile; }
void SemanticAnalyzer::pushScope() { scopes_.emplace_back(); }
void SemanticAnalyzer::popScope() { if (scopes_.size() > 1) scopes_.pop_back(); }
bool SemanticAnalyzer::declare(const Token& name, Symbol symbol) {
    auto& scope = scopes_.back();
    if (scope.contains(name.lexeme)) {
        diagnostics_.report(name.location, "'" + name.lexeme + "' is already declared in this scope");
        return false;
    }
    scope.emplace(name.lexeme, std::move(symbol));
    return true;
}
SemanticAnalyzer::Symbol* SemanticAnalyzer::resolve(const std::string& name) {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return &found->second;
    }
    return nullptr;
}
const SemanticAnalyzer::Symbol* SemanticAnalyzer::resolve(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return &found->second;
    }
    return nullptr;
}
std::string SemanticAnalyzer::typeName(const Token& t) const {
    switch (t.kind) {
    case TokenKind::KwInt: return "int"; case TokenKind::KwFloat: return "float";
    case TokenKind::KwBool: return "bool"; case TokenKind::KwString: return "string";
    case TokenKind::KwChar: return "char"; case TokenKind::KwVoid: return "void";
    case TokenKind::Identifier: return t.lexeme;
    default: return {};
    }
}
bool SemanticAnalyzer::isSupportedType(const std::string& type, bool allowVoid) const {
    return type == "int" || type == "float" || type == "bool" || type == "string" || type == "array" ||
           typeNames_.contains(type) || (allowVoid && type == "void");
}

void SemanticAnalyzer::collectTypeNames() {
    for (std::size_t i=0; i+2<tokens_.size(); ++i) {
        if ((tokens_[i].kind==TokenKind::KwStruct || tokens_[i].kind==TokenKind::KwEnum) && tokens_[i+1].kind==TokenKind::Identifier) {
            const std::string name=tokens_[i+1].lexeme; typeNames_.insert(name);
            if(tokens_[i].kind==TokenKind::KwStruct && tokens_[i+2].kind==TokenKind::LeftBrace) {
                std::size_t j=i+3;
                while(j+2<tokens_.size() && tokens_[j].kind!=TokenKind::RightBrace) {
                    if(tokens_[j].kind==TokenKind::Identifier && tokens_[j+1].kind==TokenKind::Colon) {
                        std::string fieldType=typeName(tokens_[j+2]);
                        structFieldTypes_[name][tokens_[j].lexeme]=fieldType;
                        j+=3;
                    } else ++j;
                }
            }
        }
    }
}

std::string SemanticAnalyzer::literalType(const Token& t) const {
    switch (t.kind) {
    case TokenKind::Integer: return "int"; case TokenKind::Float: return "float";
    case TokenKind::String: return "string"; case TokenKind::KwTrue: case TokenKind::KwFalse: return "bool";
    default: return {};
    }
}

void SemanticAnalyzer::collectFunctionSignatures() {
    for (std::size_t i = 0; i + 1 < tokens_.size(); ++i) {
        if (tokens_[i].kind != TokenKind::KwFn || tokens_[i + 1].kind != TokenKind::Identifier) continue;
        FunctionSymbol fn; fn.location = tokens_[i + 1].location;
        std::size_t j = i + 2;
        if (j >= tokens_.size() || tokens_[j].kind != TokenKind::LeftParen) continue;
        ++j;
        while (j < tokens_.size() && tokens_[j].kind != TokenKind::RightParen && tokens_[j].kind != TokenKind::EndOfFile) {
            if (tokens_[j].kind == TokenKind::Identifier) {
                ++j;
                if (j < tokens_.size() && tokens_[j].kind == TokenKind::Colon) ++j;
                if (j < tokens_.size()) { fn.parameterTypes.push_back(typeName(tokens_[j])); ++j; }
            } else ++j;
            if (j < tokens_.size() && tokens_[j].kind == TokenKind::Comma) ++j;
        }
        if (j < tokens_.size() && tokens_[j].kind == TokenKind::RightParen) ++j;
        if (j < tokens_.size() && tokens_[j].kind == TokenKind::Arrow) {
            ++j;
            if (j < tokens_.size()) { fn.returnType = typeName(tokens_[j]); ++j; }
        }
        const auto& name = tokens_[i + 1];
        if (functions_.contains(name.lexeme)) {
            diagnostics_.report(name.location, "function '" + name.lexeme + "' is already declared");
        } else {
            functions_.emplace(name.lexeme, std::move(fn));
        }
    }
}

std::string SemanticAnalyzer::inferArrayElementType(std::size_t begin, std::size_t end) const {
    if (begin >= end) return "any";

    if (tokens_[begin].kind == TokenKind::Identifier) {
        const auto* symbol = resolve(tokens_[begin].lexeme);
        if (symbol && symbol->type == "array") return symbol->elementType.empty() ? "any" : symbol->elementType;
    }

    if (tokens_[begin].kind == TokenKind::LeftBracket) {
        std::string commonType;
        bool sawElement = false;
        std::size_t itemBegin = begin + 1;
        int parens = 0, brackets = 0, braces = 0;
        for (std::size_t i = itemBegin; i <= end; ++i) {
            const bool boundary = i == end ||
                (tokens_[i].kind == TokenKind::RightBracket && parens == 0 && brackets == 0 && braces == 0) ||
                (tokens_[i].kind == TokenKind::Comma && parens == 0 && brackets == 0 && braces == 0);
            if (boundary) {
                if (itemBegin < i) {
                    const auto itemType = inferExpressionType(itemBegin, i);
                    if (itemType.empty() || itemType == "any") return "any";
                    if (commonType.empty()) commonType = itemType;
                    else if (commonType != itemType) {
                        if ((commonType == "int" && itemType == "float") ||
                            (commonType == "float" && itemType == "int")) commonType = "float";
                        else return "any";
                    }
                    sawElement = true;
                }
                itemBegin = i + 1;
                if (i < end && tokens_[i].kind == TokenKind::RightBracket) break;
                continue;
            }
            if (tokens_[i].kind == TokenKind::LeftParen) ++parens;
            else if (tokens_[i].kind == TokenKind::RightParen && parens > 0) --parens;
            else if (tokens_[i].kind == TokenKind::LeftBracket) ++brackets;
            else if (tokens_[i].kind == TokenKind::RightBracket && brackets > 0) --brackets;
            else if (tokens_[i].kind == TokenKind::LeftBrace) ++braces;
            else if (tokens_[i].kind == TokenKind::RightBrace && braces > 0) --braces;
        }
        return sawElement && !commonType.empty() ? commonType : "any";
    }

    if (tokens_[begin].kind == TokenKind::Identifier && begin + 1 < end &&
        tokens_[begin + 1].kind == TokenKind::LeftParen) {
        const auto& called = tokens_[begin].lexeme;
        const auto args = scanCallArguments(tokens_, begin + 1, end);
        if (called == "split" || called == "read_lines" || called == "list_dir") return "string";
        if ((called == "array_slice" || called == "reverse" || called == "array_sort" || called == "pop" || called == "remove") && !args.ranges.empty())
            return inferArrayElementType(args.ranges[0].first, args.ranges[0].second);
        if (called == "array_concat" && args.ranges.size() == 2) {
            const auto left = inferArrayElementType(args.ranges[0].first, args.ranges[0].second);
            const auto right = inferArrayElementType(args.ranges[1].first, args.ranges[1].second);
            if (left == right) return left;
            if ((left == "int" && right == "float") || (left == "float" && right == "int")) return "float";
            return "any";
        }
    }
    return "any";
}

void SemanticAnalyzer::refineArrayElementTypeAt(std::size_t callBegin, std::size_t end) {
    auto mergeElementType = [&](Symbol* arraySymbol, const std::string& valueType) {
        if (!arraySymbol || arraySymbol->type != "array") return;
        if (valueType.empty() || valueType == "any") { arraySymbol->elementType = "any"; return; }
        if (arraySymbol->elementType.empty()) arraySymbol->elementType = valueType;
        else if (arraySymbol->elementType == "any") return;
        else if (arraySymbol->elementType != valueType) {
            if ((arraySymbol->elementType == "int" && valueType == "float") ||
                (arraySymbol->elementType == "float" && valueType == "int")) arraySymbol->elementType = "float";
            else arraySymbol->elementType = "any";
        }
    };

    if (callBegin >= end || tokens_[callBegin].kind != TokenKind::Identifier) return;

    // Track direct indexed writes too: `items[0] = value` is equivalent to set().
    if (callBegin + 1 < end && tokens_[callBegin + 1].kind == TokenKind::LeftBracket) {
        int depth = 1;
        std::size_t close = callBegin + 2;
        for (; close < end && depth > 0; ++close) {
            if (tokens_[close].kind == TokenKind::LeftBracket) ++depth;
            else if (tokens_[close].kind == TokenKind::RightBracket) --depth;
        }
        if (depth == 0 && close < end && tokens_[close].kind == TokenKind::Equal) {
            auto* arraySymbol = resolve(tokens_[callBegin].lexeme);
            mergeElementType(arraySymbol, inferExpressionType(close + 1, end));
        }
    }

    if (callBegin + 1 >= end || tokens_[callBegin + 1].kind != TokenKind::LeftParen) return;
    const auto& called = tokens_[callBegin].lexeme;
    if (called != "push" && called != "insert" && called != "set") return;
    const auto args = scanCallArguments(tokens_, callBegin + 1, end);
    const std::size_t valueIndex = called == "push" ? 1 : 2;
    if (args.ranges.size() != (called == "push" ? 2u : 3u) || valueIndex >= args.ranges.size()) return;
    const auto arrayRange = args.ranges[0];
    if (arrayRange.second != arrayRange.first + 1 || tokens_[arrayRange.first].kind != TokenKind::Identifier) return;
    auto* arraySymbol = resolve(tokens_[arrayRange.first].lexeme);
    const auto valueRange = args.ranges[valueIndex];
    mergeElementType(arraySymbol, inferExpressionType(valueRange.first, valueRange.second));
}

std::string SemanticAnalyzer::inferExpressionType(std::size_t begin, std::size_t end) const {
    if (begin < end && tokens_[begin].kind == TokenKind::LeftBracket) return "array";
    if (begin + 1 < end && tokens_[begin].kind == TokenKind::Identifier && typeNames_.contains(tokens_[begin].lexeme)) {
        if (tokens_[begin+1].kind == TokenKind::LeftBrace) return tokens_[begin].lexeme;
        if (tokens_[begin+1].kind == TokenKind::Dot) return tokens_[begin].lexeme;
    }
    if (begin < end && tokens_[begin].kind == TokenKind::Identifier) {
        if (const auto* symbol = resolve(tokens_[begin].lexeme)) {
            std::string currentType = symbol->type;
            std::size_t cursor = begin + 1;
            while (cursor < end) {
                if (tokens_[cursor].kind == TokenKind::Dot && cursor + 1 < end && tokens_[cursor+1].kind == TokenKind::Identifier) {
                    const auto structure = structFieldTypes_.find(currentType);
                    if (structure == structFieldTypes_.end()) break;
                    const auto field = structure->second.find(tokens_[cursor+1].lexeme);
                    if (field == structure->second.end()) break;
                    currentType = field->second; cursor += 2;
                } else if (tokens_[cursor].kind == TokenKind::LeftBracket) {
                    if (!symbol->elementType.empty()) return symbol->elementType;
                    return {};
                } else break;
            }
            if (cursor > begin + 1 && !currentType.empty()) return currentType;
        }
        std::string qualified = tokens_[begin].lexeme;
        std::size_t callParen = begin + 1;
        while (callParen + 1 < end && tokens_[callParen].kind == TokenKind::Dot && tokens_[callParen + 1].kind == TokenKind::Identifier) {
            qualified += "." + tokens_[callParen + 1].lexeme;
            callParen += 2;
        }
        if (callParen < end && tokens_[callParen].kind == TokenKind::LeftParen) {
            if (qualified == "orbit.resources.warning_exceeded" || qualified == "orbit.resources.set_warning_limit") return "bool";
            if (qualified.rfind("orbit.profiler.", 0) == 0 || qualified.rfind("orbit.resources.", 0) == 0) return "int";
            if (qualified == "og_window.create") return "int";
            if (qualified == "og_input.text_input") return "string";
            if (qualified == "og_input.key_down" || qualified == "og_input.key_pressed" || qualified == "og_input.mouse_down" || qualified == "og_input.mouse_pressed") return "bool";
            if (qualified == "og_input.mouse_x" || qualified == "og_input.mouse_y") return "int";
            if (qualified == "og3d_asset.Validate" || qualified == "og3d_asset.Save") return "bool";
            if (qualified.rfind("og3d_asset.", 0) == 0) return "int";
            if (qualified.rfind("og3d.", 0) == 0) return "int";
            if (qualified == "og_window.poll" || qualified == "og_window.is_open") return "bool";
            if (qualified.rfind("og_window.", 0) == 0) return "int";
        }
    }
    if (begin < end && tokens_[begin].kind == TokenKind::Identifier && begin + 1 < end && tokens_[begin + 1].kind == TokenKind::LeftParen) {
        const auto& called = tokens_[begin].lexeme;
        if (called == "get" || called == "pop" || called == "remove") {
            const auto arguments = scanCallArguments(tokens_, begin + 1, end);
            if (!arguments.ranges.empty())
                return inferArrayElementType(arguments.ranges[0].first, arguments.ranges[0].second);
        }
        if (called == "reverse") {
            const auto arguments = scanCallArguments(tokens_, begin + 1, end);
            if (arguments.ranges.size() == 1)
                return inferExpressionType(arguments.ranges[0].first, arguments.ranges[0].second);
        }
        if (called == "og_init" || called == "og_is_open" || called == "og_poll") return "bool";
        if (called == "og_last_error") return "string";
        if (called == "og_width" || called == "og_height" || called == "og_time_ms") return "int";
        if (called == "og_clear" || called == "og_pixel" || called == "og_line" ||
            called == "og_rect" || called == "og_frame" || called == "og_text" ||
            called == "og_present" || called == "og_shutdown" || called == "og_delay" ||
            called == "og_clear_rgba" || called == "og_pixel_rgba" || called == "og_line_rgba" ||
            called == "og_rect_rgba" || called == "og_fill_rect" || called == "og_fill_rect_rgba" ||
            called == "og_frame_rgba" || called == "og_circle" || called == "og_circle_rgba" ||
            called == "og_fill_circle" || called == "og_fill_circle_rgba" ||
            called == "og_ellipse" || called == "og_ellipse_rgba" ||
            called == "og_fill_ellipse" || called == "og_fill_ellipse_rgba" ||
            called == "og_triangle" || called == "og_triangle_rgba" ||
            called == "og_fill_triangle" || called == "og_fill_triangle_rgba" || called == "og_text_rgba") return "int";
        if (called == "gfx_window") return "int";
        if (called == "gfx_poll") return "bool";
        if (called == "gfx_clear" || called == "gfx_rect" || called == "gfx_present" ||
            called == "gfx_close" || called == "gfx_delay") return "int";
        if (const auto builtin = standardBuiltins().find(called); builtin != standardBuiltins().end())
            return builtin->second.returnType;
        auto fn = functions_.find(called);
        if (fn != functions_.end()) return fn->second.returnType;
    }
    bool sawFloat = false;
    bool sawInt = false;
    bool sawString = false;
    bool sawBool = false;
    for (std::size_t i = begin; i < end; ++i) {
        const auto& token = tokens_[i];
        if (token.kind == TokenKind::EqualEqual || token.kind == TokenKind::BangEqual ||
            token.kind == TokenKind::Less || token.kind == TokenKind::LessEqual ||
            token.kind == TokenKind::Greater || token.kind == TokenKind::GreaterEqual ||
            token.kind == TokenKind::AndAnd || token.kind == TokenKind::OrOr || token.kind == TokenKind::Bang) {
            sawBool = true;
        }
        if (token.kind == TokenKind::Identifier && token.lexeme == "input" &&
            i + 1 < end && tokens_[i + 1].kind == TokenKind::LeftParen) sawString = true;
        auto literal = literalType(token);
        if (literal == "float") sawFloat = true;
        else if (literal == "int") sawInt = true;
        else if (literal == "string") sawString = true;
        else if (literal == "bool") sawBool = true;
        if (token.kind == TokenKind::Identifier && i + 1 < end && tokens_[i + 1].kind == TokenKind::LeftParen) {
            if (const auto builtin = standardBuiltins().find(token.lexeme); builtin != standardBuiltins().end()) {
                const auto arguments = scanCallArguments(tokens_, i + 1, end);
                const std::string resultType = builtin->second.returnType;
                if (resultType == "float") sawFloat = true;
                else if (resultType == "int") sawInt = true;
                else if (resultType == "string") sawString = true;
                else if (resultType == "bool") sawBool = true;
                else if (resultType == "array" || typeNames_.contains(resultType)) return resultType;
                if (arguments.closingParen < end) i = arguments.closingParen;
                continue;
            }
            const auto fn = functions_.find(token.lexeme);
            if (fn != functions_.end()) {
                if (fn->second.returnType == "float") sawFloat = true;
                else if (fn->second.returnType == "int") sawInt = true;
                else if (fn->second.returnType == "string") sawString = true;
                else if (fn->second.returnType == "bool") sawBool = true;
                else if (fn->second.returnType == "array" || typeNames_.contains(fn->second.returnType)) return fn->second.returnType;
            }
        }
        if (token.kind == TokenKind::Identifier &&
            !(i + 1 < end && tokens_[i + 1].kind == TokenKind::LeftParen) &&
            !(i > begin && tokens_[i - 1].kind == TokenKind::Dot)) {
            if (const auto* symbol = resolve(token.lexeme)) {
                if (symbol->type == "float") sawFloat = true;
                else if (symbol->type == "int") sawInt = true;
                else if (symbol->type == "string") sawString = true;
                else if (symbol->type == "bool") sawBool = true;
                else if (symbol->type == "array" || typeNames_.contains(symbol->type)) return symbol->type;
            }
        }
    }
    if (sawBool) return "bool";
    if (sawString) return "string";
    if (sawFloat) return "float";
    if (sawInt) return "int";
    return {};
}
void SemanticAnalyzer::checkExpression(std::size_t begin, std::size_t end) {
    for (std::size_t i = begin; i < end; ++i) {
        refineArrayElementTypeAt(i, end);
        const auto& t = tokens_[i];
        if (t.kind != TokenKind::Identifier) continue;
        if (i + 1 < end && (tokens_[i + 1].kind == TokenKind::Equal || tokens_[i + 1].kind == TokenKind::Colon)) continue;
        if (i > begin && tokens_[i - 1].kind == TokenKind::Dot) continue;
        if (typeNames_.contains(t.lexeme)) continue;
        // Resolve complete dotted API names (including multi-part namespaces).
        if (i + 1 < end && tokens_[i + 1].kind == TokenKind::Dot) {
            std::string qualified = t.lexeme;
            std::size_t cursor = i;
            while (cursor + 2 < end && tokens_[cursor + 1].kind == TokenKind::Dot &&
                   tokens_[cursor + 2].kind == TokenKind::Identifier) {
                qualified += "." + tokens_[cursor + 2].lexeme;
                cursor += 2;
            }
            if (cursor + 1 < end && tokens_[cursor + 1].kind == TokenKind::LeftParen) {
                static const std::unordered_map<std::string, std::size_t> namespaced = {
                    {"og_window.create",3}, {"og_window.clear",4}, {"og_window.rect",8},
                    {"og_window.text",7}, {"og_window.present",1}, {"og_window.poll",1}, {"og_window.is_open",1},
                    {"og_window.close",1}, {"og_window.set_title",2}, {"og_window.set_size",3},
                    {"og_window.delay",1},
                    {"og_input.key_down",2}, {"og_input.key_pressed",2}, {"og_input.text_input",1},
                    {"og_input.mouse_x",1}, {"og_input.mouse_y",1},
                    {"og_input.mouse_down",2}, {"og_input.mouse_pressed",2},
                    {"og3d.camera",7}, {"og3d.line",10}, {"og3d.cube",8},
                    {"og3d.triangle",13}, {"og3d.solid_cube",8},
                    {"og3d.set_render_distance",2}, {"og3d.set_wireframe",2},
                    {"og3d.set_vsync",2}, {"og3d.set_fps_limit",2},
                    {"og3d_asset.Create",0}, {"og3d_asset.Clone",1}, {"og3d_asset.Clear",1},
                    {"og3d_asset.SetVertex",5}, {"og3d_asset.VertexCount",1},
                    {"og3d_asset.TriangleCount",1}, {"og3d_asset.Load",1},
                    {"og3d_asset.Save",2}, {"og3d_asset.Validate",1},
                    {"og3d_asset.AddVertex",4}, {"og3d_asset.AddTriangle",4},
                    {"og3d_asset.SetColor",4}, {"og3d_asset.SetName",2},
                    {"og3d_asset.Spawn",4}, {"og3d_asset.SetPosition",4},
                    {"og3d_asset.SetRotation",4}, {"og3d_asset.SetScale",4},
                    {"og3d_asset.SetVisible",2}, {"og3d_asset.Remove",1},
                    {"og3d_asset.Unload",1}, {"og3d_asset.Draw",2},
                    {"og3d_asset.AssetCount",0}, {"og3d_asset.InstanceCount",0},
                    {"orbit.profiler.statements",0}, {"orbit.profiler.function_calls",0},
                    {"orbit.profiler.loop_iterations",0}, {"orbit.profiler.max_call_depth",0},
                    {"orbit.profiler.elapsed_ms",0}, {"orbit.profiler.reset",0},
                    {"orbit.profiler.report",0}, {"orbit.resources.asset_count",0},
                    {"orbit.resources.instance_count",0}, {"orbit.resources.vertex_count",0},
                    {"orbit.resources.triangle_count",0}, {"orbit.resources.window_count",0},
                    {"orbit.resources.estimated_bytes",0}, {"orbit.resources.warning_limit",0},
                    {"orbit.resources.warning_exceeded",0}, {"orbit.resources.set_warning_limit",1}
                };
                const auto api = namespaced.find(qualified);
                if (api != namespaced.end()) {
                    const std::size_t actual = scanCallArguments(tokens_, cursor + 1, end).ranges.size();
                    if (actual != api->second)
                        diagnostics_.report(t.location, "built-in '" + qualified + "' expects " +
                            std::to_string(api->second) + " argument(s), got " + std::to_string(actual));
                    i = cursor;
                    continue;
                }
            }
        }
        if (i + 1 < end && tokens_[i + 1].kind == TokenKind::LeftParen) {
            if (t.lexeme == "input" || t.lexeme == "print") continue;
            if (const auto builtin = standardBuiltins().find(t.lexeme); builtin != standardBuiltins().end()) {
                const std::size_t actual = scanCallArguments(tokens_, i + 1, end).ranges.size();
                if (actual != builtin->second.arity)
                    diagnostics_.report(t.location, "built-in '" + t.lexeme + "' expects " +
                        std::to_string(builtin->second.arity) + " argument(s), got " + std::to_string(actual));
                continue;
            }
            const bool isOGBuiltin = t.lexeme == "og_init" || t.lexeme == "og_shutdown" ||
                t.lexeme == "og_is_open" || t.lexeme == "og_poll" || t.lexeme == "og_present" ||
                t.lexeme == "og_delay" || t.lexeme == "og_width" || t.lexeme == "og_height" ||
                t.lexeme == "og_time_ms" || t.lexeme == "og_last_error" || t.lexeme == "og_clear" ||
                t.lexeme == "og_pixel" || t.lexeme == "og_line" || t.lexeme == "og_rect" ||
                t.lexeme == "og_frame" || t.lexeme == "og_text" ||
                t.lexeme == "og_clear_rgba" || t.lexeme == "og_pixel_rgba" || t.lexeme == "og_line_rgba" ||
                t.lexeme == "og_rect_rgba" || t.lexeme == "og_fill_rect" || t.lexeme == "og_fill_rect_rgba" ||
                t.lexeme == "og_frame_rgba" || t.lexeme == "og_circle" || t.lexeme == "og_circle_rgba" ||
                t.lexeme == "og_fill_circle" || t.lexeme == "og_fill_circle_rgba" ||
                t.lexeme == "og_ellipse" || t.lexeme == "og_ellipse_rgba" ||
                t.lexeme == "og_fill_ellipse" || t.lexeme == "og_fill_ellipse_rgba" ||
                t.lexeme == "og_triangle" || t.lexeme == "og_triangle_rgba" ||
                t.lexeme == "og_fill_triangle" || t.lexeme == "og_fill_triangle_rgba" || t.lexeme == "og_text_rgba";
            if (isOGBuiltin || t.lexeme == "gfx_window" || t.lexeme == "gfx_clear" || t.lexeme == "gfx_rect" ||
                t.lexeme == "gfx_present" || t.lexeme == "gfx_poll" || t.lexeme == "gfx_close" ||
                t.lexeme == "gfx_delay") {
                std::size_t expected = 0;
                if (t.lexeme == "og_init") expected = 3;
                else if (t.lexeme == "og_clear") expected = 3;
                else if (t.lexeme == "og_pixel") expected = 5;
                else if (t.lexeme == "og_line") expected = 7;
                else if (t.lexeme == "og_rect") expected = 7;
                else if (t.lexeme == "og_frame") expected = 8;
                else if (t.lexeme == "og_text") expected = 7;
                else if (t.lexeme == "og_clear_rgba") expected = 4;
                else if (t.lexeme == "og_pixel_rgba") expected = 6;
                else if (t.lexeme == "og_line_rgba" || t.lexeme == "og_rect_rgba") expected = 8;
                else if (t.lexeme == "og_fill_rect") expected = 7;
                else if (t.lexeme == "og_fill_rect_rgba") expected = 8;
                else if (t.lexeme == "og_frame_rgba") expected = 9;
                else if (t.lexeme == "og_circle" || t.lexeme == "og_fill_circle") expected = 6;
                else if (t.lexeme == "og_circle_rgba" || t.lexeme == "og_fill_circle_rgba") expected = 7;
                else if (t.lexeme == "og_ellipse" || t.lexeme == "og_fill_ellipse") expected = 7;
                else if (t.lexeme == "og_ellipse_rgba" || t.lexeme == "og_fill_ellipse_rgba") expected = 8;
                else if (t.lexeme == "og_triangle" || t.lexeme == "og_fill_triangle") expected = 9;
                else if (t.lexeme == "og_triangle_rgba" || t.lexeme == "og_fill_triangle_rgba") expected = 10;
                else if (t.lexeme == "og_text_rgba") expected = 8;
                else if (t.lexeme == "og_delay") expected = 1;
                else if (t.lexeme == "og_shutdown" || t.lexeme == "og_is_open" || t.lexeme == "og_poll" ||
                         t.lexeme == "og_present" || t.lexeme == "og_width" || t.lexeme == "og_height" ||
                         t.lexeme == "og_time_ms" || t.lexeme == "og_last_error") expected = 0;
                else if (t.lexeme == "gfx_window") expected = 3;
                else if (t.lexeme == "gfx_clear") expected = 4;
                else if (t.lexeme == "gfx_rect") expected = 8;
                else expected = 1;
                const std::size_t actual = scanCallArguments(tokens_, i + 1, end).ranges.size();
                if (actual != expected)
                    diagnostics_.report(t.location, "built-in '" + t.lexeme + "' expects " +
                        std::to_string(expected) + " argument(s), got " + std::to_string(actual));
                continue;
            }
            auto fn = functions_.find(t.lexeme);
            if (fn == functions_.end()) {
                diagnostics_.report(t.location, "call to undeclared function '" + t.lexeme + "'");
                continue;
            }
            const auto argumentScan = scanCallArguments(tokens_, i + 1, end);
            const auto& args = argumentScan.ranges;
            const std::size_t close = argumentScan.closingParen;
            if (fn->second.returnType == "void") {
                // A void call is legal as a statement, but it cannot be used as a value.
                std::size_t callEnd = close < end ? close + 1 : end;
                const bool statementBoundary = begin == 0 || tokens_[begin - 1].kind == TokenKind::LeftBrace ||
                    tokens_[begin - 1].kind == TokenKind::Semicolon || tokens_[begin - 1].kind == TokenKind::RightBrace ||
                    tokens_[begin - 1].kind == TokenKind::RightParen || tokens_[begin - 1].kind == TokenKind::KwElse;
                const bool standaloneCall = (i == begin && callEnd == end && statementBoundary);
                if (!standaloneCall) {
                    diagnostics_.report(t.location, "void function '" + t.lexeme + "' cannot be used as a value");
                }
            }
            if (args.size() != fn->second.parameterTypes.size()) {
                diagnostics_.report(t.location, "function '" + t.lexeme + "' expects " + std::to_string(fn->second.parameterTypes.size()) + " argument(s), got " + std::to_string(args.size()));
            } else {
                for (std::size_t a = 0; a < args.size(); ++a) {
                    const auto actual = inferExpressionType(args[a].first, args[a].second);
                    const auto& expected = fn->second.parameterTypes[a];
                    if (!actual.empty() && actual != "any" && !expected.empty() && actual != expected && !(expected == "float" && actual == "int"))
                        diagnostics_.report(tokens_[args[a].first].location, "argument " + std::to_string(a + 1) + " of '" + t.lexeme + "' expects " + expected + ", got " + actual);
                }
            }
            continue;
        }
        if (!resolve(t.lexeme)) diagnostics_.report(t.location, "use of undeclared identifier '" + t.lexeme + "'");
    }
}
void SemanticAnalyzer::checkAssignment(std::size_t begin, std::size_t end) {
    for (std::size_t i = begin; i + 1 < end; ++i) {
        if (tokens_[i].kind != TokenKind::Identifier ||
            (tokens_[i + 1].kind != TokenKind::Equal && tokens_[i + 1].kind != TokenKind::PlusEqual &&
             tokens_[i + 1].kind != TokenKind::MinusEqual && tokens_[i + 1].kind != TokenKind::StarEqual &&
             tokens_[i + 1].kind != TokenKind::SlashEqual)) continue;
        if (i > begin && tokens_[i - 1].kind == TokenKind::Dot) continue;
        auto* symbol = resolve(tokens_[i].lexeme);
        if (!symbol) diagnostics_.report(tokens_[i].location, "assignment to undeclared identifier '" + tokens_[i].lexeme + "'");
        else if (!symbol->mutableValue) diagnostics_.report(tokens_[i].location, "cannot assign to immutable variable '" + tokens_[i].lexeme + "'");
    }
}
void SemanticAnalyzer::analyzeVariable() {
    const Token keyword = peek();
    const bool isMutable = keyword.kind == TokenKind::KwVar;
    current_++;
    if (peek().kind != TokenKind::Identifier) return;
    const Token name = peek(); current_++;
    std::string declaredType;
    if (peek().kind == TokenKind::Colon) {
        current_++;
        const Token typeToken = peek();
        declaredType = typeName(typeToken);
        if (!declaredType.empty()) {
            current_++;
            if (!isSupportedType(declaredType, false))
                diagnostics_.report(typeToken.location, "unsupported variable type '" + declaredType + "'");
        } else diagnostics_.report(peek().location, "expected a type after ':'");
    }
    std::size_t exprBegin = current_;
    int braceDepth = 0, parenDepth = 0, bracketDepth = 0;
    while (!atEnd()) {
        const auto kind = peek().kind;
        if (kind == TokenKind::Semicolon && braceDepth == 0 && parenDepth == 0 && bracketDepth == 0) break;
        if (kind == TokenKind::RightBrace && braceDepth == 0 && parenDepth == 0 && bracketDepth == 0) break;
        if (kind == TokenKind::LeftBrace) ++braceDepth;
        else if (kind == TokenKind::RightBrace) --braceDepth;
        else if (kind == TokenKind::LeftParen) ++parenDepth;
        else if (kind == TokenKind::RightParen && parenDepth > 0) --parenDepth;
        else if (kind == TokenKind::LeftBracket) ++bracketDepth;
        else if (kind == TokenKind::RightBracket && bracketDepth > 0) --bracketDepth;
        ++current_;
    }
    std::size_t exprEnd = current_;
    std::size_t equalPos = exprEnd;
    for (std::size_t i = exprBegin; i < exprEnd; ++i) if (tokens_[i].kind == TokenKind::Equal) { equalPos = i; break; }
    std::string inferredType;
    if (equalPos < exprEnd && equalPos + 1 < exprEnd) {
        inferredType = inferExpressionType(equalPos + 1, exprEnd);
        checkExpression(equalPos + 1, exprEnd);
    }
    if (declaredType.empty() && inferredType.empty())
        diagnostics_.report(name.location, "cannot infer the type of '" + name.lexeme + "'; add a type or initializer");
    if (!declaredType.empty() && !inferredType.empty() && inferredType != "any" && declaredType != inferredType &&
        !(declaredType == "float" && inferredType == "int")) {
        diagnostics_.report(name.location, "type mismatch: variable '" + name.lexeme + "' is " + declaredType + " but initializer is " + inferredType);
    }
    std::string elementType;
    if (inferredType == "array" && equalPos + 1 < exprEnd) {
        const auto inferredElement = inferArrayElementType(equalPos + 1, exprEnd);
        if (inferredElement != "any") elementType = inferredElement;
    }
    declare(name, {declaredType.empty() ? inferredType : declaredType, isMutable, name.location, elementType});
    if (peek().kind == TokenKind::Semicolon) current_++;
}
void SemanticAnalyzer::analyzeFunction() {
    ++current_; // fn
    Token functionName = peek();
    if (peek().kind == TokenKind::Identifier) ++current_;

    std::vector<std::pair<Token, std::string>> params;
    if (peek().kind == TokenKind::LeftParen) {
        ++current_;
        while (!atEnd() && peek().kind != TokenKind::RightParen) {
            if (peek().kind == TokenKind::Identifier) {
                Token param = peek(); ++current_;
                if (peek().kind == TokenKind::Colon) ++current_;
                Token typeToken = peek();
                std::string type = typeName(typeToken);
                if (!type.empty()) ++current_;
                if (!isSupportedType(type, false))
                    diagnostics_.report(typeToken.location, "unsupported parameter type '" + type + "'");
                params.emplace_back(param, type);
            } else {
                ++current_;
            }
            if (peek().kind == TokenKind::Comma) ++current_;
            else if (peek().kind != TokenKind::RightParen && !atEnd()) ++current_;
        }
        if (peek().kind == TokenKind::RightParen) ++current_;
    }

    currentFunctionReturnType_ = "void";
    if (peek().kind == TokenKind::Arrow) {
        ++current_;
        Token typeToken = peek();
        currentFunctionReturnType_ = typeName(typeToken);
        if (!currentFunctionReturnType_.empty()) ++current_;
        if (!isSupportedType(currentFunctionReturnType_, true))
            diagnostics_.report(typeToken.location, "unsupported return type '" + currentFunctionReturnType_ + "'");
    }
    if (const auto it = functions_.find(functionName.lexeme); it != functions_.end())
        currentFunctionReturnType_ = it->second.returnType;

    while (!atEnd() && peek().kind != TokenKind::LeftBrace) ++current_;
    if (peek().kind == TokenKind::LeftBrace) {
        ++current_;
        pushScope();
        for (const auto& [name, type] : params)
            declare(name, {type, false, name.location, {}});
    }
}

void SemanticAnalyzer::checkReturnStatement() {
    const Token returnToken = peek();
    ++current_;
    const std::size_t begin = current_;
    int parenDepth = 0;
    int braceDepth = 0;
    int bracketDepth = 0;
    while (!atEnd()) {
        const auto kind = peek().kind;
        if (kind == TokenKind::Semicolon && parenDepth == 0 &&
            braceDepth == 0 && bracketDepth == 0) break;
        if (kind == TokenKind::RightBrace && braceDepth == 0 &&
            parenDepth == 0 && bracketDepth == 0) break;
        if (kind == TokenKind::LeftParen) ++parenDepth;
        else if (kind == TokenKind::RightParen && parenDepth > 0) --parenDepth;
        else if (kind == TokenKind::LeftBrace) ++braceDepth;
        else if (kind == TokenKind::RightBrace && braceDepth > 0) --braceDepth;
        else if (kind == TokenKind::LeftBracket) ++bracketDepth;
        else if (kind == TokenKind::RightBracket && bracketDepth > 0) --bracketDepth;
        ++current_;
    }
    const std::size_t end = current_;
    const bool hasValue = begin < end;

    if (currentFunctionReturnType_ == "void" && hasValue) {
        diagnostics_.report(returnToken.location, "void function cannot return a value");
    } else if (currentFunctionReturnType_ != "void" && !hasValue) {
        diagnostics_.report(returnToken.location, "function returning '" + currentFunctionReturnType_ + "' must return a value");
    } else if (hasValue) {
        checkExpression(begin, end);
        const std::string actual = inferExpressionType(begin, end);
        if (!actual.empty() && actual != "any" && actual != currentFunctionReturnType_ &&
            !(currentFunctionReturnType_ == "float" && actual == "int")) {
            diagnostics_.report(returnToken.location, "return type mismatch: expected " + currentFunctionReturnType_ + ", got " + actual);
        }
    }
    if (peek().kind == TokenKind::Semicolon) ++current_;
}

bool SemanticAnalyzer::analyze() {
    // Collect signatures first so calls can be checked even when a function is defined later.
    collectTypeNames();
    collectFunctionSignatures();
    while (!atEnd()) {
        if (!matchContexts_.empty() && !matchContexts_.back().inArmBody &&
            current_ < matchContexts_.back().closing) {
            if (peek().kind == TokenKind::Comma || peek().kind == TokenKind::Semicolon) { ++current_; continue; }
            auto& context = matchContexts_.back();
            const Token pattern = peek();
            if (pattern.kind == TokenKind::Integer || pattern.kind == TokenKind::String || pattern.kind == TokenKind::Minus) {
                std::string patternType;
                std::string key;
                if (pattern.kind == TokenKind::Minus) {
                    ++current_;
                    if (peek().kind == TokenKind::Integer) {
                        patternType = "int";
                        key = "int:-" + peek().lexeme;
                        ++current_;
                    } else {
                        diagnostics_.report(peek().location, "expected integer after '-' in match pattern");
                        continue;
                    }
                } else {
                    patternType = literalType(pattern);
                    key = (patternType == "int" ? "int:" : "string:") + pattern.lexeme;
                    ++current_;
                }
                if (context.defaultSeen)
                    diagnostics_.report(pattern.location, "default match arm '_' must be the last arm");
                if (!context.patterns.insert(key).second)
                    diagnostics_.report(pattern.location, "duplicate match pattern '" + pattern.lexeme + "'");
                if (!context.selectorType.empty() && patternType != context.selectorType)
                    diagnostics_.report(pattern.location, "match pattern type mismatch: expected " + context.selectorType + ", got " + patternType);
            } else if (pattern.kind == TokenKind::Identifier && pattern.lexeme == "_") {
                if (context.defaultSeen) diagnostics_.report(pattern.location, "duplicate default match arm '_' ");
                context.defaultSeen = true;
                ++current_;
            } else {
                diagnostics_.report(pattern.location, "invalid match pattern");
                ++current_;
                continue;
            }
            if (peek().kind == TokenKind::FatArrow) ++current_;
            else diagnostics_.report(peek().location, "expected '=>' after match pattern");
            if (peek().kind == TokenKind::LeftBrace) {
                const std::size_t bodyOpen = current_;
                int depth = 1;
                std::size_t bodyClose = bodyOpen + 1;
                while (bodyClose < tokens_.size() && depth > 0) {
                    if (tokens_[bodyClose].kind == TokenKind::LeftBrace) ++depth;
                    else if (tokens_[bodyClose].kind == TokenKind::RightBrace) --depth;
                    if (depth > 0) ++bodyClose;
                }
                ++current_;
                context.bodyClosing = bodyClose;
                context.inArmBody = true;
                pushScope();
            } else {
                diagnostics_.report(peek().location, "match arm body must be a block");
            }
            continue;
        }
        if (peek().kind == TokenKind::KwStruct || peek().kind == TokenKind::KwEnum) {
            ++current_;
            if (peek().kind == TokenKind::Identifier) ++current_;
            if (peek().kind == TokenKind::LeftBrace) {
                ++current_; int depth=1;
                while (!atEnd() && depth>0) { if(peek().kind==TokenKind::LeftBrace)++depth; else if(peek().kind==TokenKind::RightBrace)--depth; ++current_; }
            }
            continue;
        }
        if (peek().kind == TokenKind::KwImport) { while (!atEnd() && peek().kind != TokenKind::Semicolon) ++current_; if (!atEnd()) ++current_; continue; }
        if (peek().kind == TokenKind::KwFn) { analyzeFunction(); continue; }
        if (peek().kind == TokenKind::KwLet || peek().kind == TokenKind::KwVar || peek().kind == TokenKind::KwConst) { analyzeVariable(); continue; }
        if (peek().kind == TokenKind::KwFor) {
            ++current_;
            if (peek().kind == TokenKind::LeftParen) ++current_;

            // REV8 for-in: `for (item in iterable) { ... }`.
            // The loop variable and the body share one lexical scope.
            if (peek().kind == TokenKind::Identifier &&
                peek(1).kind == TokenKind::Identifier && peek(1).lexeme == "in") {
                const Token loopVariable = peek();
                current_ += 2;
                const auto iterableBegin = current_;
                int parenDepth = 0, bracketDepth = 0, braceDepth = 0;
                while (!atEnd()) {
                    const auto kind = peek().kind;
                    if (kind == TokenKind::RightParen && parenDepth == 0 &&
                        bracketDepth == 0 && braceDepth == 0) break;
                    if (kind == TokenKind::LeftParen) ++parenDepth;
                    else if (kind == TokenKind::RightParen && parenDepth > 0) --parenDepth;
                    else if (kind == TokenKind::LeftBracket) ++bracketDepth;
                    else if (kind == TokenKind::RightBracket && bracketDepth > 0) --bracketDepth;
                    else if (kind == TokenKind::LeftBrace) ++braceDepth;
                    else if (kind == TokenKind::RightBrace && braceDepth > 0) --braceDepth;
                    ++current_;
                }
                const auto iterableEnd = current_;
                checkExpression(iterableBegin, iterableEnd);
                const auto iterableType = inferExpressionType(iterableBegin, iterableEnd);
                std::string elementType = "any";
                if (iterableType == "string") {
                    elementType = "string"; // one UTF-8 code point per iteration
                } else if (iterableType == "array") {
                    elementType = inferArrayElementType(iterableBegin, iterableEnd);
                } else if (!iterableType.empty()) {
                    diagnostics_.report(tokens_[iterableBegin].location,
                        "for-in requires an array or string, got " + iterableType);
                }
                if (peek().kind == TokenKind::RightParen) ++current_;
                if (peek().kind == TokenKind::LeftBrace) {
                    ++current_;
                    pushScope();
                    declare(loopVariable, {elementType, false, loopVariable.location, {}});
                } else {
                    diagnostics_.report(peek().location, "for-in body must be a block");
                }
                continue;
            }

            // Existing C-style for loop analysis.
            if (peek().kind == TokenKind::KwLet || peek().kind == TokenKind::KwVar) analyzeVariable();
            else while (!atEnd() && peek().kind != TokenKind::Semicolon) ++current_;
            const auto condBegin = current_;
            while (!atEnd() && peek().kind != TokenKind::Semicolon) ++current_;
            checkExpression(condBegin, current_);
            if (peek().kind == TokenKind::Semicolon) ++current_;
            const auto incBegin = current_;
            while (!atEnd() && peek().kind != TokenKind::RightParen) ++current_;
            checkAssignment(incBegin, current_);
            checkExpression(incBegin, current_);
            if (peek().kind == TokenKind::RightParen) ++current_;
            if (peek().kind == TokenKind::LeftBrace) { ++current_; pushScope(); }
            continue;
        }
        if (peek().kind == TokenKind::KwMatch) {
            const Token matchToken = peek();
            ++current_;
            if (peek().kind != TokenKind::LeftParen) {
                diagnostics_.report(peek().location, "expected '(' after match");
                continue;
            }
            ++current_;
            const std::size_t valueBegin = current_;
            int parenDepth = 1, bracketDepth = 0, braceDepth = 0;
            while (!atEnd() && parenDepth > 0) {
                const auto kind = peek().kind;
                if (kind == TokenKind::LeftParen) ++parenDepth;
                else if (kind == TokenKind::RightParen) --parenDepth;
                else if (kind == TokenKind::LeftBracket) ++bracketDepth;
                else if (kind == TokenKind::RightBracket && bracketDepth > 0) --bracketDepth;
                else if (kind == TokenKind::LeftBrace) ++braceDepth;
                else if (kind == TokenKind::RightBrace && braceDepth > 0) --braceDepth;
                if (parenDepth > 0) ++current_;
            }
            const std::size_t valueEnd = current_;
            checkExpression(valueBegin, valueEnd);
            const std::string valueType = inferExpressionType(valueBegin, valueEnd);
            if (!valueType.empty() && valueType != "int" && valueType != "string")
                diagnostics_.report(matchToken.location, "match value must be int or string, got " + valueType);
            if (peek().kind == TokenKind::RightParen) ++current_;
            if (peek().kind != TokenKind::LeftBrace) {
                diagnostics_.report(peek().location, "expected '{' before match arms");
                continue;
            }
            const std::size_t outerOpen = current_++;
            int outerDepth = 1;
            std::size_t outerClose = outerOpen + 1;
            while (outerClose < tokens_.size() && outerDepth > 0) {
                if (tokens_[outerClose].kind == TokenKind::LeftBrace) ++outerDepth;
                else if (tokens_[outerClose].kind == TokenKind::RightBrace) --outerDepth;
                if (outerDepth > 0) ++outerClose;
            }
            MatchContext context;
            context.closing = outerClose;
            context.selectorType = valueType;
            matchContexts_.push_back(std::move(context));
            continue;
        }
        if (peek().kind == TokenKind::Comma || peek().kind == TokenKind::Semicolon) { ++current_; continue; }
        if (peek().kind == TokenKind::KwLoop) {
            ++current_;
            while (!atEnd() && peek().kind != TokenKind::LeftBrace && peek().kind != TokenKind::Semicolon) ++current_;
            if (peek().kind == TokenKind::LeftBrace) { ++current_; pushScope(); }
            continue;
        }
        if (peek().kind == TokenKind::KwIf || peek().kind == TokenKind::KwWhile) {
            ++current_;
            if (peek().kind == TokenKind::LeftParen) {
                ++current_;
                const auto begin = current_;
                int depth = 1;
                while (!atEnd() && depth > 0) {
                    if (peek().kind == TokenKind::LeftParen) ++depth;
                    else if (peek().kind == TokenKind::RightParen) --depth;
                    if (depth > 0) ++current_;
                }
                checkExpression(begin, current_);
                if (peek().kind == TokenKind::RightParen) ++current_;
            }
            while (!atEnd() && peek().kind != TokenKind::LeftBrace && peek().kind != TokenKind::Semicolon) ++current_;
            if (peek().kind == TokenKind::LeftBrace) { ++current_; pushScope(); }
            continue;
        }
        if (peek().kind == TokenKind::KwElse) { ++current_; continue; }
        if (peek().kind == TokenKind::KwReturn) { checkReturnStatement(); continue; }
        if (peek().kind == TokenKind::LeftBrace) { ++current_; pushScope(); continue; }
        if (peek().kind == TokenKind::RightBrace) {
            if (!matchContexts_.empty()) {
                auto& context = matchContexts_.back();
                if (context.inArmBody && current_ == context.bodyClosing) {
                    ++current_; popScope(); context.inArmBody = false; continue;
                }
                if (!context.inArmBody && current_ == context.closing) {
                    ++current_; matchContexts_.pop_back(); continue;
                }
            }
            if (scopes_.size() == 2) currentFunctionReturnType_.clear();
            ++current_; popScope(); continue;
        }
        std::size_t begin = current_;
        int parenDepth = 0;
        int braceDepth = 0;
        int bracketDepth = 0;
        while (!atEnd()) {
            const auto kind = peek().kind;
            if (kind == TokenKind::Semicolon && parenDepth == 0 &&
                braceDepth == 0 && bracketDepth == 0) break;
            if (kind == TokenKind::RightBrace && braceDepth == 0 &&
                parenDepth == 0 && bracketDepth == 0) break;
            if (kind == TokenKind::LeftParen) ++parenDepth;
            else if (kind == TokenKind::RightParen && parenDepth > 0) --parenDepth;
            else if (kind == TokenKind::LeftBrace) ++braceDepth;
            else if (kind == TokenKind::RightBrace && braceDepth > 0) --braceDepth;
            else if (kind == TokenKind::LeftBracket) ++bracketDepth;
            else if (kind == TokenKind::RightBracket && bracketDepth > 0) --bracketDepth;
            ++current_;
        }
        std::size_t end = current_;
        if (end > begin) { checkAssignment(begin, end); checkExpression(begin, end); }
        if (peek().kind == TokenKind::Semicolon) ++current_;
    }
    return !diagnostics_.hasErrors();
}
}
