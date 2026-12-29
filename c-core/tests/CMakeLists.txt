add_executable(test_doip_header
    test_doip_header.c
)

target_link_libraries(test_doip_header PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_header PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_header COMMAND test_doip_header)

add_executable(test_doip_gateway
    test_doip_gateway.c
)

target_link_libraries(test_doip_gateway PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_gateway PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_gateway COMMAND test_doip_gateway)

add_executable(test_doip_message
    test_doip_message.c
)

target_link_libraries(test_doip_message PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_message PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_message COMMAND test_doip_message)

add_executable(test_doip_payload
    test_doip_payload.c
)

target_link_libraries(test_doip_payload PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_payload PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_payload COMMAND test_doip_payload)

add_executable(test_doip_routing_activation_request
    test_doip_routing_activation_request.c
)

target_link_libraries(test_doip_routing_activation_request PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_routing_activation_request PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_routing_activation_request COMMAND test_doip_routing_activation_request)

add_executable(test_doip_routing_activation_response
    test_doip_routing_activation_response.c
)

target_link_libraries(test_doip_routing_activation_response PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_routing_activation_response PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_routing_activation_response COMMAND test_doip_routing_activation_response)

add_executable(test_doip_routing_activation
    test_doip_routing_activation.c
)

target_link_libraries(test_doip_routing_activation PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_routing_activation PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_routing_activation COMMAND test_doip_routing_activation)

add_executable(test_doip_routing_activation_state
    test_doip_routing_activation_state.c
)

target_link_libraries(test_doip_routing_activation_state PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_routing_activation_state PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_routing_activation_state COMMAND test_doip_routing_activation_state)

add_executable(test_doip_vehicle_identity
    test_doip_vehicle_identity.c
)

target_link_libraries(test_doip_vehicle_identity PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_vehicle_identity PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_vehicle_identity COMMAND test_doip_vehicle_identity)

add_executable(test_doip_vehicle_identification
    test_doip_vehicle_identification.c
)

target_link_libraries(test_doip_vehicle_identification PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_vehicle_identification PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_vehicle_identification COMMAND test_doip_vehicle_identification)

add_executable(test_doip_tcp_deadline
    test_doip_tcp_deadline.c
)

target_include_directories(test_doip_tcp_deadline PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(test_doip_tcp_deadline PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_tcp_deadline PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_tcp_deadline COMMAND test_doip_tcp_deadline)

add_executable(test_doip_udp_schedule
    test_doip_udp_schedule.c
)

target_include_directories(test_doip_udp_schedule PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(test_doip_udp_schedule PRIVATE doip_core)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_doip_udp_schedule PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_test(NAME test_doip_udp_schedule COMMAND test_doip_udp_schedule)

if(WIN32)
    add_executable(test_doip_tcp_server
        test_doip_tcp_server.c
    )

    target_link_libraries(test_doip_tcp_server PRIVATE doip_core ws2_32)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_doip_tcp_server PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

    add_test(NAME test_doip_tcp_server COMMAND test_doip_tcp_server)
    set_tests_properties(test_doip_tcp_server PROPERTIES TIMEOUT 45)

    add_executable(test_doip_udp_server
        test_doip_udp_server.c
    )

    target_link_libraries(test_doip_udp_server PRIVATE doip_core ws2_32)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_doip_udp_server PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

    add_test(NAME test_doip_udp_server COMMAND test_doip_udp_server)
    set_tests_properties(test_doip_udp_server PROPERTIES TIMEOUT 45)

    add_executable(test_doip_tester
        test_doip_tester.c
    )

    target_link_libraries(test_doip_tester PRIVATE doip_core ws2_32)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_doip_tester PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

    add_test(NAME test_doip_tester COMMAND test_doip_tester)
    set_tests_properties(test_doip_tester PROPERTIES TIMEOUT 20)

    add_executable(test_doip_tester_discovery
        test_doip_tester_discovery.c
    )

    target_link_libraries(test_doip_tester_discovery PRIVATE doip_core ws2_32)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_doip_tester_discovery PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

    add_test(NAME test_doip_tester_discovery COMMAND test_doip_tester_discovery)
    set_tests_properties(test_doip_tester_discovery PROPERTIES TIMEOUT 30)
endif()
