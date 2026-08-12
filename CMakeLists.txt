cmake_minimum_required(VERSION 3.16)

project(HeatSolver 
		VERSION 1.0.0
		LANGUAGES CXX		
)

set(HEAT_CORE_SOURCES
    src/input/InputLoader.cpp
    src/mesh/MfemGeometryValidator.cpp
    src/mesh/MfemMeshBuilder.cpp
    src/mesh/WedgeTopology.cpp
)

find_package(MFEM CONFIG REQUIRED)

add_library(heat_core STATIC ${HEAT_CORE_SOURCES})
target_include_directories(heat_core PUBLIC include)
target_link_libraries(heat_core PUBLIC mfem)

set_target_properties(heat_core PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

add_executable(heat_solver src/main.cpp)
target_link_libraries(heat_solver PRIVATE heat_core)
set_target_properties(heat_solver PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

include(CTest)
if(BUILD_TESTING)
    add_executable(step3_tests tests/Step3Tests.cpp)
    target_link_libraries(step3_tests PRIVATE heat_core)
    set_target_properties(step3_tests PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    add_test(NAME Step3Tests COMMAND step3_tests)
    set_tests_properties(Step3Tests PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
endif()
