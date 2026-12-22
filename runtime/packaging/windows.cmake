# Explicit desktop distribution target. Never deploy Qt into the SDK prefix.
if(NOT (WIN32 AND MSVC AND WUWE_ENABLE_INSTALL))
    return()
endif()
find_package(SQLite3 REQUIRED)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
find_file(WUWE_RUNTIME_CMARK_LICENSE NAMES copyright COPYING
    HINTS "${cmark-gfm_DIR}" NO_DEFAULT_PATH)
configure_file(packaging/package.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/package-desktop.cmake" @ONLY)
add_custom_target(wuwe_runtime_package
    COMMAND "${CMAKE_COMMAND}" "-Dconfig=$<CONFIG>" "-Dqt_bin=$<TARGET_FILE_DIR:Qt6::Core>"
        -P "${CMAKE_CURRENT_BINARY_DIR}/package-desktop.cmake"
    DEPENDS wuwe_runtime
    COMMENT "Deploy, archive and test the Windows desktop distribution"
    VERBATIM)
