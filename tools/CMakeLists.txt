add_executable(omen omen.cpp commands.cpp interrupt.cpp)

target_link_libraries(omen PRIVATE omen::libomen PkgConfig::libedit)

include(GNUInstallDirs)
install(
    TARGETS omen
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
