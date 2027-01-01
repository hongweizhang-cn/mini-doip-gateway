#include "doip_tcp_server.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "doip_header.h"
#include "doip_message.h"
#include "doip_payload_type.h"
#include "doip_routing_activation_request.h"
#include "doip_routing_activation_response.h"

#define TEST_REQUEST_SIZE \
    (DOIP_GENERIC_HEADER_SIZE + DOIP_ROUTING_ACTIVATION_REQUEST_PAYLOAD_SIZE)
#define TEST_RESPONSE_SIZE \
    (DOIP_GENERIC_HEADER_SIZE + DOIP_ROUTING_ACTIVATION_RESPONSE_PAYLOAD_SIZE)

static const uint16_t configured_client_logical_addresses[] = {
    0x0E00u,
    0x0E01u
};

typedef struct {
    doip_tcp_server_t *server;
    doip_result_t result;
} server_thread_arguments_t;

static int check_result(
    const char *test_name,
    doip_result_t expected,
    doip_result_t actual)
{
    if (expected != actual) {
        printf("FAIL: %s: expected result %d, got %d\n",
            test_name, (int)expected, (int)actual);
        return 1;
    }
    return 0;
}

static int build_request_message_with_type(
    uint16_t client_address,
    uint8_t activation_type,
    uint8_t *message,
    size_t message_capacity);

static int build_request_message(
    uint16_t client_address,
    uint8_t *message,
    size_t message_capacity)
{
    return build_request_message_with_type(
        client_address,
        DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
        message,
        message_capacity);
}

static int build_request_message_with_type(
    uint16_t client_address,
    uint8_t activation_type,
    uint8_t *message,
    size_t message_capacity)
{
    doip_routing_activation_request_t request;
    doip_header_t header;
    uint8_t request_body[DOIP_ROUTING_ACTIVATION_REQUEST_PAYLOAD_SIZE];
    doip_result_t result;

    request.source_address = client_address;
    request.activation_type = activation_type;
    result = doip_routing_activation_request_encode(
        &request, request_body, sizeof(request_body));
    if (result != DOIP_RESULT_OK) {
        return 1;
    }

    header.protocol_version = DOIP_PROTOCOL_VERSION;
    header.inverse_protocol_version = DOIP_PROTOCOL_VERSION_INVERSE;
    header.payload_type = DOIP_PAYLOAD_TYPE_ROUTING_ACTIVATION_REQUEST;
    header.payload_length = (uint32_t)sizeof(request_body);
    return doip_message_encode(
        &header, request_body, sizeof(request_body),
        message, message_capacity) == DOIP_RESULT_OK ? 0 : 1;
}

static int send_all(SOCKET socket_handle, const uint8_t *bytes, size_t byte_count)
{
    size_t sent_total = 0u;

    while (sent_total < byte_count) {
        int sent_now = send(
            socket_handle,
            (const char *)bytes + sent_total,
            (int)(byte_count - sent_total),
            0);
        if (sent_now <= 0) {
            return 1;
        }
        sent_total += (size_t)sent_now;
    }
    return 0;
}

static int receive_exact(SOCKET socket_handle, uint8_t *bytes, size_t byte_count)
{
    size_t received_total = 0u;

    while (received_total < byte_count) {
        int received_now = recv(
            socket_handle,
            (char *)bytes + received_total,
            (int)(byte_count - received_total),
            0);
        if (received_now <= 0) {
            return 1;
        }
        received_total += (size_t)received_now;
    }
    return 0;
}

static SOCKET connect_to_server(uint16_t port)
{
    struct sockaddr_in server_address;
    SOCKET client_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (client_socket == INVALID_SOCKET) {
        return INVALID_SOCKET;
    }

    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(port);
    InetPtonA(AF_INET, "127.0.0.1", &server_address.sin_addr);
    if (connect(
            client_socket,
            (const struct sockaddr *)&server_address,
            (int)sizeof(server_address)) == SOCKET_ERROR) {
        if (client_socket != INVALID_SOCKET) {
            closesocket(client_socket);
        }
        return INVALID_SOCKET;
    }

    {
        DWORD timeout_ms = 2000u;
        setsockopt(
            client_socket,
            SOL_SOCKET,
            SO_RCVTIMEO,
            (const char *)&timeout_ms,
            (int)sizeof(timeout_ms));
        setsockopt(
            client_socket,
            SOL_SOCKET,
            SO_SNDTIMEO,
            (const char *)&timeout_ms,
            (int)sizeof(timeout_ms));
    }
    return client_socket;
}

static DWORD WINAPI run_server_thread(LPVOID argument)
{
    server_thread_arguments_t *thread_arguments =
        (server_thread_arguments_t *)argument;

    thread_arguments->result = doip_tcp_server_run(thread_arguments->server);
    return 0u;
}

