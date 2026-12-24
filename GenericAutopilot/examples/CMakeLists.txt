add_library(gaf_tutorial STATIC tutorial/Cart.cpp tutorial/Position_switch.cpp)
target_include_directories(gaf_tutorial PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/tutorial)
target_link_libraries(gaf_tutorial PUBLIC GAF::components PRIVATE gaf_options)

add_library(gaf_demo_application STATIC Cpp_export.cpp Demo_application.cpp)
target_include_directories(gaf_demo_application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gaf_demo_application
    PUBLIC GAF::runtime
    PRIVATE gaf_tutorial GAF::configuration_xml GAF::demo GAF::simulation GAF::desktop gaf_options)

if(GAF_JSBSIM)
    target_link_libraries(gaf_demo_application PRIVATE GAF::jsbsim)
    target_compile_definitions(gaf_demo_application PRIVATE GAF_JSBSIM_DATA_DIRECTORY="${GAF_JSBSIM_DATA_DIRECTORY}")
endif()

add_executable(gaf_run main.cpp)
target_link_libraries(gaf_run PRIVATE gaf_demo_application gaf_options)
target_compile_definitions(gaf_run PRIVATE GAF_SCHEMA_DIRECTORY="${PROJECT_SOURCE_DIR}/config/schemas")
set_target_properties(gaf_tutorial gaf_demo_application gaf_run PROPERTIES FOLDER Examples)
# What Visual Studio starts with F5. Other generators ignore this.
set_property(DIRECTORY ${PROJECT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT gaf_run)
set_target_properties(gaf_run PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    VS_DEBUGGER_COMMAND_ARGUMENTS examples/configurations/helicopter-hold.xml)
