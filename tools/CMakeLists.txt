add_executable(omen omen.cpp)

target_link_libraries(omen PRIVATE omen::libomen)

include(GNUInstallDirs)
install(
    TARGETS omen
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
