cmake_minimum_required(VERSION 3.10)
project(InputBridge)

set(CMAKE_CXX_STANDARD 17)

# InputBridge depends on standard Windows libraries
add_executable(InputBridge InputBridge.cpp)
target_link_libraries(InputBridge user32 gdi32)
