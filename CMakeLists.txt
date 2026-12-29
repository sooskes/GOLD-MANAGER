cmake_minimum_required(VERSION 3.20)
project(Goma LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System)
find_package(TGUI 1.13 CONFIG REQUIRED)

add_executable(goma WIN32 main.cpp)
target_link_libraries(goma PRIVATE TGUI::TGUI SFML::Graphics)
if(WIN32)
    target_link_libraries(goma PRIVATE gdi32)
endif()
