#include "doip_tcp_deadline.h"

#include <stdint.h>

#define DOIP_TCP_PAYLOAD_BASE_MS ((uint64_t)2000u)
#define DOIP_TCP_PAYLOAD_PER_KIB_MS ((uint64_t)1000u)

void doip_tcp_deadline_start(
    doip_tcp_deadline_t *deadline,
    uint64_t now_ms,
    uint64_t duration_ms)
{
    if (deadline == NULL) {
        return;
    }

    if (duration_ms > UINT64_MAX - now_ms) {
        deadline->expires_at_ms = UINT64_MAX;
    } else {
        deadline->expires_at_ms = now_ms + duration_ms;
    }
    deadline->active = 1;
}

void doip_tcp_deadline_stop(doip_tcp_deadline_t *deadline)
{
    if (deadline != NULL) {
        deadline->active = 0;
        deadline->expires_at_ms = 0u;
    }
}

uint64_t doip_tcp_payload_budget_ms(uint32_t payload_length)
{
    uint64_t payload_kib;

    if (payload_length == 0u) {
        return 0u;
    }

    payload_kib = ((uint64_t)payload_length + 1023u) / 1024u;
    return DOIP_TCP_PAYLOAD_BASE_MS +
        (payload_kib * DOIP_TCP_PAYLOAD_PER_KIB_MS);
}

int doip_tcp_deadline_is_expired(
    const doip_tcp_deadline_t *deadline,
    uint64_t now_ms)
{
    return (deadline != NULL) &&
        deadline->active &&
        (now_ms >= deadline->expires_at_ms);
}

uint64_t doip_tcp_deadline_remaining_ms(
    const doip_tcp_deadline_t *deadline,
    uint64_t now_ms)
{
    if ((deadline == NULL) ||
        !deadline->active ||
        (now_ms >= deadline->expires_at_ms)) {
        return 0u;
    }

    return deadline->expires_at_ms - now_ms;
}

int doip_tcp_deadline_earliest(
    const doip_tcp_deadline_watch_t *watches,
    size_t watch_count,
    uint64_t now_ms,
    uint64_t *remaining_ms,
    doip_tcp_timeout_reason_t *reason)
{
    uint64_t earliest_remaining_ms = UINT64_MAX;
    size_t watch_index;
    int found = 0;

    if ((watches == NULL) || (remaining_ms == NULL) || (reason == NULL)) {
        return 0;
    }

    *reason = DOIP_TCP_TIMEOUT_NONE;
    *remaining_ms = 0u;
    for (watch_index = 0u; watch_index < watch_count; ++watch_index) {
        uint64_t candidate_remaining_ms;

        if ((watches[watch_index].deadline == NULL) ||
            !watches[watch_index].deadline->active) {
            continue;
        }

        candidate_remaining_ms = doip_tcp_deadline_remaining_ms(
            watches[watch_index].deadline, now_ms);
        if (!found || (candidate_remaining_ms < earliest_remaining_ms)) {
            found = 1;
            earliest_remaining_ms = candidate_remaining_ms;
            *reason = watches[watch_index].reason;
        }
    }

    if (found) {
        *remaining_ms = earliest_remaining_ms;
    }
    return found;
}

doip_tcp_deadline_result_t doip_tcp_deadline_check(
    int stop_requested,
    const doip_tcp_deadline_watch_t *watches,
    size_t watch_count,
    uint64_t now_ms,
    doip_tcp_timeout_reason_t *reason)
{
    uint64_t remaining_ms;
    doip_tcp_timeout_reason_t earliest_reason;

    if (reason != NULL) {
        *reason = DOIP_TCP_TIMEOUT_NONE;
    }
    if (stop_requested) {
        return DOIP_TCP_DEADLINE_STOPPED;
    }
    if (doip_tcp_deadline_earliest(
            watches, watch_count, now_ms, &remaining_ms, &earliest_reason) &&
        (remaining_ms == 0u)) {
        if (reason != NULL) {
            *reason = earliest_reason;
        }
        return DOIP_TCP_DEADLINE_TIMED_OUT;
    }

    return DOIP_TCP_DEADLINE_ACTIVE;
}

void doip_tcp_send_deadlines_start(
    doip_tcp_send_deadlines_t *deadlines,
    uint64_t now_ms,
    uint64_t no_progress_ms,
    uint64_t absolute_ms)
{
    if (deadlines == NULL) {
        return;
    }

    doip_tcp_deadline_start(&deadlines->no_progress, now_ms, no_progress_ms);
    doip_tcp_deadline_start(&deadlines->absolute, now_ms, absolute_ms);
}

void doip_tcp_send_deadlines_record_result(
    doip_tcp_send_deadlines_t *deadlines,
    uint64_t now_ms,
    int send_result,
    uint64_t no_progress_ms)
{
    if ((deadlines != NULL) && (send_result > 0)) {
        doip_tcp_deadline_start(
            &deadlines->no_progress, now_ms, no_progress_ms);
    }
}
