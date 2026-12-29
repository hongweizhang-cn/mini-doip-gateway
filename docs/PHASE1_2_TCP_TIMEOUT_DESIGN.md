# Phase 1.2-C - TCP Communication Timeout Design Assessment

## 1. Scope and Evidence

This document records the Phase 1.2-C design assessment and the subsequent Phase 1.2-D implementation notes. The original assessment was read-only; implementation changes are summarized in Section 12. The review covered:

- [`c-core/src/doip_tcp_server.c`](../c-core/src/doip_tcp_server.c) and [`c-core/include/doip_tcp_server.h`](../c-core/include/doip_tcp_server.h)
- [`c-core/src/doip_tcp_deadline.c`](../c-core/src/doip_tcp_deadline.c) and [`c-core/src/doip_tcp_deadline.h`](../c-core/src/doip_tcp_deadline.h)
- [`c-core/src/doip_tester.c`](../c-core/src/doip_tester.c) and [`c-core/include/doip_tester.h`](../c-core/include/doip_tester.h)
- [`c-core/tests/test_doip_tcp_server.c`](../c-core/tests/test_doip_tcp_server.c), [`c-core/tests/test_doip_tester.c`](../c-core/tests/test_doip_tester.c), and [`c-core/tests/CMakeLists.txt`](../c-core/tests/CMakeLists.txt)
- [`docs/PHASE1_2_TCP_COMMUNICATION_ASSESSMENT.md`](./PHASE1_2_TCP_COMMUNICATION_ASSESSMENT.md), [`docs/PHASE1_1_ROUTING_ACTIVATION_DESIGN.md`](./PHASE1_1_ROUTING_ACTIVATION_DESIGN.md), and [`docs/DOIP_PROJECT_ROADMAP.md`](./DOIP_PROJECT_ROADMAP.md)
- Local ISO 13400-2:2019 PDF, primarily Clause 7.7/Table 12 and Clauses 12.6.1-12.6.3. Other local parts were not needed to determine TCP_DATA timeout requirements.

The Phase 1.2-A/B test changes were preserved. This report does not claim that the project implements all of ISO 13400-2.

## 2. Current Implementation Analysis

### 2.1 Receive Path

The Windows Server retains nonblocking listening/client sockets and `select()`. It uses `GetTickCount64()` for per-connection absolute deadlines. `wait_for_socket()` checks all active deadlines and uses the shorter of the nearest remaining deadline or the 100 ms stop-poll interval, then checks stop/deadline status again after `select()`.

For each message, `process_client_messages()`:

1. Calls `receive_exact()` for the 8-byte Generic Header.
2. Decodes and validates the Header, then rejects Payload Lengths above the fixed 4096-byte local limit.
3. Calls `receive_exact()` for exactly the declared Payload Length.
4. Dispatches the complete message to Gateway Core and sends the response.
5. Starts the next Header read if the connection remains open.

`receive_exact()` still handles short reads and retries `WSAEWOULDBLOCK` / `WSAEINTR`. The active receive limits are:

- Initial Inactivity: 2 seconds from accept until a valid Routing Activation Request is received; partial input does not extend it.
- General Inactivity: 5 minutes, reset after every positive receive/send, including partial transfers.
- Header Completion: 2-second absolute deadline beginning with the first Header byte.
- Payload Completion: `2000 + ceil(payload_length / 1024) * 1000` ms, created after the validated Header; partial Payload does not extend it.
- A zero-length Payload completes the receive stage immediately; it is passed to Gateway Core, which rejects the invalid Routing Activation Request shape. No Payload wait is needed.

### 2.2 Send Path

`send_all()` waits for writability and accumulates positive partial sends. It retries `WSAEWOULDBLOCK` / `WSAEINTR` without refreshing deadlines, fails on a zero-byte send or other socket error, and enforces a 2-second no-progress deadline plus a non-refreshable 5-second absolute deadline. Positive sends refresh no-progress and General Inactivity.

The response currently produced by the Server is only 17 bytes. A TCP client that does not read it will ordinarily not fill the loopback send buffer, so Send deadline behavior is tested with the private helper rather than a timing-sensitive end-to-end stall.

### 2.3 Existing Cleanup and Tester Timeouts

After client processing returns, including on timeout, the Server closes the client socket, calls `doip_gateway_reset_routing_activation()`, and returns to the accept loop unless shutdown was requested. All timeout paths use this existing cleanup sequence.

