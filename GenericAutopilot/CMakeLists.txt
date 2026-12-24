cmake_minimum_required(VERSION 3.21)
project(Generic_autopilot VERSION 0.1.0 LANGUAGES C CXX)

option(GAF_BUILD_TESTS "Build the test suite" ON)
option(GAF_BUILD_EXAMPLES "Build the demo program" ON)
option(GAF_JSBSIM "Download JSBSim and build the airplane adapter" OFF)
option(GAF_DOWNLOAD_ERFA "Download and build ERFA instead of using an installed one" ${WIN32})
option(GAF_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
option(GAF_ASSERTIONS "Terminate on a broken precondition" ON)
option(GAF_COVERAGE "Instrument for the coverage report (Clang only)" OFF)
set(GAF_SANITIZERS "" CACHE STRING "Value for -fsanitize=, for example address,undefined")

# Groups the projects of a Visual Studio solution.
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
include(cmake/Gaf_target.cmake)

find_package(LibXml2 2.9.14 REQUIRED)
# Eigen 5 follows 3.4. Its package refuses a request for 3.4, so the version is checked here.
find_package(Eigen3 REQUIRED NO_MODULE)
if(Eigen3_VERSION VERSION_LESS 3.4)
    message(FATAL_ERROR "Eigen 3.4 or later is needed, but ${Eigen3_VERSION} was found")
endif()
include(cmake/Erfa.cmake)

if(GAF_JSBSIM)
    include(cmake/Jsbsim.cmake)
    gaf_add_jsbsim()
endif()

add_subdirectory(src)

if(GAF_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(GAF_BUILD_TESTS)
    enable_testing()
    find_package(GTest 1.12 REQUIRED)
    add_subdirectory(tests)
endif()
