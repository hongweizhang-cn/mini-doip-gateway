#ifndef DOIP_UDP_SCHEDULE_H
#define DOIP_UDP_SCHEDULE_H

#include <stddef.h>
#include <stdint.h>

#include "doip_types.h"

#define DOIP_UDP_ANNOUNCE_WAIT_MAX_MS ((uint32_t)500u)
#define DOIP_UDP_ANNOUNCE_INTERVAL_MS ((uint32_t)500u)
#define DOIP_UDP_ANNOUNCE_COUNT ((uint8_t)3u)

typedef struct {
    uint64_t deadline_ms;
    uint8_t sent_count;
    int active;
} doip_udp_announcement_schedule_t;

uint32_t doip_udp_schedule_random_wait_ms(uint32_t *state);

doip_result_t doip_udp_announcement_schedule_start(
    doip_udp_announcement_schedule_t *schedule,
    uint64_t now_ms,
    uint32_t initial_wait_ms);

int doip_udp_announcement_schedule_take_due(
    doip_udp_announcement_schedule_t *schedule,
    uint64_t now_ms);

uint64_t doip_udp_announcement_schedule_wait_ms(
    const doip_udp_announcement_schedule_t *schedule,
    uint64_t now_ms);

int doip_udp_ipv4_source_is_broadcast_or_multicast(
    uint32_t source_address_host_order,
    const uint32_t *interface_addresses_host_order,
    const uint32_t *interface_netmasks_host_order,
    size_t interface_count);

void doip_udp_announcement_destination(
    uint32_t *address_host_order,
    uint16_t *port_host_order);

#endif /* DOIP_UDP_SCHEDULE_H */
