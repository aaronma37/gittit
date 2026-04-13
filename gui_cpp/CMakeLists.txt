cmake_minimum_required(VERSION 3.10)
project(gitchat_gui)

set(CMAKE_CXX_STANDARD 17)

include(FetchContent)

# 1. Fetch Dependencies
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        docking
)
FetchContent_Declare(
    httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.15.3
)
# stb_image is single-header, we can just download it
file(DOWNLOAD https://raw.githubusercontent.com/nothings/stb/master/stb_image.h 
     ${CMAKE_CURRENT_BINARY_DIR}/stb_image.h)
file(DOWNLOAD https://raw.githubusercontent.com/juliettef/imgui_markdown/main/imgui_markdown.h 
     ${CMAKE_CURRENT_BINARY_DIR}/imgui_markdown.h)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(glfw imgui httplib)

find_package(OpenGL REQUIRED)

file(GLOB IMGUI_SOURCES "${imgui_SOURCE_DIR}/*.cpp")

add_library(imgui_lib STATIC 
    ${IMGUI_SOURCES}
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui_lib PUBLIC 
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_lib PUBLIC glfw)

add_executable(gitchat_gui main.cpp)

target_link_libraries(gitchat_gui PRIVATE 
    imgui_lib 
    glfw 
    OpenGL::GL
)

target_include_directories(gitchat_gui PRIVATE
    ${imgui_SOURCE_DIR}
    ${httplib_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR} # For stb_image.h
    ${CMAKE_CURRENT_SOURCE_DIR}/assets # For IconsFontAwesome6.h
)

target_compile_definitions(imgui_lib PUBLIC IMGUI_IMPL_API=)
