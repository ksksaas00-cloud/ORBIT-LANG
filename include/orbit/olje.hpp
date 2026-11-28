#pragma once
#include <string>

namespace orbit::olje {
// OLJE uses UTF-8 JSON text as its stable value boundary in this revision.
// parse() validates and returns canonical JSON; invalid input returns false.
bool valid(const std::string& source, std::string* error = nullptr);
bool parse(const std::string& source, std::string& canonical, std::string* error = nullptr);
bool stringify(const std::string& source, std::string& canonical, std::string* error = nullptr);
bool getString(const std::string& source, const std::string& key, std::string& value, std::string* error = nullptr);
bool getNumber(const std::string& source, const std::string& key, double& value, std::string* error = nullptr);
bool getBool(const std::string& source, const std::string& key, bool& value, std::string* error = nullptr);
bool getArray(const std::string& source, const std::string& key, std::string& value, std::string* error = nullptr);
bool getObject(const std::string& source, const std::string& key, std::string& value, std::string* error = nullptr);
bool set(const std::string& source, const std::string& key, const std::string& jsonValue, std::string& output, std::string* error = nullptr);
bool remove(const std::string& source, const std::string& key, std::string& output, std::string* error = nullptr);
std::string escape(const std::string& value);
}