`doip_tcp_server_request_stop()` sets the stop flag; the run loop checks it before deadlines and after each `select()` result, preserving shutdown precedence at the decision point. `doip_tcp_server_stop()` does not concurrently close the active client while `run()` is active. The existing TCP test exercises stop while a partial Payload is pending.

The Tester has a separate 3-second connect timeout and 5-second total budget for each send or exact-read operation, using `GetTickCount()`. Those client-side budgets do not bound Server resource use and must not be used as evidence that the Server is protected.

## 3. Timeout Requirements and Standards Basis

### 3.1 Standard Requirements

The relevant normative timing requirements are in **ISO 13400-2:2019**:

| Reference | Standard meaning |
|---|---|
| Clause 7.7, Table 12 - `T_TCP_Initial_Inactivity` | 2 s maximum initial inactivity directly after a TCP_DATA socket is established; if Routing Activation has not occurred in that period, the Entity closes the socket. |
| Clause 7.7, Table 12 - `T_TCP_General_Inactivity` | 5 min maximum inactivity on an established TCP_DATA socket, defined in terms of no data received or sent. |
| Clause 12.6.2, REQ 3.DoIP-079 | Implement an individual general inactivity timer for each supported TCP_DATA socket. |
| Clause 12.6.2, REQ 3.DoIP-080 | Start/reset the general timer to its Table 12 value when the socket becomes established and whenever data is received or sent on it. |
| Clause 12.6.2, REQ 3.DoIP-081-082 | Run the general timer while the socket is established; on expiry, close it and reset it to the listen state. |
| Clause 12.6.3, REQ 3.DoIP-083-086 | Maintain an individual initial timer, start it when the socket becomes established, stop it immediately after receipt of a valid Routing Activation Request, and close/reset the socket if it expires. |
| Clause 12.6.1.3, REQ 3.DoIP-127-128 | Add a newly established socket as initialized; after a valid Routing Activation protocol transition, associate the SA, stop the initial timer, and continue with the registered connection state. |

These are TCP_DATA connection inactivity timers. They do **not** define a per-Generic-Header receive timeout, a per-Payload receive timeout, a minimum TCP receive rate, or a generic Server send-progress timeout.

Table 12 also defines `T_TCP_Alive_Check` as 500 ms, but that timer applies to waiting for an Alive Check Response after sending an Alive Check Request. Alive Check is not implemented here; this is not a substitute for a send-progress timeout. The table's `A_DoIP_Diagnostic_Message` response timing is for Diagnostic Message confirmation behavior, not a TCP socket write deadline.

### 3.2 Project Design Decisions and Engineering Recommendations

- **Standard Requirements:** Implement the 2-second initial inactivity timer and 5-minute general inactivity timer with their standard start/reset/stop semantics.
- **Project Design Decisions:** Add bounded receive-stage and send-operation deadlines to protect this project's synchronous single-client loop. These bounds are not ISO 13400-2 requirements.
- **Engineering Recommendations:** Use absolute stage/operation deadlines so partial progress cannot extend a single incomplete operation indefinitely. Keep the 100 ms stop-poll behavior as a responsiveness interval, not as the timeout policy.

## 4. Timeout Semantics

### 4.1 Idle Connection Timeout

Do not implement one new timer that ambiguously starts at accept and is also reset after messages. Model the two standard timers explicitly:

1. **Initial inactivity:** starts when TCP becomes established (accepted), has a 2-second absolute deadline, and is not reset by partial bytes. It stops only after receipt of a valid Routing Activation Request. It therefore bounds pre-activation silence and incomplete initial activation.
2. **General inactivity:** starts when TCP becomes established and is reset whenever bytes are successfully received or sent. It remains active while the socket is established, including after Routing Activation. It is not limited to complete DoIP messages.

The standard requires the general timer to be reset by data activity; therefore, partial Header/Payload bytes count as activity for that timer. The additional absolute receive-stage deadlines below prevent a peer from extending an incomplete message by trickling bytes. Do not reset the initial timer on partial input.

After a valid Routing Activation Request is received, the initial timer stops. The general timer remains active. A complete message does not need a special "message complete" timer reset: its received bytes (and any response bytes sent) already reset the general timer under REQ 3.DoIP-080.

On either standard inactivity timer expiry, close the TCP_DATA socket, reset Gateway Routing Activation context through the existing cleanup path, and return to listening. No DoIP timeout response is defined for this local connection-lifecycle event.

### 4.2 Header Receive Timeout

