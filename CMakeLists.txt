# CMakeLists.txt
# Build script for MonitorEveryPart. CMake reads this file and creates the
# build files for one of two compilers:
#   - MSVC  (Visual Studio 2022): libraries come from vcpkg     -> build.bat
#   - MinGW (GCC from MSYS2):     libraries come from MSYS2      -> build_mingw.bat
# The C++ source code is the same for both.

cmake_minimum_required(VERSION 3.20)
project(MonitorEveryPart LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(APP_SOURCES
    src/main.cpp
    src/helpers.cpp
    src/helpers_controls.cpp
    src/database.cpp
    src/database_setup.cpp
    src/auth.cpp
    src/admin_seed.cpp
    src/ui_setup.cpp
    src/ui_onboarding.cpp
    src/initial_setup.cpp
    src/ui_settings.cpp
    src/ui_login.cpp
    src/ui_main.cpp
    src/ui_toast.cpp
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
    src/reports_data.cpp
    src/module_reports.cpp
    src/report_format.cpp
    src/report_export.cpp
    resources/app.rc
)

find_package(OpenSSL REQUIRED)

if(MSVC)
    # MySQL Connector/C from vcpkg (see vcpkg.json)
    find_package(unofficial-libmysql CONFIG REQUIRED)
    find_package(jwt-cpp CONFIG REQUIRED)

    # WIN32 = a normal Windows GUI program (no black console window).
    # MSVC embeds app.manifest itself when it is in the source list.
    add_executable(MonitorEveryPart WIN32 ${APP_SOURCES} app.manifest)

    # /W3 = normal warnings, /utf-8 = source files are UTF-8
    target_compile_options(MonitorEveryPart PRIVATE /W3 /utf-8 /permissive-)
    target_link_libraries(MonitorEveryPart PRIVATE unofficial::libmysql::libmysql jwt-cpp::jwt-cpp)
else()
    # MariaDB Connector/C from MSYS2 (it speaks the same protocol as MySQL)
    find_path(MYSQL_INCLUDE_DIR mysql.h PATH_SUFFIXES mariadb mysql REQUIRED)
    find_library(MYSQL_LIBRARY NAMES mariadb libmariadb REQUIRED)
    # jwt-cpp is header-only. build_mingw.bat downloads it and passes JWT_CPP_INCLUDE_DIR.
    find_path(JWT_CPP_INCLUDE_DIR jwt-cpp/jwt.h REQUIRED)

    # GCC does not embed the manifest by itself, so manifest.rc adds it as a resource.
    add_executable(MonitorEveryPart WIN32 ${APP_SOURCES} resources/manifest.rc)

    target_include_directories(MonitorEveryPart PRIVATE ${MYSQL_INCLUDE_DIR} ${JWT_CPP_INCLUDE_DIR})
    target_compile_options(MonitorEveryPart PRIVATE -Wall)
    # -municode: the entry point is wWinMain (Unicode).
    # -static-libgcc/-static-libstdc++: put the C++ runtime inside the exe (fewer DLLs).
    target_link_options(MonitorEveryPart PRIVATE -municode -static-libgcc -static-libstdc++)
    target_link_libraries(MonitorEveryPart PRIVATE ${MYSQL_LIBRARY})
endif()

target_compile_definitions(MonitorEveryPart PRIVATE
    UNICODE _UNICODE            # use the wide-character (W) Win32 functions
    WIN32_LEAN_AND_MEAN         # smaller windows.h, avoids winsock clashes
    NOMINMAX                    # stop windows.h defining min/max macros
    _CRT_SECURE_NO_WARNINGS
)

target_link_libraries(MonitorEveryPart PRIVATE
    OpenSSL::SSL
    OpenSSL::Crypto
    comctl32
    comdlg32
)

# Optional integration checks; normal desktop builds do not need a test database.
option(MONITOR_BUILD_TESTS "Build report and admin seed integration checks" OFF)
if(MONITOR_BUILD_TESTS)
    add_executable(MonitorEveryPartChecks
        tests/report_checks.cpp src/admin_seed.cpp src/auth.cpp src/database.cpp
        src/database_setup.cpp src/reports_data.cpp src/report_format.cpp src/initial_setup.cpp
        src/helpers.cpp src/helpers_controls.cpp src/ui_toast.cpp resources/app.rc)
    get_target_property(APP_INCLUDE_DIRS MonitorEveryPart INCLUDE_DIRECTORIES)
    get_target_property(APP_LIBRARIES MonitorEveryPart LINK_LIBRARIES)
    if(APP_INCLUDE_DIRS)
        target_include_directories(MonitorEveryPartChecks PRIVATE ${APP_INCLUDE_DIRS})
    endif()
    target_link_libraries(MonitorEveryPartChecks PRIVATE ${APP_LIBRARIES})
    target_compile_definitions(MonitorEveryPartChecks PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
    if(MSVC)
        target_compile_options(MonitorEveryPartChecks PRIVATE /W3 /utf-8)
    else()
        target_compile_options(MonitorEveryPartChecks PRIVATE -Wall)
        target_link_options(MonitorEveryPartChecks PRIVATE -static-libgcc -static-libstdc++)
    endif()
endif()
