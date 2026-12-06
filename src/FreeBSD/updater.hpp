#pragma once
#include <string>
namespace freebsd::updater {
struct Result { bool success=false; std::string message; };
// Reports availability only; package installation is intentionally delegated to pkg(8)
// and must be explicitly initiated by an administrator.
Result check();
Result install(const std::string& package_name);
}
