#ifndef DOIP_TESTER_DISCOVERY_H
#define DOIP_TESTER_DISCOVERY_H

#include <stddef.h>
#include <stdint.h>

#include "doip_types.h"
#include "doip_vehicle_identity.h"

#define DOIP_TESTER_DISCOVERY_ADDRESS_SIZE ((size_t)16u)
#define DOIP_TESTER_DISCOVERY_MAX_ENTITIES ((size_t)32u)
#define DOIP_TESTER_DISCOVERY_MAX_INTERFACES ((size_t)128u)
#define DOIP_TESTER_DISCOVERY_COLLECTION_MS ((uint32_t)2000u)
#define DOIP_TESTER_DISCOVERY_DYNAMIC_PORT_MIN ((uint16_t)49152u)
#define DOIP_TESTER_DISCOVERY_DYNAMIC_PORT_MAX ((uint16_t)65535u)
#define DOIP_TESTER_DISCOVERY_UNSOLICITED_PORT ((uint16_t)13400u)

typedef enum {
    DOIP_TESTER_DISCOVERY_REQUEST_GENERIC = 0,
    DOIP_TESTER_DISCOVERY_REQUEST_EID,
    DOIP_TESTER_DISCOVERY_REQUEST_VIN
} doip_tester_discovery_request_type_t;

typedef struct {
    doip_tester_discovery_request_type_t type;
    union {
        uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
        uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    } value;
} doip_tester_discovery_request_t;

typedef struct {
    uint32_t ipv4_address_host_order;
    uint16_t source_udp_port;
    doip_vehicle_identity_t identity;
    uint64_t last_seen_ms;
    uint32_t response_count;
} doip_tester_discovered_entity_t;

typedef enum {
    DOIP_TESTER_DISCOVERY_STATUS_IDLE = 0,
    DOIP_TESTER_DISCOVERY_STATUS_COLLECTING,
    DOIP_TESTER_DISCOVERY_STATUS_COMPLETED,
    DOIP_TESTER_DISCOVERY_STATUS_CANCELLED,
    DOIP_TESTER_DISCOVERY_STATUS_CAPACITY_REACHED,
    DOIP_TESTER_DISCOVERY_STATUS_FAILED
} doip_tester_discovery_status_t;

/*
 * Windows IPv4 Tester Discovery state. The request socket always uses a
 * dynamic UDP_TEST_EQUIPMENT_REQUEST source port. When enabled, the separate
 * announcement socket listens on UDP_DISCOVERY for unsolicited messages.
 */
typedef struct {
    char bind_address[DOIP_TESTER_DISCOVERY_ADDRESS_SIZE];
    uintptr_t request_socket;
    uintptr_t announcement_socket;
    uint16_t request_source_port;
    int announcement_listener_enabled;
    volatile long cancel_requested;
    volatile long run_active;
    int winsock_started;
    int last_socket_error;
    int last_system_error;
    uint32_t interface_addresses_host_order[
        DOIP_TESTER_DISCOVERY_MAX_INTERFACES];
    uint32_t interface_netmasks_host_order[
        DOIP_TESTER_DISCOVERY_MAX_INTERFACES];
    size_t interface_count;
    doip_tester_discovery_status_t status;
    doip_tester_discovered_entity_t entities[
        DOIP_TESTER_DISCOVERY_MAX_ENTITIES];
    size_t entity_count;
    size_t selected_index;
    int has_selection;
    uint32_t capacity_dropped_count;
    uint32_t invalid_datagram_count;
    uint32_t ignored_datagram_count;
} doip_tester_discovery_t;

doip_result_t doip_tester_discovery_init(
    doip_tester_discovery_t *discovery,
    const char *local_bind_ipv4,
    int listen_for_announcements);

doip_result_t doip_tester_discovery_run(
    doip_tester_discovery_t *discovery,
    const char *destination_ipv4,
    uint16_t destination_port,
    const doip_tester_discovery_request_t *request);

doip_result_t doip_tester_discovery_cancel(
    doip_tester_discovery_t *discovery);

doip_result_t doip_tester_discovery_clear(
    doip_tester_discovery_t *discovery);

doip_result_t doip_tester_discovery_select_by_index(
    doip_tester_discovery_t *discovery,
    size_t entity_index);

doip_result_t doip_tester_discovery_select_by_vin(
    doip_tester_discovery_t *discovery,
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE]);

doip_result_t doip_tester_discovery_select_by_eid(
    doip_tester_discovery_t *discovery,
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE]);

doip_result_t doip_tester_discovery_select_by_endpoint(
    doip_tester_discovery_t *discovery,
    uint32_t ipv4_address_host_order,
    uint16_t doip_entity_logical_address);

doip_result_t doip_tester_discovery_get_selected(
    const doip_tester_discovery_t *discovery,
    const doip_tester_discovered_entity_t **entity);

/*
 * Close both UDP sockets and balance Winsock startup. If run() is active,
 * cancel it and call close() again after run() returns.
 */
doip_result_t doip_tester_discovery_close(
    doip_tester_discovery_t *discovery);

#endif /* DOIP_TESTER_DISCOVERY_H */
