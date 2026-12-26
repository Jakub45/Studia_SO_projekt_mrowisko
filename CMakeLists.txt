cmake_minimum_required(VERSION 3.20)

project(mrowisko LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Curses REQUIRED)

# Katalog z naglowkami
include_directories(src)

# Wspolny kod dla wszystkich programow
set(COMMON_SOURCES
    src/common/error_handler/error_handler.cpp
    src/common/shared_memory/shared_memory.cpp
)

# Glowny program mrowiska
add_executable(anthill
    src/anthill/main_anthill.cpp
    src/anthill/main_anthill_fun.cpp
    ${COMMON_SOURCES}
)

# Proces krolowej
add_executable(ant_queen
    src/ant_queen/ant_queen.cpp
    src/ant_queen/ant_queen_fun.cpp
    ${COMMON_SOURCES}
)

# Program pojedynczej mrowki
add_executable(ant
    src/ant/ant.cpp
    src/ant/ant_fun.cpp
    ${COMMON_SOURCES}
)

# Proces tuneli
add_executable(tunnel
    src/tunnels/tunnels.cpp
    src/tunnels/tunnels_fun.cpp
    ${COMMON_SOURCES}
)

# Program przyroda (sygnaly z zewnatrz)
add_executable(przyroda
    src/nature/nature.cpp
)

# Interfejs TUI (ncurses)
add_executable(tui
    src/tui/tui.cpp
    src/tui/tui_fun.cpp
    ${COMMON_SOURCES}
)

target_include_directories(tui PRIVATE ${CURSES_INCLUDE_DIRS})
target_link_libraries(tui PRIVATE ${CURSES_LIBRARIES})

# Zbudowanie mrowiska buduje tez ant i tui
add_dependencies(anthill ant ant_queen tunnel tui przyroda)

# Ostrzezenia kompilatora
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    foreach(target anthill ant ant_queen tunnel tui przyroda)
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endforeach()
endif()