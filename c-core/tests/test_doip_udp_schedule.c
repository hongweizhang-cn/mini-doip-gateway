#include "doip_udp_schedule.h"

#include <stdio.h>
#include <stdint.h>

#include "doip_udp_server.h"

static int test_random_wait_range(void)
{
    uint32_t state = 0x12345678u;
    unsigned int i;

    for (i = 0u; i < 10000u; ++i) {
        uint32_t wait_ms = doip_udp_schedule_random_wait_ms(&state);
        if (wait_ms > DOIP_UDP_ANNOUNCE_WAIT_MAX_MS) {
            printf("FAIL: random wait outside [0, 500] ms\n");
            return 1;
        }
    }
    if (doip_udp_schedule_random_wait_ms(NULL) != 0u) {
        printf("FAIL: NULL random state handling\n");
        return 1;
    }
    return 0;
}

static int test_announcement_schedule(void)
{
    doip_udp_announcement_schedule_t schedule;

    if (doip_udp_announcement_schedule_start(&schedule, 1000u, 500u) !=
            DOIP_RESULT_OK ||
        schedule.deadline_ms != 1500u ||
        schedule.sent_count != 0u ||
        !schedule.active) {
        printf("FAIL: announcement schedule initialization\n");
        return 1;
    }
    if (doip_udp_announcement_schedule_take_due(&schedule, 1499u) ||
        doip_udp_announcement_schedule_wait_ms(&schedule, 1499u) != 1u) {
        printf("FAIL: initial announcement wait boundary\n");
        return 1;
    }
    if (!doip_udp_announcement_schedule_take_due(&schedule, 1500u) ||
        schedule.sent_count != 1u ||
        schedule.deadline_ms != 2000u ||
        !schedule.active) {
        printf("FAIL: first announcement deadline and count\n");
        return 1;
    }
    if (doip_udp_announcement_schedule_take_due(&schedule, 1999u) ||
        !doip_udp_announcement_schedule_take_due(&schedule, 2000u) ||
        schedule.sent_count != 2u ||
        schedule.deadline_ms != 2500u) {
        printf("FAIL: second announcement interval\n");
        return 1;
    }
    if (!doip_udp_announcement_schedule_take_due(&schedule, 2500u) ||
        schedule.sent_count != 3u ||
        schedule.active ||
        doip_udp_announcement_schedule_take_due(&schedule, 3000u)) {
        printf("FAIL: final announcement count\n");
        return 1;
    }
    if (doip_udp_announcement_schedule_start(&schedule, 0u, 501u) !=
            DOIP_RESULT_INVALID_ARGUMENT ||
        doip_udp_announcement_schedule_start(NULL, 0u, 0u) !=
            DOIP_RESULT_INVALID_ARGUMENT ||
        doip_udp_announcement_schedule_start(
            &schedule, UINT64_MAX, 1u) != DOIP_RESULT_INVALID_ARGUMENT) {
        printf("FAIL: invalid announcement schedule arguments\n");
        return 1;
    }
    return 0;
}

static int test_announcement_destination(void)
{
    uint32_t address = 0u;
    uint16_t port = 0u;

    doip_udp_announcement_destination(&address, &port);
    if ((address != 0xFFFFFFFFu) ||
        (port != DOIP_UDP_SERVER_DISCOVERY_PORT)) {
        printf("FAIL: Announcement destination is not limited broadcast:13400\n");
        return 1;
    }
    doip_udp_announcement_destination(NULL, NULL);
    return 0;
}

static int test_source_address_filter(void)
{
    const uint32_t addresses[] = {
        0xC0A80114u,
        0x0A000001u,
        0xC0A80100u
    };
    const uint32_t netmasks[] = {
        0xFFFFFF00u,
        0xFFFFFFFEu,
        0xFFFFFFFFu
    };

    if (!doip_udp_ipv4_source_is_broadcast_or_multicast(
            0xFFFFFFFFu, addresses, netmasks, 3u) ||
        !doip_udp_ipv4_source_is_broadcast_or_multicast(
            0xE0000001u, addresses, netmasks, 3u) ||
        !doip_udp_ipv4_source_is_broadcast_or_multicast(
            0xC0A801FFu, addresses, netmasks, 3u) ||
        doip_udp_ipv4_source_is_broadcast_or_multicast(
            0xC0A80120u, addresses, netmasks, 3u) ||
        doip_udp_ipv4_source_is_broadcast_or_multicast(
            0x0A000000u, addresses, netmasks, 3u) ||
        doip_udp_ipv4_source_is_broadcast_or_multicast(
            0xC0A80100u, addresses, netmasks, 3u)) {
        printf("FAIL: IPv4 broadcast/multicast source filtering\n");
        return 1;
    }
    if (doip_udp_ipv4_source_is_broadcast_or_multicast(
            0xFFFFFFFFu, NULL, NULL, 0u) != 1 ||
        doip_udp_ipv4_source_is_broadcast_or_multicast(
            0x01020304u, NULL, NULL, 0u) != 0) {
        printf("FAIL: source filtering NULL interface list behavior\n");
        return 1;
    }
    return 0;
}

int main(void)
{
    int failures = 0;

    failures += test_random_wait_range();
    failures += test_announcement_schedule();
    failures += test_announcement_destination();
    failures += test_source_address_filter();

    if (failures != 0) {
        return 1;
    }
    printf("All UDP schedule tests passed.\n");
    return 0;
}
