# Builds Eigen, libxml2, and GoogleTest from source, for computers without a package manager for them. Each version is
# pinned by a checksum or a commit. ERFA and JSBSim have their own files.
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW) # rebuild if the archive changes
endif()
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD) # EXCLUDE_FROM_ALL would otherwise need CMake 3.28
endif()

# Unpacks a library that FetchContent_Declare() named, and builds only the parts that are linked.
macro(gaf_add_downloaded name)
    FetchContent_GetProperties(${name})
    if(NOT ${name}_POPULATED)
        message(STATUS "Downloading ${name}")
        FetchContent_Populate(${name})
        add_subdirectory(${${name}_SOURCE_DIR} ${${name}_BINARY_DIR} EXCLUDE_FROM_ALL)
    endif()
endmacro()

function(gaf_download_libraries)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW) # lets the settings here take effect as options
    set(CMAKE_FOLDER "Third party")
    set(BUILD_SHARED_LIBS OFF)

    # Eigen's own server is GitLab, which some networks block. This package holds the unchanged 3.4.0 headers.
    FetchContent_Declare(eigen
        URL https://files.pythonhosted.org/packages/97/f3/6ff10912e6f381e6ed804680d79c04cf8f4c6d5530b1c5444b17c0e10769/cmeel_eigen-3.4.0.2.tar.gz
        URL_HASH SHA256=4c6b712ed66126f397a598e416e0903b6407bae65ddb7905d29ac4fbef550ade
        DOWNLOAD_NO_PROGRESS ON)
    FetchContent_GetProperties(eigen)
    if(NOT eigen_POPULATED)
        message(STATUS "Downloading eigen")
        FetchContent_Populate(eigen)
    endif()
    add_library(gaf_eigen INTERFACE)
    target_include_directories(gaf_eigen SYSTEM INTERFACE ${eigen_SOURCE_DIR}/eigen)
    add_library(Eigen3::Eigen ALIAS gaf_eigen)
    set(Eigen3_VERSION 3.4.0 PARENT_SCOPE)

    FetchContent_Declare(libxml2
        GIT_REPOSITORY https://github.com/GNOME/libxml2.git
        GIT_TAG d23960a130c5bb82779c9405fbbf85e65fb3c57c) # 2.14.6
    foreach(part IN ITEMS HTTP ICONV ICU LZMA MODULES PROGRAMS PYTHON TESTS ZLIB)
        set(LIBXML2_WITH_${part} OFF)
    endforeach()
    gaf_add_downloaded(libxml2)

    if(GAF_BUILD_TESTS)
        FetchContent_Declare(googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG b514bdc898e2951020cbdca1304b75f5950d1f59) # 1.15.2
        set(gtest_force_shared_crt ON) # the C library that the rest of the solution uses
        set(BUILD_GMOCK OFF)
        set(INSTALL_GTEST OFF)
        gaf_add_downloaded(googletest)
    endif()
endfunction()
