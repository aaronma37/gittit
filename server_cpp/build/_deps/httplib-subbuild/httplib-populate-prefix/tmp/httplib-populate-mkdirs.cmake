# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-src"
  "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-build"
  "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-subbuild/httplib-populate-prefix"
  "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-subbuild/httplib-populate-prefix/tmp"
  "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-subbuild/httplib-populate-prefix/src/httplib-populate-stamp"
  "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-subbuild/httplib-populate-prefix/src"
  "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-subbuild/httplib-populate-prefix/src/httplib-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-subbuild/httplib-populate-prefix/src/httplib-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/aaron-ma/gitchat/server_cpp/build/_deps/httplib-subbuild/httplib-populate-prefix/src/httplib-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
