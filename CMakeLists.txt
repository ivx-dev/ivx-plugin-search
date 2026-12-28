# For an image: a build with the target's own SDK, against a checkout of ivx-hmi (-DIVX_HMI=...). Needs libcurl, and
# nlohmann-json's header.
cmake_minimum_required(VERSION 3.25)
project(ivx_plugin_search LANGUAGES C CXX)
if(NOT IVX_HMI)
    message(FATAL_ERROR "-DIVX_HMI=<a checkout of ivx-hmi> is required, for plugins/plugin.cmake")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_SKIP_RPATH ON)
find_package(TheiaNode CONFIG REQUIRED)
find_package(Qt6 6.12 REQUIRED COMPONENTS Core)
find_path(NLOHMANN_JSON_INCLUDE nlohmann/json.hpp REQUIRED)
include(GNUInstallDirs)
add_subdirectory(${IVX_HMI}/plugins/common ${CMAKE_BINARY_DIR}/plugins_common)
add_subdirectory(${IVX_HMI}/plugins/common/net ${CMAKE_BINARY_DIR}/plugin_net)
include(${IVX_HMI}/plugins/plugin.cmake)
ivx_plugin(search PACKAGE search NODE Search QML Search.View IMPORTS ivx_plugin
           SOURCES search/Cse.cpp search/Ranked.cpp search/Search.cpp search/Words.cpp INCLUDES search ${NLOHMANN_JSON_INCLUDE})
target_link_libraries(search PRIVATE plugin_net)
# The licence and the notice go with the program (AGPL-3.0).
install(FILES LICENSE NOTICE DESTINATION ${CMAKE_INSTALL_DATADIR}/ivx/plugins/search)
