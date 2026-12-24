# Each library may depend only on what is listed here. See docs/architecture.md, section 2.
# With GAF_EMBEDDED, the program supplies the functions of Assertion.h, and libraries that need an operating system or
# another library are left out.
gaf_add_library(core SOURCES core/Status.cpp core/Unit.cpp)
if(NOT GAF_EMBEDDED)
    target_sources(gaf_core PRIVATE core/Assertion.cpp)
    target_compile_definitions(gaf_core PRIVATE GAF_ASSERTIONS_ENABLED=$<BOOL:${GAF_ASSERTIONS}>)
endif()

gaf_add_library(diagnostics SOURCES diagnostics/Event.cpp diagnostics/Event_queue.cpp DEPENDS GAF::core)

gaf_add_library(properties
    SOURCES properties/Property_definition.cpp properties/Property_store.cpp
    DEPENDS GAF::diagnostics)

gaf_add_library(hal SOURCES hal/Persistent_store.cpp DEPENDS GAF::properties)

gaf_add_library(interfaces SOURCES interfaces/Component_catalog.cpp interfaces/Port_binder.cpp DEPENDS GAF::hal)

gaf_add_library(configuration
    SOURCES configuration/Configuration_report.cpp
            configuration/Configuration_snapshot.cpp
            configuration/Configuration_validator.cpp
            configuration/Execution_order.cpp
    DEPENDS GAF::interfaces)

gaf_add_library(components
    SOURCES components/Channel_ports.cpp
            components/Component_manager.cpp
            components/Component_registry.cpp
            components/Component_state.cpp
            components/Hosts.cpp
    DEPENDS GAF::configuration)

gaf_add_library(scheduler
    SOURCES scheduler/Execution_engine.cpp scheduler/Execution_plan.cpp
    DEPENDS GAF::components GAF::hal)

gaf_add_library(logging SOURCES logging/Run_log.cpp DEPENDS GAF::hal)

gaf_add_library(runtime
    SOURCES runtime/Run_summary.cpp runtime/System.cpp runtime/System_state.cpp
    DEPENDS GAF::scheduler GAF::logging)

gaf_add_library(simulation
    SOURCES simulation/Hold_controllers.cpp simulation/Mock_services.cpp simulation/Mock_vehicles.cpp
        simulation/Replay.cpp
    DEPENDS GAF::components)

if(GAF_EMBEDDED)
    return()
endif()

gaf_add_library(math SOURCES math/Geodesy.cpp DEPENDS GAF::core Eigen3::Eigen PRIVATE_DEPENDS GAF::erfa)
# Excludes Eigen's LGPL code.
target_compile_definitions(gaf_math PUBLIC EIGEN_MPL2_ONLY)

gaf_add_library(configuration_xml
    SOURCES configuration_xml/Configuration_loader.cpp configuration_xml/XML_document.cpp
    DEPENDS GAF::configuration GAF::hal
    PRIVATE_DEPENDS LibXml2::LibXml2)
target_include_directories(gaf_configuration_xml PRIVATE configuration_xml)

gaf_add_library(desktop SOURCES desktop/Desktop_file_system.cpp desktop/Desktop_services.cpp DEPENDS GAF::hal)

gaf_add_library(demo SOURCES demo/Demo_components.cpp DEPENDS GAF::components PRIVATE_DEPENDS GAF::math)

if(GAF_JSBSIM)
    gaf_add_library(jsbsim
        SOURCES jsbsim/Jsbsim_vehicle.cpp
        DEPENDS GAF::components
        PRIVATE_DEPENDS GAF::math libJSBSim)
    if(NOT MSVC)
        target_compile_options(gaf_jsbsim PRIVATE -fexceptions) # DEV-16
    endif()
endif()
