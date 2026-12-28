cmake_minimum_required(VERSION 3.22)
project(grafite VERSION 0.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network Sql Svg DBus Quick QuickControls2)
find_package(LibLZMA REQUIRED) # Amazon's file lists are compressed
option(GRAFITE_TESTS "Build the test suite" ON)
option(GRAFITE_PRO "Include Grafite Pro, when its folder is here" ON)

add_compile_options(-Wall -Wextra -Wpedantic)
add_compile_definitions(GRAFITE_VERSION="${PROJECT_VERSION}" QT_NO_CAST_FROM_BYTEARRAY)

add_library(grafite_core STATIC
  src/core/vdf.cpp src/core/database.cpp src/core/steam.cpp src/core/desktopentries.cpp
  src/core/runners.cpp src/core/launcher.cpp src/core/processes.cpp src/core/importer.cpp
  src/core/peicon.cpp src/core/themes.cpp src/core/translator.cpp src/core/achievements.cpp src/core/artwork.cpp src/core/catalogue.cpp src/core/fetcher.cpp src/core/otherlaunchers.cpp src/core/protons.cpp src/core/storage.cpp
  src/core/shellwords.cpp src/core/stores.cpp src/core/storeclient.cpp src/core/downloads.cpp
  src/core/game.cpp src/core/suggest.cpp src/core/diagnosis.cpp src/core/notifier.cpp src/core/arrivals.cpp
  src/core/transfer.cpp src/core/pro.h)
target_include_directories(grafite_core PUBLIC src)
target_link_libraries(grafite_core PUBLIC Qt6::Core Qt6::Gui Qt6::Sql Qt6::Network Qt6::DBus PRIVATE LibLZMA::LibLZMA)

file(GLOB QML_FILES CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR} qml/*.qml)
file(GLOB ASSET_FILES CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR}
  themes/*.json i18n/*.json qml/icons/*.svg packaging/io.github.grafite.svg)

add_library(grafite_ui STATIC
  src/ui/gamemodel.cpp src/ui/controller.cpp src/ui/imageproviders.cpp src/ui/themecontroller.cpp
  src/ui/application.cpp src/ui/storecontroller.cpp src/ui/extras.cpp
  src/ui/discover.cpp src/ui/toolbox.cpp src/ui/tray.cpp)
target_link_libraries(grafite_ui PUBLIC grafite_core grafite_pro Qt6::Widgets Qt6::Quick Qt6::QuickControls2 Qt6::Svg)

# Grafite Pro is a separate project. Without its folder an empty stand-in takes its place, and everything else works.
if(GRAFITE_PRO AND EXISTS ${CMAKE_SOURCE_DIR}/pro/CMakeLists.txt)
  set(WITH_PRO ON)
  file(GLOB PRO_FILES CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR} pro/qml/*.qml pro/i18n/*.json pro/remote/*)
  list(APPEND ASSET_FILES ${PRO_FILES})
else()
  set(WITH_PRO OFF)
  add_library(grafite_pro STATIC src/nopro.cpp)
  target_link_libraries(grafite_pro PUBLIC grafite_core)
endif()
message(STATUS "Grafite Pro included: ${WITH_PRO}")

add_executable(grafite src/main.cpp)
qt_add_resources(grafite assets PREFIX "/" FILES ${QML_FILES} ${ASSET_FILES})
target_link_libraries(grafite PRIVATE grafite_ui)

install(TARGETS grafite RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/io.github.grafite.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/io.github.grafite.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES packaging/io.github.grafite.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

if(GRAFITE_TESTS)
  enable_testing()
  find_package(Qt6 REQUIRED COMPONENTS Test)
  # One ctest entry per test function, so that `ctest -j` runs them together.
  function(grafite_tests group file)
    add_executable(${group}_tests ${file})
    target_link_libraries(${group}_tests PRIVATE grafite_core Qt6::Test ${ARGN})
    target_compile_definitions(${group}_tests PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    file(READ ${file} code)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${file})
    string(FIND "${code}" "private slots:" begin)
    string(SUBSTRING "${code}" ${begin} -1 code)
    string(REGEX MATCHALL "\n    void [a-zA-Z]+\\(\\) {" slots "${code}")
    foreach(slot IN LISTS slots)
      string(REGEX REPLACE ".*void ([a-zA-Z]+).*" "\\1" name "${slot}")
      if(NOT name STREQUAL "initTestCase")
        add_test(NAME ${group}.${name} COMMAND ${group}_tests ${name})
      endif()
    endforeach()
  endfunction()
  # The real interface, used like a person would.
  function(grafite_ui_program name)
    add_executable(ui_${name} ${ARGN})
    qt_add_resources(ui_${name} ${name}_assets PREFIX "/" BASE ${CMAKE_SOURCE_DIR} FILES ${UI_FILES})
    target_include_directories(ui_${name} PRIVATE ${CMAKE_SOURCE_DIR}/tests)
    target_link_libraries(ui_${name} PRIVATE grafite_ui Qt6::Test)
    target_compile_definitions(ui_${name} PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  endfunction()
  set(UI_FILES ${QML_FILES} ${ASSET_FILES})
  list(TRANSFORM UI_FILES PREPEND ${CMAKE_SOURCE_DIR}/)

  foreach(group core store extra more)
    grafite_tests(${group} ${CMAKE_SOURCE_DIR}/tests/${group}_tests.cpp)
  endforeach()
  foreach(name shots stores extras discover)
    grafite_ui_program(${name} tests/ui_${name}.cpp)
    add_test(NAME ui.${name} COMMAND ui_${name} ${CMAKE_BINARY_DIR}/shots)
  endforeach()
  if(NOT WITH_PRO)
    grafite_ui_program(languages tests/ui_languages.cpp tests/languages_nopro.cpp)
  endif()
  file(GLOB LANGUAGES CONFIGURE_DEPENDS i18n/*.json)
  foreach(file IN LISTS LANGUAGES)
    get_filename_component(code ${file} NAME_WE)
    add_test(NAME ui.language_${code} COMMAND ui_languages ${code} ${CMAKE_BINARY_DIR}/shots)
  endforeach()
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_test(NAME translations COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tools/check_translations.py)
  endif()
endif()

if(WITH_PRO)
  add_subdirectory(pro)
endif()
