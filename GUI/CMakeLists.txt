cmake_minimum_required(VERSION 3.21)
project(ADS1220_Qt_Windows_COM VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt Widgets is the ONLY Qt component used. No Qt SerialPort installation required.
find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(ADS1220_Qt_Windows_COM
    main.cpp
    MainWindow.h MainWindow.cpp
    VoltagePlot.h VoltagePlot.cpp
    WinSerial.h WinSerial.cpp
)
target_link_libraries(ADS1220_Qt_Windows_COM PRIVATE Qt6::Widgets)
set_target_properties(ADS1220_Qt_Windows_COM PROPERTIES WIN32_EXECUTABLE TRUE)
if(NOT WIN32)
    message(FATAL_ERROR "This app reads COM ports through the Windows API and requires Windows.")
endif()
