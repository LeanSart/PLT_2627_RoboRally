
set(lib_client_target client_static)
set(client_target client)

generate_dia_header("${PROJECT_SOURCE_DIR}/Dia/screens.dia")
generate_dia_header("${PROJECT_SOURCE_DIR}/Dia/render.dia")
generate_dia_header("${PROJECT_SOURCE_DIR}/Dia/network_client.dia" network)

file(GLOB_RECURSE client_sources CONFIGURE_DEPENDS *.cpp)
list(REMOVE_ITEM client_sources "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")

add_library(${lib_client_target} STATIC ${client_sources})
add_dependencies(${lib_client_target} generate-headers)

target_include_directories(${lib_client_target} PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${SFML_INCLUDE_DIR}
)

target_link_libraries(${lib_client_target} PUBLIC
        ${SFML_LIBRARIES}
        shared_static
        server_static   # permet au client d'heberger la partie (PC hote) ET le mode solo
)
target_link_libraries(${lib_client_target} PRIVATE
        Threads::Threads
)

add_executable(${client_target} main.cpp)
target_link_libraries(${client_target} PUBLIC ${lib_client_target})
target_link_libraries(${client_target} PRIVATE Threads::Threads)

if(BUILD_CODE_COVERAGE)
    add_dependencies(code-coverage ${client_target})
endif()

# vim: set sw=2 sts=2 et: