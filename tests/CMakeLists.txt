include(CheckCXXCompilerFlag)
include(FetchContent)

FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.12
    GIT_SHALLOW TRUE
)

set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(doctest)

check_cxx_compiler_flag(-Wno-c2y-extensions ITO_HAS_WNO_C2Y_EXTENSIONS)

foreach(doctest_target IN ITEMS doctest doctest_with_main)
    if(TARGET ${doctest_target})
        get_target_property(DOCTEST_INCLUDES ${doctest_target} INTERFACE_INCLUDE_DIRECTORIES)
        if(DOCTEST_INCLUDES)
            set_target_properties(${doctest_target} PROPERTIES
                INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${DOCTEST_INCLUDES}"
            )
        endif()
    endif()
endforeach()

function(ito_add_unit_test name source)
    set(target_name "ito_test_${name}")

    add_executable(${target_name} ${source})
    target_compile_features(${target_name} PRIVATE cxx_std_20)
    set_target_properties(${target_name} PROPERTIES
        CXX_EXTENSIONS OFF
    )

    target_link_libraries(${target_name} PRIVATE ito::ito doctest::doctest_with_main)
    target_compile_definitions(${target_name} PRIVATE
        ITO_EXPECTED_VERSION="${PROJECT_VERSION}"
    )
    target_include_directories(${target_name} PRIVATE
        "${PROJECT_SOURCE_DIR}/src"
        "${PROJECT_SOURCE_DIR}/tests"
    )

    ito_apply_warnings(${target_name})
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        # doctest v2.4.12 includes <ciso646> under Clang, which emits a C++20 #warning on libstdc++ 15+
        target_compile_options(${target_name} PRIVATE -Wno-cpp)
    endif()
    if(ITO_HAS_WNO_C2Y_EXTENSIONS)
        target_compile_options(${target_name} PRIVATE -Wno-c2y-extensions)
    endif()
    ito_apply_clang_tidy(${target_name})

    add_test(NAME ${name} COMMAND ${target_name})
endfunction()

function(ito_add_c_api_test name source)
    set(target_name "ito_test_${name}")

    add_executable(${target_name} ${source})
    target_compile_features(${target_name} PRIVATE c_std_17)
    set_target_properties(${target_name} PROPERTIES
        C_EXTENSIONS OFF
        LINKER_LANGUAGE C
    )

    target_link_libraries(${target_name} PRIVATE ito::ito)
    target_compile_definitions(${target_name} PRIVATE
        ITO_EXPECTED_VERSION="${PROJECT_VERSION}"
    )

    ito_apply_warnings(${target_name})
    ito_apply_clang_tidy(${target_name})

    add_test(NAME ${name} COMMAND ${target_name})
endfunction()

ito_add_c_api_test(c_api unit/test_c_api.c)
ito_add_unit_test(arena unit/test_arena.cpp)
ito_add_unit_test(defer unit/test_defer.cpp)
ito_add_unit_test(dynarray unit/test_dynarray.cpp)
ito_add_unit_test(hashmap unit/test_hashmap.cpp)
ito_add_unit_test(io unit/test_io.cpp)
ito_add_unit_test(lexer unit/test_lexer.cpp)
ito_add_unit_test(render unit/test_render.cpp)
ito_add_unit_test(slice unit/test_slice.cpp)
ito_add_unit_test(source unit/test_source.cpp)
ito_add_unit_test(strview unit/test_strview.cpp)

add_executable(ito_test_integration integration/runner.cpp)
target_compile_features(ito_test_integration PRIVATE cxx_std_20)
target_include_directories(ito_test_integration PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(ito_test_integration PRIVATE ito::ito)
ito_apply_warnings(ito_test_integration)
ito_apply_clang_tidy(ito_test_integration)

file(GLOB_RECURSE programs CONFIGURE_DEPENDS
    RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/integration"
    "${CMAKE_CURRENT_SOURCE_DIR}/integration/*.ito"
)
foreach(program IN LISTS programs)
    string(REGEX REPLACE "\\.ito$" "" name "${program}")
    add_test(NAME "integration/${name}" COMMAND ito_test_integration "${program}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/integration")
    set_tests_properties("integration/${name}" PROPERTIES LABELS integration TIMEOUT 15)
endforeach()
