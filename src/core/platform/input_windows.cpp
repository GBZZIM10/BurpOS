#include "core/platform/platform_input.hpp"
#include <algorithm>
#include <cctype>
namespace burpos::platform {
std::string platform_name(){return "Windows";}
std::string normalize_key_name(const std::string& key){std::string out=key;std::transform(out.begin(),out.end(),out.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});return out;}
}
