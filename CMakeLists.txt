cmake_minimum_required(VERSION 3.19)
project(NonetGrid VERSION 2.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)
qt_standard_project_setup()

add_library(nonetgrid_core STATIC
    src/core/model/MapDocument.cpp
    src/core/model/MapDocument.h
    src/core/model/Puzzle.cpp
    src/core/model/Puzzle.h
    src/core/model/PuzzleLibrary.cpp
    src/core/model/PuzzleLibrary.h
    src/core/generator/RandomPuzzleGenerator.cpp
    src/core/generator/RandomPuzzleGenerator.h
    src/core/solver/NonogramSolver.cpp
    src/core/solver/NonogramSolver.h
    src/core/session/GameSession.cpp
    src/core/session/GameSession.h
    src/core/storage/CustomMapStore.cpp
    src/core/storage/CustomMapStore.h
    src/core/storage/ProgressStore.cpp
    src/core/storage/ProgressStore.h
)
target_include_directories(nonetgrid_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(nonetgrid_core PUBLIC Qt6::Core)

if(MSVC)
    target_compile_options(nonetgrid_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(nonetgrid_core PRIVATE -Wall -Wextra)
endif()

add_executable(nonetgrid_puzzles tools/export_puzzles.cpp)
target_link_libraries(nonetgrid_puzzles PRIVATE nonetgrid_core)

qt_add_executable(NonetGrid
    WIN32 MACOSX_BUNDLE
    src/app/main.cpp
    src/app/MainWindow.cpp
    src/app/MainWindow.h
    src/net/LanDiscovery.cpp
    src/net/LanDiscovery.h
    src/net/LanPeer.cpp
    src/net/LanPeer.h
    src/net/LanProtocol.cpp
    src/net/LanProtocol.h
    src/net/OnlineApi.cpp
    src/net/OnlineApi.h
    src/net/OnlinePeer.cpp
    src/net/OnlinePeer.h
    src/net/ProfileStore.cpp
    src/net/ProfileStore.h
    src/net/RaceFlow.cpp
    src/net/RaceFlow.h
    src/audio/PianoAudioEngine.cpp
    src/audio/PianoAudioEngine.h
    src/theme/MonumentCursor.cpp
    src/theme/MonumentCursor.h
    src/theme/MonumentTheme.cpp
    src/theme/MonumentTheme.h
    src/ui/components/AmbientWhisperOverlay.cpp
    src/ui/components/AmbientWhisperOverlay.h
    src/ui/components/BoardWidget.cpp
    src/ui/components/BoardWidget.h
    src/ui/components/IsometricPreview.cpp
    src/ui/components/IsometricPreview.h
    src/ui/components/MapEditorWidget.cpp
    src/ui/components/MapEditorWidget.h
    src/ui/components/ModeSwitchWidget.cpp
    src/ui/components/ModeSwitchWidget.h
    src/ui/components/MonumentBackdrop.cpp
    src/ui/components/MonumentBackdrop.h
    src/ui/components/MonumentButton.cpp
    src/ui/components/MonumentButton.h
    src/ui/components/MonumentCard.cpp
    src/ui/components/MonumentCard.h
    src/ui/components/ProgressStrip.cpp
    src/ui/components/ProgressStrip.h
    src/ui/overlays/OverlayBase.cpp
    src/ui/overlays/OverlayBase.h
    src/ui/overlays/RulesOverlay.cpp
    src/ui/overlays/RulesOverlay.h
    src/ui/overlays/SettingsOverlay.cpp
    src/ui/overlays/SettingsOverlay.h
    src/ui/pages/CoverPage.cpp
    src/ui/pages/CoverPage.h
    src/ui/pages/CustomMapPage.cpp
    src/ui/pages/CustomMapPage.h
    src/ui/pages/DifficultyPage.cpp
    src/ui/pages/DifficultyPage.h
    src/ui/pages/GamePage.cpp
    src/ui/pages/GamePage.h
    src/ui/pages/ImportPage.cpp
    src/ui/pages/ImportPage.h
    src/ui/pages/LanPage.cpp
    src/ui/pages/LanPage.h
    src/ui/pages/LevelSelectPage.cpp
    src/ui/pages/LevelSelectPage.h
    src/ui/pages/OnlinePage.cpp
    src/ui/pages/OnlinePage.h
)

target_link_libraries(NonetGrid
    PRIVATE
        nonetgrid_core
        Qt6::Network
        Qt6::Widgets
)

if(WIN32)
    target_link_libraries(NonetGrid PRIVATE winmm)
endif()

if(MSVC)
    target_compile_options(NonetGrid PRIVATE /W4 /utf-8)
else()
    target_compile_options(NonetGrid PRIVATE -Wall -Wextra)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.5 QUIET COMPONENTS Test)
    if(Qt6Test_FOUND)
        add_executable(nonetgrid_tests
            tests/tst_nonogram.cpp
            src/net/LanDiscovery.cpp
            src/net/LanPeer.cpp
            src/net/LanProtocol.cpp
            src/net/OnlinePeer.cpp
            src/net/ProfileStore.cpp
            src/net/RaceFlow.cpp
        )
        target_link_libraries(nonetgrid_tests PRIVATE nonetgrid_core Qt6::Test Qt6::Network)
        if(MSVC)
            target_compile_options(nonetgrid_tests PRIVATE /W4 /utf-8)
        else()
            target_compile_options(nonetgrid_tests PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME NonetGridUnitTests COMMAND nonetgrid_tests -o -,txt)
    endif()
endif()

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
