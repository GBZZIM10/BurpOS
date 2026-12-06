#include "account/profiles.hpp"
#ifdef _WIN32
#include <cstdlib>
namespace burpos::account::platform {
std::string profile_storage_root(){const char* p=std::getenv("APPDATA");return p&&*p?std::string(p)+"\\BurpOS":std::string{};}
}
#endif
