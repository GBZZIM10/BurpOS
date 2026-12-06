#pragma once
#include <string>
enum class SecurityAction { ChangeSystemSettings, InstallUpdate, ManageWifi, ManageAccounts, Shutdown };
class SecurityPolicy {
public:
    static bool requiresAdministrator(SecurityAction action);
    static bool allowedForCurrentUser(SecurityAction action);
    static std::string explanation(SecurityAction action);
};