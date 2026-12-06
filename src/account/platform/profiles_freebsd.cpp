#include "account/profiles.hpp"
#ifndef _WIN32
#include <cstdlib>
namespace burpos::account::platform {
std::string profile_storage_root(){const char* p=std::getenv("HOME");return p&&*p?std::string(p)+"/.burpos":std::string{};}
}
#endif
