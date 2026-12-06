
#include "security/policy.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>
#else
#include <unistd.h>
#endif

bool SecurityPolicy::requiresAdministrator(SecurityAction a) {
    return a == SecurityAction::InstallUpdate ||
           a == SecurityAction::ManageWifi ||
           a == SecurityAction::ChangeSystemSettings ||
           a == SecurityAction::Shutdown;
}

bool SecurityPolicy::allowedForCurrentUser(SecurityAction a) {
    if (!requiresAdministrator(a)) {
        return true;
    }

#ifdef _WIN32
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;

    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;

    if (AllocateAndInitializeSid(
            &ntAuthority,
            2,
            SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS,
            0, 0, 0, 0, 0, 0,
            &adminGroup)) {

        CheckTokenMembership(nullptr, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }

    return isAdmin == TRUE;
#else
    return geteuid() == 0;
#endif
}

std::string SecurityPolicy::explanation(SecurityAction a) {
    if (!requiresAdministrator(a)) {
        return "Ação permitida para o perfil atual.";
    }

    return allowedForCurrentUser(a)
        ? "Ação autorizada pelo sistema."
        : "Permissão administrativa necessária. Solicite autorização ao helper do BurpOS.";
}
