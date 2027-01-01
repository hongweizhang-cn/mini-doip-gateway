#include "doip_tester_discovery.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string.h>

#include "doip_header.h"
#include "doip_payload_type.h"
#include "doip_udp_ipv4.h"
#include "doip_udp_schedule.h"
#include "doip_vehicle_identification.h"

#define DOIP_TESTER_DISCOVERY_DATAGRAM_CAPACITY ((size_t)256u)
#define DOIP_TESTER_DISCOVERY_WAIT_SLICE_MS ((uint32_t)100u)

static SOCKET request_socket(const doip_tester_discovery_t *discovery)
{
    return (SOCKET)discovery->request_socket;
}

static SOCKET announcement_socket(const doip_tester_discovery_t *discovery)
{
    return (SOCKET)discovery->announcement_socket;
}

static int socket_is_valid(uintptr_t socket_value)
{
    return socket_value != (uintptr_t)INVALID_SOCKET;
}

static void record_socket_error(doip_tester_discovery_t *discovery)
{
    discovery->last_socket_error = WSAGetLastError();
}

static int is_valid_request(
    const doip_tester_discovery_request_t *request)
{
    return (request != NULL) &&
        ((request->type == DOIP_TESTER_DISCOVERY_REQUEST_GENERIC) ||
         (request->type == DOIP_TESTER_DISCOVERY_REQUEST_EID) ||
         (request->type == DOIP_TESTER_DISCOVERY_REQUEST_VIN));
}

static doip_result_t close_sockets(doip_tester_discovery_t *discovery)
{
    int failed = 0;

    if (socket_is_valid(discovery->request_socket)) {
        if (closesocket(request_socket(discovery)) == SOCKET_ERROR) {
            discovery->last_socket_error = WSAGetLastError();
            failed = 1;
        }
        discovery->request_socket = (uintptr_t)INVALID_SOCKET;
    }

    if (socket_is_valid(discovery->announcement_socket)) {
        if (closesocket(announcement_socket(discovery)) == SOCKET_ERROR) {
            discovery->last_socket_error = WSAGetLastError();
            failed = 1;
        }
        discovery->announcement_socket = (uintptr_t)INVALID_SOCKET;
    }

    if (discovery->winsock_started) {
        if (WSACleanup() == SOCKET_ERROR) {
            discovery->last_socket_error = WSAGetLastError();
            failed = 1;
        }
        discovery->winsock_started = 0;
    }
    return failed ? DOIP_RESULT_UNSUPPORTED : DOIP_RESULT_OK;
}

static doip_result_t bind_udp_socket(
    SOCKET socket_handle,
    const char *address_text,
    uint16_t port_host_order,
    struct sockaddr_in *bound_address,
    int *socket_error)
{
    struct sockaddr_in address;

    (void)memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(port_host_order);
    if (InetPtonA(AF_INET, address_text, &address.sin_addr) != 1) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    if (bind(socket_handle, (const struct sockaddr *)&address,
            sizeof(address)) == SOCKET_ERROR) {
        if (socket_error != NULL) {
            *socket_error = WSAGetLastError();
        }
        return DOIP_RESULT_UNSUPPORTED;
    }

    if (bound_address != NULL) {
        int address_size = (int)sizeof(*bound_address);
        if (getsockname(socket_handle, (struct sockaddr *)bound_address,
                &address_size) == SOCKET_ERROR) {
            if (socket_error != NULL) {
                *socket_error = WSAGetLastError();
            }
            return DOIP_RESULT_UNSUPPORTED;
        }
    }
    return DOIP_RESULT_OK;
}

static doip_result_t create_udp_socket(
    doip_tester_discovery_t *discovery,
    uintptr_t *socket_value)
{
    SOCKET created = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (created == INVALID_SOCKET) {
        record_socket_error(discovery);
        return DOIP_RESULT_UNSUPPORTED;
    }
    *socket_value = (uintptr_t)created;
    return DOIP_RESULT_OK;
}

