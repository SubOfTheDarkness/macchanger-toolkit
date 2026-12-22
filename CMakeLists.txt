cmake_minimum_required(VERSION 3.16)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" MACCHANGER_TOOLKIT_VERSION)
string(STRIP "${MACCHANGER_TOOLKIT_VERSION}" MACCHANGER_TOOLKIT_VERSION)
if(NOT MACCHANGER_TOOLKIT_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR
        "VERSION must contain a numeric MAJOR.MINOR.PATCH version; got '${MACCHANGER_TOOLKIT_VERSION}'.")
endif()

project(macchanger-toolkit VERSION "${MACCHANGER_TOOLKIT_VERSION}" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

add_executable(macchanger-toolkit
    src/system/autostart_manager.h
    src/system/autostart_manager.cpp
    src/system/notification_service.h
    src/system/notification_service.cpp
    src/system/command_task.h
    src/system/command_task.cpp
    src/alias_repository.h
    src/alias_repository.cpp
    src/alias_editor_dialog.h
    src/alias_editor_dialog.cpp
    src/network/neighbor_cache_service.h
    src/network/neighbor_cache_service.cpp
    src/network/interface_service.h
    src/network/interface_service.cpp
    src/config/config_store.h
    src/config/config_store.cpp
    src/config/config_backup_service.h
    src/config/config_backup_service.cpp
    src/config/config_import_dialog.h
    src/config/config_import_dialog.cpp
    src/config_backup_controller.h
    src/config_backup_controller.cpp
    src/ping_tabs_controller.h
    src/ping_tabs_controller.cpp
    src/mac/mac_address_service.h
    src/mac/mac_address_service.cpp
    src/main.cpp
    src/mac_tab_controller.h
    src/mac_tab_controller.cpp
    src/settings_controller.h
    src/settings_controller.cpp
    src/macchanger_widget.h
    src/macchanger_widget.cpp
    src/macchanger_widget.ui
    src/ping/ping_session.h
    src/ping/ping_session.cpp
    src/ping/ping_log_model.h
    src/ping/ping_log_model.cpp
    src/ping_tab.h
    src/ping_tab.cpp
    src/ping_tab.ui
    src/switch_button.h
    src/switch_button.cpp
    src/terminal_about_dialog.cpp
    src/terminal_about_dialog.h
    src/ping_graph.h
    src/scan_worker.h
    src/scan_worker.cpp
    src/scanner_controller.h
    src/scanner_controller.cpp
    src/terminal_help_dialog.cpp
    src/terminal_help_dialog.h
    resources/resources.qrc
    src/ping_logger_dialog.cpp
    src/ping_logger_dialog.h
    src/ping_logger_dialog.ui
)

target_link_libraries(macchanger-toolkit PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)

target_include_directories(macchanger-toolkit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(macchanger-toolkit PRIVATE
    MACCHANGER_TOOLKIT_VERSION=\"${PROJECT_VERSION}\"
)

include(GNUInstallDirs)

install(TARGETS macchanger-toolkit
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

install(FILES macchanger.desktop
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")

install(FILES resources/icon.png
    DESTINATION "${CMAKE_INSTALL_DATADIR}/pixmaps"
    RENAME macchanger-toolkit.png)

install(FILES LICENSE
    DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/macchanger-toolkit")

set(CPACK_PACKAGE_NAME "macchanger-toolkit")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_RELEASE "1")
set(CPACK_PACKAGE_CONTACT "SubOfTheDarkness <204970490+SubOfTheDarkness@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Linux MAC address manager and local network diagnostics toolkit")
set(CPACK_PACKAGE_VENDOR "SubOfTheDarkness")

set(CPACK_GENERATOR "DEB")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_NAME "macchanger-toolkit")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")
set(CPACK_DEBIAN_PACKAGE_SECTION "net")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "libc6, libqt6widgets6 (>= 6.0), libqt6gui6 (>= 6.0), libqt6network6 (>= 6.0), iproute2, iputils-ping, policykit-1")
set(CPACK_STRIP_FILES TRUE)

include(CPack)
