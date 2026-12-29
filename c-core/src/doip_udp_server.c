#include "doip_udp_server.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>

#include "doip_header.h"
#include "doip_message.h"
#include "doip_payload_type.h"
#include "doip_vehicle_identification.h"
#include "doip_udp_schedule.h"

#define DOIP_UDP_SERVER_STATE_STOPPED 0L
#define DOIP_UDP_SERVER_STATE_STARTED 1L
#define DOIP_UDP_SERVER_STATE_RUNNING 2L
#define DOIP_UDP_SERVER_STATE_STOPPING 3L
#define DOIP_UDP_SERVER_POLL_INTERVAL_MS ((uint64_t)100u)
#define DOIP_UDP_SERVER_MAX_DATAGRAM_SIZE ((size_t)65507u)
#define DOIP_UDP_SERVER_NACK_INCORRECT_PATTERN ((uint8_t)0x00u)
#define DOIP_UDP_SERVER_NACK_UNKNOWN_PAYLOAD_TYPE ((uint8_t)0x01u)
#define DOIP_UDP_SERVER_NACK_OUT_OF_MEMORY ((uint8_t)0x03u)
#define DOIP_UDP_SERVER_NACK_INVALID_PAYLOAD_LENGTH ((uint8_t)0x04u)

static SOCKET server_socket(const doip_udp_server_t *server)
{
    return (SOCKET)server->socket_handle;
}

static uint64_t monotonic_now_ms(void)
{
    return (uint64_t)GetTickCount64();
}

static int stop_is_requested(const doip_udp_server_t *server)
{
    return InterlockedCompareExchange(
        (volatile LONG *)&server->stop_requested, 0, 0) != 0;
}

static void release_server_resources(doip_udp_server_t *server)
{
    if (server->socket_handle != (uintptr_t)INVALID_SOCKET) {
        closesocket(server_socket(server));
        server->socket_handle = (uintptr_t)INVALID_SOCKET;
    }
    if (server->winsock_started) {
        WSACleanup();
        server->winsock_started = 0;
    }
    InterlockedExchange(&server->lifecycle_state, DOIP_UDP_SERVER_STATE_STOPPED);
}

static int identity_is_usable(const doip_vehicle_identity_t *identity)
{
    if (doip_vehicle_identity_validate(identity) != DOIP_RESULT_OK) {
        return 0;
    }
    if (identity->further_action_required !=
        DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION) {
        return 0;
    }
    if (!doip_vehicle_identity_vin_is_configured(identity) &&
        (!doip_vehicle_identity_eid_is_configured(identity) ||
            !doip_vehicle_identity_gid_is_configured(identity))) {
        return 0;
    }
    return 1;
}

static doip_result_t collect_interface_addresses(doip_udp_server_t *server)
{
    union {
        uint64_t alignment;
        uint8_t bytes[
            sizeof(MIB_IPADDRTABLE) +
            (DOIP_UDP_SERVER_MAX_INTERFACES * sizeof(MIB_IPADDRROW))];
    } table_buffer;
    PMIB_IPADDRTABLE table;
    ULONG table_size = (ULONG)sizeof(table_buffer.bytes);
    DWORD query_result;
    DWORD i;

    query_result = GetIpAddrTable(
        (PMIB_IPADDRTABLE)table_buffer.bytes, &table_size, FALSE);
    if (query_result != NO_ERROR) {
        server->last_system_error = (int)query_result;
        return DOIP_RESULT_UNSUPPORTED;
    }

    table = (PMIB_IPADDRTABLE)table_buffer.bytes;
    if ((size_t)table->dwNumEntries > DOIP_UDP_SERVER_MAX_INTERFACES) {
        server->last_system_error = ERROR_BUFFER_OVERFLOW;
        return DOIP_RESULT_UNSUPPORTED;
    }

    server->interface_count = 0u;
    for (i = 0u; i < table->dwNumEntries; ++i) {
        server->interface_addresses_host_order[i] =
            (uint32_t)ntohl(table->table[i].dwAddr);
        server->interface_netmasks_host_order[i] =
            (uint32_t)ntohl(table->table[i].dwMask);
    }
    server->interface_count = (size_t)table->dwNumEntries;
    return DOIP_RESULT_OK;
}

static int source_is_ignored(
    const doip_udp_server_t *server,
    uint32_t source_address_host_order)
{
    return doip_udp_ipv4_source_is_broadcast_or_multicast(
        source_address_host_order,
        server->interface_addresses_host_order,
        server->interface_netmasks_host_order,
        server->interface_count);
}

