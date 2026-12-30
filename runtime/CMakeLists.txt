find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Concurrent)

qt_standard_project_setup(REQUIRES 6.5)
if(Qt6_VERSION VERSION_GREATER_EQUAL 6.8)
    qt_policy(SET QTP0004 NEW)
endif()

if(NOT WUWE_BUILT_WITH_SQLITE)
    message(FATAL_ERROR "Wuwe Desktop requires SQLite3 for run recovery. Install SQLite3 and enable WUWE_SQLITE_MODE=on.")
endif()

add_library(wuwe_runtime_core STATIC
    src/runtime_settings.cpp src/runtime_settings.hpp src/profile_secret.cpp src/profile_secret.hpp
    src/runtime_services.cpp src/runtime_services.hpp src/runtime_mcp.cpp src/runtime_knowledge.cpp
    src/service_settings.cpp src/service_settings.hpp
    src/runtime_backend.cpp src/runtime_session.cpp src/runtime_session_manager.cpp
    src/runtime_skill_package.cpp src/runtime_skill_package.hpp src/runtime_skill_catalog.cpp
    src/runtime_skills.cpp src/runtime_skills.hpp
    src/prompt_suggestion.cpp src/prompt_suggestion.hpp
    src/prompt_suggestion_client.cpp src/prompt_suggestion_client.hpp
    src/workspace_git.cpp src/workspace_git.hpp
    src/workspace_environment.cpp src/workspace_environment.hpp
    src/workspace_permissions.cpp src/workspace_permissions.hpp
    src/runtime_interactions.cpp src/runtime_interaction_projection.cpp src/runtime_interaction_projection.hpp
    src/runtime_context.cpp src/runtime_context.hpp src/runtime_context_controller.cpp
    src/runtime_plan.cpp src/runtime_plan.hpp src/runtime_plan_snapshot.hpp
    src/runtime_plan_projection.cpp src/runtime_plan_projection.hpp
    src/runtime_plan_policy.cpp src/runtime_plan_policy.hpp
    src/runtime_controller.cpp src/runtime_agent_host_service.cpp src/runtime_desktop.cpp src/runtime_workspace.cpp src/runtime_extension.cpp src/runtime_session_migration.cpp
)
file(GLOB builtin_skills CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/skills/*/SKILL.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/skills/*/references/*.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/skills/*/templates/*.md"
)
set(skill_resources "<RCC><qresource prefix=\"/wuwe/skills\">")
foreach(skill IN LISTS builtin_skills)
    file(RELATIVE_PATH alias "${CMAKE_CURRENT_SOURCE_DIR}/skills" "${skill}")
    string(APPEND skill_resources "<file alias=\"${alias}\">${skill}</file>")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/runtime_skills.qrc" CONTENT "${skill_resources}</qresource></RCC>" @ONLY)
qt_add_resources(skill_sources "${CMAKE_CURRENT_BINARY_DIR}/runtime_skills.qrc")
target_sources(wuwe_runtime_core PRIVATE ${skill_sources})
target_compile_features(wuwe_runtime_core PUBLIC cxx_std_20)
target_include_directories(wuwe_runtime_core PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/wuwe/runtime>"
)
target_link_libraries(wuwe_runtime_core PUBLIC Qt6::Core Qt6::Concurrent wuwe)
if(WIN32)
    target_link_libraries(wuwe_runtime_core PRIVATE crypt32)
endif()
if(MSVC)
    target_compile_options(wuwe_runtime_core PRIVATE /W4 /permissive- /utf-8 /bigobj)
endif()

# Markdown belongs to the desktop, not the installed Runtime SDK.
find_package(cmark-gfm CONFIG REQUIRED)
find_package(cmark-gfm-extensions CONFIG REQUIRED)
set(markdown_libs libcmark-gfm-extensions libcmark-gfm)

set(runtime_markdown_sources src/markdown_renderer.cpp src/markdown_renderer.hpp
    src/terminal_launcher.cpp src/terminal_launcher.hpp)
qt_add_executable(wuwe_runtime WIN32 src/main.cpp src/window_chrome.hpp src/image_attachments.hpp
    ${runtime_markdown_sources})
if(WIN32)
    configure_file(packaging/windows.rc.in "${CMAKE_CURRENT_BINARY_DIR}/windows.rc" @ONLY)
    target_sources(wuwe_runtime PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/windows.rc")
endif()
qt_add_qml_module(wuwe_runtime
    URI Wuwe.Runtime
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/AppDialogWindow.qml
        qml/AppPalette.qml
        qml/ModelProfilesPage.qml
        qml/ModelConnectionForm.qml
        qml/ModelProfileWindow.qml
        qml/ProfileRemovalDialog.qml
        qml/ProfileTable.qml
        qml/SettingRow.qml
        qml/SettingsButton.qml
        qml/SettingsComboBox.qml
        qml/SettingsPage.qml
        qml/SettingsCheckBox.qml
        qml/KnowledgePage.qml
        qml/McpPage.qml
        qml/SettingsTextField.qml
        qml/SettingsWindow.qml
        qml/SkillsWindow.qml
        qml/WindowTitleBar.qml
        qml/WindowTitleButton.qml
        qml/WindowResizeHandle.qml
        qml/AppMenuBar.qml
        qml/SidebarToggleIcon.qml
        qml/AgentButton.qml
        qml/HistoryPane.qml
        qml/HistoryModel.qml
        qml/ChatModelSelector.qml
        qml/Composer.qml
        qml/FeedbackEditor.qml
        qml/InteractionPanel.qml
        qml/SlashMenu.qml
        qml/WorkspaceBar.qml
        qml/ContextIndicator.qml
        qml/ContextPopup.qml
        qml/GitBranchMenu.qml
        qml/WorkspacePermissionDialog.qml
        qml/ImageStrip.qml
        qml/ConversationSearchWindow.qml
        qml/AgentMessageList.qml
        qml/AgentConversationOutline.qml
        qml/AgentRunTimeline.qml
        qml/AgentTaskPlan.qml
        qml/MarkdownMessage.qml
        qml/MarkdownCodeBlock.qml
        qml/TerminalCommandDialog.qml
        qml/MarkdownTableBlock.qml
        qml/MessageIcon.qml
        qml/Transcript.qml
    RESOURCES
        qml/icons/window-minimize.svg
        qml/icons/window-maximize.svg
        qml/icons/window-restore.svg
        qml/icons/window-close.svg
        qml/icons/flow.svg
)

find_package(Qt6 6.5 REQUIRED COMPONENTS LinguistTools)
qt_add_translations(wuwe_runtime TS_FILES i18n/runtime_zh_CN.ts RESOURCE_PREFIX "/i18n")

target_compile_definitions(wuwe_runtime PRIVATE WUWE_RUNTIME_VERSION="${PROJECT_VERSION}")
target_compile_features(wuwe_runtime PRIVATE cxx_std_20)
target_link_libraries(wuwe_runtime PRIVATE
    ${markdown_libs}
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    wuwe_runtime_core
)

target_include_directories(wuwe_runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

if(MSVC)
    target_compile_options(wuwe_runtime PRIVATE /W4 /permissive- /utf-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(wuwe_runtime PRIVATE -Wall -Wextra -Wpedantic)
endif()

set_target_properties(wuwe_runtime PROPERTIES
    OUTPUT_NAME "wuwe-runtime"
)

option(WUWE_RUNTIME_BUILD_TESTS "Build Wuwe Desktop tests" ${WUWE_BUILD_TESTS})

if(WIN32 AND SQLite3_LIBRARY)
    get_filename_component(sqlite_lib_dir "${SQLite3_LIBRARY}" DIRECTORY)
    find_file(WUWE_RUNTIME_SQLITE_DLL sqlite3.dll HINTS "${sqlite_lib_dir}/../bin" "${sqlite_lib_dir}" NO_DEFAULT_PATH)
endif()

if(WUWE_RUNTIME_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Network)
    set(runtime_test_env "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    if(WIN32 AND WUWE_RUNTIME_SQLITE_DLL)
        get_filename_component(sqlite_bin "${WUWE_RUNTIME_SQLITE_DLL}" DIRECTORY)
        list(APPEND runtime_test_env "PATH=path_list_prepend:${sqlite_bin}")
    endif()
    function(runtime_test name source)
        set(target wuwe_runtime_${name}_tests)
        qt_add_executable(${target} tests/${source}.cpp)
        target_link_libraries(${target} PRIVATE wuwe_runtime_core ${ARGN})
        add_test(NAME ${target} COMMAND ${target} "${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml")
        set_tests_properties(${target} PROPERTIES TIMEOUT 60
            ENVIRONMENT_MODIFICATION "${runtime_test_env}")
    endfunction()
    runtime_test(desktop runtime_desktop_tests ${markdown_libs} Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Network)
    runtime_test(terminal runtime_terminal_tests ${markdown_libs} Qt6::Gui Qt6::Quick Qt6::QuickControls2)
    target_sources(wuwe_runtime_terminal_tests PRIVATE ${runtime_markdown_sources})
    if(MSVC)
        target_compile_options(wuwe_runtime_terminal_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        foreach(lib IN LISTS markdown_libs)
            set_property(TEST wuwe_runtime_desktop_tests wuwe_runtime_terminal_tests APPEND PROPERTY ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:${lib}>")
        endforeach()
    endif()
    target_sources(wuwe_runtime_desktop_tests PRIVATE src/image_attachments.hpp src/window_chrome.hpp ${runtime_markdown_sources})
    runtime_test(settings runtime_settings_tests Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Network)
    set_tests_properties(wuwe_runtime_desktop_tests wuwe_runtime_settings_tests wuwe_runtime_terminal_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")
    runtime_test(service_flow runtime_service_flow_tests Qt6::Network)
    runtime_test(services runtime_services_tests Qt6::Network)
    runtime_test(workspace runtime_workspace_tests)
    runtime_test(environment runtime_environment_tests Qt6::Network)
    set_tests_properties(wuwe_runtime_workspace_tests PROPERTIES SKIP_RETURN_CODE 77)
    runtime_test(extension runtime_extension_tests)
    runtime_test(skills runtime_skills_tests)
    if(MSVC)
        target_compile_options(wuwe_runtime_skills_tests PRIVATE /utf-8 /bigobj)
    endif()
    runtime_test(prompt_suggestion runtime_prompt_suggestion_tests)
    if(MSVC)
        target_compile_options(wuwe_runtime_prompt_suggestion_tests PRIVATE /utf-8)
    endif()
    runtime_test(plan runtime_plan_tests)
    runtime_test(context runtime_context_tests)
    if(MSVC)
        target_compile_options(wuwe_runtime_context_tests PRIVATE /bigobj /utf-8)
    endif()
    runtime_test(controller runtime_controller_tests)
    runtime_test(backend runtime_backend_tests)
    runtime_test(agent_host runtime_agent_host_service_tests)
    runtime_test(steering runtime_steering_tests)
    runtime_test(interaction runtime_interaction_tests)
    if(MSVC)
        target_compile_options(wuwe_runtime_interaction_tests PRIVATE /utf-8 /bigobj)
    endif()
    runtime_test(session runtime_session_tests)
    runtime_test(session_migration runtime_session_migration_tests)
endif()

include(GNUInstallDirs)
if(WUWE_ENABLE_INSTALL)
    if(WIN32)
        foreach(lib IN LISTS markdown_libs)
            get_target_property(lib_type ${lib} TYPE)
            if(lib_type STREQUAL "SHARED_LIBRARY")
                install(FILES "$<TARGET_FILE:${lib}>" DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT RuntimeDesktop)
            endif()
        endforeach()
    endif()
    install(TARGETS wuwe_runtime
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT RuntimeDesktop
        BUNDLE DESTINATION .
    )
    install(FILES
        src/prompt_suggestion.hpp
        src/prompt_suggestion_client.hpp
        src/runtime_backend.hpp
        src/runtime_skill_package.hpp
        src/runtime_skills.hpp
        src/workspace_permissions.hpp
        src/runtime_desktop.hpp
        src/runtime_settings.hpp
        src/service_settings.hpp
        src/runtime_extension.hpp
        src/runtime_session.hpp
        src/runtime_session_manager.hpp
        src/runtime_session_migration.hpp
        src/runtime_agent_host_service.hpp
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/wuwe/runtime"
    )
    install(TARGETS wuwe_runtime_core
        EXPORT wuwe-runtime-targets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    )
    install(EXPORT wuwe-runtime-targets
        NAMESPACE wuwe::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/wuwe"
    )
    include(CMakePackageConfigHelpers)
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/wuwe-runtime-config.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/wuwe-runtime-config.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/wuwe"
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/wuwe-runtime-config-version.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/wuwe-runtime-config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/wuwe-runtime-config-version.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/wuwe"
    )
    # Keep the original config beside the targets used by find_package(wuwe).
    # Prefix searches for wuwe-runtime look for a directory named after that package.
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/wuwe-runtime/wuwe-runtime-config.cmake"
        CONTENT [=[include("${CMAKE_CURRENT_LIST_DIR}/../wuwe/wuwe-runtime-config.cmake")
]=] @ONLY)
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/wuwe-runtime/wuwe-runtime-config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/wuwe-runtime-config-version.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/wuwe-runtime"
    )
endif()

include(packaging/windows.cmake)
