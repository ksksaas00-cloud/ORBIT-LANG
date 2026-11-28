#pragma once
#include <string>
namespace orbit {
// ORBIT's current HTTP transport is deliberately limited to localhost services.
std::string httpRequest(const std::string& url, const std::string& method,
                        const std::string& body, std::string& error);
}
