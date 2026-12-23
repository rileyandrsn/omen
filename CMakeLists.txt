cmake_minimum_required(VERSION 3.19)

project("omen" LANGUAGES CXX)

include(CTest)

add_subdirectory("src")
add_subdirectory("tools")

if(BUILD_TESTING)
    add_subdirectory("tests")
endif()