Use an **absolute 2-second Header completion deadline beginning when the first byte of a new Header is received**. Waiting for the first byte is governed by the initial/general inactivity timer; starting the Header deadline before the first byte would make it indistinguishable from idle timeout and would incorrectly close an otherwise idle active connection after 2 seconds instead of the standard 5 minutes.

Do not restart the Header deadline for each received byte. This prevents a slow client from extending a partial 8-byte Header indefinitely. Before Routing Activation, the effective deadline is the earlier of:

- the fixed initial inactivity deadline from TCP establishment; and
- the Header completion deadline from the first Header byte.

After Routing Activation, the general inactivity timer governs waiting for a first byte, and the 2-second Header deadline governs completion once the Header has begun.

### 4.3 Payload Receive Timeout

After the Header is complete and valid and Payload Length is within the existing 4096-byte limit, use a separate **absolute Payload deadline**. Do not restart it for each partial read. A size-dependent deadline gives a full 4096-byte Payload a reasonable transfer allowance while still preventing a slow-drip client from occupying the Server forever.

Recommended initial project policy:

`payload_budget_ms = 2000 + ceil(payload_length / 1024) * 1000`

This gives a 3-6 second absolute budget for non-empty Payloads of up to 4096 bytes: a 2-second startup allowance plus one second for each started KiB. A maximum-size Payload therefore has four seconds for its size-based transfer allowance. This is an engineering choice, not a standard requirement or a sliding minimum-rate guarantee. The stage budget is still capped by any earlier applicable connection deadline (notably the 2-second initial inactivity deadline before a valid Routing Activation Request).

For Payload Length zero, skip the Payload wait and dispatch the complete Header-only message to Gateway Core immediately; current Gateway validation rejects it. Do not apply a positive minimum receive rate to a zero-length Payload.

### 4.4 Send Progress Timeout

Use both:

- **No-progress deadline:** 2 seconds from send start, then reset only after a positive `send()` result.
- **Absolute send-operation deadline:** 5 seconds from send start, never reset.

The effective send deadline is the earlier of the absolute deadline and `last_positive_send + 2 seconds`. This catches both a fully stalled write and a peer that accepts tiny amounts of data indefinitely. The values are project engineering recommendations, not ISO requirements.

`WSAEWOULDBLOCK`, a `select()` timeout, and `WSAEINTR` do not count as progress and do not move either send deadline. A positive partial send advances the byte offset, updates the no-progress timestamp, and resets the standard general inactivity timer because data was sent. A zero-byte send or other Winsock error fails immediately. After either deadline expires, stop sending, close the client, and use the common cleanup path; do not attempt to continue a partial DoIP Response on a later connection.

### 4.5 Combined Timer Flow

```text
TCP established
  start initial deadline: accept time + 2 s (ISO)
  start general deadline: accept time + 5 min (ISO)
  wait for first byte; general resets on successful receive/send
       |
       +-- initial deadline expires ----------------------> close/reset/listen
       |
       +-- first Header byte
             start absolute Header deadline: +2 s (project)
             partial bytes do not move Header deadline
             |
             +-- Header deadline expires -----------------> close/reset/listen
             |
             +-- valid complete Header
                   length 0: dispatch immediately
                   length >0: start absolute Payload budget (project)
                   |
                   +-- Payload deadline expires ----------> close/reset/listen
                   |
                   +-- complete valid Routing Activation
                         stop initial timer (ISO)
                         retain/reset general timer (ISO)
                         send response with no-progress + absolute limits
                         |
                         +-- send deadline/error ----------> close/reset/listen
                         +-- successful keep-open response -> wait for first byte
                                                               general = +5 min
                         +-- close-after-response ----------> close/reset/listen

General inactivity expiry in any established state ----------> close/reset/listen
Shutdown observed in any wait -------------------------------> common shutdown cleanup
```

`select()` readiness, `WSAEWOULDBLOCK`, and `WSAEINTR` do not restart an absolute stage or operation deadline. They only cause the loop to recompute the remaining time. Positive receive/send progress resets the **general** inactivity timer as required, and positive send progress additionally resets the **send no-progress** timer; it never resets the Header, Payload, or absolute Send deadline.

## 5. Recommended Timeout Configuration

