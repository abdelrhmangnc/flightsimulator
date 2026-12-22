# Each library may depend only on what is listed here. See docs/architecture.md, section 2.
gaf_add_library(core SOURCES core/Assertion.cpp core/Status.cpp core/Unit.cpp)
target_compile_definitions(gaf_core PRIVATE GAF_ASSERTIONS_ENABLED=$<BOOL:${GAF_ASSERTIONS}>)

gaf_add_library(math SOURCES math/Geodesy.cpp DEPENDS GAF::core Eigen3::Eigen PRIVATE_DEPENDS PkgConfig::ERFA)
# Excludes Eigen's LGPL code.
target_compile_definitions(gaf_math PUBLIC EIGEN_MPL2_ONLY)

gaf_add_library(diagnostics SOURCES diagnostics/Event.cpp diagnostics/Event_queue.cpp DEPENDS GAF::core)

gaf_add_library(properties
    SOURCES properties/Property_definition.cpp properties/Property_store.cpp
    DEPENDS GAF::diagnostics)

add_library(gaf_hal INTERFACE)
add_library(GAF::hal ALIAS gaf_hal)
target_link_libraries(gaf_hal INTERFACE GAF::core)

gaf_add_library(interfaces SOURCES interfaces/Component_catalog.cpp interfaces/Port_binder.cpp DEPENDS GAF::properties)

gaf_add_library(configuration
    SOURCES configuration/Configuration_report.cpp
            configuration/Configuration_validator.cpp
            configuration/Execution_order.cpp
    DEPENDS GAF::interfaces)

gaf_add_library(configuration_xml
    SOURCES configuration_xml/Configuration_loader.cpp configuration_xml/XML_document.cpp
    DEPENDS GAF::configuration GAF::hal
    PRIVATE_DEPENDS LibXml2::LibXml2)
target_include_directories(gaf_configuration_xml PRIVATE configuration_xml)

gaf_add_library(desktop SOURCES desktop/Desktop_file_system.cpp DEPENDS GAF::hal)

gaf_add_library(components
    SOURCES components/Component_manager.cpp components/Component_registry.cpp components/Component_state.cpp
    DEPENDS GAF::configuration)

gaf_add_library(scheduler
    SOURCES scheduler/Execution_engine.cpp scheduler/Execution_plan.cpp
    DEPENDS GAF::components GAF::hal)

gaf_add_library(runtime SOURCES runtime/System.cpp runtime/System_state.cpp DEPENDS GAF::scheduler)
