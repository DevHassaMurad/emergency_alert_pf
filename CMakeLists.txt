# CMakeLists.txt
# Build script for MonitorEveryPart. CMake reads this file and creates a
# Visual Studio project. vcpkg (through the toolchain file) supplies
# MySQL Connector/C, OpenSSL and jwt-cpp.

cmake_minimum_required(VERSION 3.20)
project(MonitorEveryPart LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Libraries installed by vcpkg (see vcpkg.json)
find_package(OpenSSL REQUIRED)
find_package(jwt-cpp CONFIG REQUIRED)
find_package(unofficial-libmysql CONFIG REQUIRED)

# WIN32 = a normal Windows GUI program (no black console window)
add_executable(MonitorEveryPart WIN32
    src/main.cpp
    src/helpers.cpp
    src/helpers_controls.cpp
    src/database.cpp
    src/auth.cpp
    src/ui_setup.cpp
    src/ui_login.cpp
    src/ui_main.cpp
    src/module_dashboard.cpp
    src/module_dashboard_draw.cpp
    src/module_requests.cpp
    src/module_requests_dispatch.cpp
    src/module_noise.cpp
    src/noise_logic.cpp
    src/module_areas.cpp
    src/module_sensors.cpp
    src/module_units.cpp
    src/module_staff.cpp
    src/module_users.cpp
    src/module_logs.cpp
    resources/app.rc
    app.manifest
)

target_compile_definitions(MonitorEveryPart PRIVATE
    UNICODE _UNICODE            # use the wide-character (W) Win32 functions
    WIN32_LEAN_AND_MEAN         # smaller windows.h, avoids winsock clashes
    NOMINMAX                    # stop windows.h defining min/max macros
    _CRT_SECURE_NO_WARNINGS
)

# /W3 = normal warnings, /utf-8 = source files are UTF-8
target_compile_options(MonitorEveryPart PRIVATE /W3 /utf-8 /permissive-)

target_link_libraries(MonitorEveryPart PRIVATE
    unofficial::libmysql::libmysql
    OpenSSL::SSL
    OpenSSL::Crypto
    jwt-cpp::jwt-cpp
    comctl32
)
