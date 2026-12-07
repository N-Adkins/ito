cmake_minimum_required(VERSION 3.21)

project(ito
    VERSION 0.1.0
    LANGUAGES CXX C
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(ITO_ENABLE_WARNINGS "Enable compiler warnings" ${PROJECT_IS_TOP_LEVEL})
option(ITO_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(ITO_ENABLE_SANITIZERS "Enable ASan/UBSan" OFF)
option(ITO_ENABLE_CLANG_TIDY "Enable clang-tidy during build" OFF)
option(ITO_BUILD_TESTS "Build unit tests" ${PROJECT_IS_TOP_LEVEL})
option(ITO_INSTALL "Generate install targets" ${PROJECT_IS_TOP_LEVEL})

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB_RECURSE ITO_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_library(ito ${ITO_SOURCES})
add_library(ito::ito ALIAS ito)

target_compile_features(ito PRIVATE cxx_std_20)
set_target_properties(ito PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    LINKER_LANGUAGE C
)

# no-std stuff
set(CMAKE_CXX_IMPLICIT_LINK_LIBRARIES "")
if(MSVC)
    target_compile_options(ito PRIVATE /EHs-c- /GR- /Zc:threadSafeInit-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ito PRIVATE -fno-exceptions -fno-rtti -fno-threadsafe-statics)
endif()

target_compile_definitions(ito PRIVATE
    ITO_BUILDING
    ITO_VERSION="${PROJECT_VERSION}"
)

if(BUILD_SHARED_LIBS)
    target_compile_definitions(ito PUBLIC ITO_SHARED)
    set_target_properties(ito PROPERTIES
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
endif()

target_include_directories(ito
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

function(ito_apply_warnings target)
    if(NOT ITO_ENABLE_WARNINGS)
        return()
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        if(ITO_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wconversion
            -Wdouble-promotion
            $<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes>
            $<$<COMPILE_LANGUAGE:C>:-Wmissing-prototypes>
            $<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>
            $<$<COMPILE_LANGUAGE:CXX>:-Woverloaded-virtual>
        )
        if(ITO_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

ito_apply_warnings(ito)

if(ITO_ENABLE_CLANG_TIDY)
    find_program(ITO_CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
    set(ITO_CLANG_TIDY_CMD "${ITO_CLANG_TIDY_EXE}")
    if(ITO_WARNINGS_AS_ERRORS)
        list(APPEND ITO_CLANG_TIDY_CMD "--warnings-as-errors=*")
    endif()
endif()

function(ito_apply_clang_tidy target)
    if(ITO_ENABLE_CLANG_TIDY)
        set_target_properties(${target} PROPERTIES
            C_CLANG_TIDY "${ITO_CLANG_TIDY_CMD}"
            CXX_CLANG_TIDY "${ITO_CLANG_TIDY_CMD}"
        )
    endif()
endfunction()

ito_apply_clang_tidy(ito)

if(ITO_ENABLE_SANITIZERS)
    if(MSVC)
        target_compile_options(ito PUBLIC /fsanitize=address)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(ito PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(ito PUBLIC -fsanitize=address,undefined)
    endif()
endif()

if(ITO_INSTALL)
    install(TARGETS ito
        EXPORT itoTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )

    install(DIRECTORY include/ito
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    install(EXPORT itoTargets
        FILE itoTargets.cmake
        NAMESPACE ito::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ito
    )

    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/itoConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/itoConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ito"
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/itoConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )

    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/itoConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/itoConfigVersion.cmake"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ito
    )
endif()

if(ITO_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(PROJECT_IS_TOP_LEVEL)
    find_program(ITO_CLANG_FORMAT_EXE NAMES clang-format)
    if(ITO_CLANG_FORMAT_EXE)
        file(GLOB_RECURSE ITO_FORMAT_FILES CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.hpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.c"
        )

        add_custom_target(format
            COMMAND ${ITO_CLANG_FORMAT_EXE} -i -style=file ${ITO_FORMAT_FILES}
            COMMENT "Formatting sources with clang-format"
            VERBATIM
        )

        add_custom_target(format-check
            COMMAND ${ITO_CLANG_FORMAT_EXE} --dry-run --Werror -style=file ${ITO_FORMAT_FILES}
            COMMENT "Checking formatting with clang-format"
            VERBATIM
        )
    endif()
endif()
