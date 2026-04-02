cmake_minimum_required(VERSION 3.10)
project(cpp_plagdet LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(plagdet
  src/plagdet/ast.cpp
  src/plagdet/lexer.cpp
  src/plagdet/normalize.cpp
  src/plagdet/parser.cpp
  src/plagdet/cfg.cpp
  src/plagdet/similarity.cpp
  src/plagdet/analyzer.cpp
)

target_include_directories(plagdet PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(cpp-plagdet
  apps/cpp-plagdet/main.cpp
)

target_link_libraries(cpp-plagdet PRIVATE plagdet)

