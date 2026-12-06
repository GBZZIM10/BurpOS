#include "FreeBSD/freebsd_sys.hpp"
#include <sys/utsname.h>
#include <cstdlib>
#include <cstdio>
#include <array>
#include <sstream>
#include <unistd.h>
namespace freebsd {
bool is_freebsd() {
#ifdef __FreeBSD__
 return true;
#else
 return false;
#endif
}
HardwareInfo hardware_info() {
 HardwareInfo out; struct utsname u{};
 if(uname(&u)==0){out.kernel=u.release;out.architecture=u.machine;out.hostname=u.nodename;}
 return out;
}
std::vector<std::string> wifi_networks() {
 std::vector<std::string> out;
#ifdef __FreeBSD__
 // Intentionally no shell parsing: network discovery is provided by the network service
 // integration when configured. Empty means unsupported/not authorized.
#endif
 return out;
}
bool set_wifi_enabled(bool enabled) {
 (void)enabled;
 // Wi-Fi administration must go through the installed root helper's explicit allow-list.
 return false;
}
}