| Timeout | Recommended initial value | Basis | Too short | Too long |
|---|---:|---|---|---|
| Initial inactivity (pre-RA) | 2 s | ISO 13400-2:2019 Table 12 and REQ 3.DoIP-083-086. Start at TCP establishment; do not slide on partial bytes. | May reject a Tester that cannot complete a valid Routing Activation Request promptly after connect. | Extends the period an unregistered client can monopolize the single-client Server. |
| General inactivity | 5 min | ISO 13400-2:2019 Table 12 and REQ 3.DoIP-079-082. Reset on any successfully received or sent data. | May close an intentionally idle but valid active connection earlier than expected. | Retains a fully idle active connection and blocks the next client for longer. |
| Header completion | 2 s from first Header byte | Project policy; 8 bytes are small and the initial timer separately caps the pre-RA phase. | Could reject an unusually delayed local network or heavily loaded host. | Permits longer slow-Header resource occupancy; a sliding timer could be extended indefinitely. |
| Payload completion | `2 s + ceil(length / 1024) s`; 3-6 s for 1-4096 bytes | Project policy; fixed-size buffer and an explicit size-based allowance for the maximum local Payload. Validate under supported Windows/test environments. | Could reject a slow but legitimate diagnostic transport. | Allows an incomplete Payload to occupy the single-client slot longer. |
| Send no-progress | 2 s since last positive send | Project policy; `select()` wait/retry is not progress. | May be sensitive to severe scheduling/resource pressure. | Delays recovery from a client that cannot consume the response. |
| Absolute Send | 5 s per complete Response | Project policy; prevents repeated small positive sends from extending the operation forever. | May reject a heavily delayed but progressing connection. | Allows a response operation to hold the synchronous loop longer. |

The implementation should keep the standard 2-second and 5-minute defaults explicit and separate from the project-specific Header/Payload/Send policies. Do not label the Tester's current 3-second connect or 5-second I/O budgets as Server requirements or as ISO defaults.

Adjust project-specific values only after measuring deterministic integration tests on supported Windows environments. Keep standard timer defaults aligned with Table 12 unless a separately reviewed conformance/profile decision permits otherwise. No timer should be tuned solely to make one test pass.

## 6. Deadline and Clock Strategy

### 6.1 Monotonic Clock

Use Windows `GetTickCount64()` for elapsed-time deadlines. It is monotonic with respect to system uptime and is not changed by wall-clock synchronization or user clock adjustments. It is available for the Windows target level already declared by the Server source (`_WIN32_WINNT` at least `0x0600`) and has sufficient resolution for second-scale policies.

Represent calculated deadlines with a 64-bit unsigned millisecond value. Compute a deadline once at stage start and compare the current monotonic time against it. Avoid `time()`, local/system wall-clock time, or repeated relative countdowns that are reset by loop iterations. `QueryPerformanceCounter()` is an alternative if sub-millisecond precision becomes necessary, but it adds conversion/frequency handling without a demonstrated benefit here.

### 6.2 `select()` Integration

Keep the current nonblocking Winsock sockets. Before every `select()` call:

1. Check the Server stop flag.
2. Read monotonic time and calculate the remaining time to each active deadline.
3. Pass the minimum of those remaining values and the existing 100 ms stop-poll interval to `select()`.
4. After `select()` returns, check the stop flag and monotonic time again before treating readiness as permission to continue.
5. On `WSAEINTR`, retry only after recomputing all remaining deadlines.
6. On readiness followed by `WSAEWOULDBLOCK`, retry without changing absolute deadlines.

This preserves stop responsiveness and makes `select()` a wait primitive rather than the owner of time semantics. Separate internal wait logic can accept the nearest deadline while the listening socket continues to use only the stop-poll interval.

### 6.3 Timer Ownership and Configuration

Maintain timer state per accepted connection, not globally. A small private deadline helper that takes explicit `now_ms` values is sufficient for unit testing arithmetic and expiration precedence; avoid a broad transport abstraction or a public global clock hook.

The implementation keeps all timeout values internal and fixed; no public options initializer, mutable global clock, or test-only production hook was added. The private deadline helper accepts explicit `now_ms` values for deterministic arithmetic/progress tests. Loopback integration covers the standard Initial Inactivity timer and project receive deadlines; General Inactivity uses synthetic-time testing rather than waiting five minutes.

## 7. Connection Cleanup Behavior

Every timeout is a transport/lifecycle termination, not a Routing Activation denial. No Routing Activation Response Code is selected for an idle/partial-frame/send timeout.

Implemented behavior:

