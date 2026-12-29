#ifndef DOIP_TCP_DEADLINE_H
#define DOIP_TCP_DEADLINE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t expires_at_ms;
    int active;
} doip_tcp_deadline_t;

typedef enum {
    DOIP_TCP_TIMEOUT_NONE = 0,
    DOIP_TCP_TIMEOUT_INITIAL_INACTIVITY,
    DOIP_TCP_TIMEOUT_GENERAL_INACTIVITY,
    DOIP_TCP_TIMEOUT_HEADER_RECEIVE,
    DOIP_TCP_TIMEOUT_PAYLOAD_RECEIVE,
    DOIP_TCP_TIMEOUT_SEND_NO_PROGRESS,
    DOIP_TCP_TIMEOUT_SEND_ABSOLUTE
} doip_tcp_timeout_reason_t;

typedef struct {
    const doip_tcp_deadline_t *deadline;
    doip_tcp_timeout_reason_t reason;
} doip_tcp_deadline_watch_t;

typedef enum {
    DOIP_TCP_DEADLINE_ACTIVE = 0,
    DOIP_TCP_DEADLINE_TIMED_OUT,
    DOIP_TCP_DEADLINE_STOPPED
} doip_tcp_deadline_result_t;

typedef struct {
    doip_tcp_deadline_t no_progress;
    doip_tcp_deadline_t absolute;
} doip_tcp_send_deadlines_t;

void doip_tcp_deadline_start(
    doip_tcp_deadline_t *deadline,
    uint64_t now_ms,
    uint64_t duration_ms);

void doip_tcp_deadline_stop(doip_tcp_deadline_t *deadline);

uint64_t doip_tcp_payload_budget_ms(uint32_t payload_length);

int doip_tcp_deadline_is_expired(
    const doip_tcp_deadline_t *deadline,
    uint64_t now_ms);

uint64_t doip_tcp_deadline_remaining_ms(
    const doip_tcp_deadline_t *deadline,
    uint64_t now_ms);

int doip_tcp_deadline_earliest(
    const doip_tcp_deadline_watch_t *watches,
    size_t watch_count,
    uint64_t now_ms,
    uint64_t *remaining_ms,
    doip_tcp_timeout_reason_t *reason);

doip_tcp_deadline_result_t doip_tcp_deadline_check(
    int stop_requested,
    const doip_tcp_deadline_watch_t *watches,
    size_t watch_count,
    uint64_t now_ms,
    doip_tcp_timeout_reason_t *reason);

void doip_tcp_send_deadlines_start(
    doip_tcp_send_deadlines_t *deadlines,
    uint64_t now_ms,
    uint64_t no_progress_ms,
    uint64_t absolute_ms);

void doip_tcp_send_deadlines_record_result(
    doip_tcp_send_deadlines_t *deadlines,
    uint64_t now_ms,
    int send_result,
    uint64_t no_progress_ms);

#endif
