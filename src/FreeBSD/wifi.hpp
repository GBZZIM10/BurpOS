#pragma once
#include <string>
#include <vector>
namespace freebsd::wifi {
struct AccessPoint { std::string ssid, security; int signal_percent=0; };
std::vector<AccessPoint> scan();
bool set_enabled(bool enabled,std::string& error);
}