static doip_result_t set_socket_nonblocking(
    doip_tester_discovery_t *discovery,
    SOCKET socket_handle)
{
    u_long nonblocking = 1u;
    if (ioctlsocket(socket_handle, FIONBIO, &nonblocking) == SOCKET_ERROR) {
        record_socket_error(discovery);
        return DOIP_RESULT_UNSUPPORTED;
    }
    return DOIP_RESULT_OK;
}

static int destination_is_broadcast(
    const doip_tester_discovery_t *discovery,
    uint32_t address_host_order)
{
    size_t i;

    if (address_host_order == 0xFFFFFFFFu) {
        return 1;
    }
    for (i = 0u; i < discovery->interface_count; ++i) {
        uint32_t host_mask =
            ~discovery->interface_netmasks_host_order[i];
        if ((host_mask > 1u) &&
            (address_host_order ==
                ((discovery->interface_addresses_host_order[i] &
                    discovery->interface_netmasks_host_order[i]) |
                    host_mask))) {
            return 1;
        }
    }
    return 0;
}

static doip_result_t bind_dynamic_request_socket(
    doip_tester_discovery_t *discovery)
{
    const uint32_t port_count =
        (uint32_t)DOIP_TESTER_DISCOVERY_DYNAMIC_PORT_MAX -
        (uint32_t)DOIP_TESTER_DISCOVERY_DYNAMIC_PORT_MIN + 1u;
    struct sockaddr_in bound_address;
    doip_result_t result;
    uint32_t start_port_index;
    uint32_t attempt;

    result = bind_udp_socket(
        request_socket(discovery),
        discovery->bind_address,
        0u,
        &bound_address,
        &discovery->last_socket_error);
    if ((result == DOIP_RESULT_OK) &&
        (ntohs(bound_address.sin_port) >=
            DOIP_TESTER_DISCOVERY_DYNAMIC_PORT_MIN)) {
        discovery->request_source_port = ntohs(bound_address.sin_port);
        return set_socket_nonblocking(
            discovery, request_socket(discovery));
    }

    if (socket_is_valid(discovery->request_socket)) {
        if (closesocket(request_socket(discovery)) == SOCKET_ERROR) {
            record_socket_error(discovery);
            return DOIP_RESULT_UNSUPPORTED;
        }
        discovery->request_socket = (uintptr_t)INVALID_SOCKET;
    }
    result = create_udp_socket(discovery, &discovery->request_socket);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    start_port_index = (uint32_t)(GetTickCount64() % (uint64_t)port_count);
    for (attempt = 0u; attempt < port_count; ++attempt) {
        uint32_t port_index = (start_port_index + attempt) % port_count;
        uint16_t port = (uint16_t)(
            (uint32_t)DOIP_TESTER_DISCOVERY_DYNAMIC_PORT_MIN + port_index);

        result = bind_udp_socket(
            request_socket(discovery),
            discovery->bind_address,
            port,
            NULL,
            &discovery->last_socket_error);
        if (result == DOIP_RESULT_OK) {
            discovery->request_source_port = port;
            discovery->last_socket_error = 0;
            return set_socket_nonblocking(
                discovery, request_socket(discovery));
        }
        if ((discovery->last_socket_error != WSAEADDRINUSE) &&
            (discovery->last_socket_error != WSAEACCES)) {
            return result;
        }
    }
    return DOIP_RESULT_UNSUPPORTED;
}