- A receive-stage timeout returns a distinct internal timeout result for logging and test diagnostics, then exits `process_client_messages()`.
- A Send timeout returns a send failure result; a partial Response, if any bytes have already been sent, is abandoned by closing the socket.
- The outer Server loop remains the sole owner of accepted-client cleanup: close the client socket exactly once, reset Gateway Routing Activation state exactly once, then return to `accept()` unless shutdown is requested.
- Do not mutate/clear the binding early while the TCP socket is still open. Cleanup follows socket closure, matching the existing ownership flow.
- If shutdown is observed while a timeout is also close to expiring, shutdown takes precedence for result/log classification. Both paths still converge on one cleanup sequence; no second close or state reset is performed.
- A timeout should not make a healthy listening socket fatal. The Server should continue accepting a new client after client timeout cleanup.

## 8. Test Strategy

### 8.1 Determinism

Use the existing Windows loopback integration harness and its Socket/Server ownership helpers. Do not assert TCP packetization or depend on a particular `send()`/`recv()` segmentation. For timer tests, use a generous upper-bound observation window and avoid assertions at a millisecond boundary. Use the private deadline helper with synthetic timestamps for exact "deadline does not slide" and precedence checks.

Keep production timer values fixed and avoid a test-only API. General Inactivity is covered using synthetic time because a five-minute loopback wait is not suitable for this suite. The TCP Server CTest timeout was increased to 45 seconds to accommodate the receive-timeout scenarios.

### 8.2 Test Matrix

| Test | Setup and operation | Expected result | Test form / notes |
|---|---|---|---|
| 1. Idle pre-activation connection | Connect and send no bytes. Observe the socket until a generous upper bound beyond the 2-second initial timer. | Server closes the accepted socket and returns to accept. No DoIP response is sent. | Loopback integration using the standard initial timer. |
| 2. Header receive timeout | On an activated connection, send 3 bytes of a new Header, then stop. | Absolute Header deadline closes the connection; no Gateway dispatch or response for the incomplete frame. | Loopback integration using the 2-second project policy and a broad close-observation window. |
| 3. Payload receive timeout | Send a valid Header declaring a bounded nonzero Payload and then only part of it. | Absolute Payload deadline closes/reset the connection; no partial Request is dispatched. | Loopback integration using the default 3-second budget for the 11-byte Routing Activation Request Payload. |
| 4. Slow partial Header | After activation, send Header bytes at 700 ms intervals, but do not finish the Header before its absolute deadline. | Connection still closes; each byte does not restart the deadline. | Loopback integration plus synthetic-time deadline checks; no packet boundary assumptions. |
| 5. Slow partial Payload | Send a valid bounded Header and drip Payload bytes at 700 ms intervals without completing it. | Payload deadline expires even though data repeatedly resets General Inactivity. | Loopback integration plus synthetic-time size-budget test. |
| 6. Send no-progress timeout | Exercise the send-deadline helper with no positive progress, then with repeated `WSAEWOULDBLOCK`/`WSAEINTR` results. | No-progress deadline is unchanged by non-progress results; timeout terminates send. A positive partial send alone refreshes no-progress, never absolute Send. | Unit/helper test with synthetic clock and controlled result inputs. Current 17-byte loopback Response cannot reliably fill the peer's TCP receive window; do not add a timing-only integration test or test-only production hook. |
| 7. Timeout cleanup | Trigger a receive timeout and observe EOF/reset from the timed-out client. | Client is closed and the Server remains able to accept another connection. | Loopback integration; verify no timeout Response is expected. |
| 8. Different-SA activation after timeout | Activate Tester A with configured SA `0x0E00`, send a partial Header until its absolute timeout closes the connection, then connect Tester B using configured SA `0x0E01`. | A's socket closes; B receives `0x10` for its first activation, proving old Gateway state was cleared. | Loopback integration; General Inactivity itself is not accelerated or waited out. |
| 9. Shutdown while timeout wait is pending | Start an incomplete Header/Payload wait and request Server shutdown well before its deadline; separately unit-test simultaneous-expiry precedence with synthetic time. | Stop is observed within the poll bound, one cleanup occurs, `run()` returns normally, and no new client is serviced. | Loopback plus deadline-helper test; do not synchronize on an exact millisecond race. |

The existing tests already cover stop while a partial Payload is pending, disconnects, and re-accept after several client errors. Future timeout tests should extend these cases rather than build a new network test framework.

## 9. Open Questions

1. **Resolved configuration decision:** Keep timeout values fixed and private; do not add a per-server public options API or test-only hook.
2. **Resolved testing decision:** Use synthetic-time helper tests for the five-minute General timer and Send-stall behavior. Do not wait five minutes or introduce a flaky loopback Send stall.
3. **Engineering follow-up:** Revisit the project-specific Header/Payload/Send budgets only if repeatable measurements on intended deployment targets demonstrate a need. These remain project policies, not ISO requirements.
4. **Scope limitation:** The Server handles Routing Activation but not Alive Check or Diagnostic Messages. Adding those messages and their protocol-specific timing remains separate work.

