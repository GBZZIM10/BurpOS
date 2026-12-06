#pragma once
// profiles.hpp - perfis persistentes em ~/.burpos/profiles.cfg (ou $BURPOS_DATA).

#include <string>
#include <vector>

struct Profile {
    std::string name;
    int avatar = 0;  // indice de cor
};

class ProfileStore {
public:
    static constexpr int kMax = 6;

    ProfileStore();
    bool load();        // sempre deixa ao menos 1 perfil
    bool save() const;
    static std::string clean_name(std::string s);

    std::vector<Profile> profiles;
    int last = 0;  // ultimo perfil usado

private:
    std::string dir_, path_;
};