static int wait_for_server_thread(HANDLE thread, DWORD timeout_ms)
{
    DWORD wait_result = WaitForSingleObject(thread, timeout_ms);

    if (wait_result != WAIT_OBJECT_0) {
        printf("FAIL: server thread did not stop within %lu ms\n",
            (unsigned long)timeout_ms);
        return 1;
    }
    return 0;
}

static int wait_until_server_loop_running(
    const doip_tcp_server_t *server,
    DWORD timeout_ms)
{
    DWORD started_at = GetTickCount();

    while ((DWORD)(GetTickCount() - started_at) < timeout_ms) {
        if (InterlockedCompareExchange(
                (volatile LONG *)&server->lifecycle_state, 0, 0) == 2L) {
            return 0;
        }
        Sleep(10u);
    }

    printf("FAIL: service loop did not enter running state within %lu ms\n",
        (unsigned long)timeout_ms);
    return 1;
}

static int expect_connection_closed_after_header(
    uint16_t server_port,
    const uint8_t generic_header[DOIP_GENERIC_HEADER_SIZE],
    const char *test_name)
{
    SOCKET client_socket = connect_to_server(server_port);
    uint8_t unexpected_response_byte;
    int receive_result;

    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: %s: could not connect to server\n", test_name);
        return 1;
    }
    Sleep(150u);
    if (send_all(
            client_socket, generic_header, DOIP_GENERIC_HEADER_SIZE) != 0) {
        printf("FAIL: %s: could not send Generic Header\n", test_name);
        closesocket(client_socket);
        return 1;
    }
    shutdown(client_socket, SD_SEND);

    receive_result = recv(
        client_socket, (char *)&unexpected_response_byte, 1, 0);
    {
        int receive_error = receive_result == SOCKET_ERROR
            ? WSAGetLastError()
            : 0;

        closesocket(client_socket);
        if ((receive_result == 0) ||
            ((receive_result == SOCKET_ERROR) &&
             ((receive_error == WSAECONNRESET) ||
              (receive_error == WSAECONNABORTED)))) {
            return 0;
        }
        printf("FAIL: %s: server did not close rejected connection "
            "(recv=%d, Winsock error=%d)\n",
            test_name, receive_result, receive_error);
        return 1;
    }
}

static int check_response_code(
    const uint8_t *response_message,
    size_t response_message_size,
    uint16_t expected_client_address,
    uint8_t expected_response_code)
{
    doip_message_view_t decoded_message;
    doip_routing_activation_response_t response_body;
    doip_result_t result;

    if (response_message_size != TEST_RESPONSE_SIZE) {
        printf("FAIL: response has unexpected complete-message length\n");
        return 1;
    }

    result = doip_message_decode(
        response_message, response_message_size, &decoded_message);
    if (check_result("decode_response_message", DOIP_RESULT_OK, result) != 0) {
        return 1;
    }
    if ((decoded_message.header.payload_type !=
            DOIP_PAYLOAD_TYPE_ROUTING_ACTIVATION_RESPONSE) ||
        (decoded_message.header.payload_length !=
            DOIP_ROUTING_ACTIVATION_RESPONSE_PAYLOAD_SIZE)) {
        printf("FAIL: response Generic Header fields mismatch\n");
        return 1;
    }

    result = doip_routing_activation_response_decode(
        decoded_message.payload,
        decoded_message.header.payload_length,
        &response_body);
    if (check_result("decode_response_body", DOIP_RESULT_OK, result) != 0) {
        return 1;
    }
    if ((response_body.client_logical_address != expected_client_address) ||
        (response_body.doip_entity_logical_address != 0x1000u) ||
        (response_body.response_code != expected_response_code)) {
        printf("FAIL: response Body fields mismatch\n");
        return 1;
    }
    return 0;
}

static int check_success_response(
    const uint8_t *response_message,
    size_t response_message_size,
    uint16_t expected_client_address)
{
    return check_response_code(
        response_message, response_message_size, expected_client_address, 0x10u);
}

static int send_fragmented_request(
    SOCKET client_socket,
    const uint8_t request_message[TEST_REQUEST_SIZE])
{
    if ((send_all(client_socket, request_message, 3u) != 0)) {
        return 1;
    }
    Sleep(30u);
    if (send_all(client_socket, request_message + 3u, 5u) != 0) {
        return 1;
    }
    Sleep(30u);
    if (send_all(
            client_socket,
            request_message + DOIP_GENERIC_HEADER_SIZE,
            2u) != 0) {
        return 1;
    }
    Sleep(30u);
    return send_all(
        client_socket,
        request_message + DOIP_GENERIC_HEADER_SIZE + 2u,
        DOIP_ROUTING_ACTIVATION_REQUEST_PAYLOAD_SIZE - 2u);
}