## 10. Implementation Plan

1. **Completed:** Confirm the standard-vs-project boundary and keep configuration private/fixed.
2. **Completed:** Add private monotonic deadline arithmetic and synthetic-time tests for creation, remaining time, expiry, earliest deadline, Send progress, and shutdown precedence.
3. **Completed:** Implement the per-connection initial (2 s) and general (5 min) inactivity timers; reset General on each positive receive/send.
4. **Completed:** Add absolute Header and size-dependent Payload deadlines with existing fixed buffers, exact reads, and nonblocking sockets.
5. **Completed:** Add Send no-progress and absolute deadlines while preserving immediate handling of non-retryable Winsock errors.
6. **Completed:** Route timeout exits through existing client close/Gateway reset logic and preserve stop-first deadline checks.
7. **Completed:** Add loopback tests for initial idle, partial/slow Header and Payload, timeout cleanup, and different-SA activation after timeout.
8. **Completed:** Run Clean Build, full CTest, three consecutive TCP Server integration runs, and `git diff --check`.

## 11. Summary Recommendation

The implementation follows the two ISO TCP_DATA timer values: initial inactivity is 2 seconds from TCP establishment until receipt of a valid Routing Activation Request, and general inactivity is 5 minutes reset on every successful receive/send. Project-specific absolute stage budgets are 2 seconds for Header completion after its first byte and `2 seconds + 1 second per KiB` for nonempty Payloads up to the existing 4096-byte cap. Send uses a 2-second no-progress limit and 5-second absolute limit. `GetTickCount64()` drives nearest-deadline waits while retaining the 100 ms stop poll and existing single-client cleanup. No public test-configuration API was introduced.

## 12. Implementation Notes

### 12.1 Clock, Deadline Helper, and Server Integration

- `c-core/src/doip_tcp_deadline.c` and its private header provide absolute deadline creation, stop, expiry, remaining-time and earliest-deadline operations. Arithmetic takes explicit `now_ms` input and uses 64-bit millisecond values.
- `doip_tcp_server.c` obtains monotonic time through Windows `GetTickCount64()`. `select()` waits for the smaller of 100 ms and the nearest active deadline; `WSAEINTR`, `WSAEWOULDBLOCK`, and select polling do not restart deadlines.
- Initial and General Inactivity deadlines are maintained per accepted client. Positive partial and complete receives/sends reset General; a complete valid Routing Activation Request stops Initial.
- Header completion begins at its first byte. Payload completion starts after valid Header/length checks and uses the size-derived absolute budget. A zero-length Payload skips the receive wait.
- Send starts both deadlines at the beginning of each response. Positive sends refresh no-progress and General only; the absolute Send deadline remains fixed.
- Timeout exits reuse the existing close-client, reset-Gateway, and return-to-accept cleanup path. No public Server API, timeout options, or clock hook was added.

### 12.2 Implemented Test Coverage and Results

- `test_doip_tcp_deadline` uses synthetic timestamps for creation, remaining time, expiry, saturation, earliest deadline/reason, Payload budget rounding, General/Initial/Stage deadline behavior, positive partial-send progress, non-progress results, immutable absolute Send, and shutdown precedence.
- `test_doip_tcp_server` adds live Initial Inactivity, Header/Payload timeout, slow partial Header/Payload, timeout cleanup, and different-SA reconnection cases. The existing partial-Payload stop test continues to cover shutdown while waiting.
- Clean Build passed (38 build steps). Full CTest passed 11/11 tests. `test_doip_tcp_server` passed three consecutive final standalone runs (13.08 s, 13.03 s, and 13.02 s).

### 12.3 Differences and Remaining Test Limits

- No timeout semantics or configured values differ from the agreed Phase 1.2-D parameters. The implementation uses fixed internal constants, as required; the earlier assessment's optional per-instance timeout configuration is not used.
- General Inactivity's 5-minute behavior is checked with synthetic-time helper tests rather than a five-minute loopback test. Send no-progress/absolute behavior is likewise tested via the helper because a 17-byte Response cannot reliably produce a loopback send stall. No end-to-end Send-stall result is claimed.
- Header/Payload slow-drip integration cases use 700 ms write intervals and broad close-observation windows; exact absolute-deadline arithmetic is separately checked with synthetic time. No TCP packetization assumptions are made.
