cmake_minimum_required(VERSION 3.19)

project("omen" LANGUAGES CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # Added for clangd autocomplete.

# pkg-config support.
find_package(PkgConfig REQUIRED)
pkg_check_modules(libedit REQUIRED IMPORTED_TARGET libedit)

include(CTest) # BUILD_TESTING option is ON by default.

add_subdirectory("src")
add_subdirectory("tools")

if(BUILD_TESTING)
    find_package(Catch2 CONFIG REQUIRED)
    add_subdirectory("tests")
endif()
