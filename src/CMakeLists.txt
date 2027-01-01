add_library(libomen process.cpp pipe.cpp register.cpp)
add_library(omen::libomen ALIAS libomen)

set_target_properties(
    libomen
    PROPERTIES OUTPUT_NAME omen
)

target_compile_features(libomen PUBLIC cxx_std_17)

target_include_directories(libomen
    PUBLIC
        $<INSTALL_INTERFACE:include>
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>

    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/include
)

include(GNUInstallDirs)
install(TARGETS libomen
    EXPORT omen-targets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    DIRECTORY ${PROJECT_SOURCE_DIR}/include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    EXPORT omen-targets
    FILE omen-config.cmake
    NAMESPACE omen::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/omen
)
