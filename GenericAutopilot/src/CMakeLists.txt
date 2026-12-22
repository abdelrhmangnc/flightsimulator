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
