#pragma once
#include <string>
#include <vector>
namespace freebsd {
struct HardwareInfo { std::string kernel, architecture, hostname; };
HardwareInfo hardware_info();
std::vector<std::string> wifi_networks(); // read-only scan; no credentials are returned
bool set_wifi_enabled(bool enabled);     // delegated to OS service policy, never shell interpolation
bool is_freebsd();
}