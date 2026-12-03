cmake_minimum_required(VERSION 3.20)
project(loadazy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# FLTK is built from source into third_party/fltk-build (see scripts/build_fltk.bat)
if(NOT FLTK_DIR)
  set(FLTK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fltk-build")
endif()
find_package(FLTK REQUIRED)

add_executable(loadazy WIN32
  src/main.cpp
  src/engine.cpp
  src/http_client.cpp
  src/widgets.cpp
)

target_include_directories(loadazy PRIVATE src)
target_compile_definitions(loadazy PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)

# fltk::images brings Fl_PNG_Image (needed for logo.png) plus png/jpeg/z
if(TARGET fltk::images)
  target_link_libraries(loadazy PRIVATE fltk::images winhttp)
elseif(TARGET fltk::fltk)
  target_link_libraries(loadazy PRIVATE fltk::fltk winhttp)
else()
  target_link_libraries(loadazy PRIVATE ${FLTK_LIBRARIES} winhttp)
endif()

if(MSVC)
  target_compile_options(loadazy PRIVATE /utf-8 /W3)
endif()

set_target_properties(loadazy PROPERTIES OUTPUT_NAME "loadazy")

# logo.png is loaded at runtime from the exe folder, so keep a copy next to it
add_custom_command(TARGET loadazy POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/logo.png"
          "$<TARGET_FILE_DIR:loadazy>/logo.png"
)
