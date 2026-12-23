add_library(gaf_demo_application STATIC Demo_application.cpp)
target_include_directories(gaf_demo_application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gaf_demo_application
    PUBLIC GAF::runtime
    PRIVATE GAF::configuration_xml GAF::demo GAF::simulation GAF::desktop gaf_options)

add_executable(gaf_run main.cpp)
target_link_libraries(gaf_run PRIVATE gaf_demo_application gaf_options)
target_compile_definitions(gaf_run PRIVATE GAF_SCHEMA_DIRECTORY="${PROJECT_SOURCE_DIR}/config/schemas")