static int send_activation_and_check(
    SOCKET client_socket,
    uint16_t source_address,
    uint8_t activation_type,
    uint8_t expected_response_code,
    const char *test_name)
{
    uint8_t request_message[TEST_REQUEST_SIZE];
    uint8_t response_message[TEST_RESPONSE_SIZE];

    if (build_request_message_with_type(
            source_address,
            activation_type,
            request_message,
            sizeof(request_message)) != 0 ||
        send_all(client_socket, request_message, sizeof(request_message)) != 0 ||
        receive_exact(client_socket, response_message, sizeof(response_message)) != 0) {
        printf("FAIL: %s: Request/Response exchange failed\n", test_name);
        return 1;
    }

    return check_response_code(
        response_message,
        sizeof(response_message),
        source_address,
        expected_response_code);
}

static int expect_socket_closed(SOCKET client_socket, const char *test_name)
{
    uint8_t unexpected_byte;
    int receive_result = recv(client_socket, (char *)&unexpected_byte, 1, 0);

    if (receive_result == 0) {
        return 0;
    }
    if ((receive_result == SOCKET_ERROR) &&
        ((WSAGetLastError() == WSAECONNRESET) ||
         (WSAGetLastError() == WSAECONNABORTED))) {
        return 0;
    }

    printf("FAIL: %s: TCP_DATA socket remained open after denial\n", test_name);
    return 1;
}

static int expect_timeout_close(
    SOCKET client_socket,
    const char *test_name,
    DWORD observation_timeout_ms)
{
    DWORD receive_timeout_ms = observation_timeout_ms;
    uint8_t received_byte;
    int receive_result;
    int receive_error;

    if (setsockopt(
            client_socket,
            SOL_SOCKET,
            SO_RCVTIMEO,
            (const char *)&receive_timeout_ms,
            (int)sizeof(receive_timeout_ms)) == SOCKET_ERROR) {
        printf("FAIL: %s: could not set timeout observation window "
            "(Winsock error %d)\n",
            test_name, WSAGetLastError());
        return 1;
    }

    receive_result = recv(client_socket, (char *)&received_byte, 1, 0);
    receive_error = receive_result == SOCKET_ERROR ? WSAGetLastError() : 0;
    if ((receive_result == 0) ||
        ((receive_result == SOCKET_ERROR) &&
         ((receive_error == WSAECONNRESET) ||
          (receive_error == WSAECONNABORTED)))) {
        return 0;
    }

    printf("FAIL: %s: connection did not close before observation timeout "
        "(recv=%d, Winsock error=%d)\n",
        test_name, receive_result, receive_error);
    return 1;
}

static int test_routing_activation_socket_actions(uint16_t server_port)
{
    SOCKET client_socket;
    int failures = 0;

    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: could not connect for Activation Type policy test\n");
        return 1;
    }
    failures += send_activation_and_check(
        client_socket, 0x0E00u, DOIP_ROUTING_ACTIVATION_TYPE_DEFAULT,
        0x10u, "default_activation_type");
    failures += send_activation_and_check(
        client_socket, 0x0E00u, DOIP_ROUTING_ACTIVATION_TYPE_DEFAULT,
        0x10u, "same_type_repeat");
    failures += send_activation_and_check(
        client_socket, 0x0E00u, DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
        0x10u, "default_to_regulatory_type");
    failures += send_activation_and_check(
        client_socket, 0x0E00u, DOIP_ROUTING_ACTIVATION_TYPE_DEFAULT,
        0x10u, "regulatory_to_default_type");
    failures += send_activation_and_check(
        client_socket, 0x0E00u, 0xE0u, 0x06u,
        "unsupported_type_after_activation");
    failures += expect_socket_closed(
        client_socket, "unsupported_type_after_activation");
    closesocket(client_socket);

    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: could not reconnect after unsupported Activation Type\n");
        return failures + 1;
    }
    failures += send_activation_and_check(
        client_socket, 0x0E00u, DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
        0x10u, "reactivation_after_unsupported_type_close");
    failures += send_activation_and_check(
        client_socket, 0x0E01u, DOIP_ROUTING_ACTIVATION_TYPE_DEFAULT,
        0x02u, "different_source_address_on_same_socket");
    failures += expect_socket_closed(
        client_socket, "different_source_address_on_same_socket");
    closesocket(client_socket);

    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: could not reconnect after same-socket SA mismatch\n");
        return failures + 1;
    }
    failures += send_activation_and_check(
        client_socket, 0x1234u, DOIP_ROUTING_ACTIVATION_TYPE_DEFAULT,
        0x00u, "unknown_source_address");
    failures += expect_socket_closed(client_socket, "unknown_source_address");
    closesocket(client_socket);

    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: could not reconnect after unknown Source Address\n");
        return failures + 1;
    }
    failures += send_activation_and_check(
        client_socket, 0x0E01u, DOIP_ROUTING_ACTIVATION_TYPE_DEFAULT,
        0x10u, "activation_after_unknown_source_close");
    closesocket(client_socket);

    return failures;
}

