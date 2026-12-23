# Common settings for every target in the project.
add_library(gaf_options INTERFACE)
target_compile_features(gaf_options INTERFACE cxx_std_17)
target_compile_options(gaf_options INTERFACE
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast
    -Wdouble-promotion -Wfloat-equal -Wnull-dereference -Wnon-virtual-dtor -Woverloaded-virtual
    $<$<BOOL:${GAF_WARNINGS_AS_ERRORS}>:-Werror>)
# Contracting a*b+c into one rounding step would make results depend on the target CPU.
target_compile_options(gaf_options INTERFACE -ffp-contract=off)
if(GAF_SANITIZERS)
    target_compile_options(gaf_options INTERFACE
        -fsanitize=${GAF_SANITIZERS} -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(gaf_options INTERFACE -fsanitize=${GAF_SANITIZERS})
endif()

if(GAF_COVERAGE)
    target_compile_options(gaf_options INTERFACE -fprofile-instr-generate -fcoverage-mapping)
    target_link_options(gaf_options INTERFACE -fprofile-instr-generate)
endif()

# gaf_add_library(<name> SOURCES ... DEPENDS ... PRIVATE_DEPENDS ...)
# Creates gaf_<name> with alias GAF::<name>. Framework code is built without exceptions.
function(gaf_add_library name)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDS;PRIVATE_DEPENDS" ${ARGN})
    add_library(gaf_${name} STATIC ${ARG_SOURCES})
    add_library(GAF::${name} ALIAS gaf_${name})
    set_target_properties(gaf_${name} PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
    target_include_directories(gaf_${name} PUBLIC ${PROJECT_SOURCE_DIR}/include)
    target_compile_features(gaf_${name} PUBLIC cxx_std_17)
    target_compile_options(gaf_${name} PRIVATE -fno-exceptions)
    target_link_libraries(gaf_${name}
        PUBLIC ${ARG_DEPENDS}
        PRIVATE ${ARG_PRIVATE_DEPENDS} $<BUILD_INTERFACE:gaf_options>)
endfunction()
