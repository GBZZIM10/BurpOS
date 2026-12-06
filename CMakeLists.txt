
cmake_minimum_required(VERSION 3.20)

project(BurpOS
    VERSION 1.0.0
    DESCRIPTION "BurpOS - Custom Operating System Shell"
    LANGUAGES C CXX
)

# ==================================================
# CONFIGURAÇÕES DO COMPILADOR
# ==================================================

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BURPOS_DEV_LINUX "Permite compilar em Linux apenas para testes" OFF)
option(BURPOS_ENABLE_EDITOR "Inclui o Editor XML de desenvolvedor (arrastavel)" ON)
set(BURPOS_GITHUB_REPOSITORY "GBZZIM10/BurpOS" CACHE STRING "GitHub owner/repo usado pelo OTA Stable")

# ==================================================
# DEPENDÊNCIAS
# ==================================================

find_package(SDL2 REQUIRED)
find_package(SDL2_ttf REQUIRED)
find_package(SDL2_image REQUIRED)
find_package(SDL2_mixer REQUIRED)
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_package(SQLite3 REQUIRED)
if(TARGET SQLite3::SQLite3)
    set(BURPOS_SQLITE_TARGET SQLite3::SQLite3)
else()
    set(BURPOS_SQLITE_TARGET SQLite::SQLite3)
endif()
find_package(Threads REQUIRED)
find_package(tinyxml2 CONFIG REQUIRED)

find_path(ARGON2_INCLUDE_DIR
    NAMES argon2.h
    REQUIRED
)

find_library(ARGON2_LIBRARY
    NAMES argon2
    REQUIRED
)

# ==================================================
# DETECÇÃO DO SISTEMA OPERACIONAL
# ==================================================

if(WIN32)

    set(BURPOS_PLATFORM "Windows")

elseif(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")

    set(BURPOS_PLATFORM "FreeBSD")

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND BURPOS_DEV_LINUX)

    # Somente para validar a compilacao em CI/desenvolvimento (usa as fontes POSIX do FreeBSD).
    set(BURPOS_PLATFORM "FreeBSD")
    set(BURPOS_IS_POSIX TRUE)

else()

    message(FATAL_ERROR
        "Sistema operacional não suportado pelo BurpOS."
    )

endif()

message(STATUS "BurpOS Platform: ${BURPOS_PLATFORM}")

# ==================================================
# ARQUIVOS DO PROJETO
# ==================================================

file(GLOB_RECURSE SOURCES
    "${PROJECT_SOURCE_DIR}/src/*.cpp"
)

# Excluir arquivos internos e gerados pelo CMake

list(FILTER SOURCES EXCLUDE REGEX "/CMakeFiles/")
list(FILTER SOURCES EXCLUDE REGEX "/CompilerId")

# Renderer e SDL2 puro: stubs OpenGL ficam fora do build
list(FILTER SOURCES EXCLUDE REGEX "/rendering/opengl/")

# ==================================================
# SELEÇÃO DE ARQUIVOS POR PLATAFORMA
# ==================================================

if(WIN32)

    # Remover implementações exclusivas do FreeBSD

    list(FILTER SOURCES EXCLUDE
        REGEX ".*_freebsd\\.cpp$"
    )

    list(FILTER SOURCES EXCLUDE
        REGEX "/FreeBSD/"
    )

elseif(BURPOS_PLATFORM STREQUAL "FreeBSD")

    # Remover implementações exclusivas do Windows

    list(FILTER SOURCES EXCLUDE
        REGEX ".*_windows\\.cpp$"
    )

    list(FILTER SOURCES EXCLUDE
        REGEX "/Windows/"
    )

endif()

# Editor XML de desenvolvedor (src/dev). Remova a pasta src/dev ou use
# -DBURPOS_ENABLE_EDITOR=OFF para compilar sem ele.
set(BURPOS_HAS_EDITOR FALSE)
if(BURPOS_ENABLE_EDITOR AND EXISTS "${PROJECT_SOURCE_DIR}/src/dev/xml_editor.cpp")
    set(BURPOS_HAS_EDITOR TRUE)
