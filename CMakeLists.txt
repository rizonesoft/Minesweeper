cmake_minimum_required(VERSION 4.0)
project(Minesweeper LANGUAGES C)
include("${IMPOSSIBLE_SDK_DIR}/cmake/ImpossibleSDK.cmake")
include_directories(engine)
set(ENGINE engine/engine.c engine/board.c)

impossible_add_program(Minesweeper WINDOW TIER 0 SOURCES src/main.c ${ENGINE})
impossible_add_program(engine-tests CONSOLE TIER 0 SOURCES tests/engine_tests.c ${ENGINE})