static int check_two_responses(
    SOCKET client_socket,
    const uint16_t expected_source_addresses[2],
    const uint8_t expected_response_codes[2],
    const char *test_name)
{
    uint8_t response_message[TEST_RESPONSE_SIZE];
    size_t response_index;

    for (response_index = 0u; response_index < 2u; ++response_index) {
        if (receive_exact(
                client_socket, response_message, sizeof(response_message)) != 0) {
            printf("FAIL: %s: Response %lu was incomplete or missing\n",
                test_name, (unsigned long)(response_index + 1u));
            return 1;
        }
        if (check_response_code(
                response_message,
                sizeof(response_message),
                expected_source_addresses[response_index],
                expected_response_codes[response_index]) != 0) {
            printf("FAIL: %s: Response %lu was out of order or incorrect\n",
                test_name, (unsigned long)(response_index + 1u));
            return 1;
        }
    }

    return 0;
}

static int test_back_to_back_doip_messages(uint16_t server_port)
{
    const char *name = "back_to_back_doip_messages";
    const uint16_t expected_source_addresses[2] = {0x0E00u, 0x0E01u};
    const uint8_t expected_response_codes[2] = {0x10u, 0x02u};
    SOCKET client_socket = INVALID_SOCKET;
    uint8_t request_stream[TEST_REQUEST_SIZE * 2u];
    int failures = 0;

    if ((build_request_message_with_type(
             0x0E00u,
             DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
             request_stream,
             TEST_REQUEST_SIZE) != 0) ||
        (build_request_message_with_type(
             0x0E01u,
             DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
             request_stream + TEST_REQUEST_SIZE,
             TEST_REQUEST_SIZE) != 0)) {
        printf("FAIL: %s: Request stream construction failed\n", name);
        return 1;
    }

    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: %s: could not connect to server\n", name);
        return 1;
    }

    if (send_all(client_socket, request_stream, sizeof(request_stream)) != 0) {
        printf("FAIL: %s: could not send both complete Requests\n", name);
        failures++;
        goto cleanup;
    }

    failures += check_two_responses(
        client_socket,
        expected_source_addresses,
        expected_response_codes,
        name);
    if (failures == 0) {
        failures += expect_socket_closed(client_socket, name);
    }

cleanup:
    if (client_socket != INVALID_SOCKET) {
        closesocket(client_socket);
    }
    return failures;
}

static int test_multiple_messages_in_small_writes(uint16_t server_port)
{
    const char *name = "multiple_messages_in_small_writes";
    const size_t write_sizes[] = {1u, 4u, 7u, 2u, 3u, 6u, 7u};
    const uint16_t expected_source_addresses[2] = {0x0E01u, 0x0E00u};
    const uint8_t expected_response_codes[2] = {0x10u, 0x02u};
    SOCKET client_socket = INVALID_SOCKET;
    uint8_t request_stream[TEST_REQUEST_SIZE * 2u];
    size_t stream_offset = 0u;
    size_t write_index;
    int failures = 0;

    if ((build_request_message_with_type(
             0x0E01u,
             DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
             request_stream,
             TEST_REQUEST_SIZE) != 0) ||
        (build_request_message_with_type(
             0x0E00u,
             DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
             request_stream + TEST_REQUEST_SIZE,
             TEST_REQUEST_SIZE) != 0)) {
        printf("FAIL: %s: Request stream construction failed\n", name);
        return 1;
    }

    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: %s: could not connect to server\n", name);
        return 1;
    }

    for (write_index = 0u;
         write_index < sizeof(write_sizes) / sizeof(write_sizes[0]);
         ++write_index) {
        if (send_all(
                client_socket,
                request_stream + stream_offset,
                write_sizes[write_index]) != 0) {
            printf("FAIL: %s: write %lu failed\n",
                name, (unsigned long)(write_index + 1u));
            failures++;
            goto cleanup;
        }
        stream_offset += write_sizes[write_index];
    }

    if (stream_offset != sizeof(request_stream)) {
        printf("FAIL: %s: test write sizes did not cover the stream\n", name);
        failures++;
        goto cleanup;
    }

    failures += check_two_responses(
        client_socket,
        expected_source_addresses,
        expected_response_codes,
        name);
    if (failures == 0) {
        failures += expect_socket_closed(client_socket, name);
    }

cleanup:
    if (client_socket != INVALID_SOCKET) {
        closesocket(client_socket);
    }
    return failures;
}

