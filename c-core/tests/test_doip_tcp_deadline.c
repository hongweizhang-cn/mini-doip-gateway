#include <stdint.h>
#include <stdio.h>

#include "doip_tcp_deadline.h"

static int check_condition(const char *test_name, int condition)
{
    if (!condition) {
        printf("FAIL: %s\n", test_name);
        return 1;
    }
    return 0;
}

static int test_deadline_creation_and_expiration(void)
{
    doip_tcp_deadline_t deadline = {0u, 0};
    int failures = 0;

    doip_tcp_deadline_start(&deadline, 100u, 20u);
    failures += check_condition(
        "deadline is active after start", deadline.active != 0);
    failures += check_condition(
        "remaining time before deadline",
        doip_tcp_deadline_remaining_ms(&deadline, 119u) == 1u);
    failures += check_condition(
        "deadline is not expired before target",
        !doip_tcp_deadline_is_expired(&deadline, 119u));
    failures += check_condition(
        "deadline expires at target",
        doip_tcp_deadline_is_expired(&deadline, 120u));
    failures += check_condition(
        "expired deadline has no remaining time",
        doip_tcp_deadline_remaining_ms(&deadline, 120u) == 0u);

    doip_tcp_deadline_stop(&deadline);
    failures += check_condition(
        "stopped deadline is inactive", deadline.active == 0);

    doip_tcp_deadline_start(&deadline, UINT64_MAX - 2u, 10u);
    failures += check_condition(
        "deadline addition saturates",
        deadline.expires_at_ms == UINT64_MAX);
    failures += check_condition(
        "saturated deadline expires at maximum time",
        doip_tcp_deadline_is_expired(&deadline, UINT64_MAX));
    return failures;
}

static int test_earliest_deadline(void)
{
    doip_tcp_deadline_t initial_deadline = {0u, 0};
    doip_tcp_deadline_t general_deadline = {0u, 0};
    doip_tcp_deadline_watch_t watches[2];
    uint64_t remaining_ms = 0u;
    doip_tcp_timeout_reason_t reason = DOIP_TCP_TIMEOUT_NONE;
    int failures = 0;

    doip_tcp_deadline_start(&initial_deadline, 100u, 50u);
    doip_tcp_deadline_start(&general_deadline, 100u, 300000u);
    watches[0].deadline = &general_deadline;
    watches[0].reason = DOIP_TCP_TIMEOUT_GENERAL_INACTIVITY;
    watches[1].deadline = &initial_deadline;
    watches[1].reason = DOIP_TCP_TIMEOUT_INITIAL_INACTIVITY;

    failures += check_condition(
        "earliest active deadline is found",
        doip_tcp_deadline_earliest(
            watches, 2u, 120u, &remaining_ms, &reason));
    failures += check_condition(
        "earliest deadline is selected independent of watch order",
        (remaining_ms == 30u) &&
            (reason == DOIP_TCP_TIMEOUT_INITIAL_INACTIVITY));
    failures += check_condition(
        "earliest deadline reports expiration",
        doip_tcp_deadline_earliest(
            watches, 2u, 150u, &remaining_ms, &reason) &&
            (remaining_ms == 0u) &&
            (reason == DOIP_TCP_TIMEOUT_INITIAL_INACTIVITY));

    doip_tcp_deadline_stop(&initial_deadline);
    failures += check_condition(
        "remaining active deadline is selected",
        doip_tcp_deadline_earliest(
            watches, 2u, 120u, &remaining_ms, &reason) &&
            (remaining_ms == 299980u) &&
            (reason == DOIP_TCP_TIMEOUT_GENERAL_INACTIVITY));
    return failures;
}

static int test_send_deadline_progress(void)
{
    doip_tcp_send_deadlines_t deadlines = {
        {0u, 0},
        {0u, 0}
    };
    uint64_t absolute_expiration;
    int failures = 0;

    doip_tcp_send_deadlines_start(&deadlines, 100u, 2000u, 5000u);
    absolute_expiration = deadlines.absolute.expires_at_ms;

    doip_tcp_send_deadlines_record_result(&deadlines, 500u, -1, 2000u);
    failures += check_condition(
        "WSAEWOULDBLOCK result does not refresh no-progress",
        deadlines.no_progress.expires_at_ms == 2100u);
    doip_tcp_send_deadlines_record_result(&deadlines, 700u, -1, 2000u);
    failures += check_condition(
        "WSAEINTR result does not refresh no-progress",
        deadlines.no_progress.expires_at_ms == 2100u);
    doip_tcp_send_deadlines_record_result(&deadlines, 900u, 0, 2000u);
    failures += check_condition(
        "zero-byte send does not refresh no-progress",
        deadlines.no_progress.expires_at_ms == 2100u);

    doip_tcp_send_deadlines_record_result(&deadlines, 1500u, 3, 2000u);
    failures += check_condition(
        "positive partial send refreshes no-progress",
        deadlines.no_progress.expires_at_ms == 3500u);
    failures += check_condition(
        "positive partial send does not refresh absolute deadline",
        deadlines.absolute.expires_at_ms == absolute_expiration);
    failures += check_condition(
        "absolute deadline still expires independently",
        doip_tcp_deadline_is_expired(
            &deadlines.absolute, absolute_expiration));
    return failures;
}

