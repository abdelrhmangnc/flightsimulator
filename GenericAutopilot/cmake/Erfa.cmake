# Provides ERFA as target GAF::erfa: the installed library, or with GAF_DOWNLOAD_ERFA the same version built
# from source, for systems without a package. The archive is that of the Python package, which holds the
# complete C source. It is pinned by its checksum.
# To build without a network, set FETCHCONTENT_SOURCE_DIR_ERFA to an unpacked copy.
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW) # rebuild if the archive changes
endif()

add_library(gaf_erfa INTERFACE)
add_library(GAF::erfa ALIAS gaf_erfa)
if(GAF_DOWNLOAD_ERFA)
    # The archive has no CMakeLists.txt, so this only unpacks it.
    FetchContent_Declare(erfa
        URL https://files.pythonhosted.org/packages/71/39/63cc8291b0cf324ae710df41527faf7d331bce573899199d926b3e492260/pyerfa-2.0.1.5.tar.gz
        URL_HASH SHA256=17d6b24fe4846c65d5e7d8c362dcb08199dc63b30a236aedd73875cc83e1f6c0
        DOWNLOAD_NO_PROGRESS ON)
    FetchContent_MakeAvailable(erfa)
    set(GAF_ERFA_SOURCE_DIRECTORY ${erfa_SOURCE_DIR}/liberfa/erfa/src)
    file(GLOB GAF_ERFA_SOURCES CONFIGURE_DEPENDS ${GAF_ERFA_SOURCE_DIRECTORY}/*.c)
    # Its test program, and version functions that need its own build system.
    list(FILTER GAF_ERFA_SOURCES EXCLUDE REGEX "/(t_erfa_c|t_erfa_c_extra|erfaversion)\\.c$")
    add_library(gaf_erfa_c STATIC ${GAF_ERFA_SOURCES})
    if(NOT MSVC)
        target_compile_options(gaf_erfa_c PRIVATE -ffp-contract=off) # as in Gaf_target.cmake
    endif()
    set_target_properties(gaf_erfa_c PROPERTIES FOLDER "Third party")
    target_include_directories(gaf_erfa_c SYSTEM INTERFACE ${GAF_ERFA_SOURCE_DIRECTORY})
    target_link_libraries(gaf_erfa INTERFACE gaf_erfa_c)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(ERFA REQUIRED IMPORTED_TARGET erfa>=2.0)
    target_link_libraries(gaf_erfa INTERFACE PkgConfig::ERFA)
endif()