static int test_abrupt_disconnect_resets_routing_activation(
    uint16_t server_port)
{
    const char *name = "abrupt_disconnect_resets_routing_activation";
    SOCKET tester_a_socket = INVALID_SOCKET;
    SOCKET tester_b_socket = INVALID_SOCKET;
    struct linger abortive_close;
    int failures = 0;

    tester_a_socket = connect_to_server(server_port);
    if (tester_a_socket == INVALID_SOCKET) {
        printf("FAIL: %s: Tester A could not connect\n", name);
        return 1;
    }
    if (send_activation_and_check(
            tester_a_socket,
            0x0E00u,
            DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
            0x10u,
            "tester_a_activated_sa_0e00") != 0) {
        failures++;
        goto cleanup;
    }

    abortive_close.l_onoff = 1u;
    abortive_close.l_linger = 0u;
    if (setsockopt(
            tester_a_socket,
            SOL_SOCKET,
            SO_LINGER,
            (const char *)&abortive_close,
            (int)sizeof(abortive_close)) == SOCKET_ERROR) {
        printf("FAIL: %s: could not enable abortive close (Winsock error %d)\n",
            name, WSAGetLastError());
        failures++;
        goto cleanup;
    }
    closesocket(tester_a_socket);
    tester_a_socket = INVALID_SOCKET;

    tester_b_socket = connect_to_server(server_port);
    if (tester_b_socket == INVALID_SOCKET) {
        printf("FAIL: %s: Tester B could not reconnect\n", name);
        failures++;
        goto cleanup;
    }
    failures += send_activation_and_check(
        tester_b_socket,
        0x0E01u,
        DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
        0x10u,
        "tester_b_activated_sa_0e01_after_tester_a_abort");

cleanup:
    if (tester_a_socket != INVALID_SOCKET) {
        closesocket(tester_a_socket);
    }
    if (tester_b_socket != INVALID_SOCKET) {
        closesocket(tester_b_socket);
    }
    return failures;
}

static int test_initial_inactivity_timeout(uint16_t server_port)
{
    const char *name = "initial_inactivity_timeout";
    SOCKET client_socket = connect_to_server(server_port);
    int failures;

    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: %s: could not connect to server\n", name);
        return 1;
    }

    failures = expect_timeout_close(client_socket, name, 5000u);
    closesocket(client_socket);
    return failures;
}

static int test_header_timeout_and_different_sa_reconnect(
    uint16_t server_port)
{
    const char *name = "header_timeout_and_different_sa_reconnect";
    SOCKET tester_a_socket = INVALID_SOCKET;
    SOCKET tester_b_socket = INVALID_SOCKET;
    uint8_t request_message[TEST_REQUEST_SIZE];
    int failures = 0;

    if (build_request_message(0x0E00u, request_message, sizeof(request_message)) != 0) {
        printf("FAIL: %s: Request construction failed\n", name);
        return 1;
    }

    tester_a_socket = connect_to_server(server_port);
    if (tester_a_socket == INVALID_SOCKET) {
        printf("FAIL: %s: Tester A could not connect\n", name);
        return 1;
    }
    if (send_activation_and_check(
            tester_a_socket,
            0x0E00u,
            DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
            0x10u,
            "header_timeout_tester_a_activation") != 0) {
        failures++;
        goto cleanup;
    }
    if (send_all(tester_a_socket, request_message, 3u) != 0) {
        printf("FAIL: %s: could not send partial Header\n", name);
        failures++;
        goto cleanup;
    }
    failures += expect_timeout_close(tester_a_socket, name, 5000u);
    closesocket(tester_a_socket);
    tester_a_socket = INVALID_SOCKET;
    if (failures != 0) {
        goto cleanup;
    }

    tester_b_socket = connect_to_server(server_port);
    if (tester_b_socket == INVALID_SOCKET) {
        printf("FAIL: %s: Tester B could not connect after timeout\n", name);
        failures++;
        goto cleanup;
    }
    failures += send_activation_and_check(
        tester_b_socket,
        0x0E01u,
        DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
        0x10u,
        "different_sa_activation_after_header_timeout");

cleanup:
    if (tester_a_socket != INVALID_SOCKET) {
        closesocket(tester_a_socket);
    }
    if (tester_b_socket != INVALID_SOCKET) {
        closesocket(tester_b_socket);
    }
    return failures;
}

static int test_slow_partial_header_timeout(uint16_t server_port)
{
    const char *name = "slow_partial_header_timeout";
    SOCKET client_socket = INVALID_SOCKET;
    uint8_t request_message[TEST_REQUEST_SIZE];
    size_t byte_index;
    int failures = 0;

    if (build_request_message(0x0E00u, request_message, sizeof(request_message)) != 0) {
        printf("FAIL: %s: Request construction failed\n", name);
        return 1;
    }
    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: %s: could not connect to server\n", name);
        return 1;
    }
    if (send_activation_and_check(
            client_socket,
            0x0E00u,
            DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
            0x10u,
            "slow_header_activation") != 0) {
        failures++;
        goto cleanup;
    }

    for (byte_index = 0u; byte_index < 3u; ++byte_index) {
        if (send_all(
                client_socket, request_message + byte_index, 1u) != 0) {
            printf("FAIL: %s: partial Header write failed\n", name);
            failures++;
            goto cleanup;
        }
        if (byte_index < 2u) {
            Sleep(700u);
        }
    }
    failures += expect_timeout_close(client_socket, name, 1500u);

