#include "doip_tester_discovery.h"
#include "doip_tester.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "doip_header.h"
#include "doip_payload_type.h"
#include "doip_tcp_server.h"
#include "doip_vehicle_identification.h"

#define TEST_ENTITY_COUNT ((size_t)3u)
#define TESTER_LOGICAL_ADDRESS ((uint16_t)0x0E00u)
#define TEST_ENTITY_LOGICAL_ADDRESS ((uint16_t)0x1002u)

static const uint8_t test_vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {
    'W', 'B', 'A', '1', '2', '3', '4', '5', '6',
    '7', '8', '9', 'A', 'B', 'C', 'D', 'E'
};

typedef struct {
    SOCKET socket_handle;
    uint16_t port;
    DWORD thread_result;
    int send_unsolicited_announcement;
} fake_discovery_server_t;

typedef struct {
    doip_tcp_server_t server;
    doip_result_t result;
} tcp_server_thread_data_t;

typedef struct {
    doip_tester_discovery_t *discovery;
    uint16_t destination_port;
    doip_result_t result;
} discovery_run_thread_data_t;

static int failures;

static void check(int condition, const char *description)
{
    if (!condition) {
        printf("FAIL: %s\n", description);
        ++failures;
    }
}

static void make_identity(
    size_t index,
    doip_vehicle_identity_t *identity)
{
    uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
    uint8_t gid[DOIP_VEHICLE_IDENTITY_GID_SIZE];
    size_t i;

    (void)doip_vehicle_identity_init(identity);
    (void)doip_vehicle_identity_set_logical_address(
        identity, (uint16_t)(0x1000u + index));
    (void)doip_vehicle_identity_set_vin(identity, test_vin);
    for (i = 0u; i < DOIP_VEHICLE_IDENTITY_EID_SIZE; ++i) {
        eid[i] = (uint8_t)(0x20u + index + i);
        gid[i] = (uint8_t)(0x40u + index + i);
    }
    (void)doip_vehicle_identity_set_eid(identity, eid);
    (void)doip_vehicle_identity_set_gid(identity, gid);
}

static int build_response(
    const doip_vehicle_identity_t *identity,
    uint8_t *datagram,
    size_t datagram_capacity,
    size_t *datagram_size)
{
    doip_header_t header;

    if (datagram_capacity <
        DOIP_GENERIC_HEADER_SIZE +
            DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE) {
        return 1;
    }
    header.protocol_version = DOIP_PROTOCOL_VERSION;
    header.inverse_protocol_version = DOIP_PROTOCOL_VERSION_INVERSE;
    header.payload_type = DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT;
    header.payload_length =
        (uint32_t)DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE;
    if (doip_header_encode(&header, datagram, datagram_capacity) !=
        DOIP_RESULT_OK) {
        return 1;
    }
    if (doip_vehicle_identification_response_encode(
            identity,
            datagram + DOIP_GENERIC_HEADER_SIZE,
            datagram_capacity - DOIP_GENERIC_HEADER_SIZE) != DOIP_RESULT_OK) {
        return 1;
    }
    *datagram_size =
        DOIP_GENERIC_HEADER_SIZE +
        DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE;
    return 0;
}

static int request_matches_identity(
    const uint8_t *datagram,
    size_t datagram_size,
    const doip_vehicle_identity_t *identity,
    uint16_t *payload_type)
{
    doip_header_t header;

    if (doip_vehicle_identification_udp_discovery_header_decode(
            datagram, datagram_size, &header) != DOIP_RESULT_OK) {
        return 0;
    }
    *payload_type = header.payload_type;
    if (header.payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST) {
        return datagram_size == DOIP_GENERIC_HEADER_SIZE;
    }
    if (header.payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) {
        uint8_t requested_eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
        return doip_vehicle_identification_eid_request_decode(
                datagram + DOIP_GENERIC_HEADER_SIZE,
                (size_t)header.payload_length,
                requested_eid) == DOIP_RESULT_OK &&
            memcmp(requested_eid, identity->eid, sizeof(requested_eid)) == 0;
    }
    if (header.payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN) {
        uint8_t requested_vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
        return doip_vehicle_identification_vin_request_decode(
                datagram + DOIP_GENERIC_HEADER_SIZE,
                (size_t)header.payload_length,
                requested_vin) == DOIP_RESULT_OK &&
            memcmp(requested_vin, identity->vin, sizeof(requested_vin)) == 0;
    }
    return 0;
}

static DWORD WINAPI run_fake_discovery_server(LPVOID argument)
{
    fake_discovery_server_t *fake =
        (fake_discovery_server_t *)argument;
    size_t request_number;

    for (request_number = 0u; request_number < 3u; ++request_number) {
        uint8_t request_datagram[DOIP_GENERIC_HEADER_SIZE +
            DOIP_VEHICLE_IDENTITY_VIN_SIZE];
        struct sockaddr_in tester_address;
        int tester_address_size = (int)sizeof(tester_address);
        int received;
        uint16_t payload_type = 0u;
        size_t entity_index;
        int sent_match = 0;

        received = recvfrom(
            fake->socket_handle,
            (char *)request_datagram,
            (int)sizeof(request_datagram),
            0,
            (struct sockaddr *)&tester_address,
            &tester_address_size);
        if (received == SOCKET_ERROR) {
            fake->thread_result = (DWORD)WSAGetLastError();
            return fake->thread_result;
        }

        for (entity_index = 0u; entity_index < TEST_ENTITY_COUNT;
                ++entity_index) {
            doip_vehicle_identity_t identity;
            uint8_t response_datagram[DOIP_GENERIC_HEADER_SIZE +
                DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE + 1u];
            size_t response_size = 0u;

            make_identity(entity_index, &identity);
            if (!request_matches_identity(
                    request_datagram, (size_t)received, &identity,
                    &payload_type)) {
                if (payload_type ==
                    DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) {
                    continue;
                }
                if (payload_type ==
                    DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN) {
                    continue;
                }
                fake->thread_result = 1u;
                return fake->thread_result;
            }
            if ((payload_type ==
                    DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) &&
                (identity.doip_entity_logical_address !=
                    TEST_ENTITY_LOGICAL_ADDRESS)) {
                continue;
            }
            if (build_response(
                    &identity, response_datagram,
                    sizeof(response_datagram), &response_size) != 0) {
                fake->thread_result = 2u;
                return fake->thread_result;
            }
            if (request_number == 0u) {
                response_datagram[response_size] = 0xA5u;
                if (sendto(
                        fake->socket_handle,
                        (const char *)response_datagram,
                        (int)(response_size + 1u),
                        0,
                        (const struct sockaddr *)&tester_address,
                        (int)sizeof(tester_address)) !=
                    (int)(response_size + 1u)) {
                    fake->thread_result = 3u;
                    return fake->thread_result;
                }
            }
            if (sendto(
                    fake->socket_handle,
                    (const char *)response_datagram,
                    (int)response_size,
                    0,
                    (const struct sockaddr *)&tester_address,
                    (int)sizeof(tester_address)) != (int)response_size) {
                fake->thread_result = 4u;
                return fake->thread_result;
            }
            sent_match = 1;
            if (payload_type ==
                DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) {
                break;
            }
        }
        if (!sent_match) {
            fake->thread_result = 5u;
            return fake->thread_result;
        }
        if ((payload_type ==
                DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST) &&
            fake->send_unsolicited_announcement) {
            doip_vehicle_identity_t identity;
            uint8_t announcement[
                DOIP_GENERIC_HEADER_SIZE +
                DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
            size_t announcement_size = 0u;
            struct sockaddr_in announcement_target = tester_address;

            make_identity(0u, &identity);
            if (build_response(
                    &identity, announcement, sizeof(announcement),
                    &announcement_size) != 0) {
                fake->thread_result = 6u;
                return fake->thread_result;
            }
            announcement_target.sin_port =
                htons(DOIP_TESTER_DISCOVERY_UNSOLICITED_PORT);
            if (sendto(
                    fake->socket_handle,
                    (const char *)announcement,
                    (int)announcement_size,
                    0,
                    (const struct sockaddr *)&announcement_target,
                    (int)sizeof(announcement_target)) !=
                (int)announcement_size) {
                fake->thread_result = 7u;
                return fake->thread_result;
            }
        }
    }
    fake->thread_result = 0u;
    return 0u;
}

static DWORD WINAPI run_tcp_server(LPVOID argument)
{
    tcp_server_thread_data_t *thread_data =
        (tcp_server_thread_data_t *)argument;
    thread_data->result = doip_tcp_server_run(&thread_data->server);
    return 0u;
}

static DWORD WINAPI run_discovery(LPVOID argument)
{
    discovery_run_thread_data_t *thread_data =
        (discovery_run_thread_data_t *)argument;
    doip_tester_discovery_request_t request;

    (void)memset(&request, 0, sizeof(request));
    request.type = DOIP_TESTER_DISCOVERY_REQUEST_GENERIC;
    thread_data->result = doip_tester_discovery_run(
        thread_data->discovery,
        "127.0.0.1",
        thread_data->destination_port,
        &request);
    return 0u;
}

static int start_fake_discovery_server(fake_discovery_server_t *fake)
{
    struct sockaddr_in address;
    int address_size = (int)sizeof(address);

    fake->socket_handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fake->socket_handle == INVALID_SOCKET) {
        return 1;
    }
    (void)memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0u;
    if (bind(fake->socket_handle, (const struct sockaddr *)&address,
            (int)sizeof(address)) == SOCKET_ERROR ||
        getsockname(fake->socket_handle, (struct sockaddr *)&address,
            &address_size) == SOCKET_ERROR) {
        closesocket(fake->socket_handle);
        return 1;
    }
    fake->port = ntohs(address.sin_port);
    fake->thread_result = 0xFFFFFFFFu;
    fake->send_unsolicited_announcement = 0;
    return 0;
}

static int test_discovery_collection_and_tcp_handoff(void)
{
    WSADATA winsock_data;
    fake_discovery_server_t fake;
    HANDLE fake_thread;
    tcp_server_thread_data_t tcp_thread_data;
    HANDLE tcp_thread;
    doip_tester_discovery_t discovery;
    doip_tester_discovery_request_t request;
    doip_result_t result;
    const doip_tester_discovered_entity_t *selected;
    doip_routing_activation_response_t routing_response;
    discovery_run_thread_data_t cancel_thread_data;
    HANDLE cancel_thread;
    uint8_t selected_eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
    uint8_t gateway_eid[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {
        0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u
    };
    uint16_t configured_client_address = TESTER_LOGICAL_ADDRESS;
    DWORD wait_result;

    if (WSAStartup(MAKEWORD(2, 2), &winsock_data) != 0) {
        printf("FAIL: test WSAStartup\n");
        return 1;
    }
    check(start_fake_discovery_server(&fake) == 0,
        "fake UDP Discovery responder starts");
    if (failures != 0) {
        (void)WSACleanup();
        return 1;
    }
    fake_thread = CreateThread(
        NULL, 0u, run_fake_discovery_server, &fake, 0u, NULL);
    check(fake_thread != NULL, "fake UDP responder thread starts");
    if (fake_thread == NULL) {
        closesocket(fake.socket_handle);
        (void)WSACleanup();
        return 1;
    }

    result = doip_tcp_server_init(
        &tcp_thread_data.server,
        "127.0.0.1",
        0u,
        TEST_ENTITY_LOGICAL_ADDRESS,
        &configured_client_address,
        1u);
    check(result == DOIP_RESULT_OK &&
        doip_tcp_server_start(&tcp_thread_data.server) == DOIP_RESULT_OK,
        "Gateway TCP server starts for Discovery handoff");
    if (failures != 0) {
        closesocket(fake.socket_handle);
        WaitForSingleObject(fake_thread, 1000u);
        CloseHandle(fake_thread);
        (void)WSACleanup();
        return 1;
    }
    tcp_thread_data.result = DOIP_RESULT_UNSUPPORTED;
    tcp_thread = CreateThread(
        NULL, 0u, run_tcp_server, &tcp_thread_data, 0u, NULL);
    check(tcp_thread != NULL, "Gateway TCP service thread starts");
    if (tcp_thread == NULL) {
        (void)doip_tcp_server_stop(&tcp_thread_data.server);
        closesocket(fake.socket_handle);
        WaitForSingleObject(fake_thread, 1000u);
        CloseHandle(fake_thread);
        (void)WSACleanup();
        return 1;
    }

    result = doip_vehicle_identity_set_vin(
        &tcp_thread_data.server.gateway.vehicle_identity, test_vin);
    check(result == DOIP_RESULT_OK,
        "Gateway TCP Entity identity has configured VIN");
    (void)doip_vehicle_identity_set_eid(
        &tcp_thread_data.server.gateway.vehicle_identity, gateway_eid);

    result = doip_tester_discovery_init(&discovery, "127.0.0.1", 1);
    if ((result != DOIP_RESULT_OK) &&
        (discovery.last_socket_error == WSAEADDRINUSE)) {
        printf("SKIP: UDP_DISCOVERY port 13400 is already occupied; "
            "testing solicited responses without the listener.\n");
        result = doip_tester_discovery_init(&discovery, "127.0.0.1", 0);
    } else if (result == DOIP_RESULT_OK) {
        fake.send_unsolicited_announcement = 1;
    }
    check(result == DOIP_RESULT_OK &&
        discovery.request_source_port != 0u &&
        discovery.request_source_port >=
            DOIP_TESTER_DISCOVERY_DYNAMIC_PORT_MIN,
        "Tester binds a dynamic request UDP port");
    if (result != DOIP_RESULT_OK) {
        (void)doip_tcp_server_stop(&tcp_thread_data.server);
        WaitForSingleObject(tcp_thread, 3000u);
        CloseHandle(tcp_thread);
        closesocket(fake.socket_handle);
        WaitForSingleObject(fake_thread, 1000u);
        CloseHandle(fake_thread);
        (void)WSACleanup();
        return 1;
    }

    (void)memset(&request, 0, sizeof(request));
    request.type = DOIP_TESTER_DISCOVERY_REQUEST_GENERIC;
    result = doip_tester_discovery_run(
        &discovery, "127.0.0.1", fake.port, &request);
    check(result == DOIP_RESULT_OK &&
        discovery.entity_count == TEST_ENTITY_COUNT,
        "generic Discovery collects multiple DoIP Entities through deadline");
    check(discovery.invalid_datagram_count > 0u,
        "trailing-byte response datagram is rejected");
    if (discovery.announcement_listener_enabled) {
        check(discovery.entities[0].response_count > 1u,
            "separate UDP_DISCOVERY listener receives unsolicited Announcement");
    }

    request.type = DOIP_TESTER_DISCOVERY_REQUEST_EID;
    {
        doip_vehicle_identity_t identity;
        make_identity(2u, &identity);
        (void)memcpy(request.value.eid, identity.eid, sizeof(request.value.eid));
        (void)memcpy(selected_eid, identity.eid, sizeof(selected_eid));
    }
    result = doip_tester_discovery_run(
        &discovery, "127.0.0.1", fake.port, &request);
    check(result == DOIP_RESULT_OK &&
        discovery.entity_count == TEST_ENTITY_COUNT,
        "EID-directed Discovery collects only matching Entity response");

    request.type = DOIP_TESTER_DISCOVERY_REQUEST_VIN;
    (void)memcpy(request.value.vin, test_vin, sizeof(request.value.vin));
    result = doip_tester_discovery_run(
        &discovery, "127.0.0.1", fake.port, &request);
    check(result == DOIP_RESULT_OK &&
        discovery.entity_count == TEST_ENTITY_COUNT,
        "VIN-directed Discovery request encodes and receives matching responses");

    check(doip_tester_discovery_select_by_vin(&discovery, test_vin) ==
        DOIP_RESULT_AMBIGUOUS,
        "VIN matching does not silently select among multiple Entities");
    check(doip_tester_discovery_select_by_eid(&discovery, selected_eid) ==
        DOIP_RESULT_OK,
        "explicit EID selection identifies the intended DoIP Entity");
    check(doip_tester_discovery_get_selected(&discovery, &selected) ==
        DOIP_RESULT_OK &&
        selected->identity.doip_entity_logical_address ==
            TEST_ENTITY_LOGICAL_ADDRESS &&
        selected->ipv4_address_host_order == 0x7F000001u &&
        selected->source_udp_port == fake.port,
        "selected Entity retains source IPv4, source port, and logical address");
    if (doip_tester_discovery_get_selected(&discovery, &selected) ==
        DOIP_RESULT_OK) {
        result = doip_tester_run(
            "127.0.0.1",
            tcp_thread_data.server.bound_port,
            TESTER_LOGICAL_ADDRESS,
            selected->identity.doip_entity_logical_address,
            &routing_response);
        check(result == DOIP_RESULT_OK &&
            routing_response.response_code ==
                DOIP_ROUTING_ACTIVATION_RESPONSE_CODE_SUCCESS,
            "selected discovered Entity completes TCP Routing Activation");
    }

    check(doip_tester_discovery_select_by_index(
            &discovery, discovery.entity_count) == DOIP_RESULT_NOT_FOUND,
        "out-of-range Entity selection is rejected");
    cancel_thread_data.discovery = &discovery;
    cancel_thread_data.destination_port = fake.port;
    cancel_thread_data.result = DOIP_RESULT_UNSUPPORTED;
    cancel_thread = CreateThread(
        NULL, 0u, run_discovery, &cancel_thread_data, 0u, NULL);
    check(cancel_thread != NULL, "cancellable Discovery thread starts");
    if (cancel_thread != NULL) {
        DWORD start = GetTickCount();
        while ((InterlockedCompareExchange(
                    &discovery.run_active, 0, 0) == 0) &&
            ((DWORD)(GetTickCount() - start) < 1000u)) {
            Sleep(5u);
        }
        check(doip_tester_discovery_cancel(&discovery) == DOIP_RESULT_OK,
            "active Discovery can be cancelled");
        wait_result = WaitForSingleObject(cancel_thread, 1000u);
        check(wait_result == WAIT_OBJECT_0 &&
            cancel_thread_data.result == DOIP_RESULT_CANCELLED,
            "cancelled Discovery returns without waiting for full collection");
        CloseHandle(cancel_thread);
    }
    check(doip_tester_discovery_clear(&discovery) == DOIP_RESULT_OK &&
        discovery.entity_count == 0u &&
        doip_tester_discovery_get_selected(&discovery, &selected) ==
            DOIP_RESULT_NOT_FOUND,
        "clear removes saved Entities and selection");
    check(doip_tester_discovery_close(&discovery) == DOIP_RESULT_OK,
        "both Tester UDP sockets close cleanly");
    wait_result = WaitForSingleObject(fake_thread, 5000u);
    check(wait_result == WAIT_OBJECT_0 && fake.thread_result == 0u,
        "fake responder validates generic, EID, and VIN Request wire bytes");
    closesocket(fake.socket_handle);
    CloseHandle(fake_thread);

    (void)doip_tcp_server_request_stop(&tcp_thread_data.server);
    wait_result = WaitForSingleObject(tcp_thread, 3000u);
    check(wait_result == WAIT_OBJECT_0 &&
        tcp_thread_data.result == DOIP_RESULT_OK,
        "Gateway TCP server stops cleanly after handoff");
    CloseHandle(tcp_thread);
    (void)WSACleanup();
    return failures == 0 ? 0 : 1;
}

int main(void)
{
    if (test_discovery_collection_and_tcp_handoff() != 0) {
        return 1;
    }
    printf("All test_doip_tester_discovery tests passed.\n");
    return 0;
}
