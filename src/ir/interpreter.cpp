#include "orbit/ir/interpreter.hpp"
#include "orbit/olje.hpp"
#include "orbit/http.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <filesystem>
#include <cmath>
#include <chrono>
#include <random>
#include <thread>

namespace orbit::ir {
namespace {

struct RuntimeFault : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::size_t utf8Width(unsigned char c) {
    if ((c & 0x80u) == 0) return 1;
    if ((c & 0xE0u) == 0xC0u) return 2;
    if ((c & 0xF0u) == 0xE0u) return 3;
    if ((c & 0xF8u) == 0xF0u) return 4;
    return 1;
}

std::vector<std::string> utf8Codepoints(const std::string& text) {
    std::vector<std::string> result;
    for (std::size_t i = 0; i < text.size();) {
        const auto width = std::min(utf8Width(static_cast<unsigned char>(text[i])), text.size() - i);
        result.push_back(text.substr(i, width));
        i += width;
    }
    return result;
}

std::uint32_t utf8Decode(const std::string& s) {
    if (s.empty()) return 0;
    const auto c=static_cast<unsigned char>(s[0]);
    if(c<0x80) return c;
    if((c&0xE0)==0xC0 && s.size()>=2) return ((c&0x1F)<<6)|(static_cast<unsigned char>(s[1])&0x3F);
    if((c&0xF0)==0xE0 && s.size()>=3) return ((c&0x0F)<<12)|((static_cast<unsigned char>(s[1])&0x3F)<<6)|(static_cast<unsigned char>(s[2])&0x3F);
    if((c&0xF8)==0xF0 && s.size()>=4) return ((c&7)<<18)|((static_cast<unsigned char>(s[1])&0x3F)<<12)|((static_cast<unsigned char>(s[2])&0x3F)<<6)|(static_cast<unsigned char>(s[3])&0x3F);
    return c;
}
std::string utf8Encode(std::uint32_t cp) {
    std::string o;
    if(cp<=0x7F) o.push_back(static_cast<char>(cp));
    else if(cp<=0x7FF){o.push_back(static_cast<char>(0xC0|(cp>>6)));o.push_back(static_cast<char>(0x80|(cp&63)));}
    else if(cp<=0xFFFF){o.push_back(static_cast<char>(0xE0|(cp>>12)));o.push_back(static_cast<char>(0x80|((cp>>6)&63)));o.push_back(static_cast<char>(0x80|(cp&63)));}
    else{o.push_back(static_cast<char>(0xF0|(cp>>18)));o.push_back(static_cast<char>(0x80|((cp>>12)&63)));o.push_back(static_cast<char>(0x80|((cp>>6)&63)));o.push_back(static_cast<char>(0x80|(cp&63)));}
    return o;
}
bool unicodeSpace(std::uint32_t c){return c==9||c==10||c==11||c==12||c==13||c==32||c==0x85||c==0xA0||c==0x1680||(c>=0x2000&&c<=0x200A)||c==0x2028||c==0x2029||c==0x202F||c==0x205F||c==0x3000;}
bool unicodeDigitCode(std::uint32_t c){return(c>='0'&&c<='9')||(c>=0x0660&&c<=0x0669)||(c>=0x06F0&&c<=0x06F9)||(c>=0x0966&&c<=0x096F);}
bool unicodeLetterCode(std::uint32_t c){return(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>=0x00C0&&c<=0x02AF)||(c>=0x0370&&c<=0x052F)||(c>=0x1E00&&c<=0x1EFF);}
std::uint32_t unicodeMapCase(std::uint32_t c,bool upper){
    if(upper){if(c>='a'&&c<='z')return c-32;if((c>=0x00E0&&c<=0x00F6)||(c>=0x00F8&&c<=0x00FE))return c-32;if(c>=0x0430&&c<=0x044F)return c-32;if(c==0x0451)return 0x0401;if(c>=0x0450&&c<=0x045F)return c-0x50;if((c>=0x03B1&&c<=0x03C1)||(c>=0x03C3&&c<=0x03CB))return c-32;}
    else{if(c>='A'&&c<='Z')return c+32;if((c>=0x00C0&&c<=0x00D6)||(c>=0x00D8&&c<=0x00DE))return c+32;if(c>=0x0410&&c<=0x042F)return c+32;if(c==0x0401)return 0x0451;if(c>=0x0400&&c<=0x040F)return c+0x50;if((c>=0x0391&&c<=0x03A1)||(c>=0x03A3&&c<=0x03AB))return c+32;}
    return c;
}
std::string unicodeCaseIR(const std::string& text,bool upper){std::string out;for(const auto& cp:utf8Codepoints(text))out+=utf8Encode(unicodeMapCase(utf8Decode(cp),upper));return out;}
std::string trimUnicodeIR(const std::string& text,bool left,bool right){auto cps=utf8Codepoints(text);std::size_t a=0,b=cps.size();if(left)while(a<b&&unicodeSpace(utf8Decode(cps[a])))++a;if(right)while(b>a&&unicodeSpace(utf8Decode(cps[b-1])))--b;std::string out;for(std::size_t i=a;i<b;++i)out+=cps[i];return out;}
template<class Pred> bool allCodepointsIR(const std::string& text,Pred pred){if(text.empty())return false;for(const auto& cp:utf8Codepoints(text)){auto c=utf8Decode(cp);if(c<0x80&&static_cast<unsigned char>(cp[0])>=0x80)return false;if(!pred(c))return false;}return true;}
std::string jsonEscapeIR(const std::string& value){std::string out;for(unsigned char c:value){switch(c){case '"':out+="\\\"";break;case '\\':out+="\\\\";break;case '\b':out+="\\b";break;case '\f':out+="\\f";break;case '\n':out+="\\n";break;case '\r':out+="\\r";break;case '\t':out+="\\t";break;default:if(c<0x20){const char* h="0123456789abcdef";out+="\\u00";out+=h[c>>4];out+=h[c&15];}else out+=static_cast<char>(c);}}return out;}
std::string jsonGetStringIR(const std::string& json,const std::string& key){const auto needle="\""+key+"\"";auto p=json.find(needle);if(p==std::string::npos)return {};p=json.find(':',p+needle.size());if(p==std::string::npos)return {};p=json.find('"',p+1);if(p==std::string::npos)return {};std::string out;for(++p;p<json.size();++p){char c=json[p];if(c=='"')return out;if(c=='\\'&&p+1<json.size()){char n=json[++p];switch(n){case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;case 'b':out+='\b';break;case 'f':out+='\f';break;case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;default:out+=n;break;}}else out+=c;}return {};}

std::filesystem::path pathFromUtf8(const std::string& text) {
    std::u8string encoded;
    encoded.reserve(text.size());
    for (unsigned char byte : text) encoded.push_back(static_cast<char8_t>(byte));
    return std::filesystem::path(encoded);
}

std::string pathToUtf8(const std::filesystem::path& path) {
    const auto encoded = path.u8string();
    return std::string(reinterpret_cast<const char*>(encoded.data()), encoded.size());
}

bool checkedAdd(std::int64_t a, std::int64_t b, std::int64_t& out) {
    if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
        (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b)) return false;
    out = a + b; return true;
}
bool checkedSub(std::int64_t a, std::int64_t b, std::int64_t& out) {
    if ((b < 0 && a > std::numeric_limits<std::int64_t>::max() + b) ||
        (b > 0 && a < std::numeric_limits<std::int64_t>::min() + b)) return false;
    out = a - b; return true;
}
bool checkedMul(std::int64_t a, std::int64_t b, std::int64_t& out) {
    if (a == 0 || b == 0) { out = 0; return true; }
    if ((a == -1 && b == std::numeric_limits<std::int64_t>::min()) ||
        (b == -1 && a == std::numeric_limits<std::int64_t>::min())) return false;
    if (a > 0) {
        if (b > 0 ? a > std::numeric_limits<std::int64_t>::max() / b
                  : b < std::numeric_limits<std::int64_t>::min() / a) return false;
    } else {
        if (b > 0 ? a < std::numeric_limits<std::int64_t>::min() / b
                  : a < std::numeric_limits<std::int64_t>::max() / b) return false;
    }
    out = a * b; return true;
}

bool truthyIR(const RuntimeValue& value) {
    if (const auto* v=std::get_if<bool>(&value.payload)) return *v;
    if (const auto* v=std::get_if<std::int64_t>(&value.payload)) return *v!=0;
    if (const auto* v=std::get_if<double>(&value.payload)) return *v!=0.0;
    if (const auto* v=std::get_if<std::string>(&value.payload)) return !v->empty();
    if (const auto* v=std::get_if<std::shared_ptr<RuntimeArray>>(&value.payload)) return *v&&!(*v)->elements.empty();
    return true;
}

bool valuesEqual(const RuntimeValue& a, const RuntimeValue& b) {
    if (a.payload.index() != b.payload.index()) return false;
    if (const auto* v = std::get_if<std::monostate>(&a.payload)) { (void)v; return true; }
    if (const auto* v = std::get_if<bool>(&a.payload)) return *v == std::get<bool>(b.payload);
    if (const auto* v = std::get_if<std::int64_t>(&a.payload)) return *v == std::get<std::int64_t>(b.payload);
    if (const auto* v = std::get_if<double>(&a.payload)) return *v == std::get<double>(b.payload);
    if (const auto* v = std::get_if<std::string>(&a.payload)) return *v == std::get<std::string>(b.payload);
    if (const auto* v = std::get_if<RuntimeEnum>(&a.payload)) return *v == std::get<RuntimeEnum>(b.payload);
    if (const auto* v = std::get_if<std::shared_ptr<RuntimeCell>>(&a.payload)) return *v == std::get<std::shared_ptr<RuntimeCell>>(b.payload);
    if (const auto* v = std::get_if<std::shared_ptr<RuntimeArray>>(&a.payload)) {
        const auto& rhs = std::get<std::shared_ptr<RuntimeArray>>(b.payload);
        if (!*v || !rhs || (*v)->elements.size() != rhs->elements.size()) return !*v && !rhs;
        for (std::size_t i = 0; i < (*v)->elements.size(); ++i)
            if (!valuesEqual((*v)->elements[i], rhs->elements[i])) return false;
        return true;
    }
    if (const auto* v = std::get_if<std::shared_ptr<RuntimeStruct>>(&a.payload)) {
        const auto& rhs = std::get<std::shared_ptr<RuntimeStruct>>(b.payload);
        if (!*v || !rhs || (*v)->typeName != rhs->typeName || (*v)->fields.size() != rhs->fields.size()) return !*v && !rhs;
        for (std::size_t i = 0; i < (*v)->fields.size(); ++i)
            if ((*v)->fields[i].first != rhs->fields[i].first || !valuesEqual((*v)->fields[i].second, rhs->fields[i].second)) return false;
        return true;
    }
    return false;
}

std::string formatValue(const RuntimeValue& value) {
    if (std::holds_alternative<std::monostate>(value.payload)) return "nil";
    if (const auto* v = std::get_if<bool>(&value.payload)) return *v ? "true" : "false";
    if (const auto* v = std::get_if<std::int64_t>(&value.payload)) return std::to_string(*v);
    if (const auto* v = std::get_if<double>(&value.payload)) {
        std::ostringstream out; out << std::setprecision(15) << *v; return out.str();
    }
    if (const auto* v = std::get_if<std::string>(&value.payload)) return *v;
    if (const auto* v = std::get_if<RuntimeEnum>(&value.payload)) return v->typeName + "." + v->variant;
    if (const auto* v = std::get_if<std::shared_ptr<RuntimeArray>>(&value.payload)) {
        std::ostringstream out; out << '[';
        if (*v) for (std::size_t i = 0; i < (*v)->elements.size(); ++i) { if (i) out << ", "; out << formatValue((*v)->elements[i]); }
        out << ']'; return out.str();
    }
    if (const auto* v = std::get_if<std::shared_ptr<RuntimeStruct>>(&value.payload)) {
        std::ostringstream out; if (!*v) return "<null-struct>"; out << (*v)->typeName << "{";
        if (*v) for (std::size_t i = 0; i < (*v)->fields.size(); ++i) { if (i) out << ", "; out << (*v)->fields[i].first << ": " << formatValue((*v)->fields[i].second); }
        out << '}'; return out.str();
    }
    return "<pointer>";
}

class Engine {
public:
    Engine(const Module& module, ExecutionOptions options) : module_(module), options_(options) {
        functions_.reserve(module.functions.size());
        if (options_.collectProfile) functionProfiles_.reserve(module.functions.size());
        for (const auto& fn : module.functions) {
            functions_.emplace(fn.name, &fn);
            if (options_.collectProfile) functionProfiles_.emplace(fn.name, FunctionProfile{fn.name});
        }
        if (options_.collectProfile) opcodeCounts_.resize(static_cast<std::size_t>(Opcode::Return) + 1, 0);
        if (!options_.output) options_.output = &std::cout;
        if (!options_.assets) options_.assets = &ownedAssets_;
    }