cleanup:
    if (client_socket != INVALID_SOCKET) {
        closesocket(client_socket);
    }
    return failures;
}

static int test_partial_payload_timeout(uint16_t server_port)
{
    const char *name = "partial_payload_timeout";
    SOCKET client_socket = INVALID_SOCKET;
    uint8_t request_message[TEST_REQUEST_SIZE];
    int failures = 0;

    if (build_request_message(0x0E00u, request_message, sizeof(request_message)) != 0) {
        printf("FAIL: %s: Request construction failed\n", name);
        return 1;
    }
    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: %s: could not connect to server\n", name);
        return 1;
    }
    if (send_activation_and_check(
            client_socket,
            0x0E00u,
            DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
            0x10u,
            "partial_payload_activation") != 0) {
        failures++;
        goto cleanup;
    }
    if (send_all(
            client_socket,
            request_message,
            DOIP_GENERIC_HEADER_SIZE + 2u) != 0) {
        printf("FAIL: %s: could not send Header and partial Payload\n", name);
        failures++;
        goto cleanup;
    }
    failures += expect_timeout_close(client_socket, name, 5000u);

cleanup:
    if (client_socket != INVALID_SOCKET) {
        closesocket(client_socket);
    }
    return failures;
}

static int test_slow_partial_payload_timeout(uint16_t server_port)
{
    const char *name = "slow_partial_payload_timeout";
    SOCKET client_socket = INVALID_SOCKET;
    uint8_t request_message[TEST_REQUEST_SIZE];
    size_t payload_byte_index;
    int failures = 0;

    if (build_request_message(0x0E00u, request_message, sizeof(request_message)) != 0) {
        printf("FAIL: %s: Request construction failed\n", name);
        return 1;
    }
    client_socket = connect_to_server(server_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: %s: could not connect to server\n", name);
        return 1;
    }
    if (send_activation_and_check(
            client_socket,
            0x0E00u,
            DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY,
            0x10u,
            "slow_payload_activation") != 0) {
        failures++;
        goto cleanup;
    }
    if (send_all(
            client_socket,
            request_message,
            DOIP_GENERIC_HEADER_SIZE + 1u) != 0) {
        printf("FAIL: %s: could not send Header and first Payload byte\n", name);
        failures++;
        goto cleanup;
    }

    for (payload_byte_index = 1u; payload_byte_index < 4u;
         ++payload_byte_index) {
        Sleep(700u);
        if (send_all(
                client_socket,
                request_message + DOIP_GENERIC_HEADER_SIZE + payload_byte_index,
                1u) != 0) {
            printf("FAIL: %s: slow Payload write failed\n", name);
            failures++;
            goto cleanup;
        }
    }
    failures += expect_timeout_close(client_socket, name, 1500u);

cleanup:
    if (client_socket != INVALID_SOCKET) {
        closesocket(client_socket);
    }
    return failures;
}