static int test_connection_and_receive_deadlines(void)
{
    doip_tcp_deadline_t initial_deadline = {0u, 0};
    doip_tcp_deadline_t general_deadline = {0u, 0};
    doip_tcp_deadline_t header_deadline = {0u, 0};
    doip_tcp_deadline_t payload_deadline = {0u, 0};
    int failures = 0;

    doip_tcp_deadline_start(&initial_deadline, 0u, 2000u);
    doip_tcp_deadline_start(&general_deadline, 0u, 300000u);
    doip_tcp_deadline_start(&header_deadline, 100u, 2000u);
    doip_tcp_deadline_start(&payload_deadline, 2000u, 3000u);

    doip_tcp_deadline_start(&general_deadline, 1000u, 300000u);
    failures += check_condition(
        "general inactivity resets on data activity",
        general_deadline.expires_at_ms == 301000u);
    failures += check_condition(
        "general inactivity expires after its reset period",
        doip_tcp_deadline_is_expired(&general_deadline, 301000u));
    failures += check_condition(
        "initial inactivity is not extended by partial input",
        initial_deadline.expires_at_ms == 2000u);
    failures += check_condition(
        "Header deadline is absolute after the first byte",
        header_deadline.expires_at_ms == 2100u);
    failures += check_condition(
        "Header deadline expires without per-byte extension",
        doip_tcp_deadline_is_expired(&header_deadline, 2100u));
    failures += check_condition(
        "zero-length Payload has no receive budget",
        doip_tcp_payload_budget_ms(0u) == 0u);
    failures += check_condition(
        "one KiB Payload has a three-second budget",
        (doip_tcp_payload_budget_ms(1u) == 3000u) &&
            (doip_tcp_payload_budget_ms(1024u) == 3000u));
    failures += check_condition(
        "two-KiB Payload budget includes both bucket boundaries",
        (doip_tcp_payload_budget_ms(1025u) == 4000u) &&
            (doip_tcp_payload_budget_ms(2048u) == 4000u));
    failures += check_condition(
        "three-KiB Payload budget includes both bucket boundaries",
        (doip_tcp_payload_budget_ms(2049u) == 5000u) &&
            (doip_tcp_payload_budget_ms(3072u) == 5000u));
    failures += check_condition(
        "four-KiB Payload budget includes both bucket boundaries",
        (doip_tcp_payload_budget_ms(3073u) == 6000u) &&
            (doip_tcp_payload_budget_ms(4096u) == 6000u));
    doip_tcp_deadline_start(
        &payload_deadline, 2000u, doip_tcp_payload_budget_ms(7u));
    failures += check_condition(
        "Payload deadline uses its size-derived budget",
        payload_deadline.expires_at_ms == 5000u);
    return failures;
}

static int test_shutdown_precedes_timeout(void)
{
    doip_tcp_deadline_t deadline = {0u, 0};
    doip_tcp_deadline_watch_t watch;
    doip_tcp_timeout_reason_t reason = DOIP_TCP_TIMEOUT_NONE;
    int failures = 0;

    doip_tcp_deadline_start(&deadline, 100u, 10u);
    watch.deadline = &deadline;
    watch.reason = DOIP_TCP_TIMEOUT_HEADER_RECEIVE;

    failures += check_condition(
        "shutdown wins when timeout is also expired",
        doip_tcp_deadline_check(1, &watch, 1u, 110u, &reason) ==
            DOIP_TCP_DEADLINE_STOPPED);
    failures += check_condition(
        "shutdown result does not report a timeout",
        reason == DOIP_TCP_TIMEOUT_NONE);
    failures += check_condition(
        "deadline is reported when shutdown is not requested",
        doip_tcp_deadline_check(0, &watch, 1u, 110u, &reason) ==
            DOIP_TCP_DEADLINE_TIMED_OUT);
    failures += check_condition(
        "reported timeout reason is preserved",
        reason == DOIP_TCP_TIMEOUT_HEADER_RECEIVE);
    return failures;
}

int main(void)
{
    int failures = 0;

    failures += test_deadline_creation_and_expiration();
    failures += test_earliest_deadline();
    failures += test_send_deadline_progress();
    failures += test_connection_and_receive_deadlines();
    failures += test_shutdown_precedes_timeout();

    if (failures != 0) {
        printf("%d TCP deadline test(s) failed.\n", failures);
        return 1;
    }

    printf("All test_doip_tcp_deadline tests passed.\n");
    return 0;
}
