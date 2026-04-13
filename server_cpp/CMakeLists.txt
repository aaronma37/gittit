cmake_minimum_required(VERSION 3.10)
project(gitchat_server)

set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(
    httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.15.3
)
FetchContent_MakeAvailable(httplib)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GIT2 REQUIRED libgit2)

find_library(SQLITE3_LIBRARY sqlite3 REQUIRED)
find_path(SQLITE3_INCLUDE_DIR sqlite3.h REQUIRED)

add_executable(gitchat_server main.cpp)

target_include_directories(gitchat_server PRIVATE
    ${httplib_SOURCE_DIR}
    ${GIT2_INCLUDE_DIRS}
    ${SQLITE3_INCLUDE_DIR}
)

target_link_libraries(gitchat_server PRIVATE
    ${GIT2_LIBRARIES}
    ${SQLITE3_LIBRARY}
    pthread
)
