
set(lib_server_target server_static)
set(server_target server)

generate_dia_header("${PROJECT_SOURCE_DIR}/Dia/engines.dia")
generate_dia_header("${PROJECT_SOURCE_DIR}/Dia/network_server.dia" network)

file(GLOB_RECURSE server_sources CONFIGURE_DEPENDS *.cpp)
list(REMOVE_ITEM server_sources "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")

add_library(${lib_server_target} STATIC ${server_sources})
add_dependencies(${lib_server_target} generate-headers)

target_include_directories(${lib_server_target} PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${SFML_INCLUDE_DIR}
)

target_link_libraries(${lib_server_target} PUBLIC
        shared_static
        sfml-network
        sfml-system
        Threads::Threads
)

target_compile_options(${lib_server_target} PUBLIC
        -Wall -Wextra
        "SHELL:-include SFML/Network.hpp"
)

# Executable serveur dedie (optionnel, mais tres pratique pour tester)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")
  add_executable(${server_target} main.cpp)
  target_link_libraries(${server_target} PRIVATE ${lib_server_target})
endif()

# vim: set sw=2 sts=2 et:

