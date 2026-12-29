#include "doip_udp_server.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "doip_gateway.h"
#include "doip_message.h"
#include "doip_payload_type.h"
#include "doip_vehicle_identification.h"

#define TEST_EID_SIZE DOIP_VEHICLE_IDENTITY_EID_SIZE
#define TEST_VIN_SIZE DOIP_VEHICLE_IDENTITY_VIN_SIZE
#define TEST_GID_SIZE DOIP_VEHICLE_IDENTITY_GID_SIZE
#define TEST_MAX_MESSAGE_SIZE (DOIP_GENERIC_HEADER_SIZE + TEST_VIN_SIZE)

static const uint8_t test_eid[TEST_EID_SIZE] = {
    0x02u, 0x10u, 0x20u, 0x30u, 0x40u, 0x50u
};
static const uint8_t test_gid[TEST_GID_SIZE] = {
    0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u
};
static const uint8_t test_vin[TEST_VIN_SIZE] = {
    'W', 'B', 'A', '1', '2', '3', '4', '5', '6',
    '7', '8', '9', 'A', 'B', 'C', 'D', 'E'
};

typedef struct {
    doip_udp_server_t *server;
    doip_result_t result;
} udp_thread_arguments_t;

static int failures;

static void check(int condition, const char *description)
{
    if (!condition) {
        printf("FAIL: %s\n", description);
        ++failures;
    }
}

static DWORD WINAPI run_udp_server_thread(LPVOID argument)
{
    udp_thread_arguments_t *thread_arguments =
        (udp_thread_arguments_t *)argument;

    thread_arguments->result =
        doip_udp_server_run(thread_arguments->server);
    return 0u;
}

static size_t build_request(
    uint8_t protocol_version,
    uint8_t inverse_protocol_version,
    uint16_t payload_type,
    const uint8_t *payload,
    size_t payload_size,
    uint32_t declared_payload_length,
    uint8_t *message,
    size_t message_capacity)
{
    if ((message == NULL) ||
        (message_capacity < DOIP_GENERIC_HEADER_SIZE + payload_size) ||
        ((payload_size != 0u) && (payload == NULL))) {
        return 0u;
    }

    message[0] = protocol_version;
    message[1] = inverse_protocol_version;
    message[2] = (uint8_t)(payload_type >> 8);
    message[3] = (uint8_t)payload_type;
    message[4] = (uint8_t)(declared_payload_length >> 24);
    message[5] = (uint8_t)(declared_payload_length >> 16);
    message[6] = (uint8_t)(declared_payload_length >> 8);
    message[7] = (uint8_t)declared_payload_length;
    if (payload_size != 0u) {
        memcpy(&message[DOIP_GENERIC_HEADER_SIZE], payload, payload_size);
    }
    return DOIP_GENERIC_HEADER_SIZE + payload_size;
}

static int send_request(
    SOCKET client_socket,
    const struct sockaddr_in *server_address,
    uint8_t protocol_version,
    uint8_t inverse_protocol_version,
    uint16_t payload_type,
    const uint8_t *payload,
    size_t payload_size,
    uint32_t declared_payload_length)
{
    uint8_t message[TEST_MAX_MESSAGE_SIZE + 1u];
    size_t message_size = build_request(
        protocol_version,
        inverse_protocol_version,
        payload_type,
        payload,
        payload_size,
        declared_payload_length,
        message,
        sizeof(message));
    int sent_size;

    if (message_size == 0u) {
        return 1;
    }
    sent_size = sendto(
        client_socket,
        (const char *)message,
        (int)message_size,
        0,
        (const struct sockaddr *)server_address,
        (int)sizeof(*server_address));
    return sent_size == (int)message_size ? 0 : 1;
}

static int send_short_datagram(
    SOCKET client_socket,
    const struct sockaddr_in *server_address)
{
    const uint8_t short_header[] = {0x02u, 0xFDu, 0x00u};
    int sent_size = sendto(
        client_socket,
        (const char *)short_header,
        (int)sizeof(short_header),
        0,
        (const struct sockaddr *)server_address,
        (int)sizeof(*server_address));

    return sent_size == (int)sizeof(short_header) ? 0 : 1;
}

static int receive_datagram(
    SOCKET client_socket,
    uint8_t *message,
    size_t message_capacity,
    struct sockaddr_in *source,
    uint32_t timeout_ms)
{
    fd_set read_set;
    struct timeval timeout;
    int select_result;
    int source_length = (int)sizeof(*source);
    int received_size;

    FD_ZERO(&read_set);
    FD_SET(client_socket, &read_set);
    timeout.tv_sec = (long)(timeout_ms / 1000u);
    timeout.tv_usec = (long)((timeout_ms % 1000u) * 1000u);
    select_result = select(0, &read_set, NULL, NULL, &timeout);
    if (select_result == 0) {
        return 0;
    }
    if (select_result == SOCKET_ERROR) {
        return -1;
    }

    received_size = recvfrom(
        client_socket,
        (char *)message,
        (int)message_capacity,
        0,
        (struct sockaddr *)source,
        &source_length);
    return received_size == SOCKET_ERROR ? -1 : received_size;
}

static int verify_response(
    SOCKET client_socket,
    uint16_t expected_server_port,
    const doip_vehicle_identity_t *identity,
    uint32_t timeout_ms)
{
    uint8_t message[DOIP_GENERIC_HEADER_SIZE +
        DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
    struct sockaddr_in source;
    doip_message_view_t decoded;
    int received_size = receive_datagram(
        client_socket, message, sizeof(message), &source, timeout_ms);

    if (received_size <= 0) {
        return 1;
    }
    if ((ntohs(source.sin_port) != expected_server_port) ||
        (ntohl(source.sin_addr.s_addr) != 0x7F000001u)) {
        printf("FAIL: response source endpoint did not match UDP server\n");
        return 1;
    }
    if (doip_message_decode(
            message, (size_t)received_size, &decoded) != DOIP_RESULT_OK ||
        decoded.header.protocol_version != DOIP_PROTOCOL_VERSION ||
        decoded.header.inverse_protocol_version !=
            DOIP_PROTOCOL_VERSION_INVERSE ||
        decoded.header.payload_type !=
            DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT ||
        decoded.header.payload_length !=
            DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE) {
        printf("FAIL: incorrect Vehicle Identification Response Header\n");
        return 1;
    }
    if ((memcmp(decoded.payload, identity->vin, TEST_VIN_SIZE) != 0) ||
        (decoded.payload[17] != 0x12u) ||
        (decoded.payload[18] != 0x34u) ||
        (memcmp(&decoded.payload[19], identity->eid, TEST_EID_SIZE) != 0) ||
        (memcmp(&decoded.payload[25], identity->gid, TEST_GID_SIZE) != 0) ||
        (decoded.payload[31] != identity->further_action_required) ||
        (decoded.payload[32] != identity->vin_gid_sync_status)) {
        printf("FAIL: incorrect Vehicle Identification Response payload\n");
        return 1;
    }
    return 0;
}

static int verify_nack(
    SOCKET client_socket,
    uint16_t expected_server_port,
    uint8_t expected_code)
{
    uint8_t message[DOIP_GENERIC_HEADER_SIZE + 1u];
    struct sockaddr_in source;
    doip_message_view_t decoded;
    int received_size = receive_datagram(
        client_socket, message, sizeof(message), &source, 1000u);

    if (received_size <= 0) {
        printf("FAIL: expected Generic Header NACK was not received\n");
        return 1;
    }
    if ((ntohs(source.sin_port) != expected_server_port) ||
        (doip_message_decode(
            message, (size_t)received_size, &decoded) != DOIP_RESULT_OK) ||
        (decoded.header.payload_type !=
            DOIP_PAYLOAD_TYPE_GENERIC_HEADER_NACK) ||
        (decoded.header.payload_length != 1u) ||
        (decoded.payload[0] != expected_code)) {
        printf("FAIL: incorrect Generic Header NACK\n");
        return 1;
    }
    return 0;
}

static int expect_no_datagram(SOCKET client_socket, const char *description)
{
    uint8_t message[64];
    struct sockaddr_in source;
    int received_size = receive_datagram(
        client_socket, message, sizeof(message), &source, 100u);

    if (received_size != 0) {
        printf("FAIL: %s (received result %d)\n", description, received_size);
        return 1;
    }
    return 0;
}

static int prepare_gateway(doip_gateway_t *gateway)
{
    static const uint16_t clients[] = {0x0E00u};
    doip_result_t result;

    result = doip_gateway_init(gateway, 0x1234u, clients, 1u);
    if (result == DOIP_RESULT_OK) {
        result = doip_vehicle_identity_set_vin(
            &gateway->vehicle_identity, test_vin);
    }
    if (result == DOIP_RESULT_OK) {
        result = doip_vehicle_identity_set_eid(
            &gateway->vehicle_identity, test_eid);
    }
    if (result == DOIP_RESULT_OK) {
        result = doip_vehicle_identity_set_gid(
            &gateway->vehicle_identity, test_gid);
    }
    if (result == DOIP_RESULT_OK) {
        result = doip_vehicle_identity_set_further_action_required(
            &gateway->vehicle_identity,
            DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION);
    }
    return result == DOIP_RESULT_OK ? 0 : 1;
}

static int test_udp_server_identity_gate(void)
{
    doip_vehicle_identity_t identity;
    doip_udp_server_t server;

    check(doip_vehicle_identity_init(&identity) == DOIP_RESULT_OK &&
        doip_vehicle_identity_set_logical_address(&identity, 0x1234u) ==
            DOIP_RESULT_OK,
        "initialize unconfigured test identity");
    check(doip_udp_server_init(
            &server, "127.0.0.1", 0u, &identity) ==
            DOIP_RESULT_UNSUPPORTED,
        "server rejects an Entity with no configured VIN or EID/GID pair");
    check(doip_vehicle_identity_set_eid(&identity, test_eid) ==
            DOIP_RESULT_OK &&
        doip_udp_server_init(
            &server, "127.0.0.1", 0u, &identity) ==
            DOIP_RESULT_UNSUPPORTED,
        "server requires GID when VIN is unavailable");
    check(doip_vehicle_identity_set_gid(&identity, test_gid) ==
            DOIP_RESULT_OK &&
        doip_udp_server_init(
            &server, "127.0.0.1", 0u, &identity) == DOIP_RESULT_OK,
        "EID/GID pair is accepted when VIN is unavailable");
    check(doip_vehicle_identity_set_further_action_required(
            &identity,
            DOIP_VEHICLE_FURTHER_ACTION_ROUTING_ACTIVATION) ==
            DOIP_RESULT_OK &&
        doip_udp_server_init(
            &server, "127.0.0.1", 0u, &identity) ==
            DOIP_RESULT_UNSUPPORTED,
        "server refuses to advertise unsupported further action");
    return failures == 0 ? 0 : 1;
}

static int test_udp_server_requests(void)
{
    doip_gateway_t gateway;
    doip_udp_server_t server;
    udp_thread_arguments_t thread_arguments;
    HANDLE thread;
    SOCKET client_socket;
    struct sockaddr_in server_address;
    struct sockaddr_in client_local_address;
    int client_local_address_length = (int)sizeof(client_local_address);
    uint8_t wrong_eid[TEST_EID_SIZE];
    uint8_t wrong_vin[TEST_VIN_SIZE];
    uint8_t trailing_eid[TEST_EID_SIZE + 1u];
    uint8_t message[TEST_MAX_MESSAGE_SIZE + 1u];
    size_t message_size;
    doip_routing_activation_state_t initial_activation_state;
    uint16_t initial_activation_address;
    DWORD wait_result;

    if (prepare_gateway(&gateway) != 0) {
        printf("FAIL: Gateway/Vehicle Identity setup\n");
        return 1;
    }
    initial_activation_state = gateway.routing_activation.state;
    initial_activation_address = gateway.routing_activation.client_logical_address;

    if (doip_udp_server_init(
            &server,
            "127.0.0.1",
            0u,
            &gateway.vehicle_identity) != DOIP_RESULT_OK) {
        printf("FAIL: UDP Server initialization\n");
        return 1;
    }
    if (doip_udp_server_start(&server) != DOIP_RESULT_OK) {
        printf("FAIL: UDP Server initialization (socket error %d, system %d)\n",
            server.last_socket_error, server.last_system_error);
        (void)doip_udp_server_stop(&server);
        return 1;
    }

    thread_arguments.server = &server;
    thread_arguments.result = DOIP_RESULT_UNSUPPORTED;
    thread = CreateThread(
        NULL, 0u, run_udp_server_thread, &thread_arguments, 0u, NULL);
    if (thread == NULL) {
        printf("FAIL: UDP Server thread creation\n");
        (void)doip_udp_server_stop(&server);
        return 1;
    }

    client_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (client_socket == INVALID_SOCKET) {
        printf("FAIL: UDP client socket creation\n");
        doip_udp_server_request_stop(&server);
        WaitForSingleObject(thread, 2000u);
        CloseHandle(thread);
        return 1;
    }
    memset(&client_local_address, 0, sizeof(client_local_address));
    client_local_address.sin_family = AF_INET;
    client_local_address.sin_addr.s_addr = htonl(0x7F000001u);
    if (bind(
            client_socket,
            (const struct sockaddr *)&client_local_address,
            (int)sizeof(client_local_address)) == SOCKET_ERROR) {
        printf("FAIL: requester UDP socket bind\n");
        closesocket(client_socket);
        doip_udp_server_request_stop(&server);
        WaitForSingleObject(thread, 2000u);
        CloseHandle(thread);
        return 1;
    }
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(server.bound_port);
    InetPtonA(AF_INET, "127.0.0.1", &server_address.sin_addr);

    check(getsockname(
            client_socket,
            (struct sockaddr *)&client_local_address,
            &client_local_address_length) == 0,
        "requester has a local UDP endpoint");

    message_size = build_request(
        0x02u, 0xFDu,
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID,
        test_eid, sizeof(test_eid), (uint32_t)sizeof(test_eid),
        message, sizeof(message));
    check(message_size != 0u &&
        sendto(
            client_socket, (const char *)message, (int)message_size, 0,
            (const struct sockaddr *)&server_address,
            (int)sizeof(server_address)) == (int)message_size,
        "send standard-version EID request");
    check(verify_response(
            client_socket, server.bound_port,
            &gateway.vehicle_identity, 1000u) == 0,
        "matching EID gets a Table 5 Response at requester endpoint");

    check(send_request(
            client_socket, &server_address,
            0xFFu, 0x00u,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID,
            test_eid, sizeof(test_eid), (uint32_t)sizeof(test_eid)) == 0,
        "send Default Protocol Version EID request");
    check(verify_response(
            client_socket, server.bound_port,
            &gateway.vehicle_identity, 1000u) == 0,
        "Default Protocol Version request gets a normal-version response");

    memcpy(wrong_eid, test_eid, sizeof(wrong_eid));
    wrong_eid[5] ^= 0x01u;
    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID,
            wrong_eid, sizeof(wrong_eid), (uint32_t)sizeof(wrong_eid)) == 0,
        "send non-matching EID request");
    check(expect_no_datagram(
            client_socket, "non-matching EID must not get a Response") == 0,
        "non-matching EID response policy");

    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN,
            test_vin, sizeof(test_vin), (uint32_t)sizeof(test_vin)) == 0,
        "send matching VIN request");
    check(verify_response(
            client_socket, server.bound_port,
            &gateway.vehicle_identity, 1000u) == 0,
        "matching VIN gets a Response");

    memcpy(wrong_vin, test_vin, sizeof(wrong_vin));
    wrong_vin[16] ^= 0x01u;
    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN,
            wrong_vin, sizeof(wrong_vin), (uint32_t)sizeof(wrong_vin)) == 0,
        "send non-matching VIN request");
    check(expect_no_datagram(
            client_socket, "non-matching VIN must not get a Response") == 0,
        "non-matching VIN response policy");

    memset(trailing_eid, 0xA5u, sizeof(trailing_eid));
    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID,
            trailing_eid, sizeof(trailing_eid), (uint32_t)TEST_EID_SIZE) == 0,
        "send EID request with trailing byte");
    check(verify_nack(
            client_socket, server.bound_port, 0x04u) == 0,
        "trailing bytes are rejected with invalid-length NACK");

    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID,
            test_eid, TEST_EID_SIZE - 1u, (uint32_t)TEST_EID_SIZE) == 0,
        "send truncated EID request");
    check(verify_nack(
            client_socket, server.bound_port, 0x04u) == 0,
        "truncated EID request is rejected");

    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT,
            NULL, 0u, 0u) == 0,
        "send incomplete Vehicle Announcement");
    check(verify_nack(
            client_socket, server.bound_port, 0x04u) == 0,
        "incorrect Table 5 payload length is rejected");

    check(send_request(
            client_socket, &server_address,
            0x01u, 0xFEu,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST,
            NULL, 0u, 0u) == 0,
        "send invalid Protocol Version");
    check(verify_nack(
            client_socket, server.bound_port, 0x00u) == 0,
        "invalid Protocol Version gets incorrect-pattern NACK");

    check(send_request(
            client_socket, &server_address,
            0xFFu, 0x01u,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST,
            NULL, 0u, 0u) == 0,
        "send invalid inverse version");
    check(verify_nack(
            client_socket, server.bound_port, 0x00u) == 0,
        "invalid inverse Protocol Version gets NACK");

    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_ROUTING_ACTIVATION_REQUEST,
            NULL, 0u, 0u) == 0,
        "send unsupported UDP Payload Type");
    check(verify_nack(
            client_socket, server.bound_port, 0x01u) == 0,
        "unsupported UDP Payload Type gets unknown-type NACK");

    check(send_request(
            client_socket, &server_address,
            0xFFu, 0x00u,
            DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT,
            NULL, 0u, 0u) == 0,
        "send special version with non-request Payload Type");
    check(verify_nack(
            client_socket, server.bound_port, 0x00u) == 0,
        "Default Protocol Version is rejected for Vehicle Announcement");

    check(send_short_datagram(client_socket, &server_address) == 0,
        "send short Generic Header");
    check(expect_no_datagram(
            client_socket, "short Generic Header is discarded") == 0,
        "short Generic Header handling");

    check(send_request(
            client_socket, &server_address,
            0x02u, 0xFDu,
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST,
            NULL, 0u, 0u) == 0,
        "send generic Vehicle Identification Request");
    check(verify_response(
            client_socket, server.bound_port,
            &gateway.vehicle_identity, 1500u) == 0,
        "generic request receives delayed Response");

    check(gateway.routing_activation.state == initial_activation_state &&
        gateway.routing_activation.client_logical_address ==
            initial_activation_address,
        "UDP Discovery did not change Routing Activation state");

    closesocket(client_socket);
    doip_udp_server_request_stop(&server);
    wait_result = WaitForSingleObject(thread, 2000u);
    check(wait_result == WAIT_OBJECT_0,
        "UDP worker exits after stop request");
    if (wait_result == WAIT_OBJECT_0) {
        check(thread_arguments.result == DOIP_RESULT_OK,
            "UDP worker returns success on orderly stop");
    }
    CloseHandle(thread);
    check(server.socket_handle == (uintptr_t)INVALID_SOCKET &&
        server.winsock_started == 0,
        "UDP worker releases its socket and Winsock lifecycle");
    return failures == 0 ? 0 : 1;
}

int main(void)
{
    WSADATA winsock_data;

    if (WSAStartup(MAKEWORD(2, 2), &winsock_data) != 0) {
        printf("FAIL: test Winsock initialization\n");
        return 1;
    }

    (void)test_udp_server_identity_gate();
    if (test_udp_server_requests() != 0) {
        WSACleanup();
        return 1;
    }

    WSACleanup();
    printf("All UDP Server integration tests passed.\n");
    return 0;
}
