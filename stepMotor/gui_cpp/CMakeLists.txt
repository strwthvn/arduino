cmake_minimum_required(VERSION 3.16)
project(motor_gui_cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets SerialPort)

add_executable(motor_gui WIN32
    main.cpp
    MainWindow.cpp
    MainWindow.h
)

target_link_libraries(motor_gui PRIVATE Qt6::Widgets Qt6::SerialPort)