    ExecutionResult execute(const std::string& entry) {
        ExecutionResult result;
        std::vector<VerificationError> errors;
        if (!verify(module_, errors)) {
            result.error = errors.empty() ? "IR verification failed" : "IR verification failed: " + errors.front().message;
            if (!errors.empty()) { result.function = errors.front().function; result.block = errors.front().block; result.instructionIndex = errors.front().instructionIndex; result.location = errors.front().location; }
            return result;
        }
        const auto found = functions_.find(entry);
        if (found == functions_.end()) { result.error = "entry function '" + entry + "' was not found"; return result; }
        const auto executionStarted = options_.collectProfile
            ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        try {
            result.value = call(*found->second, {}, 0);
            result.success = true;
        } catch (const RuntimeFault& fault) {
            result.error = fault.what();
            result.function = currentFunction_;
            result.block = currentBlock_;
            result.instructionIndex = currentInstruction_;
            result.location = currentLocation_;
        }
        result.instructionsExecuted = steps_;
        if (options_.collectProfile) {
            result.elapsedNanoseconds = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - executionStarted).count());
            result.opcodeCounts = opcodeCounts_;
            result.functionProfiles.reserve(functionProfiles_.size());
            for (const auto& [name, profile] : functionProfiles_) {
                (void)name;
                if (profile.calls != 0) result.functionProfiles.push_back(profile);
            }
        }
        return result;
    }

