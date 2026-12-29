
set(lib_shared_target shared_static)

foreach(dia_name board players state file)
  generate_dia_header("${PROJECT_SOURCE_DIR}/Dia/${dia_name}.dia")
endforeach()

file(GLOB_RECURSE shared_sources CONFIGURE_DEPENDS *.cpp)

add_library(${lib_shared_target} STATIC ${shared_sources} ${jsoncpp_sources})
add_dependencies(${lib_shared_target} generate-headers)

target_include_directories(${lib_shared_target} PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${jsoncpp_include_dir}
)

target_compile_options(${lib_shared_target} PUBLIC
        -Wall -Wextra
        "SHELL:-include optional"
        "SHELL:-include memory"
)

# vim: set sw=2 sts=2 et:

