cmake_minimum_required(VERSION 3.16)

project(HeatSolver 
		VERSION 1.0.0
		LANGUAGES CXX		
)

set(SRC
    src/main.cpp
    src/input/InputLoader.cpp
)

add_executable(heat_solver ${SRC})

set_target_properties(heat_solver PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(heat_solver PRIVATE include)