static doip_result_t send_message_to(
    doip_udp_server_t *server,
    const struct sockaddr_in *destination,
    uint16_t payload_type,
    const uint8_t *payload,
    size_t payload_size)
{
    uint8_t message[DOIP_GENERIC_HEADER_SIZE +
        DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
    doip_header_t header;
    size_t message_size;
    int sent_size;
    doip_result_t result;

    if ((destination == NULL) ||
        (payload_size > DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    header.protocol_version = DOIP_PROTOCOL_VERSION;
    header.inverse_protocol_version = DOIP_PROTOCOL_VERSION_INVERSE;
    header.payload_type = payload_type;
    header.payload_length = (uint32_t)payload_size;
    result = doip_message_encode(
        &header, payload, payload_size, message, sizeof(message));
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    message_size = DOIP_GENERIC_HEADER_SIZE + payload_size;
    sent_size = sendto(
        server_socket(server),
        (const char *)message,
        (int)message_size,
        0,
        (const struct sockaddr *)destination,
        (int)sizeof(*destination));
    if (sent_size != (int)message_size) {
        server->last_socket_error = WSAGetLastError();
        fprintf(stderr, "DoIP UDP sendto failed (Winsock error %d).\n",
            server->last_socket_error);
        return DOIP_RESULT_UNSUPPORTED;
    }
    return DOIP_RESULT_OK;
}

static doip_result_t send_negative_acknowledgement(
    doip_udp_server_t *server,
    const struct sockaddr_in *destination,
    uint8_t nack_code)
{
    return send_message_to(
        server,
        destination,
        DOIP_PAYLOAD_TYPE_GENERIC_HEADER_NACK,
        &nack_code,
        sizeof(nack_code));
}

static doip_result_t send_vehicle_identification_response(
    doip_udp_server_t *server,
    const struct sockaddr_in *destination)
{
    uint8_t payload[DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
    doip_result_t result;

    result = doip_vehicle_identification_response_encode(
        server->identity, payload, sizeof(payload));
    if (result != DOIP_RESULT_OK) {
        return result;
    }
    return send_message_to(
        server,
        destination,
        DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT,
        payload,
        sizeof(payload));
}

static doip_result_t add_pending_response(
    doip_udp_server_t *server,
    const struct sockaddr_in *destination,
    uint64_t now_ms)
{
    doip_udp_server_pending_response_t *pending;

    if (server->pending_response_count >=
        DOIP_UDP_SERVER_MAX_PENDING_RESPONSES) {
        return DOIP_RESULT_UNSUPPORTED;
    }

    pending = &server->pending_responses[server->pending_response_count];
    pending->deadline_ms = now_ms +
        (uint64_t)doip_udp_schedule_random_wait_ms(&server->random_state);
    pending->destination_address_host_order =
        (uint32_t)ntohl(destination->sin_addr.s_addr);
    pending->destination_port_host_order = (uint16_t)ntohs(destination->sin_port);
    ++server->pending_response_count;
    return DOIP_RESULT_OK;
}

static doip_result_t process_datagram(
    doip_udp_server_t *server,
    const uint8_t *datagram,
    size_t datagram_size,
    const struct sockaddr_in *source,
    uint64_t now_ms)
{
    doip_header_t header;
    doip_result_t result;
    uint8_t requested_identity[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    int matches;

    if ((datagram_size < DOIP_GENERIC_HEADER_SIZE) ||
        (source->sin_port == 0u) ||
        source_is_ignored(server, (uint32_t)ntohl(source->sin_addr.s_addr))) {
        return DOIP_RESULT_OK;
    }

    result = doip_vehicle_identification_udp_discovery_header_decode(
        datagram, datagram_size, &header);
    if (result != DOIP_RESULT_OK) {
        (void)send_negative_acknowledgement(
            server, source, DOIP_UDP_SERVER_NACK_INCORRECT_PATTERN);
        return DOIP_RESULT_OK;
    }

    if (header.payload_type == DOIP_PAYLOAD_TYPE_GENERIC_HEADER_NACK) {
        return DOIP_RESULT_OK;
    }
    if ((header.payload_type !=
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST) &&
        (header.payload_type !=
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) &&
        (header.payload_type !=
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN) &&
        (header.payload_type != DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT)) {
        (void)send_negative_acknowledgement(
            server, source, DOIP_UDP_SERVER_NACK_UNKNOWN_PAYLOAD_TYPE);
        return DOIP_RESULT_OK;
    }
    if ((uint64_t)header.payload_length !=
        (uint64_t)(datagram_size - DOIP_GENERIC_HEADER_SIZE)) {
        (void)send_negative_acknowledgement(
            server, source, DOIP_UDP_SERVER_NACK_INVALID_PAYLOAD_LENGTH);
        return DOIP_RESULT_OK;
    }
    if (header.payload_type == DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT) {
        if (header.payload_length !=
            DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE) {
            (void)send_negative_acknowledgement(
                server, source, DOIP_UDP_SERVER_NACK_INVALID_PAYLOAD_LENGTH);
        }
        return DOIP_RESULT_OK;
    }

    if (header.payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST) {
        result = doip_vehicle_identification_request_decode(
            &datagram[DOIP_GENERIC_HEADER_SIZE],
            datagram_size - DOIP_GENERIC_HEADER_SIZE);
        if (result != DOIP_RESULT_OK) {
            (void)send_negative_acknowledgement(
                server, source, DOIP_UDP_SERVER_NACK_INVALID_PAYLOAD_LENGTH);
            return DOIP_RESULT_OK;
        }
        result = add_pending_response(server, source, now_ms);
        if (result != DOIP_RESULT_OK) {
            (void)send_negative_acknowledgement(
                server, source, DOIP_UDP_SERVER_NACK_OUT_OF_MEMORY);
        }
        return DOIP_RESULT_OK;
    }

    if (header.payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) {
        result = doip_vehicle_identification_eid_request_decode(
            &datagram[DOIP_GENERIC_HEADER_SIZE],
            datagram_size - DOIP_GENERIC_HEADER_SIZE,
            requested_identity);
        if (result != DOIP_RESULT_OK) {
            (void)send_negative_acknowledgement(
                server, source, DOIP_UDP_SERVER_NACK_INVALID_PAYLOAD_LENGTH);
            return DOIP_RESULT_OK;
        }
        result = doip_vehicle_identity_eid_matches(
            server->identity, requested_identity, &matches);
    } else {
        result = doip_vehicle_identification_vin_request_decode(
            &datagram[DOIP_GENERIC_HEADER_SIZE],
            datagram_size - DOIP_GENERIC_HEADER_SIZE,
            requested_identity);
        if (result != DOIP_RESULT_OK) {
            (void)send_negative_acknowledgement(
                server, source, DOIP_UDP_SERVER_NACK_INVALID_PAYLOAD_LENGTH);
            return DOIP_RESULT_OK;
        }
        result = doip_vehicle_identity_vin_matches(
            server->identity, requested_identity, &matches);
    }

    if (result != DOIP_RESULT_OK) {
        fprintf(stderr, "DoIP UDP identity matching failed (result %d).\n",
            (int)result);
    } else if (matches) {
        (void)send_vehicle_identification_response(server, source);
    }
    return DOIP_RESULT_OK;
}

static void send_due_responses(doip_udp_server_t *server, uint64_t now_ms)
{
    size_t i = 0u;

    while (i < server->pending_response_count) {
        doip_udp_server_pending_response_t pending =
            server->pending_responses[i];
        if (pending.deadline_ms > now_ms) {
            ++i;
            continue;
        }

        {
            struct sockaddr_in destination;
            memset(&destination, 0, sizeof(destination));
            destination.sin_family = AF_INET;
            destination.sin_addr.s_addr =
                htonl(pending.destination_address_host_order);
            destination.sin_port = htons(pending.destination_port_host_order);
            (void)send_vehicle_identification_response(server, &destination);
        }
        --server->pending_response_count;
        server->pending_responses[i] =
            server->pending_responses[server->pending_response_count];
    }
}

static void send_due_announcements(doip_udp_server_t *server, uint64_t now_ms)
{
    struct sockaddr_in destination;
    uint32_t destination_address_host_order;
    uint16_t destination_port_host_order;
    doip_udp_announcement_schedule_t schedule;

    schedule.deadline_ms = server->announcement_deadline_ms;
    schedule.sent_count = server->announcement_count_sent;
    schedule.active = server->announcement_active;
    if (!doip_udp_announcement_schedule_take_due(&schedule, now_ms)) {
        return;
    }

    doip_udp_announcement_destination(
        &destination_address_host_order, &destination_port_host_order);
    memset(&destination, 0, sizeof(destination));
    destination.sin_family = AF_INET;
    destination.sin_addr.s_addr = htonl(destination_address_host_order);
    destination.sin_port = htons(destination_port_host_order);
    (void)send_vehicle_identification_response(server, &destination);

    server->announcement_deadline_ms = schedule.deadline_ms;
    server->announcement_count_sent = schedule.sent_count;
    server->announcement_active = schedule.active;
}

static uint64_t next_wait_ms(const doip_udp_server_t *server, uint64_t now_ms)
{
    uint64_t wait_ms = DOIP_UDP_SERVER_POLL_INTERVAL_MS;
    size_t i;

    for (i = 0u; i < server->pending_response_count; ++i) {
        uint64_t pending_wait =
            (server->pending_responses[i].deadline_ms <= now_ms)
                ? 0u
                : server->pending_responses[i].deadline_ms - now_ms;
        if (pending_wait < wait_ms) {
            wait_ms = pending_wait;
        }
    }

    if (server->announcement_active) {
        uint64_t announcement_wait =
            (server->announcement_deadline_ms <= now_ms)
                ? 0u
                : server->announcement_deadline_ms - now_ms;
        if (announcement_wait < wait_ms) {
            wait_ms = announcement_wait;
        }
    }
    return wait_ms;
}

doip_result_t doip_udp_server_init(
    doip_udp_server_t *server,
    const char *bind_address,
    uint16_t port,
    const doip_vehicle_identity_t *identity)
{
    size_t bind_address_length;

    if ((server == NULL) || (bind_address == NULL) || (identity == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    bind_address_length = strlen(bind_address);
    if ((bind_address_length == 0u) ||
        (bind_address_length >= DOIP_UDP_SERVER_ADDRESS_SIZE)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (!identity_is_usable(identity)) {
        return DOIP_RESULT_UNSUPPORTED;
    }

    memset(server, 0, sizeof(*server));
    memcpy(server->bind_address, bind_address, bind_address_length + 1u);
    server->configured_port = port;
    server->socket_handle = (uintptr_t)INVALID_SOCKET;
    server->identity = identity;
    server->random_state = (uint32_t)GetTickCount();
    return DOIP_RESULT_OK;
}

doip_result_t doip_udp_server_start(doip_udp_server_t *server)
{
    WSADATA winsock_data;
    struct sockaddr_in address;
    int broadcast_enabled = 1;
    int socket_option_result;
    int address_length;
    doip_result_t result;

    if ((server == NULL) || (server->identity == NULL) ||
        (server->socket_handle != (uintptr_t)INVALID_SOCKET) ||
        (server->lifecycle_state != DOIP_UDP_SERVER_STATE_STOPPED)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (!identity_is_usable(server->identity)) {
        return DOIP_RESULT_UNSUPPORTED;
    }

    {
        int startup_result = WSAStartup(MAKEWORD(2, 2), &winsock_data);
        if (startup_result != 0) {
            server->last_socket_error = startup_result;
            return DOIP_RESULT_UNSUPPORTED;
        }
    }
    server->winsock_started = 1;

    result = collect_interface_addresses(server);
    if (result != DOIP_RESULT_OK) {
        release_server_resources(server);
        return result;
    }

    server->socket_handle = (uintptr_t)socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (server_socket(server) == INVALID_SOCKET) {
        server->last_socket_error = WSAGetLastError();
        release_server_resources(server);
        return DOIP_RESULT_UNSUPPORTED;
    }

    socket_option_result = setsockopt(
        server_socket(server),
        SOL_SOCKET,
        SO_BROADCAST,
        (const char *)&broadcast_enabled,
        (int)sizeof(broadcast_enabled));
    if (socket_option_result == SOCKET_ERROR) {
        server->last_socket_error = WSAGetLastError();
        release_server_resources(server);
        return DOIP_RESULT_UNSUPPORTED;
    }

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(server->configured_port);
    if (InetPtonA(AF_INET, server->bind_address, &address.sin_addr) != 1) {
        server->last_socket_error = WSAEINVAL;
        release_server_resources(server);
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (bind(
            server_socket(server),
            (const struct sockaddr *)&address,
            (int)sizeof(address)) == SOCKET_ERROR) {
        server->last_socket_error = WSAGetLastError();
        release_server_resources(server);
        return DOIP_RESULT_UNSUPPORTED;
    }

    address_length = (int)sizeof(address);
    if (getsockname(
            server_socket(server),
            (struct sockaddr *)&address,
            &address_length) == SOCKET_ERROR) {
        server->last_socket_error = WSAGetLastError();
        release_server_resources(server);
        return DOIP_RESULT_UNSUPPORTED;
    }
    server->bound_port = (uint16_t)ntohs(address.sin_port);
    server->pending_response_count = 0u;
    server->announcement_count_sent = 0u;
    server->announcement_active = 0;
    InterlockedExchange(&server->stop_requested, 0);

    if (server->random_state == 0u) {
        server->random_state = 0xA341316Cu;
    }
    {
        doip_udp_announcement_schedule_t schedule;
        uint32_t initial_wait_ms =
            doip_udp_schedule_random_wait_ms(&server->random_state);
        result = doip_udp_announcement_schedule_start(
            &schedule, monotonic_now_ms(), initial_wait_ms);
        if (result != DOIP_RESULT_OK) {
            release_server_resources(server);
            return result;
        }
        server->announcement_deadline_ms = schedule.deadline_ms;
        server->announcement_count_sent = schedule.sent_count;
        server->announcement_active = schedule.active;
    }

    InterlockedExchange(&server->lifecycle_state, DOIP_UDP_SERVER_STATE_STARTED);
    return DOIP_RESULT_OK;
}

doip_result_t doip_udp_server_run(doip_udp_server_t *server)
{
    uint8_t datagram[DOIP_UDP_SERVER_MAX_DATAGRAM_SIZE];
    doip_result_t result = DOIP_RESULT_OK;

    if (server == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (InterlockedCompareExchange(
            &server->lifecycle_state,
            DOIP_UDP_SERVER_STATE_RUNNING,
            DOIP_UDP_SERVER_STATE_STARTED) != DOIP_UDP_SERVER_STATE_STARTED) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (server->socket_handle == (uintptr_t)INVALID_SOCKET) {
        release_server_resources(server);
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    while (!stop_is_requested(server)) {
        fd_set read_set;
        struct timeval timeout;
        uint64_t now_ms = monotonic_now_ms();
        uint64_t wait_ms;
        int select_result;

        send_due_responses(server, now_ms);
        send_due_announcements(server, now_ms);
        if (stop_is_requested(server)) {
            break;
        }

        wait_ms = next_wait_ms(server, monotonic_now_ms());
        FD_ZERO(&read_set);
        FD_SET(server_socket(server), &read_set);
        timeout.tv_sec = (long)(wait_ms / 1000u);
        timeout.tv_usec = (long)((wait_ms % 1000u) * 1000u);
        select_result = select(0, &read_set, NULL, NULL, &timeout);
        if (select_result == SOCKET_ERROR) {
            server->last_socket_error = WSAGetLastError();
            if (server->last_socket_error == WSAEINTR) {
                continue;
            }
            result = DOIP_RESULT_UNSUPPORTED;
            break;
        }
        if (select_result == 0) {
            continue;
        }

        {
            struct sockaddr_in source;
            int source_length = (int)sizeof(source);
            int received_size;

            received_size = recvfrom(
                server_socket(server),
                (char *)datagram,
                (int)sizeof(datagram),
                0,
                (struct sockaddr *)&source,
                &source_length);
            if (received_size == SOCKET_ERROR) {
                server->last_socket_error = WSAGetLastError();
                if ((server->last_socket_error == WSAEINTR) ||
                    (server->last_socket_error == WSAEWOULDBLOCK)) {
                    continue;
                }
                result = DOIP_RESULT_UNSUPPORTED;
                break;
            }

            (void)process_datagram(
                server,
                datagram,
                (size_t)received_size,
                &source,
                monotonic_now_ms());
        }
    }

    InterlockedExchange(&server->lifecycle_state, DOIP_UDP_SERVER_STATE_STOPPING);
    release_server_resources(server);
    return result;
}

doip_result_t doip_udp_server_request_stop(doip_udp_server_t *server)
{
    if (server == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    InterlockedExchange(&server->stop_requested, 1);
    return DOIP_RESULT_OK;
}

doip_result_t doip_udp_server_stop(doip_udp_server_t *server)
{
    if (server == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    for (;;) {
        LONG state = InterlockedCompareExchange(
            &server->lifecycle_state, 0, 0);
        if ((state == DOIP_UDP_SERVER_STATE_RUNNING) ||
            (state == DOIP_UDP_SERVER_STATE_STOPPING)) {
            return doip_udp_server_request_stop(server);
        }
        if (state == DOIP_UDP_SERVER_STATE_STARTED) {
            if (InterlockedCompareExchange(
                    &server->lifecycle_state,
                    DOIP_UDP_SERVER_STATE_STOPPING,
                    DOIP_UDP_SERVER_STATE_STARTED) !=
                DOIP_UDP_SERVER_STATE_STARTED) {
                continue;
            }
        }
        if (server->socket_handle != (uintptr_t)INVALID_SOCKET ||
            server->winsock_started) {
            release_server_resources(server);
        } else {
            InterlockedExchange(
                &server->lifecycle_state, DOIP_UDP_SERVER_STATE_STOPPED);
        }
        return DOIP_RESULT_OK;
    }
}
