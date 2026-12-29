#ifndef DOIP_UDP_SERVER_H
#define DOIP_UDP_SERVER_H

#include <stddef.h>
#include <stdint.h>

#include "doip_types.h"
#include "doip_vehicle_identity.h"

#define DOIP_UDP_SERVER_ADDRESS_SIZE ((size_t)16u)
#define DOIP_UDP_SERVER_MAX_PENDING_RESPONSES ((size_t)64u)
#define DOIP_UDP_SERVER_MAX_INTERFACES ((size_t)128u)
#define DOIP_UDP_SERVER_DISCOVERY_PORT ((uint16_t)13400u)

typedef struct {
    uint64_t deadline_ms;
    uint32_t destination_address_host_order;
    uint16_t destination_port_host_order;
} doip_udp_server_pending_response_t;

/*
 * Windows-only IPv4 UDP Discovery endpoint state. The identity is borrowed
 * and must remain valid and unchanged for the server lifetime.
 */
typedef struct {
    char bind_address[DOIP_UDP_SERVER_ADDRESS_SIZE];
    uint16_t configured_port;
    uint16_t bound_port;
    uintptr_t socket_handle;
    volatile long stop_requested;
    volatile long lifecycle_state;
    int winsock_started;
    int last_socket_error;
    int last_system_error;
    const doip_vehicle_identity_t *identity;
    uint32_t interface_addresses_host_order[DOIP_UDP_SERVER_MAX_INTERFACES];
    uint32_t interface_netmasks_host_order[DOIP_UDP_SERVER_MAX_INTERFACES];
    size_t interface_count;
    uint32_t random_state;
    doip_udp_server_pending_response_t pending_responses[
        DOIP_UDP_SERVER_MAX_PENDING_RESPONSES];
    size_t pending_response_count;
    uint64_t announcement_deadline_ms;
    uint8_t announcement_count_sent;
    int announcement_active;
} doip_udp_server_t;

doip_result_t doip_udp_server_init(
    doip_udp_server_t *server,
    const char *bind_address,
    uint16_t port,
    const doip_vehicle_identity_t *identity);

doip_result_t doip_udp_server_start(doip_udp_server_t *server);

/*
 * Run the UDP receive/scheduling loop. It owns socket and Winsock cleanup.
 */
doip_result_t doip_udp_server_run(doip_udp_server_t *server);

doip_result_t doip_udp_server_request_stop(doip_udp_server_t *server);

/*
 * Request shutdown while run is active, or clean up immediately if run has
 * not started. Do not call concurrently with init or start.
 */
doip_result_t doip_udp_server_stop(doip_udp_server_t *server);

#endif /* DOIP_UDP_SERVER_H */
