cmake_minimum_required(VERSION 3.16)
project(ManageDskQt VERSION 0.20 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(managedsk
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/dskpanel.cpp
    src/dskpanel.h
    src/translation.h
    src/dsk.cpp
    src/dsk.h
    src/amsdos.cpp
    src/amsdos.h
    src/z80.cpp
    src/z80.h
    src/basic.cpp
    src/basic.h
    src/viewers.cpp
    src/viewers.h
    src/dragdrop.h
    src/palette.h
    src/palettedialog.cpp
    src/palettedialog.h
    src/colorpicker12.cpp
    src/colorpicker12.h
    src/flowlayout.cpp
    src/flowlayout.h
    src/mainwindow.ui
    src/dskpanel.ui
    src/fileinfodialog.ui
    src/fileviewerdialog.ui
    src/directorydialog.ui
    src/sectordialog.ui
    src/palettedialog.ui
)

target_include_directories(managedsk PRIVATE src)
target_link_libraries(managedsk PRIVATE Qt6::Widgets)

install(TARGETS managedsk RUNTIME DESTINATION bin)
