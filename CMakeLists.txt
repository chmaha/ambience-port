cmake_minimum_required(VERSION 3.16)
project(ambience VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(AMB_BUILD_PLUGINS "Build the CLAP and VST3 plugins" ON)

add_library(amb_core STATIC core/ambience.cpp)
target_include_directories(amb_core PUBLIC core)

add_executable(render core/render.cpp)
target_link_libraries(render PRIVATE amb_core)

set(AMB_GEN "${CMAKE_CURRENT_BINARY_DIR}/gen")
foreach(face Regular Bold)
  add_custom_command(
    OUTPUT "${AMB_GEN}/fonts_${face}.inc"
    COMMAND "${CMAKE_COMMAND}" -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/fonts/liberation/LiberationSans-${face}.ttf
            -DOUTPUT=${AMB_GEN}/fonts_${face}.inc -DNAME=kFont${face} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake
    DEPENDS thirdparty/fonts/liberation/LiberationSans-${face}.ttf cmake/embed.cmake
    VERBATIM)
endforeach()
add_custom_target(amb_fonts DEPENDS "${AMB_GEN}/fonts_Regular.inc" "${AMB_GEN}/fonts_Bold.inc")

add_library(amb_gui STATIC gui/Gfx.cpp gui/AmbienceGui.cpp gui/AmbienceBank.cpp gui/Fonts.cpp)
add_dependencies(amb_gui amb_fonts)
target_link_libraries(amb_gui PUBLIC amb_core)
target_include_directories(amb_gui PUBLIC gui PRIVATE "${AMB_GEN}" thirdparty/DPF/dgl/src/nanovg)

if(AMB_BUILD_PLUGINS)
  include(cmake/plugins.cmake)
endif()

if(AMB_BUILD_PLUGINS AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
  option(AMB_INSTALL_LOCAL "Copy the built plugins and the JSFX into place after building" ON)
  set(AMB_JSFX_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../DSP-Ports-JSFX/Plugin Ports" CACHE PATH "Folder that receives Ambience.jsfx")
  if(AMB_INSTALL_LOCAL)
    add_custom_target(install-local ALL
      COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_BINARY_DIR}/bin/ambience.vst3" "$ENV{HOME}/.vst3/ambience.vst3"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "$ENV{HOME}/.clap"
      COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_BINARY_DIR}/bin/ambience.clap" "$ENV{HOME}/.clap/ambience.clap"
      COMMENT "Installing Ambience VST3, CLAP and JSFX"
      VERBATIM)
    add_dependencies(install-local ambience-vst3 ambience-clap)
    if(IS_DIRECTORY "${AMB_JSFX_DIR}")
      add_custom_command(TARGET install-local POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/jsfx/Ambience.jsfx" "${AMB_JSFX_DIR}/Ambience.jsfx"
        VERBATIM)
    else()
      message(STATUS "JSFX folder not found, not copying: ${AMB_JSFX_DIR}")
    endif()
  endif()
endif()