else()
    list(FILTER SOURCES EXCLUDE REGEX "/src/dev/")
endif()

if(NOT SOURCES)

    message(FATAL_ERROR
        "Nenhum arquivo .cpp encontrado em src/"
    )

endif()

# ==================================================
# EXECUTÁVEL PRINCIPAL
# ==================================================

add_executable(burpos_shell
    ${SOURCES}
)

# ==================================================
# DIRETÓRIOS DE INCLUDES
# ==================================================

target_include_directories(burpos_shell PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${ARGON2_INCLUDE_DIR}"
)

# ==================================================
# BIBLIOTECAS
# ==================================================

target_link_libraries(burpos_shell PRIVATE

    # SDL2
    SDL2::SDL2
    SDL2_ttf::SDL2_ttf
    SDL2_image::SDL2_image
    SDL2_mixer::SDL2_mixer

    tinyxml2::tinyxml2

    # Rede
    CURL::libcurl
    OpenSSL::Crypto

    # Banco de dados
    ${BURPOS_SQLITE_TARGET}

    # Threads
    Threads::Threads

    # Segurança
    "${ARGON2_LIBRARY}"
)

if(WIN32)
    target_compile_definitions(burpos_shell PRIVATE
        BURPOS_GITHUB_REPOSITORY=\"${BURPOS_GITHUB_REPOSITORY}\"
        SDL_MAIN_HANDLED
        BURPOS_PLATFORM_WINDOWS=1
    )
elseif(BURPOS_PLATFORM STREQUAL "FreeBSD")
    target_compile_definitions(burpos_shell PRIVATE
        BURPOS_GITHUB_REPOSITORY=\"${BURPOS_GITHUB_REPOSITORY}\"
        BURPOS_PLATFORM_FREEBSD=1
    )
endif()

if(BURPOS_HAS_EDITOR)
    target_compile_definitions(burpos_shell PRIVATE BURPOS_EDITOR=1)
endif()

# ==================================================
# OPÇÕES DE COMPILAÇÃO
# ==================================================

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")

    target_compile_options(burpos_shell PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )

endif()

# ==================================================
# HELPER ADMINISTRATIVO
# ==================================================

if(BURPOS_PLATFORM STREQUAL "FreeBSD")

    # Helper privilegiado separado do processo gráfico.
    # Instalar manualmente com proprietário root
    # e permissões restritas.

    add_executable(burpos-admin-helper
        helper/burpos-admin-helper.cpp
    )

    target_include_directories(burpos-admin-helper PRIVATE
        "${ARGON2_INCLUDE_DIR}"
    )

    target_link_libraries(burpos-admin-helper PRIVATE
        "${ARGON2_LIBRARY}"
    )

    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")

        target_compile_options(burpos-admin-helper PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )

    endif()

    message(STATUS
        "Admin helper: ENABLED (FreeBSD)"
    )

else()

    message(STATUS
        "Admin helper: DISABLED (Windows development)"
    )

endif()

# ==================================================
# INFORMAÇÕES DE BUILD
# ==================================================

message(STATUS "================================")
message(STATUS " BurpOS Build Configuration")
message(STATUS "================================")
message(STATUS " Version: ${PROJECT_VERSION}")
message(STATUS " C++ Standard: C++20")
message(STATUS " Platform: ${BURPOS_PLATFORM}")
message(STATUS " Executable: burpos_shell")
message(STATUS " Editor XML (dev): ${BURPOS_HAS_EDITOR}")
message(STATUS " Source files: ${SOURCES}")
message(STATUS "================================")

# Install the executable and runtime resources as one relocatable application tree.
include(GNUInstallDirs)
install(TARGETS burpos_shell
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY layouts assets apps store media
    DESTINATION ${CMAKE_INSTALL_DATADIR}/burpos
    OPTIONAL
)
install(FILES README-PORTABILITY.md
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
    OPTIONAL
)
