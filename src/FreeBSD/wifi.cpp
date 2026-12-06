#include "FreeBSD/wifi.hpp"
#ifdef __FreeBSD__
#include <cstdlib>
#include <cstdio>
#include <array>
#endif
namespace freebsd::wifi {
std::vector<AccessPoint> scan(){
 std::vector<AccessPoint> result;
 // Safe default: scan is not attempted from an unprivileged UI process. A future
 // backend can use the native routing socket without changing this API.
 return result;
}
bool set_enabled(bool enabled,std::string& error){
 (void)enabled;
 error="A alteração de interfaces Wi-Fi requer autorização explícita do serviço administrativo.";
 return false;
}
}
