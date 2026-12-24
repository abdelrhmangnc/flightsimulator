add_library(gaf_test_support STATIC support/Allocation_counter.cpp)
set_target_properties(gaf_test_support PROPERTIES FOLDER Tests)
target_include_directories(gaf_test_support PUBLIC support)
target_link_libraries(gaf_test_support PUBLIC gaf_options GTest::gtest_main)

function(gaf_add_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDS" ${ARGN})
    add_executable(${name} ${ARG_SOURCES})
    target_link_libraries(${name} PRIVATE gaf_test_support ${ARG_DEPENDS})
    # Per build, so that test runs of different builds cannot disturb each other.
    target_compile_definitions(${name} PRIVATE GAF_TEST_OUTPUT_DIRECTORY="${CMAKE_CURRENT_BINARY_DIR}")
    set_target_properties(${name} PROPERTIES FOLDER Tests)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endfunction()

gaf_add_test(core_tests SOURCES unit/Core_tests.cpp DEPENDS GAF::core)
gaf_add_test(math_tests SOURCES unit/Math_tests.cpp DEPENDS GAF::math GAF::erfa)
target_compile_definitions(math_tests PRIVATE EIGEN_RUNTIME_NO_MALLOC)
if(Eigen3_VERSION VERSION_GREATER_EQUAL 5 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # GCC 16 warns inside Eigen's Cholesky factorization about an empty block, for which Eigen does not run the
    # code in question. The warning stays visible, but does not stop the build.
    target_compile_options(math_tests PRIVATE -Wno-error=null-dereference)
endif()
gaf_add_test(diagnostics_tests SOURCES unit/Diagnostics_tests.cpp DEPENDS GAF::diagnostics)
gaf_add_test(property_tests SOURCES unit/Property_tests.cpp DEPENDS GAF::properties)
gaf_add_test(configuration_tests
    SOURCES unit/Component_catalog_tests.cpp unit/Validator_tests.cpp unit/Loader_tests.cpp
    DEPENDS GAF::configuration_xml GAF::desktop)
target_compile_definitions(configuration_tests PRIVATE
    GAF_SCHEMA_DIRECTORY="${PROJECT_SOURCE_DIR}/config/schemas")

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME convention_check
    COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_conventions.py ${PROJECT_SOURCE_DIR})
gaf_add_test(component_tests SOURCES unit/Component_tests.cpp DEPENDS GAF::runtime)
gaf_add_test(system_tests SOURCES integration/System_tests.cpp DEPENDS GAF::runtime)
gaf_add_test(fault_tests SOURCES integration/Fault_tests.cpp DEPENDS GAF::runtime)
gaf_add_test(logging_tests SOURCES unit/Logging_tests.cpp DEPENDS GAF::runtime)
gaf_add_test(simulation_tests SOURCES unit/Simulation_tests.cpp DEPENDS GAF::simulation GAF::desktop)
if(GAF_BUILD_EXAMPLES)
    gaf_add_test(application_tests SOURCES integration/Application_tests.cpp DEPENDS gaf_demo_application)
    gaf_add_test(spatial_tests SOURCES integration/Spatial_tests.cpp
        DEPENDS gaf_demo_application GAF::runtime GAF::simulation)
    foreach(name IN ITEMS helicopter-hold attitude signals)
        set(source ${PROJECT_SOURCE_DIR}/examples/stm32/System_configuration.cpp)
        if(NOT name STREQUAL "helicopter-hold")
            set(source ${CMAKE_CURRENT_BINARY_DIR}/exported-${name}.cpp)
            file(GLOB parts CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/examples/configurations/${name}/*.xml)
            add_custom_command(OUTPUT ${source}
                COMMAND gaf_run --export-cpp ${PROJECT_SOURCE_DIR}/examples/configurations/${name}.xml > ${source}
                DEPENDS gaf_run ${PROJECT_SOURCE_DIR}/examples/configurations/${name}.xml ${parts} VERBATIM)
        endif()
        gaf_add_test(cpp_export_${name}_tests SOURCES integration/Cpp_export_tests.cpp ${source}
            DEPENDS gaf_demo_application GAF::configuration_xml GAF::desktop)
        target_compile_definitions(cpp_export_${name}_tests PRIVATE
            GAF_SCHEMA_DIRECTORY="${PROJECT_SOURCE_DIR}/config/schemas" GAF_EXPORTED_FILE="${source}"
            GAF_XML_CONFIGURATION="${PROJECT_SOURCE_DIR}/examples/configurations/${name}.xml")
    endforeach()
    gaf_add_test(tutorial_tests SOURCES integration/Tutorial_tests.cpp DEPENDS gaf_tutorial GAF::runtime)
    add_test(NAME document_check
        COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_documents.py ${PROJECT_SOURCE_DIR}
            $<TARGET_FILE:gaf_run>)
    add_test(NAME regression_baselines
        COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_baselines.py $<TARGET_FILE:gaf_run>
            ${PROJECT_SOURCE_DIR}/examples/configurations ${CMAKE_CURRENT_SOURCE_DIR}/baselines
            ${CMAKE_CURRENT_BINARY_DIR}/baseline-runs)
    add_test(NAME plot_run_tests
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/plot_run_tests.py $<TARGET_FILE:gaf_run>
            ${PROJECT_SOURCE_DIR}/examples/configurations)
    add_test(NAME command_line_mistake COMMAND gaf_run)
    set_tests_properties(command_line_mistake PROPERTIES PASS_REGULAR_EXPRESSION "Usage: gaf_run")
endif()
gaf_add_test(library_component_tests SOURCES integration/Library_component_tests.cpp
    DEPENDS GAF::runtime GAF::simulation GAF::demo GAF::configuration_xml GAF::desktop)
if(GAF_JSBSIM AND GAF_BUILD_EXAMPLES)
    gaf_add_test(jsbsim_tests SOURCES integration/Jsbsim_tests.cpp
        DEPENDS GAF::jsbsim libJSBSim gaf_demo_application GAF::runtime)
    target_compile_definitions(jsbsim_tests PRIVATE GAF_JSBSIM_DATA_DIRECTORY="${GAF_JSBSIM_DATA_DIRECTORY}")
endif()
foreach(name IN ITEMS jsbsim_tests spatial_tests application_tests library_component_tests)
    if(TARGET ${name})
        target_compile_definitions(${name} PRIVATE
            GAF_SCHEMA_DIRECTORY="${PROJECT_SOURCE_DIR}/config/schemas"
            GAF_CONFIGURATION_DIRECTORY="${PROJECT_SOURCE_DIR}/examples/configurations")
    endif()
endforeach()