static doip_result_t encode_request_datagram(
    const doip_tester_discovery_request_t *request,
    uint8_t *datagram,
    size_t datagram_capacity,
    size_t *datagram_size)
{
    doip_header_t header;
    doip_result_t result;
    size_t payload_size;

    if ((request == NULL) || (datagram == NULL) ||
        (datagram_size == NULL) || (datagram_capacity < 8u)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    header.protocol_version =
        DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION;
    header.inverse_protocol_version =
        DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION_INVERSE;

    switch (request->type) {
    case DOIP_TESTER_DISCOVERY_REQUEST_GENERIC:
        header.payload_type =
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST;
        header.payload_length = 0u;
        payload_size = 0u;
        break;
    case DOIP_TESTER_DISCOVERY_REQUEST_EID:
        header.payload_type =
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID;
        header.payload_length = (uint32_t)DOIP_VEHICLE_IDENTITY_EID_SIZE;
        payload_size = DOIP_VEHICLE_IDENTITY_EID_SIZE;
        break;
    case DOIP_TESTER_DISCOVERY_REQUEST_VIN:
        header.payload_type =
            DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN;
        header.payload_length = (uint32_t)DOIP_VEHICLE_IDENTITY_VIN_SIZE;
        payload_size = DOIP_VEHICLE_IDENTITY_VIN_SIZE;
        break;
    default:
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    if (datagram_capacity < 8u + payload_size) {
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }
    result = doip_vehicle_identification_udp_discovery_header_encode(
        &header, datagram, datagram_capacity);
    if (result != DOIP_RESULT_OK) {
        return result;
    }
    if (request->type == DOIP_TESTER_DISCOVERY_REQUEST_EID) {
        result = doip_vehicle_identification_eid_request_encode(
            request->value.eid, datagram + 8u, datagram_capacity - 8u);
    } else if (request->type == DOIP_TESTER_DISCOVERY_REQUEST_VIN) {
        result = doip_vehicle_identification_vin_request_encode(
            request->value.vin, datagram + 8u, datagram_capacity - 8u);
    } else {
        result = doip_vehicle_identification_request_encode(
            datagram + 8u, datagram_capacity - 8u);
    }
    if (result == DOIP_RESULT_OK) {
        *datagram_size = 8u + payload_size;
    }
    return result;
}

static int identity_is_usable(const doip_vehicle_identity_t *identity)
{
    return (doip_vehicle_identity_validate(identity) == DOIP_RESULT_OK) &&
        (doip_vehicle_identity_vin_is_configured(identity) ||
        (doip_vehicle_identity_eid_is_configured(identity) &&
            doip_vehicle_identity_gid_is_configured(identity)));
}

static int identities_are_same_entity(
    const doip_tester_discovered_entity_t *existing,
    uint32_t ipv4_address_host_order,
    const doip_vehicle_identity_t *identity)
{
    int existing_eid_configured =
        doip_vehicle_identity_eid_is_configured(&existing->identity);
    int incoming_eid_configured =
        doip_vehicle_identity_eid_is_configured(identity);

    if (existing->identity.doip_entity_logical_address !=
        identity->doip_entity_logical_address) {
        return 0;
    }

    if (existing_eid_configured != incoming_eid_configured) {
        return 0;
    }
    if (existing_eid_configured) {
        return memcmp(existing->identity.eid, identity->eid,
                DOIP_VEHICLE_IDENTITY_EID_SIZE) == 0;
    }
    if ((existing->ipv4_address_host_order != ipv4_address_host_order) ||
        (existing->ipv4_address_host_order == 0u)) {
        return 0;
    }

    if (doip_vehicle_identity_vin_is_configured(&existing->identity) &&
        doip_vehicle_identity_vin_is_configured(identity)) {
        return memcmp(existing->identity.vin, identity->vin,
                DOIP_VEHICLE_IDENTITY_VIN_SIZE) == 0;
    }
    return 1;
}

static void save_entity(
    doip_tester_discovery_t *discovery,
    uint32_t ipv4_address_host_order,
    uint16_t source_udp_port,
    const doip_vehicle_identity_t *identity,
    uint64_t now_ms)
{
    size_t i;

    for (i = 0u; i < discovery->entity_count; ++i) {
        if (identities_are_same_entity(
                &discovery->entities[i], ipv4_address_host_order, identity)) {
            discovery->entities[i].ipv4_address_host_order =
                ipv4_address_host_order;
            discovery->entities[i].source_udp_port = source_udp_port;
            discovery->entities[i].identity = *identity;
            discovery->entities[i].last_seen_ms = now_ms;
            ++discovery->entities[i].response_count;
            return;
        }
    }

    if (discovery->entity_count >= DOIP_TESTER_DISCOVERY_MAX_ENTITIES) {
        ++discovery->capacity_dropped_count;
        discovery->status = DOIP_TESTER_DISCOVERY_STATUS_CAPACITY_REACHED;
        return;
    }

    discovery->entities[discovery->entity_count].ipv4_address_host_order =
        ipv4_address_host_order;
    discovery->entities[discovery->entity_count].source_udp_port =
        source_udp_port;
    discovery->entities[discovery->entity_count].identity = *identity;
    discovery->entities[discovery->entity_count].last_seen_ms = now_ms;
    discovery->entities[discovery->entity_count].response_count = 1u;
    ++discovery->entity_count;
}

static int parse_response_datagram(
    const uint8_t *datagram,
    size_t datagram_size,
    doip_vehicle_identity_t *identity)
{
    doip_header_t header;
    size_t expected_size;

    if (datagram_size < DOIP_GENERIC_HEADER_SIZE) {
        return 0;
    }
    if (doip_header_decode(datagram, datagram_size, &header) !=
        DOIP_RESULT_OK) {
        return 0;
    }
    if (header.payload_type != DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT) {
        return 0;
    }
    expected_size = DOIP_GENERIC_HEADER_SIZE + (size_t)header.payload_length;
    if ((expected_size != datagram_size) ||
        (header.payload_length !=
            DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE)) {
        return 0;
    }
    if (doip_vehicle_identification_response_decode(
            datagram + DOIP_GENERIC_HEADER_SIZE,
            (size_t)header.payload_length,
            identity) != DOIP_RESULT_OK) {
        return 0;
    }
    return identity_is_usable(identity);
}

static void receive_datagrams(
    doip_tester_discovery_t *discovery,
    SOCKET socket_handle)
{
    uint8_t datagram[DOIP_TESTER_DISCOVERY_DATAGRAM_CAPACITY];

    for (;;) {
        struct sockaddr_in source;
        int source_size = (int)sizeof(source);
        int received;
        doip_vehicle_identity_t identity;
        uint32_t source_address_host_order;

        received = recvfrom(
            socket_handle,
            (char *)datagram,
            (int)sizeof(datagram),
            0,
            (struct sockaddr *)&source,
            &source_size);
        if (received == SOCKET_ERROR) {
            int error = WSAGetLastError();
            if ((error == WSAEWOULDBLOCK) || (error == WSAEINTR)) {
                return;
            }
            if (error == WSAEMSGSIZE) {
                ++discovery->invalid_datagram_count;
                continue;
            }
            discovery->last_socket_error = error;
            discovery->status = DOIP_TESTER_DISCOVERY_STATUS_FAILED;
            return;
        }

        source_address_host_order = (uint32_t)ntohl(source.sin_addr.s_addr);
        if ((source_address_host_order == 0u) ||
            doip_udp_ipv4_source_is_broadcast_or_multicast(
                source_address_host_order,
                discovery->interface_addresses_host_order,
                discovery->interface_netmasks_host_order,
                discovery->interface_count)) {
            ++discovery->ignored_datagram_count;
            continue;
        }

        if (!parse_response_datagram(
                datagram, (size_t)received, &identity)) {
            ++discovery->invalid_datagram_count;
            continue;
        }
        save_entity(
            discovery,
            source_address_host_order,
            ntohs(source.sin_port),
            &identity,
            (uint64_t)GetTickCount64());
    }
}

doip_result_t doip_tester_discovery_init(
    doip_tester_discovery_t *discovery,
    const char *local_bind_ipv4,
    int listen_for_announcements)
{
    WSADATA winsock_data;
    doip_result_t result;
    int startup_result;
    const char *bind_address = (local_bind_ipv4 == NULL)
        ? "0.0.0.0" : local_bind_ipv4;
    size_t address_length;

    if ((discovery == NULL) ||
        ((listen_for_announcements != 0) &&
         (listen_for_announcements != 1))) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    address_length = strlen(bind_address);
    if ((address_length == 0u) ||
        (address_length >= DOIP_TESTER_DISCOVERY_ADDRESS_SIZE)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    (void)memset(discovery, 0, sizeof(*discovery));
    discovery->request_socket = (uintptr_t)INVALID_SOCKET;
    discovery->announcement_socket = (uintptr_t)INVALID_SOCKET;
    (void)memcpy(discovery->bind_address, bind_address, address_length + 1u);
    discovery->announcement_listener_enabled = listen_for_announcements;
    discovery->status = DOIP_TESTER_DISCOVERY_STATUS_IDLE;

    result = doip_udp_ipv4_collect_interfaces(
        discovery->interface_addresses_host_order,
        discovery->interface_netmasks_host_order,
        DOIP_TESTER_DISCOVERY_MAX_INTERFACES,
        &discovery->interface_count,
        &discovery->last_system_error);
    if (result != DOIP_RESULT_OK) {
        return result;
    }
    startup_result = WSAStartup(MAKEWORD(2, 2), &winsock_data);
    if (startup_result != 0) {
        discovery->last_socket_error = startup_result;
        return DOIP_RESULT_UNSUPPORTED;
    }
    discovery->winsock_started = 1;

    result = create_udp_socket(discovery, &discovery->request_socket);
    if (result != DOIP_RESULT_OK) {
        (void)close_sockets(discovery);
        return result;
    }
    result = bind_dynamic_request_socket(discovery);
    if (result != DOIP_RESULT_OK) {
        (void)close_sockets(discovery);
        return result;
    }

    if (listen_for_announcements) {
        result = create_udp_socket(discovery, &discovery->announcement_socket);
        if (result != DOIP_RESULT_OK) {
            (void)close_sockets(discovery);
            return result;
        }
        result = bind_udp_socket(
            announcement_socket(discovery),
            discovery->bind_address,
            DOIP_TESTER_DISCOVERY_UNSOLICITED_PORT,
            NULL,
            &discovery->last_socket_error);
        if (result != DOIP_RESULT_OK) {
            (void)close_sockets(discovery);
            return result;
        }
        result = set_socket_nonblocking(
            discovery, announcement_socket(discovery));
        if (result != DOIP_RESULT_OK) {
            (void)close_sockets(discovery);
            return result;
        }
    }
    return DOIP_RESULT_OK;
}

doip_result_t doip_tester_discovery_run(
    doip_tester_discovery_t *discovery,
    const char *destination_ipv4,
    uint16_t destination_port,
    const doip_tester_discovery_request_t *request)
{
    uint8_t datagram[DOIP_GENERIC_HEADER_SIZE +
        DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    size_t datagram_size = 0u;
    struct sockaddr_in destination;
    doip_result_t result;
    int broadcast_enabled = 0;
    int wait_error = 0;
    uint64_t deadline;
    LONG previous_active;

    if ((discovery == NULL) || (destination_ipv4 == NULL) ||
        (destination_port == 0u) || !is_valid_request(request) ||
        !discovery->winsock_started ||
        !socket_is_valid(discovery->request_socket)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    previous_active = InterlockedCompareExchange(&discovery->run_active, 1, 0);
    if (previous_active != 0) {
        return DOIP_RESULT_UNSUPPORTED;
    }
    InterlockedExchange(&discovery->cancel_requested, 0);
    discovery->status = DOIP_TESTER_DISCOVERY_STATUS_COLLECTING;
    discovery->has_selection = 0;

    (void)memset(&destination, 0, sizeof(destination));
    destination.sin_family = AF_INET;
    destination.sin_port = htons(destination_port);
    if (InetPtonA(AF_INET, destination_ipv4, &destination.sin_addr) != 1) {
        discovery->status = DOIP_TESTER_DISCOVERY_STATUS_FAILED;
        InterlockedExchange(&discovery->run_active, 0);
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    result = encode_request_datagram(
        request, datagram, sizeof(datagram), &datagram_size);
    if (result != DOIP_RESULT_OK) {
        discovery->status = DOIP_TESTER_DISCOVERY_STATUS_FAILED;
        InterlockedExchange(&discovery->run_active, 0);
        return result;
    }

    if (destination_is_broadcast(
            discovery, (uint32_t)ntohl(destination.sin_addr.s_addr))) {
        broadcast_enabled = 1;
        if (setsockopt(
                request_socket(discovery),
                SOL_SOCKET,
                SO_BROADCAST,
                (const char *)&broadcast_enabled,
                (int)sizeof(broadcast_enabled)) == SOCKET_ERROR) {
            record_socket_error(discovery);
            discovery->status = DOIP_TESTER_DISCOVERY_STATUS_FAILED;
            InterlockedExchange(&discovery->run_active, 0);
            return DOIP_RESULT_UNSUPPORTED;
        }
    }

    if (sendto(
            request_socket(discovery),
            (const char *)datagram,
            (int)datagram_size,
            0,
            (const struct sockaddr *)&destination,
            (int)sizeof(destination)) == SOCKET_ERROR) {
        record_socket_error(discovery);
        discovery->status = DOIP_TESTER_DISCOVERY_STATUS_FAILED;
        InterlockedExchange(&discovery->run_active, 0);
        return DOIP_RESULT_UNSUPPORTED;
    }

    deadline = (uint64_t)GetTickCount64() +
        DOIP_TESTER_DISCOVERY_COLLECTION_MS;
    while ((uint64_t)GetTickCount64() < deadline) {
        fd_set read_set;
        struct timeval timeout;
        uint64_t now = (uint64_t)GetTickCount64();
        uint64_t remaining = deadline - now;
        uint32_t slice = (remaining > DOIP_TESTER_DISCOVERY_WAIT_SLICE_MS)
            ? DOIP_TESTER_DISCOVERY_WAIT_SLICE_MS
            : (uint32_t)remaining;
        int selected;

        if (InterlockedCompareExchange(&discovery->cancel_requested, 0, 0) !=
            0) {
            discovery->status = DOIP_TESTER_DISCOVERY_STATUS_CANCELLED;
            InterlockedExchange(&discovery->run_active, 0);
            return DOIP_RESULT_CANCELLED;
        }

        FD_ZERO(&read_set);
        FD_SET(request_socket(discovery), &read_set);
        if (discovery->announcement_listener_enabled &&
            socket_is_valid(discovery->announcement_socket)) {
            FD_SET(announcement_socket(discovery), &read_set);
        }
        timeout.tv_sec = (long)(slice / 1000u);
        timeout.tv_usec = (long)((slice % 1000u) * 1000u);
        selected = select(0, &read_set, NULL, NULL, &timeout);
        if (selected == SOCKET_ERROR) {
            wait_error = WSAGetLastError();
            if (wait_error == WSAEINTR) {
                continue;
            }
            discovery->last_socket_error = wait_error;
            discovery->status = DOIP_TESTER_DISCOVERY_STATUS_FAILED;
            InterlockedExchange(&discovery->run_active, 0);
            return DOIP_RESULT_UNSUPPORTED;
        }
        if (selected == 0) {
            continue;
        }
        if (FD_ISSET(request_socket(discovery), &read_set)) {
            receive_datagrams(discovery, request_socket(discovery));
        }
        if (discovery->announcement_listener_enabled &&
            socket_is_valid(discovery->announcement_socket) &&
            FD_ISSET(announcement_socket(discovery), &read_set)) {
            receive_datagrams(discovery, announcement_socket(discovery));
        }
        if (discovery->status == DOIP_TESTER_DISCOVERY_STATUS_FAILED) {
            InterlockedExchange(&discovery->run_active, 0);
            return DOIP_RESULT_UNSUPPORTED;
        }
    }

    if (discovery->status !=
        DOIP_TESTER_DISCOVERY_STATUS_CAPACITY_REACHED) {
        discovery->status = DOIP_TESTER_DISCOVERY_STATUS_COMPLETED;
    }
    InterlockedExchange(&discovery->run_active, 0);
    return DOIP_RESULT_OK;
}

doip_result_t doip_tester_discovery_cancel(
    doip_tester_discovery_t *discovery)
{
    if (discovery == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (InterlockedCompareExchange(&discovery->run_active, 0, 0) == 0) {
        return DOIP_RESULT_NOT_FOUND;
    }
    InterlockedExchange(&discovery->cancel_requested, 1);
    return DOIP_RESULT_OK;
}

doip_result_t doip_tester_discovery_clear(
    doip_tester_discovery_t *discovery)
{
    if (discovery == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (InterlockedCompareExchange(&discovery->run_active, 0, 0) != 0) {
        return DOIP_RESULT_UNSUPPORTED;
    }
    discovery->entity_count = 0u;
    discovery->has_selection = 0;
    discovery->selected_index = 0u;
    discovery->capacity_dropped_count = 0u;
    discovery->invalid_datagram_count = 0u;
    discovery->ignored_datagram_count = 0u;
    discovery->status = DOIP_TESTER_DISCOVERY_STATUS_IDLE;
    return DOIP_RESULT_OK;
}

static doip_result_t select_unique_index(
    doip_tester_discovery_t *discovery,
    size_t match_count,
    size_t match_index)
{
    if (match_count == 0u) {
        discovery->has_selection = 0;
        return DOIP_RESULT_NOT_FOUND;
    }
    if (match_count > 1u) {
        discovery->has_selection = 0;
        return DOIP_RESULT_AMBIGUOUS;
    }
    discovery->selected_index = match_index;
    discovery->has_selection = 1;
    return DOIP_RESULT_OK;
}

doip_result_t doip_tester_discovery_select_by_index(
    doip_tester_discovery_t *discovery,
    size_t entity_index)
{
    if (discovery == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (entity_index >= discovery->entity_count) {
        discovery->has_selection = 0;
        return DOIP_RESULT_NOT_FOUND;
    }
    discovery->selected_index = entity_index;
    discovery->has_selection = 1;
    return DOIP_RESULT_OK;
}

doip_result_t doip_tester_discovery_select_by_vin(
    doip_tester_discovery_t *discovery,
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE])
{
    size_t count = 0u;
    size_t match_index = 0u;
    size_t i;

    if ((discovery == NULL) || (vin == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    for (i = 0u; i < discovery->entity_count; ++i) {
        if (doip_vehicle_identity_vin_is_configured(
                &discovery->entities[i].identity) &&
            memcmp(discovery->entities[i].identity.vin, vin,
                DOIP_VEHICLE_IDENTITY_VIN_SIZE) == 0) {
            ++count;
            match_index = i;
        }
    }
    return select_unique_index(discovery, count, match_index);
}

doip_result_t doip_tester_discovery_select_by_eid(
    doip_tester_discovery_t *discovery,
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE])
{
    size_t count = 0u;
    size_t match_index = 0u;
    size_t i;

    if ((discovery == NULL) || (eid == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    for (i = 0u; i < discovery->entity_count; ++i) {
        if (doip_vehicle_identity_eid_is_configured(
                &discovery->entities[i].identity) &&
            memcmp(discovery->entities[i].identity.eid, eid,
                DOIP_VEHICLE_IDENTITY_EID_SIZE) == 0) {
            ++count;
            match_index = i;
        }
    }
    return select_unique_index(discovery, count, match_index);
}

doip_result_t doip_tester_discovery_select_by_endpoint(
    doip_tester_discovery_t *discovery,
    uint32_t ipv4_address_host_order,
    uint16_t doip_entity_logical_address)
{
    size_t count = 0u;
    size_t match_index = 0u;
    size_t i;

    if (discovery == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    for (i = 0u; i < discovery->entity_count; ++i) {
        if ((discovery->entities[i].ipv4_address_host_order ==
                ipv4_address_host_order) &&
            (discovery->entities[i].identity.doip_entity_logical_address ==
                doip_entity_logical_address)) {
            ++count;
            match_index = i;
        }
    }
    return select_unique_index(discovery, count, match_index);
}

doip_result_t doip_tester_discovery_get_selected(
    const doip_tester_discovery_t *discovery,
    const doip_tester_discovered_entity_t **entity)
{
    if ((discovery == NULL) || (entity == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (!discovery->has_selection ||
        (discovery->selected_index >= discovery->entity_count)) {
        return DOIP_RESULT_NOT_FOUND;
    }
    *entity = &discovery->entities[discovery->selected_index];
    return DOIP_RESULT_OK;
}

doip_result_t doip_tester_discovery_close(
    doip_tester_discovery_t *discovery)
{
    if (discovery == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (InterlockedCompareExchange(&discovery->run_active, 0, 0) != 0) {
        InterlockedExchange(&discovery->cancel_requested, 1);
        return DOIP_RESULT_UNSUPPORTED;
    }
    return close_sockets(discovery);
}
