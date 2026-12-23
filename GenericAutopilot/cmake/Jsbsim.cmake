# Downloads and builds JSBSim (LGPL-2.1) as target libJSBSim. The archive is pinned by its checksum.
# To build without a network, set FETCHCONTENT_SOURCE_DIR_JSBSIM to an unpacked copy.
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW) # rebuild if the archive changes
endif()
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD) # EXCLUDE_FROM_ALL would otherwise need CMake 3.28
endif()

function(gaf_add_jsbsim)
    # JSBSim's archive lacks files that some of its options need. SKBUILD turns those off, and is the way
    # its own Python package is built.
    set(SKBUILD ON)
    set(PkgConfig_FOUND OFF)
    set(BUILD_SHARED_LIBS OFF)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW) # lets the settings here take effect as options
    set(BUILD_DOCS OFF)
    set(BUILD_PYTHON_MODULE OFF)
    FetchContent_Declare(jsbsim
        URL https://files.pythonhosted.org/packages/source/j/jsbsim/jsbsim-1.3.3.tar.gz
        URL_HASH SHA256=7b2b1f5dc3728f9c5fd98dc95da23c0b12fc31306142373f6d612ebf1a49f899
        DOWNLOAD_NO_PROGRESS ON)
    FetchContent_GetProperties(jsbsim)
    if(NOT jsbsim_POPULATED)
        FetchContent_Populate(jsbsim)
        # Builds only what is linked, not JSBSim's own programs.
        add_subdirectory(${jsbsim_SOURCE_DIR} ${jsbsim_BINARY_DIR} EXCLUDE_FROM_ALL)
    endif()
    # Warnings in its headers are not ours to fix.
    get_target_property(directories libJSBSim INTERFACE_INCLUDE_DIRECTORIES)
    set_target_properties(libJSBSim PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${directories}")
    set(GAF_JSBSIM_DATA_DIRECTORY ${jsbsim_SOURCE_DIR} PARENT_SCOPE)
endfunction()
