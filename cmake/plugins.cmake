add_subdirectory(thirdparty/DPF "${CMAKE_CURRENT_BINARY_DIR}/dpf" EXCLUDE_FROM_ALL)

if(WIN32)
  set(AMB_PLATFORM_UI_FILES plugin/Win32Cursor.cpp)
elseif(APPLE)
  set(AMB_PLATFORM_UI_FILES plugin/MacCursor.mm)
  set_source_files_properties(${AMB_PLATFORM_UI_FILES} PROPERTIES COMPILE_OPTIONS -fobjc-arc)
else()
  set(AMB_PLATFORM_UI_FILES plugin/X11Cursor.cpp)
endif()

dpf_add_plugin(ambience
  TARGETS vst3 clap
  UI_TYPE opengl
  MONOLITHIC
  FILES_DSP plugin/AmbiencePlugin.cpp
  FILES_UI plugin/AmbienceUI.cpp ${AMB_PLATFORM_UI_FILES})
target_include_directories(ambience PUBLIC plugin gui core)
target_link_libraries(ambience PUBLIC amb_core amb_gui)
if(NOT WIN32 AND NOT APPLE)
  foreach(format vst3 clap)
    target_link_options(ambience-${format} PRIVATE -Wl,--exclude-libs,ALL -Wl,--no-undefined)
  endforeach()
endif()
