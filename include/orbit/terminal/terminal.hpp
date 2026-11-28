#pragma once
#include <iosfwd>

namespace orbit::terminal {
int run(std::istream& input, std::ostream& output, std::ostream& errors);
}
