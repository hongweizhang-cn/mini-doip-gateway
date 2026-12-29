#include "doip_udp_schedule.h"

#include <stddef.h>

#include "doip_udp_server.h"

uint32_t doip_udp_schedule_random_wait_ms(uint32_t *state)
{
    uint32_t value;

    if (state == NULL) {
        return 0u;
    }

    value = *state;
    if (value == 0u) {
        value = 0x6D2B79F5u;
    }
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;

    return value % (DOIP_UDP_ANNOUNCE_WAIT_MAX_MS + 1u);
}

doip_result_t doip_udp_announcement_schedule_start(
    doip_udp_announcement_schedule_t *schedule,
    uint64_t now_ms,
    uint32_t initial_wait_ms)
{
    if (schedule == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (initial_wait_ms > DOIP_UDP_ANNOUNCE_WAIT_MAX_MS) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (now_ms > (UINT64_MAX - (uint64_t)initial_wait_ms)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    schedule->deadline_ms = now_ms + (uint64_t)initial_wait_ms;
    schedule->sent_count = 0u;
    schedule->active = 1;
    return DOIP_RESULT_OK;
}

int doip_udp_announcement_schedule_take_due(
    doip_udp_announcement_schedule_t *schedule,
    uint64_t now_ms)
{
    if ((schedule == NULL) || !schedule->active ||
        (now_ms < schedule->deadline_ms)) {
        return 0;
    }

    ++schedule->sent_count;
    if (schedule->sent_count >= DOIP_UDP_ANNOUNCE_COUNT) {
        schedule->active = 0;
    } else {
        schedule->deadline_ms =
            now_ms + (uint64_t)DOIP_UDP_ANNOUNCE_INTERVAL_MS;
    }
    return 1;
}

uint64_t doip_udp_announcement_schedule_wait_ms(
    const doip_udp_announcement_schedule_t *schedule,
    uint64_t now_ms)
{
    if ((schedule == NULL) || !schedule->active ||
        (schedule->deadline_ms <= now_ms)) {
        return 0u;
    }
    return schedule->deadline_ms - now_ms;
}

int doip_udp_ipv4_source_is_broadcast_or_multicast(
    uint32_t source_address_host_order,
    const uint32_t *interface_addresses_host_order,
    const uint32_t *interface_netmasks_host_order,
    size_t interface_count)
{
    size_t i;

    if ((source_address_host_order == 0xFFFFFFFFu) ||
        ((source_address_host_order & 0xF0000000u) == 0xE0000000u)) {
        return 1;
    }

    if ((interface_addresses_host_order == NULL) ||
        (interface_netmasks_host_order == NULL)) {
        return 0;
    }

    for (i = 0u; i < interface_count; ++i) {
        uint32_t host_mask = ~interface_netmasks_host_order[i];

        if (host_mask <= 1u) {
            continue;
        }
        if (source_address_host_order ==
            ((interface_addresses_host_order[i] &
                interface_netmasks_host_order[i]) | host_mask)) {
            return 1;
        }
    }

    return 0;
}

void doip_udp_announcement_destination(
    uint32_t *address_host_order,
    uint16_t *port_host_order)
{
    if (address_host_order != NULL) {
        *address_host_order = 0xFFFFFFFFu;
    }
    if (port_host_order != NULL) {
        *port_host_order = DOIP_UDP_SERVER_DISCOVERY_PORT;
    }
}
