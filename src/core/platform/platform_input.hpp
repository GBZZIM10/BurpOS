#pragma once
#include <string>
namespace burpos::platform {
std::string platform_name();
std::string normalize_key_name(const std::string& key);
}
