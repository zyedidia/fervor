cmake_minimum_required(VERSION 3.25)
project(fervor_examples LANGUAGES C CXX)

# The examples can also be built on their own with an installed engine.
if(NOT TARGET fervor::fervor)
	find_package(fervor REQUIRED)
endif()

fervor_add_game(hello SOURCES hello/main.cpp ASSETS hello/assets)
fervor_add_game(physics SOURCES physics/main.cpp)
fervor_add_game(room SOURCES room/main.cpp)
fervor_add_game(multiplayer SOURCES multiplayer/main.cpp CONSOLE)