static int test_server_lifecycle_and_stream_handling(void)
{
    const char *name = "server_lifecycle_and_stream_handling";
    doip_tcp_server_t server;
    server_thread_arguments_t thread_arguments;
    HANDLE server_thread;
    SOCKET client_socket = INVALID_SOCKET;
    uint8_t request_message[TEST_REQUEST_SIZE];
    uint8_t response_message[TEST_RESPONSE_SIZE];
    uint8_t partial_header[3] = {0x03u, 0xFCu, 0x00u};
    uint8_t invalid_version_header[DOIP_GENERIC_HEADER_SIZE];
    uint8_t invalid_inverse_header[DOIP_GENERIC_HEADER_SIZE];
    uint8_t oversized_header[DOIP_GENERIC_HEADER_SIZE];
    doip_header_t header;
    doip_result_t result;
    int failures = 0;

    if (doip_tcp_server_init(
            NULL,
            "127.0.0.1",
            0u,
            0x1000u,
            configured_client_logical_addresses,
            sizeof(configured_client_logical_addresses) /
                sizeof(configured_client_logical_addresses[0])) !=
        DOIP_RESULT_INVALID_ARGUMENT) {
        printf("FAIL: null_server initialization was not rejected\n");
        return 1;
    }
    if (doip_tcp_server_init(
            &server,
            "not-an-ip",
            0u,
            0x1000u,
            configured_client_logical_addresses,
            sizeof(configured_client_logical_addresses) /
                sizeof(configured_client_logical_addresses[0])) != DOIP_RESULT_OK) {
        printf("FAIL: server config initialization failed\n");
        return 1;
    }

    result = doip_tcp_server_start(&server);
    if (check_result("invalid_bind_address", DOIP_RESULT_INVALID_ARGUMENT, result) != 0) {
        return 1;
    }
    result = doip_tcp_server_stop(&server);
    if (check_result("stop_after_start_failure", DOIP_RESULT_OK, result) != 0) {
        return 1;
    }
    if (doip_tcp_server_init(
            &server,
            "127.0.0.1",
            0u,
            0x1000u,
            configured_client_logical_addresses,
            sizeof(configured_client_logical_addresses) /
                sizeof(configured_client_logical_addresses[0])) != DOIP_RESULT_OK) {
        printf("FAIL: valid server config initialization failed\n");
        return 1;
    }

    result = doip_tcp_server_stop(&server);
    if (check_result("stop_after_init", DOIP_RESULT_OK, result) != 0) {
        return 1;
    }

    result = doip_tcp_server_start(&server);
    if (check_result(name, DOIP_RESULT_OK, result) != 0) {
        printf("  startup socket error: %d\n", server.last_socket_error);
        return 1;
    }

    result = doip_tcp_server_stop(&server);
    if (check_result("stop_before_run", DOIP_RESULT_OK, result) != 0) {
        return 1;
    }
    result = doip_tcp_server_start(&server);
    if (check_result("restart_after_stop_before_run", DOIP_RESULT_OK, result) != 0) {
        printf("  startup socket error: %d\n", server.last_socket_error);
        return 1;
    }
    if (server.bound_port == 0u) {
        printf("FAIL: dynamic port was not assigned\n");
        doip_tcp_server_stop(&server);
        return 1;
    }

    thread_arguments.server = &server;
    thread_arguments.result = DOIP_RESULT_UNSUPPORTED;
    server_thread = CreateThread(
        NULL, 0u, run_server_thread, &thread_arguments, 0u, NULL);
    if (server_thread == NULL) {
        printf("FAIL: could not create service-loop test thread\n");
        doip_tcp_server_stop(&server);
        return 1;
    }

    if (build_request_message(
            0x0E00u, request_message, sizeof(request_message)) != 0) {
        printf("FAIL: request message preparation failed\n");
        failures++;
        goto stop_server;
    }

    client_socket = connect_to_server(server.bound_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: client could not connect to listening server\n");
        failures++;
        goto stop_server;
    }
    if (send_fragmented_request(client_socket, request_message) != 0 ||
        receive_exact(client_socket, response_message, sizeof(response_message)) != 0) {
        printf("FAIL: fragmented Request did not produce a complete Response\n");
        failures++;
        if (client_socket != INVALID_SOCKET) {
            closesocket(client_socket);
        }
        goto stop_server;
    }
    failures += check_success_response(
        response_message, sizeof(response_message), 0x0E00u);
    closesocket(client_socket);
    client_socket = INVALID_SOCKET;
    failures += test_routing_activation_socket_actions(server.bound_port);
    failures += test_back_to_back_doip_messages(server.bound_port);
    failures += test_multiple_messages_in_small_writes(server.bound_port);
    failures += test_abrupt_disconnect_resets_routing_activation(
        server.bound_port);
    failures += test_initial_inactivity_timeout(server.bound_port);
    failures += test_header_timeout_and_different_sa_reconnect(
        server.bound_port);
    failures += test_slow_partial_header_timeout(server.bound_port);
    failures += test_partial_payload_timeout(server.bound_port);
    failures += test_slow_partial_payload_timeout(server.bound_port);

    client_socket = connect_to_server(server.bound_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: client could not connect for incomplete-header case\n");
        failures++;
        goto stop_server;
    }
    send_all(client_socket, partial_header, sizeof(partial_header));
    closesocket(client_socket);
    client_socket = INVALID_SOCKET;

    client_socket = connect_to_server(server.bound_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: client could not connect for incomplete-Payload case\n");
        failures++;
        goto stop_server;
    }
    send_all(
        client_socket,
        request_message,
        DOIP_GENERIC_HEADER_SIZE + 2u);
    shutdown(client_socket, SD_SEND);
    closesocket(client_socket);
    Sleep(150u);

    client_socket = connect_to_server(server.bound_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: client could not reconnect after incomplete Payload\n");
        failures++;
        goto stop_server;
    }
    send_all(
        client_socket,
        request_message,
        DOIP_GENERIC_HEADER_SIZE + 2u);
    shutdown(client_socket, SD_SEND);
    closesocket(client_socket);
    client_socket = INVALID_SOCKET;
    Sleep(50u);

    header.protocol_version = DOIP_PROTOCOL_VERSION;
    header.inverse_protocol_version = DOIP_PROTOCOL_VERSION_INVERSE;
    header.payload_type = DOIP_PAYLOAD_TYPE_ROUTING_ACTIVATION_REQUEST;
    header.payload_length = 0u;
    if (doip_header_encode(
            &header, invalid_version_header, sizeof(invalid_version_header)) !=
        DOIP_RESULT_OK) {
        printf("FAIL: invalid-version Header preparation failed\n");
        failures++;
        goto stop_server;
    }
    invalid_version_header[0] = 0x03u;
    invalid_version_header[1] = 0xFCu;
    failures += expect_connection_closed_after_header(
        server.bound_port, invalid_version_header, "unsupported_protocol_version");

    if (doip_header_encode(
            &header, invalid_inverse_header, sizeof(invalid_inverse_header)) !=
        DOIP_RESULT_OK) {
        printf("FAIL: invalid-inverse Header preparation failed\n");
        failures++;
        goto stop_server;
    }
    invalid_inverse_header[1] = 0xFCu;
    failures += expect_connection_closed_after_header(
        server.bound_port, invalid_inverse_header, "mismatched_version_inverse");

    header.payload_length =
        (uint32_t)(DOIP_TCP_SERVER_MAX_PAYLOAD_SIZE + 1u);
    if (doip_header_encode(
            &header, oversized_header, sizeof(oversized_header)) !=
        DOIP_RESULT_OK) {
        printf("FAIL: oversized Header preparation failed\n");
        failures++;
        goto stop_server;
    }
    failures += expect_connection_closed_after_header(
        server.bound_port, oversized_header, "oversized_payload_length");

    client_socket = connect_to_server(server.bound_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: server did not accept a new client after invalid frames\n");
        failures++;
        goto stop_server;
    }
    if (send_all(client_socket, request_message, sizeof(request_message)) != 0 ||
        receive_exact(client_socket, response_message, sizeof(response_message)) != 0) {
        printf("FAIL: reconnected client did not receive a complete Response\n");
        failures++;
        closesocket(client_socket);
        goto stop_server;
    }
    failures += check_success_response(
        response_message, sizeof(response_message), 0x0E00u);
    closesocket(client_socket);
    client_socket = INVALID_SOCKET;

    client_socket = connect_to_server(server.bound_port);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: client could not connect for stop-during-read case\n");
        failures++;
        goto stop_server;
    }
    send_all(
        client_socket,
        request_message,
        DOIP_GENERIC_HEADER_SIZE + 2u);
    Sleep(50u);

