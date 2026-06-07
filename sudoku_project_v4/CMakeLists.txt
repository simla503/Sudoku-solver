cmake_minimum_required(VERSION 3.14)
project(SudokuSolver CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O2")

include_directories(include)

add_executable(sudoku_server
    src/main.cpp
    src/solver.cpp
)

find_package(Threads REQUIRED)
target_link_libraries(sudoku_server Threads::Threads)

# Windows: link Winsock2
if(WIN32)
    target_link_libraries(sudoku_server ws2_32)
endif()
