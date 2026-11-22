cmake_minimum_required(VERSION 3.19)
project(NonetGrid LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

qt_add_executable(NonetGrid
    WIN32 MACOSX_BUNDLE
    main.cpp
    widget.cpp
    widget.h
    boardwidget.cpp
    boardwidget.h
    gamepage.cpp
    gamepage.h
    referencepage.cpp
    referencepage.h
    puzzle.cpp
    puzzle.h
    resources.qrc
)

target_link_libraries(NonetGrid
    PRIVATE
        Qt::Core
        Qt::Widgets
)

install(TARGETS NonetGrid
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET NonetGrid
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
