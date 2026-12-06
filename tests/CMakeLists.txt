include(FetchContent)

FetchContent_Declare(
    unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.1
    GIT_SHALLOW TRUE
)

set(UNITY_EXTENSION_FIXTURE OFF CACHE BOOL "" FORCE)
set(UNITY_EXTENSION_MEMORY OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(unity)

target_compile_definitions(unity PUBLIC UNITY_INCLUDE_DOUBLE)
get_target_property(UNITY_INCLUDES unity INTERFACE_INCLUDE_DIRECTORIES)
if(UNITY_INCLUDES)
    set_target_properties(unity PROPERTIES
        INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${UNITY_INCLUDES}"
    )
endif()

function(ito_add_unit_test name source)
    set(target_name "ito_test_${name}")

    add_executable(${target_name} ${source})
    target_compile_features(${target_name} PRIVATE c_std_17)
    set_target_properties(${target_name} PROPERTIES
        C_EXTENSIONS OFF
    )

    target_link_libraries(${target_name} PRIVATE ito::ito unity)
    target_compile_definitions(${target_name} PRIVATE
        ITO_EXPECTED_VERSION="${PROJECT_VERSION}"
    )
    target_include_directories(${target_name} PRIVATE
        "${PROJECT_SOURCE_DIR}/src"
    )

    ito_apply_warnings(${target_name})
    ito_apply_clang_tidy(${target_name})

    add_test(NAME ${name} COMMAND ${target_name})
endfunction()

ito_add_unit_test(version unit/test_version.c)
ito_add_unit_test(arena unit/test_arena.c)