stop_server:
    result = doip_tcp_server_request_stop(&server);
    if (check_result("request_stop", DOIP_RESULT_OK, result) != 0) {
        failures++;
    }
    failures += wait_for_server_thread(server_thread, 3000u);
    if (thread_arguments.result != DOIP_RESULT_OK) {
        printf("FAIL: service loop returned %d\n", (int)thread_arguments.result);
        failures++;
    }
    if (client_socket != INVALID_SOCKET) {
        closesocket(client_socket);
    }
    CloseHandle(server_thread);
    return failures;
}

static int test_stop_while_waiting_for_connection(void)
{
    const char *name = "stop_while_waiting_for_connection";
    doip_tcp_server_t server;
    server_thread_arguments_t thread_arguments;
    HANDLE server_thread;
    doip_result_t result;
    int failures = 0;

    result = doip_tcp_server_init(
        &server,
        "127.0.0.1",
        0u,
        0x1000u,
        configured_client_logical_addresses,
        sizeof(configured_client_logical_addresses) /
            sizeof(configured_client_logical_addresses[0]));
    if (check_result(name, DOIP_RESULT_OK, result) != 0) {
        return 1;
    }
    result = doip_tcp_server_start(&server);
    if (check_result(name, DOIP_RESULT_OK, result) != 0) {
        return 1;
    }

    thread_arguments.server = &server;
    thread_arguments.result = DOIP_RESULT_UNSUPPORTED;
    server_thread = CreateThread(
        NULL, 0u, run_server_thread, &thread_arguments, 0u, NULL);
    if (server_thread == NULL) {
        printf("FAIL: %s: could not start service-loop thread\n", name);
        doip_tcp_server_stop(&server);
        return 1;
    }
    if (wait_until_server_loop_running(&server, 2000u) != 0) {
        failures++;
    }

    result = doip_tcp_server_request_stop(&server);
    if (check_result(name, DOIP_RESULT_OK, result) != 0) {
        failures++;
    }
    failures += wait_for_server_thread(server_thread, 3000u);
    if (thread_arguments.result != DOIP_RESULT_OK) {
        printf("FAIL: %s: service loop returned %d\n",
            name, (int)thread_arguments.result);
        failures++;
    }
    CloseHandle(server_thread);
    return failures;
}

int main(void)
{
    WSADATA winsock_data;
    int failures;
    int startup_result = WSAStartup(MAKEWORD(2, 2), &winsock_data);

    if (startup_result != 0) {
        printf("FAIL: test WSAStartup returned %d\n", startup_result);
        return 1;
    }

    failures = test_stop_while_waiting_for_connection();
    failures += test_server_lifecycle_and_stream_handling();
    WSACleanup();
    if (failures != 0) {
        printf("%d TCP Server test(s) failed.\n", failures);
        return 1;
    }

    printf("All test_doip_tcp_server tests passed.\n");
    return 0;
}
