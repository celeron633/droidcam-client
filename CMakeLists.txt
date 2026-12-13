cmake_minimum_required(VERSION 3.22)
project(CamView LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
add_executable(CamView WIN32 main.cpp stream.h theme.h CamView.rc)
qt_add_resources(CamView icons PREFIX "/" FILES CamView.ico)
target_link_libraries(CamView PRIVATE Qt6::Widgets Qt6::Network)
target_compile_options(CamView PRIVATE /utf-8 /W4)

