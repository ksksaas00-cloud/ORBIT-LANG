#pragma once
#include "orbit/token.hpp"
#include <string>
#include <vector>
namespace orbit {
std::string formatSource(const std::string& source, const std::vector<Token>& tokens, unsigned indentWidth = 4);
}