private:
    const Module& module_;
    ExecutionOptions options_;
    AssetEngine ownedAssets_;
    std::unordered_map<std::string, const Function*> functions_;
    std::size_t steps_{0};
    std::vector<std::uint64_t> opcodeCounts_;
    std::unordered_map<std::string, FunctionProfile> functionProfiles_;
    std::uint64_t profilerStatements_{0}, profilerCalls_{0}, profilerLoops_{0};
    std::size_t profilerMaxDepth_{0};
    std::size_t resourceWarningLimit_{64u*1024u*1024u};
    std::chrono::steady_clock::time_point profilerStarted_{std::chrono::steady_clock::now()};
    std::string currentFunction_, currentBlock_;
    std::size_t currentInstruction_{0};
    SourceLocation currentLocation_;

    void recordInstruction(Opcode opcode) {
        if (!options_.collectProfile) return;
        const auto index = static_cast<std::size_t>(opcode);
        if (index < opcodeCounts_.size()) ++opcodeCounts_[index];
        const auto profile = functionProfiles_.find(currentFunction_);
        if (profile != functionProfiles_.end()) ++profile->second.instructions;
    }

    RuntimeValue operand(const Operand& op, const std::unordered_map<ValueId, RuntimeValue>& values) {
        if (const auto* ref = std::get_if<ValueRef>(&op)) {
            const auto it = values.find(ref->id);
            if (it == values.end()) throw RuntimeFault("runtime read of undefined IR value %" + std::to_string(ref->id));
            return it->second;
        }
        const auto& c = std::get<Constant>(op);
        return RuntimeValue{c.type, std::visit([](const auto& v) -> RuntimePayload { return v; }, c.value)};
    }

    std::int64_t integer(const RuntimeValue& value, const char* what) {
        const auto* v = std::get_if<std::int64_t>(&value.payload);
        if (!v) throw RuntimeFault(std::string(what) + " must be an integer");
        return *v;
    }
    double number(const RuntimeValue& value, const char* what) {
        if (const auto* v = std::get_if<double>(&value.payload)) return *v;
        if (const auto* v = std::get_if<std::int64_t>(&value.payload)) return static_cast<double>(*v);
        throw RuntimeFault(std::string(what) + " must be numeric");
    }
    bool boolean(const RuntimeValue& value, const char* what) {
        const auto* v = std::get_if<bool>(&value.payload);
        if (!v) throw RuntimeFault(std::string(what) + " must be bool");
        return *v;
    }
    std::string string(const RuntimeValue& value, const char* what) {
        const auto* v = std::get_if<std::string>(&value.payload);
        if (!v) throw RuntimeFault(std::string(what) + " must be string");
        return *v;
    }

    RuntimeValue call(const Function& function, const std::vector<RuntimeValue>& arguments, std::size_t depth) {
        if (depth >= options_.maxCallDepth) throw RuntimeFault("maximum IR call depth exceeded");
        ++profilerCalls_; profilerMaxDepth_=std::max(profilerMaxDepth_,depth+1);
        auto profileIt = functionProfiles_.end();
        if (options_.collectProfile) {
            profileIt = functionProfiles_.find(function.name);
            if (profileIt != functionProfiles_.end()) ++profileIt->second.calls;
        }
        struct ProfileTimer {
            std::uint64_t* destination{};
            std::chrono::steady_clock::time_point started{};
            explicit ProfileTimer(std::uint64_t* target) : destination(target) {
                if (destination) started = std::chrono::steady_clock::now();
            }
            ~ProfileTimer() {
                if (destination) *destination += static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - started).count());
            }
        } profileTimer(options_.collectProfile && profileIt != functionProfiles_.end() ? &profileIt->second.inclusiveNanoseconds : nullptr);
        if (arguments.size() != function.parameters.size()) throw RuntimeFault("internal call argument count mismatch for '" + function.name + "'");
        std::unordered_map<ValueId, RuntimeValue> values;
        for (std::size_t i = 0; i < arguments.size(); ++i) values.emplace(function.parameters[i].id, arguments[i]);
        std::unordered_map<BlockId, const BasicBlock*> blocks;
        for (const auto& block : function.blocks) blocks.emplace(block.id, &block);
        if (function.blocks.empty()) throw RuntimeFault("function '" + function.name + "' has no entry block");
        BlockId current = function.blocks.front().id;
        std::optional<BlockId> predecessor;
        const auto previousFunction = currentFunction_;
        currentFunction_ = function.name;

        while (true) {
            const auto blockIt = blocks.find(current);
            if (blockIt == blocks.end()) throw RuntimeFault("branch reached an unknown basic block");
            const BasicBlock& block = *blockIt->second;
            currentBlock_ = block.name;
            // PHI nodes are evaluated as a group at block entry, against the incoming edge.
            std::vector<std::pair<ValueId, RuntimeValue>> phiResults;
            std::size_t firstNonPhi = 0;
            for (; firstNonPhi < block.instructions.size() && block.instructions[firstNonPhi].opcode == Opcode::Phi; ++firstNonPhi) {
                const auto& ins = block.instructions[firstNonPhi];
                currentInstruction_ = firstNonPhi; currentLocation_ = ins.location;
                if (++steps_ > options_.maxInstructions) throw RuntimeFault("maximum IR instruction budget exceeded (limit: " + std::to_string(options_.maxInstructions) + ", executed: " + std::to_string(steps_) + ")");
                ++profilerStatements_;
                recordInstruction(ins.opcode);
                if (!predecessor) throw RuntimeFault("PHI instruction executed without a predecessor edge");
                const auto incoming = std::find_if(ins.incoming.begin(), ins.incoming.end(), [&](const PhiIncoming& item) { return item.predecessor == *predecessor; });
                if (incoming == ins.incoming.end()) throw RuntimeFault("PHI has no value for the incoming predecessor");
                phiResults.emplace_back(ins.result->id, operand(incoming->value, values));
            }
            for (auto& [id, value] : phiResults) values[id] = std::move(value);

            bool transferred = false;
            for (std::size_t i = firstNonPhi; i < block.instructions.size(); ++i) {
                const auto& ins = block.instructions[i];
                currentInstruction_ = i; currentLocation_ = ins.location;
                if (++steps_ > options_.maxInstructions) throw RuntimeFault("maximum IR instruction budget exceeded (limit: " + std::to_string(options_.maxInstructions) + ", executed: " + std::to_string(steps_) + ")");
                ++profilerStatements_;
                recordInstruction(ins.opcode);
                auto get = [&](std::size_t index) { return operand(ins.operands.at(index), values); };
                auto setResult = [&](RuntimeValue value) { if (ins.result) values[ins.result->id] = std::move(value); };
                switch (ins.opcode) {
                case Opcode::Constant: setResult(get(0)); break;
                case Opcode::Add: case Opcode::Subtract: case Opcode::Multiply: case Opcode::Divide: case Opcode::Modulo: {
                    auto a = get(0), b = get(1);
                    if (const auto* sa = std::get_if<std::string>(&a.payload)) {
                        if (ins.opcode != Opcode::Add) throw RuntimeFault("only string addition is supported");
                        setResult({ins.result->type, *sa + string(b, "right operand")}); break;
                    }
                    if (ins.result->type.kind == TypeKind::I64) {
                        const auto x = integer(a, "left operand"), y = integer(b, "right operand"); std::int64_t out = 0;
                        if (ins.opcode == Opcode::Add && !checkedAdd(x,y,out)) throw RuntimeFault("integer overflow in add");
                        if (ins.opcode == Opcode::Subtract && !checkedSub(x,y,out)) throw RuntimeFault("integer overflow in subtract");
                        if (ins.opcode == Opcode::Multiply && !checkedMul(x,y,out)) throw RuntimeFault("integer overflow in multiply");
                        if (ins.opcode == Opcode::Divide) { if (y == 0) throw RuntimeFault("division by zero"); if (x == std::numeric_limits<std::int64_t>::min() && y == -1) throw RuntimeFault("integer overflow in divide"); out = x / y; }
                        if (ins.opcode == Opcode::Modulo) { if (y == 0) throw RuntimeFault("modulo by zero"); if (x == std::numeric_limits<std::int64_t>::min() && y == -1) out = 0; else out = x % y; }
                        setResult({ins.result->type, out});
                    } else {
                        const double x = number(a,"left operand"), y = number(b,"right operand"); double out = 0;
                        if (ins.opcode == Opcode::Add) out = x + y;
                        if (ins.opcode == Opcode::Subtract) out = x - y;
                        if (ins.opcode == Opcode::Multiply) out = x * y;
                        if (ins.opcode == Opcode::Divide) {
                            if (y == 0.0) throw RuntimeFault("division by zero");
                            out = x / y;
                        }
                        setResult({ins.result->type,out});
                    }
                    break;
                }
                case Opcode::Not: setResult({ins.result->type, !boolean(get(0), "not operand")}); break;
                case Opcode::Equal: case Opcode::NotEqual: case Opcode::Less: case Opcode::LessEqual: case Opcode::Greater: case Opcode::GreaterEqual: {
                    const auto a=get(0), b=get(1); bool out=false;
                    if (ins.opcode == Opcode::Equal || ins.opcode == Opcode::NotEqual) { out=valuesEqual(a,b); if(ins.opcode==Opcode::NotEqual) out=!out; }
                    else if (const auto* x=std::get_if<std::int64_t>(&a.payload)) { const auto y=integer(b,"comparison operand"); if(ins.opcode==Opcode::Less)out=*x<y; if(ins.opcode==Opcode::LessEqual)out=*x<=y; if(ins.opcode==Opcode::Greater)out=*x>y; if(ins.opcode==Opcode::GreaterEqual)out=*x>=y; }
                    else if (std::holds_alternative<double>(a.payload)) { const double x=number(a,"comparison operand"), y=number(b,"comparison operand"); if(ins.opcode==Opcode::Less)out=x<y; if(ins.opcode==Opcode::LessEqual)out=x<=y; if(ins.opcode==Opcode::Greater)out=x>y; if(ins.opcode==Opcode::GreaterEqual)out=x>=y; }
                    else { const auto x=string(a,"comparison operand"), y=string(b,"comparison operand"); if(ins.opcode==Opcode::Less)out=x<y; if(ins.opcode==Opcode::LessEqual)out=x<=y; if(ins.opcode==Opcode::Greater)out=x>y; if(ins.opcode==Opcode::GreaterEqual)out=x>=y; }
                    setResult({ins.result->type,out}); break;
                }
                case Opcode::Alloca: setResult({ins.result->type, std::make_shared<RuntimeCell>()}); break;
                case Opcode::Load: { auto ptr=get(0); auto cell=std::get_if<std::shared_ptr<RuntimeCell>>(&ptr.payload); if(!cell||!*cell) throw RuntimeFault("load from invalid pointer"); if(!(*cell)->value) throw RuntimeFault("load from uninitialized memory"); setResult(*(*cell)->value); break; }
                case Opcode::Store: { auto ptr=get(0); auto cell=std::get_if<std::shared_ptr<RuntimeCell>>(&ptr.payload); if(!cell||!*cell) throw RuntimeFault("store to invalid pointer"); (*cell)->value=get(1); break; }
                case Opcode::Call: { std::vector<RuntimeValue> args; for(const auto& op:ins.operands) args.push_back(operand(op,values)); const auto callee=functions_.find(ins.symbol); if(callee==functions_.end()) throw RuntimeFault("unknown IR function '"+ins.symbol+"'"); auto returned=call(*callee->second,args,depth+1); if(ins.result) setResult(std::move(returned)); break; }
                case Opcode::ArrayCreate: { auto array=std::make_shared<RuntimeArray>(); for(const auto& op:ins.operands) array->elements.push_back(operand(op,values)); setResult({ins.result->type,array}); break; }
                case Opcode::ArrayGet: { auto a=get(0); auto p=std::get_if<std::shared_ptr<RuntimeArray>>(&a.payload); if(!p||!*p) throw RuntimeFault("array.get on invalid array"); auto index=integer(get(1),"array index"); if(index<0||static_cast<std::uint64_t>(index)>=(*p)->elements.size()) throw RuntimeFault("array index out of bounds"); setResult((*p)->elements[static_cast<std::size_t>(index)]); break; }
                case Opcode::ArraySet: { auto a=get(0); auto p=std::get_if<std::shared_ptr<RuntimeArray>>(&a.payload); if(!p||!*p) throw RuntimeFault("array.set on invalid array"); auto index=integer(get(1),"array index"); if(index<0||static_cast<std::uint64_t>(index)>=(*p)->elements.size()) throw RuntimeFault("array index out of bounds"); (*p)->elements[static_cast<std::size_t>(index)]=get(2); break; }
                case Opcode::Length: { auto a=get(0); if(const auto* p=std::get_if<std::shared_ptr<RuntimeArray>>(&a.payload)) setResult({ins.result->type,static_cast<std::int64_t>((*p)->elements.size())}); else setResult({ins.result->type,static_cast<std::int64_t>(utf8Codepoints(string(a,"length operand")).size())}); break; }
                case Opcode::StringGet: { auto s=string(get(0),"string.get operand"); auto chars=utf8Codepoints(s); auto index=integer(get(1),"string index"); if(index<0||static_cast<std::uint64_t>(index)>=chars.size()) throw RuntimeFault("string index out of bounds"); setResult({ins.result->type,chars[static_cast<std::size_t>(index)]}); break; }
                case Opcode::EnumCreate: setResult({ins.result->type,RuntimeEnum{ins.result->type.name,ins.symbol}}); break;
                case Opcode::StructCreate: { auto object=std::make_shared<RuntimeStruct>(); object->typeName=ins.result->type.name; const auto def=std::find_if(module_.structTypes.begin(),module_.structTypes.end(),[&](const StructDefinition& d){return d.name==object->typeName;}); if(def==module_.structTypes.end()) throw RuntimeFault("unknown struct definition '"+object->typeName+"'"); for(std::size_t k=0;k<def->fields.size();++k) object->fields.emplace_back(def->fields[k].name,operand(ins.operands[k],values)); setResult({ins.result->type,object}); break; }
                case Opcode::FieldGet: case Opcode::FieldSet: { auto object=get(0); auto p=std::get_if<std::shared_ptr<RuntimeStruct>>(&object.payload); if(!p||!*p) throw RuntimeFault("field access on invalid struct"); const auto fieldName=std::get<std::string>(std::get<Constant>(ins.operands[1]).value); auto field=std::find_if((*p)->fields.begin(),(*p)->fields.end(),[&](const auto& f){return f.first==fieldName;}); if(field==(*p)->fields.end()) throw RuntimeFault("unknown struct field '"+fieldName+"'"); if(ins.opcode==Opcode::FieldGet) setResult(field->second); else field->second=get(2); break; }
                case Opcode::Phi: throw RuntimeFault("internal error: PHI was not handled at block entry");
                case Opcode::IntrinsicCall: {
                    std::vector<RuntimeValue> args; for(const auto& op:ins.operands) args.push_back(operand(op,values));
                    const auto& n=ins.symbol;
                    if(n.rfind("orbit.profiler.",0)==0){
                        const auto method=n.substr(15);const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-profilerStarted_).count();
                        if(method=="statements")setResult({ins.result->type,static_cast<std::int64_t>(profilerStatements_)});
                        else if(method=="function_calls")setResult({ins.result->type,static_cast<std::int64_t>(profilerCalls_)});
                        else if(method=="loop_iterations")setResult({ins.result->type,static_cast<std::int64_t>(profilerLoops_)});
                        else if(method=="max_call_depth")setResult({ins.result->type,static_cast<std::int64_t>(profilerMaxDepth_)});
                        else if(method=="elapsed_ms")setResult({ins.result->type,static_cast<std::int64_t>(elapsed)});
                        else if(method=="reset"){profilerStatements_=profilerCalls_=profilerLoops_=0;profilerMaxDepth_=0;profilerStarted_=std::chrono::steady_clock::now();setResult({ins.result->type,std::int64_t{0}});}
                        else if(method=="report") {auto bytes=(options_.assets?options_.assets:&ownedAssets_)->estimatedMemoryBytes()+(options_.graphics?options_.graphics->estimatedMemoryBytes():0);(*options_.output)<<"ORBIT PROFILER 0.1 (IR)\n  elapsed_ms: "<<elapsed<<"\n  instructions: "<<profilerStatements_<<"\n  function_calls: "<<profilerCalls_<<"\n  loop_iterations: "<<profilerLoops_<<"\n  max_call_depth: "<<profilerMaxDepth_<<"\n  estimated_memory_bytes: "<<bytes<<"\n";setResult({ins.result->type,std::int64_t{0}});}
                        else throw RuntimeFault("unknown ORBIT profiler method '"+method+"'");
                    }
                    else if(n.rfind("orbit.resources.",0)==0){
                        const auto method=n.substr(16);auto& assets=options_.assets?*options_.assets:ownedAssets_;const auto bytes=assets.estimatedMemoryBytes()+(options_.graphics?options_.graphics->estimatedMemoryBytes():0);
                        if(method=="set_warning_limit"){auto limit=integer(args.at(0),"resource warning limit");if(limit<0||limit>1099511627776ll)throw RuntimeFault("resource warning limit is outside supported range");resourceWarningLimit_=static_cast<std::size_t>(limit);setResult({ins.result->type,true});}
                        else if(method=="asset_count")setResult({ins.result->type,static_cast<std::int64_t>(assets.assetCount())});
                        else if(method=="instance_count")setResult({ins.result->type,static_cast<std::int64_t>(assets.instanceCount())});
                        else if(method=="vertex_count")setResult({ins.result->type,static_cast<std::int64_t>(assets.totalVertexCount())});
                        else if(method=="triangle_count")setResult({ins.result->type,static_cast<std::int64_t>(assets.totalTriangleCount())});
                        else if(method=="window_count")setResult({ins.result->type,static_cast<std::int64_t>(options_.graphics?options_.graphics->windowCount():0)});
                        else if(method=="estimated_bytes")setResult({ins.result->type,static_cast<std::int64_t>(std::min<std::size_t>(bytes,static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max())))});
                        else if(method=="warning_limit")setResult({ins.result->type,static_cast<std::int64_t>(resourceWarningLimit_)});
                        else if(method=="warning_exceeded")setResult({ins.result->type,resourceWarningLimit_!=0&&bytes>resourceWarningLimit_});
                        else throw RuntimeFault("unknown ORBIT resource method '"+method+"'");
                    }
                    else if (n.rfind("og3d_asset.", 0) == 0) {
                        if (!options_.assets) throw RuntimeFault("ORBIT ASSET ENGINE is unavailable");
                        AssetEngine& assets = *options_.assets;
                        const std::string method = n.substr(11);
                        std::string error;
                        auto id = [&](std::size_t index) -> std::int64_t {
                            if (index >= args.size()) throw RuntimeFault("missing asset integer argument");
                            return integer(args[index], "asset handle/index");
                        };
                        auto num = [&](std::size_t index) -> double {
                            if (index >= args.size()) throw RuntimeFault("missing asset numeric argument");
                            return number(args[index], "asset coordinate");
                        };
                        auto text = [&](std::size_t index) -> std::string {
                            if (index >= args.size()) throw RuntimeFault("missing asset string argument");
                            return string(args[index], "asset string");
                        };
                        auto fail = [&]() -> void { throw RuntimeFault(error.empty() ? "ORBIT ASSET ENGINE operation failed" : error); };
                        RuntimeValue returned{Type::i64Type(), std::int64_t{0}};
                        if (method == "Create") returned.payload = assets.create();
                        else if (method == "Clone") { auto value=assets.clone(id(0),error); if(!value)fail(); returned.payload=value; }
                        else if (method == "Clear") { if(!assets.clear(id(0),error))fail(); }
                        else if (method == "SetVertex") { if(!assets.setVertex(id(0),id(1),num(2),num(3),num(4),error))fail(); }
                        else if (method == "VertexCount") returned.payload=static_cast<std::int64_t>(assets.vertexCount(id(0)));
                        else if (method == "TriangleCount") returned.payload=static_cast<std::int64_t>(assets.triangleCount(id(0)));
                        else if (method == "Load") { auto value=assets.load(text(0),error); if(!value)fail(); returned.payload=value; }
                        else if (method == "Validate") { if(!assets.validate(text(0),error))fail(); returned={Type::boolType(),true}; }
                        else if (method == "Save") { if(!assets.save(id(0),text(1),error))fail(); returned={Type::boolType(),true}; }
                        else if (method == "AddVertex") { if(!assets.addVertex(id(0),num(1),num(2),num(3),error))fail(); }
                        else if (method == "AddTriangle") { if(!assets.addTriangle(id(0),id(1),id(2),id(3),error))fail(); }
                        else if (method == "SetColor") { if(!assets.setColor(id(0),static_cast<int>(id(1)),static_cast<int>(id(2)),static_cast<int>(id(3)),error))fail(); }
                        else if (method == "SetName") { if(!assets.setName(id(0),text(1),error))fail(); }
                        else if (method == "Spawn") { auto value=assets.spawn(id(0),num(1),num(2),num(3),error); if(!value)fail(); returned.payload=value; }
                        else if (method == "SetPosition" || method == "SetRotation" || method == "SetScale") {
                            const auto handle=id(0); const auto x=num(1),y=num(2),z=num(3);
                            const bool ok=method=="SetPosition"?assets.setPosition(handle,x,y,z,error):method=="SetRotation"?assets.setRotation(handle,x,y,z,error):assets.setScale(handle,x,y,z,error);
                            if(!ok)fail();
                        }
                        else if (method == "SetVisible") { if(!assets.setVisible(id(0),boolean(args.at(1),"asset visibility"),error))fail(); }
                        else if (method == "Remove") { if(!assets.remove(id(0),error))fail(); }
                        else if (method == "Unload") { if(!assets.unload(id(0),error))fail(); }
                        else if (method == "AssetCount") returned.payload=static_cast<std::int64_t>(assets.assetCount());
                        else if (method == "InstanceCount") returned.payload=static_cast<std::int64_t>(assets.instanceCount());
                        else if (method == "Draw") {
                            if (!options_.graphics) throw RuntimeFault("ORBIT ASSET ENGINE Draw requires an active graphics backend");
                            const auto* instance=assets.getInstance(id(1));
                            if(!instance) throw RuntimeFault("unknown asset instance handle");
                            if(instance->visible) {
                                const auto* asset=assets.getAsset(instance->asset);
                                if(!asset) throw RuntimeFault("asset instance refers to an unavailable mesh");
                                const double rx=instance->rx*3.141592653589793/180.0, ry=instance->ry*3.141592653589793/180.0, rz=instance->rz*3.141592653589793/180.0;
                                const double cx=std::cos(rx),sx=std::sin(rx),cy=std::cos(ry),sy=std::sin(ry),cz=std::cos(rz),sz=std::sin(rz);
                                auto transform=[&](const AssetVertex& v){double x=v.x*instance->sx,y=v.y*instance->sy,z=v.z*instance->sz;double y1=y*cx-z*sx,z1=y*sx+z*cx;double x2=x*cy+z1*sy,z2=-x*sy+z1*cy;return AssetVertex{x2*cz-y1*sz+instance->x,x2*sz+y1*cz+instance->y,z2+instance->z};};
                                for(const auto& tri:asset->triangles){auto a=transform(asset->vertices.at(tri.a)),b=transform(asset->vertices.at(tri.b)),c=transform(asset->vertices.at(tri.c));if(!options_.graphics->triangle3D(id(0),a.x,a.y,a.z,b.x,b.y,b.z,c.x,c.y,c.z,asset->red,asset->green,asset->blue,error))fail();}
                            }
                        }
                        if(ins.result) { returned.type=ins.result->type; setResult(std::move(returned)); }
                    }
                    else if(n=="print") { for(std::size_t k=0;k<args.size();++k){if(k)(*options_.output)<<' ';(*options_.output)<<formatValue(args[k]);} (*options_.output)<<'\n'; }
                    else if(n=="to_string") setResult({ins.result->type,formatValue(args[0])});
                    else if(n=="write_text") { std::ofstream file(string(args[0],"write_text path"),std::ios::binary); bool ok=static_cast<bool>(file); if(ok){file<<string(args[1],"write_text contents");ok=static_cast<bool>(file);} setResult({ins.result->type,ok}); }
                    else if(n=="push") { auto p=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload); if(!p||!*p)throw RuntimeFault("push expects an array"); (*p)->elements.push_back(args[1]); setResult({ins.result->type,static_cast<std::int64_t>((*p)->elements.size())}); }
                    else if(n=="pop") { auto p=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload); if(!p||!*p)throw RuntimeFault("pop expects an array"); if((*p)->elements.empty())throw RuntimeFault("pop from empty array"); auto v=(*p)->elements.back();(*p)->elements.pop_back();setResult(std::move(v)); }
                    else if(n=="len") {
                        if(args.size()!=1) throw RuntimeFault("len expects one argument");
                        if(auto p=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload)) setResult({ins.result->type,static_cast<std::int64_t>((*p)?(*p)->elements.size():0)});
                        else setResult({ins.result->type,static_cast<std::int64_t>(utf8Codepoints(string(args[0],"len")).size())});
                    }
                    else if(n=="clear" || n=="has_index" || n=="array_capacity" || n=="array_shrink_to_fit" || n=="array_reserve" || n=="get" || n=="set" || n=="remove" || n=="has" || n=="insert") {
                        if(args.empty()) throw RuntimeFault(n+" expects an array");
                        auto p=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload);
                        if(!p||!*p) throw RuntimeFault(n+" expects an array");
                        auto& values=(*p)->elements;
                        auto idx=[&](std::size_t at)->std::size_t { if(at>=args.size()) throw RuntimeFault(n+" is missing an index"); auto v=integer(args[at],"array index"); if(v<0||static_cast<std::uint64_t>(v)>values.size()) throw RuntimeFault("array index out of bounds"); return static_cast<std::size_t>(v); };
                        if(n=="clear") { if(args.size()!=1) throw RuntimeFault("clear expects one array"); const auto old=values.size(); values.clear(); if(ins.result)setResult({ins.result->type,static_cast<std::int64_t>(old)}); }
                        else if(n=="has_index"||n=="has") { if(args.size()!=2) throw RuntimeFault(n+" expects array and index"); auto i=integer(args[1],"array index"); setResult({ins.result->type,i>=0&&static_cast<std::uint64_t>(i)<values.size()}); }
                        else if(n=="array_capacity") { if(args.size()!=1) throw RuntimeFault("array_capacity expects one array"); setResult({ins.result->type,static_cast<std::int64_t>((*p)->elements.capacity())}); }
                        else if(n=="array_shrink_to_fit") { if(args.size()!=1) throw RuntimeFault("array_shrink_to_fit expects one array"); values.shrink_to_fit(); if(ins.result)setResult({ins.result->type,static_cast<std::int64_t>(values.capacity())}); }
                        else if(n=="array_reserve") { if(args.size()!=2) throw RuntimeFault("array_reserve expects array and capacity"); auto c=integer(args[1],"array capacity"); if(c<0||c>1'000'000) throw RuntimeFault("array capacity is outside supported range"); values.reserve(static_cast<std::size_t>(c)); if(ins.result)setResult({ins.result->type,static_cast<std::int64_t>(values.capacity())}); }
                        else if(n=="get") { if(args.size()!=2) throw RuntimeFault("get expects array and index"); auto i=idx(1); if(i>=values.size()) throw RuntimeFault("array index out of bounds"); setResult(values[i]); }
                        else if(n=="set") { if(args.size()!=3) throw RuntimeFault("set expects array, index and value"); auto i=idx(1); if(i>=values.size()) throw RuntimeFault("array index out of bounds"); values[i]=args[2]; }
                        else if(n=="remove") { if(args.size()!=2) throw RuntimeFault("remove expects array and index"); auto i=idx(1); if(i>=values.size()) throw RuntimeFault("array index out of bounds"); auto removed=values[i]; values.erase(values.begin()+static_cast<std::ptrdiff_t>(i)); if(ins.result)setResult(std::move(removed)); }
                        else if(n=="insert") { if(args.size()!=3) throw RuntimeFault("insert expects array, index and value"); auto i=idx(1); values.insert(values.begin()+static_cast<std::ptrdiff_t>(i),args[2]); if(ins.result)setResult({ins.result->type,static_cast<std::int64_t>(values.size())}); }
                    }
                    else if(n=="trim" || n=="trim_start" || n=="trim_end" || n=="reverse" || n=="contains" || n=="starts_with" || n=="ends_with" || n=="replace" || n=="repeat" || n=="index_of" || n=="last_index_of" || n=="split" || n=="join") {
                        if(n=="reverse" && args.size()==1 && std::holds_alternative<std::shared_ptr<RuntimeArray>>(args[0].payload)) { auto source=std::get<std::shared_ptr<RuntimeArray>>(args[0].payload); auto copy=std::make_shared<RuntimeArray>(); if(source)copy->elements.assign(source->elements.rbegin(),source->elements.rend()); setResult({ins.result->type,copy}); }
                        else if(n=="trim"||n=="trim_start"||n=="trim_end") { if(args.size()!=1) throw RuntimeFault(n+" expects one string"); auto v=string(args[0],n.c_str()); setResult({ins.result->type,trimUnicodeIR(v,n!="trim_end",n!="trim_start")}); }
                        else if(n=="reverse") { if(args.size()!=1) throw RuntimeFault("reverse expects one string or array"); auto chars=utf8Codepoints(string(args[0],"reverse")); std::reverse(chars.begin(),chars.end()); std::string out; for(const auto& c:chars)out+=c; setResult({ins.result->type,std::move(out)}); }
                        else if(n=="contains"||n=="starts_with"||n=="ends_with"||n=="index_of"||n=="last_index_of") { if(args.size()!=2) throw RuntimeFault(n+" expects two arguments"); if(auto array=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload)){if(!*array)throw RuntimeFault(n+" received an invalid array");auto found=(*array)->elements.end();if(n=="index_of"||n=="contains")found=std::find_if((*array)->elements.begin(),(*array)->elements.end(),[&](const RuntimeValue& v){return valuesEqual(v,args[1]) || ((std::holds_alternative<std::int64_t>(v.payload)||std::holds_alternative<double>(v.payload))&&(std::holds_alternative<std::int64_t>(args[1].payload)||std::holds_alternative<double>(args[1].payload))&&number(v,"array value")==number(args[1],"search value"));});else if(n=="last_index_of")found=std::find_if((*array)->elements.rbegin(),(*array)->elements.rend(),[&](const RuntimeValue& v){return valuesEqual(v,args[1]) || ((std::holds_alternative<std::int64_t>(v.payload)||std::holds_alternative<double>(v.payload))&&(std::holds_alternative<std::int64_t>(args[1].payload)||std::holds_alternative<double>(args[1].payload))&&number(v,"array value")==number(args[1],"search value"));}).base();if(n=="contains")setResult({ins.result->type,found!=(*array)->elements.end()});else if(n=="index_of")setResult({ins.result->type,found==(*array)->elements.end()?std::int64_t{-1}:static_cast<std::int64_t>(found-(*array)->elements.begin())});else if(n=="last_index_of"){auto reverseFound=std::find_if((*array)->elements.rbegin(),(*array)->elements.rend(),[&](const RuntimeValue& v){return valuesEqual(v,args[1]) || ((std::holds_alternative<std::int64_t>(v.payload)||std::holds_alternative<double>(v.payload))&&(std::holds_alternative<std::int64_t>(args[1].payload)||std::holds_alternative<double>(args[1].payload))&&number(v,"array value")==number(args[1],"search value"));});setResult({ins.result->type,reverseFound==(*array)->elements.rend()?std::int64_t{-1}:static_cast<std::int64_t>((*array)->elements.size()-1-static_cast<std::size_t>(reverseFound-(*array)->elements.rbegin()))});}else throw RuntimeFault(n+" is only defined for strings or arrays where supported");}else{const auto a=string(args[0],n.c_str()),b=string(args[1],n.c_str());if(n=="contains")setResult({ins.result->type,a.find(b)!=std::string::npos});else if(n=="starts_with")setResult({ins.result->type,a.rfind(b,0)==0});else if(n=="ends_with")setResult({ins.result->type,b.size()<=a.size()&&a.compare(a.size()-b.size(),b.size(),b)==0});else{auto pos=n=="index_of"?a.find(b):a.rfind(b);setResult({ins.result->type,pos==std::string::npos?std::int64_t{-1}:static_cast<std::int64_t>(utf8Codepoints(a.substr(0,pos)).size())});}} }
                        else if(n=="replace") { if(args.size()!=3) throw RuntimeFault("replace expects text, search and replacement"); auto v=string(args[0],"replace"),from=string(args[1],"replace"),to=string(args[2],"replace"); if(!from.empty()){std::size_t pos=0;while((pos=v.find(from,pos))!=std::string::npos){v.replace(pos,from.size(),to);pos+=to.size();}} setResult({ins.result->type,std::move(v)}); }
                        else if(n=="repeat") { if(args.size()!=2) throw RuntimeFault("repeat expects text and count"); auto v=string(args[0],"repeat"); auto count=integer(args[1],"repeat count"); if(count<0||count>1'000'000||(!v.empty()&&static_cast<std::uint64_t>(count)>16'777'216/v.size()))throw RuntimeFault("repeat result exceeds supported size"); std::string out;out.reserve(v.size()*static_cast<std::size_t>(count));for(std::int64_t i=0;i<count;++i)out+=v;setResult({ins.result->type,std::move(out)}); }
                        else if(n=="split") { if(args.size()!=2) throw RuntimeFault("split expects text and separator"); auto v=string(args[0],"split"),sep=string(args[1],"split"); auto out=std::make_shared<RuntimeArray>(); if(sep.empty()){for(auto& c:utf8Codepoints(v))out->elements.push_back({Type::stringType(),c});}else{std::size_t pos=0;while(true){auto next=v.find(sep,pos);out->elements.push_back({Type::stringType(),v.substr(pos,next==std::string::npos?next:next-pos)});if(next==std::string::npos)break;pos=next+sep.size();}}setResult({ins.result->type,out}); }
                        else if(n=="join") { if(args.size()!=2) throw RuntimeFault("join expects array and separator"); auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload);if(!a||!*a)throw RuntimeFault("join expects an array");auto sep=string(args[1],"join separator");std::string out;for(std::size_t i=0;i<(*a)->elements.size();++i){if(i)out+=sep;out+=formatValue((*a)->elements[i]);}setResult({ins.result->type,std::move(out)}); }
                    }
                    else if(n=="upper"||n=="lower"||n=="trim"||n=="trim_start"||n=="trim_end") {
                        if(args.size()!=1) throw RuntimeFault(n+" expects one string argument");
                        auto value=string(args[0],n.c_str());
                        auto out=n=="upper"?unicodeCaseIR(value,true):n=="lower"?unicodeCaseIR(value,false):n=="trim"?trimUnicodeIR(value,true,true):n=="trim_start"?trimUnicodeIR(value,true,false):trimUnicodeIR(value,false,true);
                        setResult({ins.result->type,std::move(out)});
                    }
                    else if(n=="substring"||n=="char_at") {
                        const std::size_t expected=n=="substring"?3:2;if(args.size()!=expected)throw RuntimeFault(n+" received incorrect argument count");
                        auto chars=utf8Codepoints(string(args[0],n.c_str()));auto start=integer(args[1],"string index");if(start<0||static_cast<std::uint64_t>(start)>chars.size())throw RuntimeFault(n+" index is out of range");
                        std::size_t end=static_cast<std::size_t>(start)+1;if(n=="substring"){auto length=integer(args[2],"substring length");if(length<0||static_cast<std::uint64_t>(length)>chars.size()-static_cast<std::size_t>(start))throw RuntimeFault("substring range is out of bounds");end=static_cast<std::size_t>(start+length);}else if(static_cast<std::size_t>(start)==chars.size())throw RuntimeFault("char_at index is out of range");
                        std::string out;for(std::size_t i=static_cast<std::size_t>(start);i<end;++i)out+=chars[i];setResult({ins.result->type,std::move(out)});
                    }
                    else if(n=="array_slice"||n=="array_concat"||n=="array_sort"||n=="array_find") {
                        if(args.empty()) throw RuntimeFault(n+" expects an array");
                        auto src=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload);
                        if(!src||!*src) throw RuntimeFault(n+" expects an array");
                        const auto& values=(*src)->elements;
                        auto out=std::make_shared<RuntimeArray>();
                        if(n=="array_slice"){if(args.size()!=3)throw RuntimeFault("array_slice expects array, start, end");auto a=integer(args[1],"slice start"),b=integer(args[2],"slice end");if(a<0||b<a||static_cast<std::uint64_t>(b)>values.size())throw RuntimeFault("array_slice range must satisfy 0 <= start <= end <= array length");out->elements.assign(values.begin()+a,values.begin()+b);setResult({ins.result->type,out});}
                        else if(n=="array_concat"){if(args.size()!=2)throw RuntimeFault("array_concat expects two arrays");auto rhs=std::get_if<std::shared_ptr<RuntimeArray>>(&args[1].payload);if(!rhs||!*rhs)throw RuntimeFault("array_concat expects two arrays");if(values.size()+(*rhs)->elements.size()>1'000'000)throw RuntimeFault("array_concat result exceeds 1000000 elements");out->elements=values;out->elements.insert(out->elements.end(),(*rhs)->elements.begin(),(*rhs)->elements.end());setResult({ins.result->type,out});}
                        else if(n=="array_sort"){if(args.size()!=1)throw RuntimeFault("array_sort expects one array");out->elements=values;if(out->elements.size()>1'000'000)throw RuntimeFault("array_sort input exceeds 1000000 elements");if(!out->elements.empty()){auto numeric=std::all_of(out->elements.begin(),out->elements.end(),[](const RuntimeValue& v){return std::holds_alternative<std::int64_t>(v.payload)||std::holds_alternative<double>(v.payload);});auto strings=std::all_of(out->elements.begin(),out->elements.end(),[](const RuntimeValue& v){return std::holds_alternative<std::string>(v.payload);});if(!numeric&&!strings)throw RuntimeFault("array_sort supports arrays containing only numbers or only strings");if(numeric)std::stable_sort(out->elements.begin(),out->elements.end(),[](const RuntimeValue&a,const RuntimeValue&b){auto x=std::holds_alternative<double>(a.payload)?std::get<double>(a.payload):static_cast<double>(std::get<std::int64_t>(a.payload));auto y=std::holds_alternative<double>(b.payload)?std::get<double>(b.payload):static_cast<double>(std::get<std::int64_t>(b.payload));return x<y;});else std::stable_sort(out->elements.begin(),out->elements.end(),[](const RuntimeValue&a,const RuntimeValue&b){return std::get<std::string>(a.payload)<std::get<std::string>(b.payload);});}setResult({ins.result->type,out});}
                        else{if(args.size()!=2)throw RuntimeFault("array_find expects array and value");std::int64_t found=-1;for(std::size_t i=0;i<values.size();++i){if(valuesEqual(values[i],args[1])){found=static_cast<std::int64_t>(i);break;}const bool an=std::holds_alternative<std::int64_t>(values[i].payload)||std::holds_alternative<double>(values[i].payload);const bool bn=std::holds_alternative<std::int64_t>(args[1].payload)||std::holds_alternative<double>(args[1].payload);if(an&&bn&&number(values[i],"array_find")==number(args[1],"array_find")){found=static_cast<std::int64_t>(i);break;}}setResult({ins.result->type,found});}
                    }
                    else if(n=="type_of"||n=="is_number"||n=="is_string"||n=="is_bool"||n=="is_empty"||n=="is_finite"||n=="is_nan"||n=="is_infinite"||n=="is_even"||n=="is_odd"||n=="sign"||n=="is_ascii"||n=="is_alpha"||n=="is_digit"||n=="is_alnum"||n=="is_whitespace") {
                        if(args.size()!=1) throw RuntimeFault(n+" expects one argument");
                        const auto& v=args[0];
                        const bool numeric=std::holds_alternative<std::int64_t>(v.payload)||std::holds_alternative<double>(v.payload);const bool str=std::holds_alternative<std::string>(v.payload);const bool arr=std::holds_alternative<std::shared_ptr<RuntimeArray>>(v.payload);
                        if(n=="type_of"){std::string t="unknown";if(std::holds_alternative<std::int64_t>(v.payload))t="int";else if(std::holds_alternative<double>(v.payload))t="float";else if(std::holds_alternative<bool>(v.payload))t="bool";else if(str)t="string";else if(arr)t="array";else if(auto e=std::get_if<RuntimeEnum>(&v.payload))t=e->typeName;else if(auto st=std::get_if<std::shared_ptr<RuntimeStruct>>(&v.payload);st&&*st)t=(*st)->typeName;setResult({ins.result->type,t});}
                        else if(n=="is_number")setResult({ins.result->type,numeric});else if(n=="is_string")setResult({ins.result->type,str});else if(n=="is_bool")setResult({ins.result->type,std::holds_alternative<bool>(v.payload)});
                        else if(n=="is_empty")setResult({ins.result->type,(str&&std::get<std::string>(v.payload).empty())||(arr&&(!std::get<std::shared_ptr<RuntimeArray>>(v.payload)||std::get<std::shared_ptr<RuntimeArray>>(v.payload)->elements.empty()))});
                        else if(n=="is_finite"||n=="is_nan"||n=="is_infinite"){double x=numeric?number(v,n.c_str()):0.0;setResult({ins.result->type,numeric&&(n=="is_finite"?std::isfinite(x):n=="is_nan"?std::isnan(x):std::isinf(x))});}
                        else if(n=="is_ascii"||n=="is_alpha"||n=="is_digit"||n=="is_alnum"||n=="is_whitespace"){auto text=string(v,n.c_str());bool ok=n=="is_ascii"?std::all_of(text.begin(),text.end(),[](unsigned char c){return c<128;}):n=="is_alpha"?allCodepointsIR(text,unicodeLetterCode):n=="is_digit"?allCodepointsIR(text,unicodeDigitCode):n=="is_alnum"?allCodepointsIR(text,[](std::uint32_t c){return unicodeLetterCode(c)||unicodeDigitCode(c);}):allCodepointsIR(text,unicodeSpace);setResult({ins.result->type,ok});}
                        else{if(!numeric)throw RuntimeFault(n+" expects a numeric argument");double x=number(v,n.c_str());if(n=="is_even")setResult({ins.result->type,std::fmod(std::fabs(std::trunc(x)),2.0)==0.0});else if(n=="is_odd")setResult({ins.result->type,std::fmod(std::fabs(std::trunc(x)),2.0)==1.0});else setResult({ins.result->type,static_cast<std::int64_t>((x>0)-(x<0))});}
                    }
                    else if(n=="json_escape"||n=="json_get_string") {if(n=="json_escape"){if(args.size()!=1)throw RuntimeFault("json_escape expects one string");setResult({ins.result->type,jsonEscapeIR(string(args[0],n.c_str()))});}else{if(args.size()!=2)throw RuntimeFault("json_get_string expects JSON text and key");setResult({ins.result->type,jsonGetStringIR(string(args[0],"JSON text"),string(args[1],"JSON key"))});}}
                    else if(n=="http_get"||n=="http_post") {if(args.size()!=(n=="http_get"?1u:2u))throw RuntimeFault(n+" expects URL and optional body");std::string error;auto response=httpRequest(string(args[0],"HTTP URL"),n=="http_get"?"GET":"POST",n=="http_post"?string(args[1],"HTTP body"):std::string{},error);if(!error.empty())throw RuntimeFault(error);setResult({ins.result->type,std::move(response)});}
                    else if(n.rfind("olje_",0)==0) {
                        std::string error, output; auto arg=[&](std::size_t i){return string(args.at(i),n.c_str());};
                        if(n=="olje_parse"||n=="olje_stringify"){if(args.size()!=1||!olje::parse(arg(0),output,&error))throw RuntimeFault(error.empty()?n+" expects one valid JSON string":error);setResult({ins.result->type,std::move(output)});}
                        else if(n=="olje_valid"){if(args.size()!=1)throw RuntimeFault("olje_valid expects one JSON string");setResult({ins.result->type,olje::valid(arg(0),&error)});}
                        else if(n=="olje_get_string"){if(args.size()!=2||!olje::getString(arg(0),arg(1),output,&error))throw RuntimeFault(error.empty()?"olje_get_string expects JSON and key":error);setResult({ins.result->type,std::move(output)});}
                        else if(n=="olje_get_number"){double v{};if(args.size()!=2||!olje::getNumber(arg(0),arg(1),v,&error))throw RuntimeFault(error.empty()?"olje_get_number expects JSON and key":error);setResult({ins.result->type,v});}
                        else if(n=="olje_get_bool"){bool v{};if(args.size()!=2||!olje::getBool(arg(0),arg(1),v,&error))throw RuntimeFault(error.empty()?"olje_get_bool expects JSON and key":error);setResult({ins.result->type,v});}
                        else if(n=="olje_get_array"||n=="olje_get_object"){bool ok=n=="olje_get_array"?olje::getArray(arg(0),arg(1),output,&error):olje::getObject(arg(0),arg(1),output,&error);if(args.size()!=2||!ok)throw RuntimeFault(error.empty()?n+" expects JSON and key":error);setResult({ins.result->type,std::move(output)});}
                        else if(n=="olje_set"){if(args.size()!=3||!olje::set(arg(0),arg(1),arg(2),output,&error))throw RuntimeFault(error.empty()?"olje_set expects JSON, key and JSON value":error);setResult({ins.result->type,std::move(output)});}
                        else if(n=="olje_remove"){if(args.size()!=2||!olje::remove(arg(0),arg(1),output,&error))throw RuntimeFault(error.empty()?"olje_remove expects JSON and key":error);setResult({ins.result->type,std::move(output)});}
                        else throw RuntimeFault("unknown OLJE operation: "+n);
                    }

                    else if(n=="assert") {if(args.size()!=2)throw RuntimeFault("assert expects condition and message");if(!boolean(args[0],"assert condition"))throw RuntimeFault("assertion failed: "+string(args[1],"assert message"));setResult({ins.result->type,true});}
                    else if(n=="to_int"||n=="to_float"||n=="to_string"||n=="str") {if(args.size()!=1)throw RuntimeFault(n+" expects one argument");if(n=="to_string"||n=="str")setResult({ins.result->type,formatValue(args[0])});else{double x=0;if(std::holds_alternative<std::int64_t>(args[0].payload)||std::holds_alternative<double>(args[0].payload))x=number(args[0],n.c_str());else{auto text=string(args[0],n.c_str());try{std::size_t used=0;if(n=="to_int"){auto v=std::stoll(text,&used);if(used!=text.size())throw RuntimeFault("invalid numeric string");setResult({ins.result->type,static_cast<std::int64_t>(v)});continue;}x=std::stod(text,&used);if(used!=text.size())throw RuntimeFault("invalid numeric string");}catch(const RuntimeFault&){throw;}catch(...){throw RuntimeFault("conversion failed in "+n);}}if(n=="to_int"){if(!std::isfinite(x)||x<-9223372036854775808.0||x>=9223372036854775808.0)throw RuntimeFault("to_int value is outside the supported 64-bit integer range");setResult({ins.result->type,static_cast<std::int64_t>(x)});}else setResult({ins.result->type,x});}}
                    else if(n=="map_range") {if(args.size()!=5)throw RuntimeFault("map_range expects five numeric arguments");double v=number(args[0],n.c_str()),a=number(args[1],n.c_str()),b=number(args[2],n.c_str()),c=number(args[3],n.c_str()),d=number(args[4],n.c_str());if(a==b)throw RuntimeFault("map_range input range cannot be zero");setResult({ins.result->type,c+(v-a)*(d-c)/(b-a)});}
                    else if(n=="array_map"||n=="array_filter") {if(args.size()!=2)throw RuntimeFault(n+" expects array and callback name");auto arr=std::get_if<std::shared_ptr<RuntimeArray>>(&args[0].payload);if(!arr||!*arr)throw RuntimeFault(n+" expects an array");auto callbackName=string(args[1],"callback name");auto fn=functions_.find(callbackName);if(fn==functions_.end())throw RuntimeFault(n+" callback '"+callbackName+"' was not found");if(fn->second->parameters.size()!=1||fn->second->returnType.kind==TypeKind::Void)throw RuntimeFault(n+" callback must accept one parameter and return a value");if((*arr)->elements.size()>1'000'000)throw RuntimeFault(n+" input exceeds 1000000 elements");auto out=std::make_shared<RuntimeArray>();for(const auto& item:(*arr)->elements){auto v=call(*fn->second,{item},depth+1);if(n=="array_map")out->elements.push_back(std::move(v));else if(truthyIR(v))out->elements.push_back(item);}setResult({ins.result->type,out});}
                    else if(n=="random_int" || n=="random_float") { if(args.size()!=2)throw RuntimeFault(n+" expects two bounds"); static std::mt19937_64 rng{std::random_device{}()}; const auto lo=number(args[0],"random lower bound"),hi=number(args[1],"random upper bound");if(!std::isfinite(lo)||!std::isfinite(hi)||lo>hi)throw RuntimeFault("random bounds must be finite and minimum must not exceed maximum");if(n=="random_int"){if(std::trunc(lo)!=lo||std::trunc(hi)!=hi||lo<static_cast<double>(std::numeric_limits<std::int64_t>::min())||hi>=-static_cast<double>(std::numeric_limits<std::int64_t>::min()))throw RuntimeFault("random_int bounds must be integers in i64 range");setResult({ins.result->type,std::uniform_int_distribution<std::int64_t>(static_cast<std::int64_t>(lo),static_cast<std::int64_t>(hi))(rng)});}else setResult({ins.result->type,std::uniform_real_distribution<double>(lo,hi)(rng)}); }
                    else if(n=="clock_ms") { if(!args.empty())throw RuntimeFault("clock_ms expects no arguments");auto now=std::chrono::steady_clock::now().time_since_epoch();setResult({ins.result->type,static_cast<std::int64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count())}); }
                    else if(n=="current_dir") { if(!args.empty())throw RuntimeFault("current_dir expects no arguments");std::error_code ec;auto p=std::filesystem::current_path(ec);if(ec)throw RuntimeFault("cannot get current directory: "+ec.message());setResult({ins.result->type,pathToUtf8(p)}); }
                    else if(n=="sleep_ms") { if(args.size()!=1)throw RuntimeFault("sleep_ms expects one duration");auto ms=number(args[0],"sleep duration");if(!std::isfinite(ms)||ms<0||ms>60000)throw RuntimeFault("sleep duration must be between 0 and 60000 ms");std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<std::int64_t>(ms)));setResult({ins.result->type,std::int64_t{0}}); }
                    else if(n=="file_exists"||n=="is_dir"||n=="is_file"||n=="file_size"||n=="read_text"||n=="write_text"||n=="append_text"||n=="file_delete"||n=="make_dir"||n=="list_dir"||n=="read_lines"||n=="write_lines"||n=="path_join"||n=="path_absolute"||n=="path_normalize"||n=="path_filename"||n=="path_stem"||n=="path_extension"||n=="path_parent"||n=="path_is_absolute"||n=="copy_file"||n=="rename_path") {
                        namespace fs=std::filesystem;auto pathArg=[&](std::size_t i){return pathFromUtf8(string(args.at(i),"filesystem path"));};if(args.empty())throw RuntimeFault(n+" expects a path");auto path=pathArg(0);std::error_code ec;
                        if(n=="path_join"||n=="copy_file"||n=="rename_path"){if(args.size()!=2)throw RuntimeFault(n+" expects two paths");auto second=pathArg(1);if(n=="path_join")setResult({ins.result->type,pathToUtf8((path/second).lexically_normal())});else if(n=="copy_file"){bool ok=fs::copy_file(path,second,fs::copy_options::none,ec);if(ec)throw RuntimeFault("copy_file failed: "+ec.message());setResult({ins.result->type,ok});}else{fs::rename(path,second,ec);if(ec)throw RuntimeFault("rename_path failed: "+ec.message());setResult({ins.result->type,true});}}
                        else if(n=="path_absolute"||n=="path_normalize"||n=="path_filename"||n=="path_stem"||n=="path_extension"||n=="path_parent"||n=="path_is_absolute"){if(args.size()!=1)throw RuntimeFault(n+" expects one path");if(n=="path_is_absolute")setResult({ins.result->type,path.is_absolute()});else{auto out=n=="path_absolute"?fs::absolute(path,ec).lexically_normal():n=="path_normalize"?path.lexically_normal():n=="path_filename"?path.filename():n=="path_stem"?path.stem():n=="path_extension"?path.extension():path.parent_path();if(ec)throw RuntimeFault(n+" failed: "+ec.message());setResult({ins.result->type,pathToUtf8(out)});}}
                        else if(n=="file_exists"||n=="is_dir"||n=="is_file"){if(args.size()!=1)throw RuntimeFault(n+" expects one path");bool v=n=="file_exists"?fs::exists(path,ec):n=="is_dir"?fs::is_directory(path,ec):fs::is_regular_file(path,ec);if(ec)throw RuntimeFault(n+" failed: "+ec.message());setResult({ins.result->type,v});}
                        else if(n=="file_size"){auto size=fs::file_size(path,ec);if(ec)throw RuntimeFault("file_size failed: "+ec.message());if(size>static_cast<std::uintmax_t>(std::numeric_limits<std::int64_t>::max()))throw RuntimeFault("file size exceeds i64");setResult({ins.result->type,static_cast<std::int64_t>(size)});}
                        else if(n=="read_text"){std::ifstream f(path,std::ios::binary);if(!f)throw RuntimeFault("cannot open file: "+pathToUtf8(path));std::ostringstream data;data<<f.rdbuf();if(f.bad())throw RuntimeFault("file read failed");setResult({ins.result->type,data.str()});}
                        else if(n=="write_text"||n=="append_text"){if(args.size()!=2)throw RuntimeFault(n+" expects path and text");std::ofstream f(path,std::ios::binary|(n=="append_text"?std::ios::app:std::ios::trunc));if(!f)throw RuntimeFault("cannot write file: "+pathToUtf8(path));f<<string(args[1],"file contents");setResult({ins.result->type,static_cast<bool>(f)});}
                        else if(n=="file_delete"){bool v=fs::remove(path,ec);if(ec)throw RuntimeFault("file_delete failed: "+ec.message());setResult({ins.result->type,v});}
                        else if(n=="make_dir"){bool v=fs::create_directories(path,ec);if(ec)throw RuntimeFault("make_dir failed: "+ec.message());if(!v)v=fs::is_directory(path,ec);if(ec)throw RuntimeFault("make_dir failed: "+ec.message());setResult({ins.result->type,v});}
                        else if(n=="list_dir"){auto a=std::make_shared<RuntimeArray>();for(fs::directory_iterator it(path,ec),end;it!=end&&!ec;it.increment(ec))a->elements.push_back({Type::stringType(),pathToUtf8(it->path().filename())});if(ec)throw RuntimeFault("list_dir failed: "+ec.message());std::sort(a->elements.begin(),a->elements.end(),[](const RuntimeValue&x,const RuntimeValue&y){return std::get<std::string>(x.payload)<std::get<std::string>(y.payload);});setResult({ins.result->type,a});}
                        else if(n=="read_lines"){std::ifstream f(path,std::ios::binary);if(!f)throw RuntimeFault("cannot open file: "+pathToUtf8(path));auto a=std::make_shared<RuntimeArray>();std::string line;while(std::getline(f,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();a->elements.push_back({Type::stringType(),line});}if(f.bad())throw RuntimeFault("read_lines failed");setResult({ins.result->type,a});}
                        else if(n=="write_lines"){if(args.size()!=2)throw RuntimeFault("write_lines expects path and array");auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&args[1].payload);if(!a||!*a)throw RuntimeFault("write_lines expects an array");std::ofstream f(path,std::ios::binary|std::ios::trunc);if(!f)throw RuntimeFault("cannot write lines file");for(const auto& v:(*a)->elements)f<<string(v,"line")<<'\n';setResult({ins.result->type,static_cast<bool>(f)});}
                    }
                    else {
                        auto unary=[&](double x)->double { if(n=="sin")return std::sin(x);if(n=="cos")return std::cos(x);if(n=="tan")return std::tan(x);if(n=="asin")return std::asin(x);if(n=="acos")return std::acos(x);if(n=="atan")return std::atan(x);if(n=="log")return std::log(x);if(n=="log10")return std::log10(x);if(n=="exp")return std::exp(x);if(n=="sqrt")return std::sqrt(x);if(n=="abs")return std::fabs(x);if(n=="degrees")return x*180.0/3.14159265358979323846;if(n=="radians")return x*3.14159265358979323846/180.0;return x; };
                        const double x=number(args[0],"math intrinsic");
                        if(n=="floor"||n=="ceil"||n=="round"){double y=n=="floor"?std::floor(x):n=="ceil"?std::ceil(x):std::round(x);if(!std::isfinite(y)||y<static_cast<double>(std::numeric_limits<std::int64_t>::min())||y>=-static_cast<double>(std::numeric_limits<std::int64_t>::min()))throw RuntimeFault("math result is outside i64 range");setResult({ins.result->type,static_cast<std::int64_t>(y)});}
                        else if(n=="pow"||n=="min"||n=="max"||n=="atan2"||n=="hypot"){const double y=number(args[1],"math intrinsic");double out=n=="pow"?std::pow(x,y):n=="min"?std::min(x,y):n=="max"?std::max(x,y):n=="atan2"?std::atan2(x,y):std::hypot(x,y);setResult({ins.result->type,out});}
                        else setResult({ins.result->type,unary(x)});
                    }
                    break;
                }
                case Opcode::GraphicsWindowCreate: case Opcode::GraphicsWindowClear:
                case Opcode::GraphicsWindowRect: case Opcode::GraphicsWindowText:
                case Opcode::GraphicsWindowPresent: case Opcode::GraphicsWindowPoll:
                case Opcode::GraphicsWindowClose: case Opcode::GraphicsWindowSetTitle:
                case Opcode::GraphicsWindowSetSize: case Opcode::GraphicsWindowDelay:
                case Opcode::GraphicsInputKeyDown: case Opcode::GraphicsInputKeyPressed:
                case Opcode::GraphicsInputText: case Opcode::GraphicsInputMouseX:
                case Opcode::GraphicsInputMouseY: case Opcode::GraphicsInputMouseDown:
                case Opcode::GraphicsInputMousePressed: case Opcode::Graphics3DCamera:
                case Opcode::Graphics3DLine: case Opcode::Graphics3DCube: case Opcode::Graphics3DTriangle:
                case Opcode::Graphics3DSolidCube: case Opcode::Graphics3DSetRenderDistance:
                case Opcode::Graphics3DSetWireframe: case Opcode::Graphics3DSetVsync:
                case Opcode::Graphics3DSetFpsLimit: {
                    if (!options_.graphics) throw RuntimeFault("native graphics instruction requires an active graphics backend");
                    std::vector<RuntimeValue> args; args.reserve(ins.operands.size());
                    for (const auto& op : ins.operands) args.push_back(operand(op,values));
                    auto asInt = [&](std::size_t index, const char* what) -> int {
                        const auto v=integer(args.at(index),what);
                        if(v<std::numeric_limits<int>::min()||v>std::numeric_limits<int>::max())
                            throw RuntimeFault(std::string(what)+" is outside the 32-bit integer range");
                        return static_cast<int>(v);
                    };
                    std::string error;
                    bool state=false;
                    RuntimeValue returned{Type::i64Type(),std::int64_t{0}};
                    bool ok=true;
                    switch(ins.opcode) {
                    case Opcode::GraphicsWindowCreate: {
                        const auto id=options_.graphics->createWindow(string(args[0],"window title"),asInt(1,"window width"),asInt(2,"window height"),error);
                        if(id<=0) throw RuntimeFault(error.empty()?"could not create graphics window":error);
                        returned={Type::i64Type(),id}; break;
                    }
                    case Opcode::GraphicsWindowClear:
                        ok=options_.graphics->clear(integer(args[0],"window handle"),asInt(1,"red"),asInt(2,"green"),asInt(3,"blue"),error); break;
                    case Opcode::GraphicsWindowRect:
                        ok=options_.graphics->rectangle(integer(args[0],"window handle"),asInt(1,"x"),asInt(2,"y"),asInt(3,"width"),asInt(4,"height"),asInt(5,"red"),asInt(6,"green"),asInt(7,"blue"),error); break;
                    case Opcode::GraphicsWindowText:
                        ok=options_.graphics->text(integer(args[0],"window handle"),asInt(1,"x"),asInt(2,"y"),string(args[3],"text"),asInt(4,"red"),asInt(5,"green"),asInt(6,"blue"),error); break;
                    case Opcode::GraphicsWindowPresent:
                        ok=options_.graphics->present(integer(args[0],"window handle"),error); break;
                    case Opcode::GraphicsWindowPoll:
                        ok=options_.graphics->poll(integer(args[0],"window handle"),state,error); returned={Type::boolType(),state}; break;
                    case Opcode::GraphicsWindowClose:
                        ok=options_.graphics->close(integer(args[0],"window handle"),error); break;
                    case Opcode::GraphicsWindowSetTitle:
                        ok=options_.graphics->setTitle(integer(args[0],"window handle"),string(args[1],"window title"),error); break;
                    case Opcode::GraphicsWindowSetSize:
                        ok=options_.graphics->setSize(integer(args[0],"window handle"),asInt(1,"window width"),asInt(2,"window height"),error); break;
                    case Opcode::GraphicsWindowDelay:
                        options_.graphics->delay(asInt(0,"delay milliseconds")); break;
                    case Opcode::GraphicsInputKeyDown:
                        ok=options_.graphics->keyDown(integer(args[0],"window handle"),string(args[1],"key name"),state,error); returned={Type::boolType(),state}; break;
                    case Opcode::GraphicsInputKeyPressed:
                        ok=options_.graphics->keyPressed(integer(args[0],"window handle"),string(args[1],"key name"),state,error); returned={Type::boolType(),state}; break;
                    case Opcode::GraphicsInputText: {
                        std::string value; ok=options_.graphics->takeTextInput(integer(args[0],"window handle"),value,error); returned={Type::stringType(),std::move(value)}; break;
                    }
                    case Opcode::GraphicsInputMouseX: case Opcode::GraphicsInputMouseY: {
                        int x=0,y=0; ok=options_.graphics->mousePosition(integer(args[0],"window handle"),x,y,error);
                        returned={Type::i64Type(),static_cast<std::int64_t>(ins.opcode==Opcode::GraphicsInputMouseX?x:y)}; break;
                    }
                    case Opcode::GraphicsInputMouseDown:
                        ok=options_.graphics->mouseDown(integer(args[0],"window handle"),asInt(1,"mouse button"),state,error); returned={Type::boolType(),state}; break;
                    case Opcode::GraphicsInputMousePressed:
                        ok=options_.graphics->mousePressed(integer(args[0],"window handle"),asInt(1,"mouse button"),state,error); returned={Type::boolType(),state}; break;
                    case Opcode::Graphics3DCamera:
                        ok=options_.graphics->setCamera3D(integer(args[0],"window handle"),number(args[1],"camera x"),number(args[2],"camera y"),number(args[3],"camera z"),number(args[4],"camera yaw"),number(args[5],"camera pitch"),number(args[6],"camera fov"),error); break;
                    case Opcode::Graphics3DLine:
                        ok=options_.graphics->line3D(integer(args[0],"window handle"),number(args[1],"x1"),number(args[2],"y1"),number(args[3],"z1"),number(args[4],"x2"),number(args[5],"y2"),number(args[6],"z2"),asInt(7,"red"),asInt(8,"green"),asInt(9,"blue"),error); break;
                    case Opcode::Graphics3DCube:
                        ok=options_.graphics->cube3D(integer(args[0],"window handle"),number(args[1],"cube x"),number(args[2],"cube y"),number(args[3],"cube z"),number(args[4],"cube size"),asInt(5,"red"),asInt(6,"green"),asInt(7,"blue"),error); break;
                    case Opcode::Graphics3DSolidCube:
                        ok=options_.graphics->solidCube3D(integer(args[0],"window handle"),number(args[1],"cube x"),number(args[2],"cube y"),number(args[3],"cube z"),number(args[4],"cube size"),asInt(5,"red"),asInt(6,"green"),asInt(7,"blue"),error); break;
                    case Opcode::Graphics3DTriangle:
                        ok=options_.graphics->triangle3D(integer(args[0],"window handle"),number(args[1],"x1"),number(args[2],"y1"),number(args[3],"z1"),number(args[4],"x2"),number(args[5],"y2"),number(args[6],"z2"),number(args[7],"x3"),number(args[8],"y3"),number(args[9],"z3"),asInt(10,"red"),asInt(11,"green"),asInt(12,"blue"),error); break;
                    case Opcode::Graphics3DSetRenderDistance:
                        ok=options_.graphics->setRenderDistance3D(integer(args[0],"window handle"),number(args[1],"render distance"),error); break;
                    case Opcode::Graphics3DSetWireframe:
                        ok=options_.graphics->setWireframe3D(integer(args[0],"window handle"),boolean(args[1],"wireframe flag"),error); break;
                    case Opcode::Graphics3DSetVsync:
                        ok=options_.graphics->setVsync3D(integer(args[0],"window handle"),boolean(args[1],"vsync flag"),error); break;
                    case Opcode::Graphics3DSetFpsLimit:
                        ok=options_.graphics->setFpsLimit3D(integer(args[0],"window handle"),asInt(1,"FPS limit"),error); break;
                    default: break;
                    }
                    if(!ok) throw RuntimeFault(error.empty()?"native graphics operation failed":error);
                    setResult(std::move(returned));
                    break;
                }
                case Opcode::ExternalCall: {auto host=options_.externalFunctions.find(ins.symbol);if(host==options_.externalFunctions.end())throw RuntimeFault("external call '"+ins.symbol+"' has no registered host implementation");std::vector<RuntimeValue> args;for(const auto& op:ins.operands)args.push_back(operand(op,values));std::string error;auto returned=host->second(args,error);if(!error.empty())throw RuntimeFault("external call '"+ins.symbol+"' failed: "+error);if(ins.result)setResult(std::move(returned));break;}
                case Opcode::IntToFloat: setResult({ins.result->type,static_cast<double>(integer(get(0),"int_to_float source"))}); break;
                case Opcode::FloatToInt: { const double x=number(get(0),"float_to_int source"); if(!std::isfinite(x)||x<static_cast<double>(std::numeric_limits<std::int64_t>::min())||x>=-static_cast<double>(std::numeric_limits<std::int64_t>::min()))throw RuntimeFault("float_to_int value is outside i64 range"); setResult({ins.result->type,static_cast<std::int64_t>(x)}); break; }
                case Opcode::Branch: if(ins.targets[0]<=current)++profilerLoops_; predecessor=current; current=ins.targets[0]; transferred=true; break;
                case Opcode::ConditionalBranch: {auto target=ins.targets[boolean(get(0),"branch condition")?0:1];if(target<=current)++profilerLoops_;predecessor=current;current=target;transferred=true;break;}
                case Opcode::Return: { RuntimeValue returned{Type::voidType(),std::monostate{}}; if(!ins.operands.empty()) returned=get(0); currentFunction_=previousFunction; return returned; }
                }
                if (transferred) break;
            }
            if (!transferred) throw RuntimeFault("basic block completed without a control-flow transfer");
        }
    }
};

} // namespace

Interpreter::Interpreter(ExecutionOptions options) : options_(options) {}
ExecutionResult Interpreter::run(const Module& module, const std::string& entry) {
    return Engine(module, options_).execute(entry);
}
std::string runtimeValueToString(const RuntimeValue& value) { return formatValue(value); }

} // namespace orbit::ir
