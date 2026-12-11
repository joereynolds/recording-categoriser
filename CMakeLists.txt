cmake_minimum_required(VERSION 3.21)
project(music-idea-tagger VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Multimedia Sql Concurrent)
qt_standard_project_setup()

qt_add_executable(music-idea-tagger
    src/main.cpp
    src/Recording.h src/Recording.cpp
    src/Scanner.h src/Scanner.cpp
    src/Database.h src/Database.cpp
    src/RecordingModel.h src/RecordingModel.cpp
    src/FilterProxy.h src/FilterProxy.cpp
    src/ChipDelegate.h src/ChipDelegate.cpp
    src/FlowLayout.h src/FlowLayout.cpp
    src/StarRating.h src/StarRating.cpp
    src/DetailPanel.h src/DetailPanel.cpp
    src/PlayerBar.h src/PlayerBar.cpp
    src/DurationProber.h src/DurationProber.cpp
    src/RecordingTable.h src/RecordingTable.cpp
    src/MainWindow.h src/MainWindow.cpp
)

target_link_libraries(music-idea-tagger PRIVATE
    Qt6::Widgets Qt6::Multimedia Qt6::Sql Qt6::Concurrent)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(music-idea-tagger PRIVATE -Wall -Wextra)
endif()

install(TARGETS music-idea-tagger RUNTIME DESTINATION bin)
