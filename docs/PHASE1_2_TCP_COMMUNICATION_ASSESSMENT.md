# Phase 1.2 — TCP Communication Assessment

## 1. Scope and Evidence

This assessment began as a read-only review of the Phase 1.2 TCP path. Follow-up work added the Phase 1.2-A/B stream and disconnect regression tests, then implemented the agreed Phase 1.2-D timeout policy in the Server and added focused deadline and loopback tests. The original modular, single-client architecture and public Server API were retained.

The review covered:

- [`c-core/src/doip_tcp_server.c`](../c-core/src/doip_tcp_server.c) and [`c-core/include/doip_tcp_server.h`](../c-core/include/doip_tcp_server.h)
- [`c-core/src/doip_tcp_deadline.c`](../c-core/src/doip_tcp_deadline.c) and [`c-core/src/doip_tcp_deadline.h`](../c-core/src/doip_tcp_deadline.h)
- [`c-core/src/doip_tester.c`](../c-core/src/doip_tester.c) and [`c-core/include/doip_tester.h`](../c-core/include/doip_tester.h)
- [`c-core/src/doip_header.c`](../c-core/src/doip_header.c), [`c-core/src/doip_message.c`](../c-core/src/doip_message.c), and relevant protocol headers
- [`c-core/tests/test_doip_tcp_server.c`](../c-core/tests/test_doip_tcp_server.c), [`c-core/tests/test_doip_tester.c`](../c-core/tests/test_doip_tester.c), and related codec tests
- Root and C-core CMake configuration
- [`README.md`](../README.md), [`PHASE1_1_ROUTING_ACTIVATION_DESIGN.md`](./PHASE1_1_ROUTING_ACTIVATION_DESIGN.md), and [`DOIP_PROJECT_ROADMAP.md`](./DOIP_PROJECT_ROADMAP.md)

The Phase 1.2-A/B test changes were present before timeout implementation and have been preserved.

## 2. Executive Summary

The existing Server uses a bounded, synchronous, single-client design. It reads exactly the Generic Header size, validates the declared Payload Length against the fixed 4096-byte limit, reads exactly that Payload size, and passes one complete message to Gateway Core. It then loops for the next message on the same connection. `send_all()` similarly loops until all bytes are sent or a transport error/stop condition occurs.

No framing or buffer-overflow defect was identified. Exact reads continue to support TCP fragmentation, and later frame bytes remain available to the next loop iteration. The Server now combines the existing 100 ms stop polling interval with absolute elapsed-time deadlines: ISO TCP_DATA initial/general inactivity timers, a Header completion deadline, a Payload-size-derived completion deadline, and both Send no-progress and absolute deadlines. The polling interval remains a stop responsiveness bound, not a network timeout.

Windows integration tests cover fragmented and consecutive Requests, partial Header/Payload disconnects, invalid Headers, oversized Payload Length, timeout closure, and later reconnects. Back-to-back and small-write cases assert byte-stream processing and ordered Responses, not packet boundaries. Deadline arithmetic, timeout precedence, Payload budgets, and Send progress rules are tested with synthetic monotonic timestamps. The 5-minute General Inactivity timeout and a Server Send stall are not tested by waiting/manufacturing a long loopback stall; these limits and their reset rules are covered through the private deadline helper and implementation review.

The implemented timeout policy and framing tests address the identified single-client reliability gaps. The evidence still does **not** justify multi-client support, worker threads, asynchronous I/O, ring buffers, or a new TCP framework.

## 3. Current TCP Architecture

The CMake project uses C99. Windows-only Server and Tester targets are compiled under `WIN32`; the Server uses Winsock. The Server:

1. Creates a nonblocking IPv4 listening socket and waits with `select()`.
2. Accepts one client and serves it synchronously to completion.
3. Uses nonblocking client sockets and `select()`-based readiness checks.
4. Processes one DoIP frame at a time; it does not accept or service another client while the current client is active.
5. Closes the client socket and resets the Gateway Routing Activation context before returning to `accept()`.

The listen backlog (`SOMAXCONN`) is not multi-client service. A connection may complete at the OS layer and wait in the backlog, but it does not receive DoIP processing while the current client is being served.

The Tester has separate connection and I/O deadlines: a 3-second connection timeout and a 5-second deadline for its send operation and for each exact-read stage. These client-side limits do not protect Server resources from an idle or stalled client.

## 4. Receive and Stream-Framing Analysis

### 4.1 `receive_exact()`

Server `receive_exact()` repeatedly:

- Waits for readability using `wait_for_socket()`.
- Calls nonblocking `recv()` for the remaining byte count.
- Adds positive receive counts until the requested number of bytes is complete.
- Treats `recv() == 0` as peer disconnect.
- Retries `WSAEWOULDBLOCK` and `WSAEINTR`; other Winsock errors return a failure result.

It does not over-read beyond the requested count. The caller first requests 8 bytes for the Generic Header, then requests exactly the declared Payload Length. Bytes for a following DoIP frame remain available for the next iteration of `process_client_messages()`.

### 4.2 Frame Validation and Dispatch

After receiving the 8-byte Header, the Server calls `doip_header_decode()`, which validates the supported protocol-version pair and decodes Payload Type and 32-bit Payload Length in big-endian order. The Server rejects lengths above 4096 before receiving the Payload. Once the full Payload is read, the exact complete-message length is passed to Gateway Core, which decodes the complete message again and applies the Routing Activation policy.

Malformed Headers and oversized declarations cause the current client loop to end without a DoIP error response. A Gateway structural error similarly ends the client loop. Cleanup closes the client and resets Routing Activation state.

### 4.3 Framing Conclusions

- **Generic Header split across sends/receives:** handled by the exact-read loop.
- **Payload split across sends/receives:** handled by the same loop.
- **Header and Payload arriving at different times:** handled because the Server completes the Header stage before beginning the Payload stage.
- **Multiple frames in one TCP stream:** the loop reads one exact frame at a time, then starts another Header read. Back-to-back and small-write integration tests now send two complete frames before reading either Response and verify ordered Responses.
- **TCP packet boundaries:** the application cannot require one `send()` to map to one TCP segment or one `recv()`. Existing tests issue multiple sends with delays, which encourages partial reads but does not guarantee a particular packetization.

No framing defect was confirmed from source inspection. The new tests assert byte-stream framing and do not infer TCP packet boundaries from application writes.

## 5. Send Analysis

Server `send_all()` waits for writability, sends the remaining bytes, and accumulates positive send results until all bytes are written. It retries `WSAEWOULDBLOCK` and `WSAEINTR` without refreshing deadlines. Positive sends refresh General Inactivity and the 2-second no-progress deadline; the 5-second absolute Send deadline never moves. A zero-byte send or another Winsock error is treated as failure. A stop request terminates the send loop.

After a send failure, `process_client_messages()` returns a failure result. The outer client loop closes the socket and resets Routing Activation state. This is a safe cleanup path in the inspected code.

Send no-progress and absolute deadlines now bound Server response writes. Their arithmetic and progress semantics are tested using synthetic timestamps. A hard peer disconnect reaches the existing cleanup path, but no deterministic end-to-end Send stall is claimed because the Server's current Routing Activation Response is only 17 bytes.

Tester-side `send_all()` also handles partial sends and retries interrupted/would-block operations, but its overall operation has a 5-second deadline.

## 6. Timeout Behavior

### 6.1 Implemented Server Behavior

`GetTickCount64()` supplies monotonic millisecond timestamps. Before each `select()`, `wait_for_socket()` checks shutdown and all active deadlines, then waits for the shorter of the nearest remaining deadline or the existing 100 ms stop-poll interval. It checks shutdown and deadlines again after `select()` reports readiness. `WSAEINTR`, `WSAEWOULDBLOCK`, and readiness polling do not restart deadlines.

The active timers are:

- **Initial inactivity:** 2 seconds from accept until a complete Routing Activation Request is received; partial input does not extend it.
- **General inactivity:** 5 minutes from accept and reset after every positive `recv()` or `send()`, including partial transfers.
- **Header completion:** 2 seconds from receipt of the first byte of a new Header; subsequent bytes do not extend it.
- **Payload completion:** `2000 + ceil(payload_length / 1024) * 1000` ms, started after Header validation; partial Payload does not extend it. Zero-length Payload skips the receive wait.
- **Send:** 2-second no-progress and 5-second absolute deadlines; only a positive send refreshes no-progress.

All expirations leave message processing and use the existing client close and Gateway Routing Activation reset path. Shutdown is checked before timeout at the deadline decision point. The initial/general timer values are based on ISO 13400-2:2019 Clause 7.7/Table 12; the Header, Payload, and Send limits are project policy, not ISO requirements.

### 6.2 Tester Behavior

The Tester has explicit bounded connect and I/O waits. Its response reader reads the Generic Header, validates the declared Payload Length against its 4096-byte local limit, requires the Routing Activation Response Payload Length to be exactly 9, then reads that Payload. Fake-peer tests exercise invalid/truncated responses, delayed responses, and Tester timeout handling. Those tests do not establish corresponding Server timeout behavior.

## 7. Connection Lifecycle and Resource Cleanup

The inspected Server lifecycle has one client cleanup path after `process_client_messages()` returns:

- Normal peer disconnect: close client and reset Gateway state.
- Invalid Header, oversized Payload, Gateway error, or receive/send failure: close client and reset Gateway state.
- Routing Activation denial requesting close-after-response: send the complete response, return from the client loop, close client, reset Gateway state.
- Stop requested while waiting for accept or client data: exit the loop, close client/listening sockets, and call `WSACleanup()`.
- Fatal listener readiness/accept error: release socket/Winsock resources and transition to stopped.
- Accepted-client nonblocking setup failure: close that client and continue listening.

The `close_socket()` helper guards against closing an invalid socket and marks the stored handle invalid after closure. Server cleanup releases the client socket, listening socket, and Winsock startup state. The Tester closes its socket and calls `WSACleanup()` through its common cleanup path.

The normal client loop resets Routing Activation state after every completed client session, including failures. Existing integration tests show that the Server continues accepting new clients after malformed or incomplete input and after Routing Activation denials. A sharper test for **active connection disconnect followed by activation from a different configured SA** would better prove that stale state is not inherited: reconnecting with the same SA alone could succeed even if a stale same-SA binding remained.

## 8. Buffer and Payload Safety

- The Server allocates fixed stack buffers sized as `8 + 4096` bytes for input and output; no dynamic allocation is used in this path.
- The Header is decoded from exactly the 8-byte Header buffer before Payload reception.
- Payload Length is checked against 4096 before computing `8 + payload_length` or reading into the input buffer.
- After that check, `complete_message_size` is bounded by 4104; the receive count passed to Winsock is at most 4096 (or 8 for the Header), so the conversion to Winsock's `int` parameter is bounded.
- The Header Payload Length is decoded as `uint32_t`; the comparison occurs before addition to the message size. No integer-overflow path was identified for the fixed 4096-byte limit.
- A declared zero-length Payload leads to a complete Header-only message passed to Gateway Core; the Routing Activation decoder rejects its invalid Request Payload length and the connection is closed.
- The Tester uses a fixed 4096-byte Payload buffer and validates both the maximum and expected 9-byte Response length before receiving the Payload.

The 4096-byte limit is an explicit local resource bound. This review found no concrete reason to change it.

## 9. Test Coverage Matrix

| # | Scenario | Existing coverage | Missing coverage / qualification | Recommended test type | Expected Server behavior |
|---:|---|---|---|---|---|
| 1 | Normal complete DoIP message reception | Windows `test_doip_tcp_server.c` sends a complete Routing Activation exchange and validates the complete Response. | No separate framing unit is needed for this fixed-buffer integration path. | Integration | Return one complete Response; keep or close the client according to the Gateway action. |
| 2 | Generic Header delivered in multiple TCP sends | Existing `send_fragmented_request()` sends the Header as 3 bytes then 5 bytes, with delays. | TCP may coalesce application writes; this does not prove exact packet segmentation. | Integration | Accumulate all 8 Header bytes, then decode. |
| 3 | Payload delivered in multiple TCP sends | Existing helper sends 2 Payload bytes and then the remainder. | As above, packet boundaries are not guaranteed by TCP. | Integration | Accumulate the declared Payload size before dispatch. |
| 4 | Header and Payload delivered separately | Existing helper delays between Header sends and Payload sends; partial Payload timeout tests stop before the declared Payload completes. | The timeout case validates closure; normal complete Header-then-Payload behavior remains covered by the existing exchange tests. | Integration | Retain the connection while waiting for complete input, unless an active deadline expires. |
| 5 | Two DoIP messages delivered consecutively | `test_back_to_back_doip_messages` sends the concatenated complete Routing Activation Requests before reading any Response. It verifies the ordered `0x10` then `0x02` Responses, their Source Addresses, and closure after the conflicting request. | Application writes do not establish TCP packet boundaries; the test asserts stream-level framing only. | Integration | Process both frames in order and return the corresponding Responses without losing the second frame. |
| 6 | Multiple DoIP messages delivered in small chunks | `test_multiple_messages_in_small_writes` sends the concatenated two-Request stream in seven small writes and verifies the ordered `0x10` then `0x02` Responses and final connection closure. | The OS may coalesce writes; the test does not assert how bytes are segmented on the network. | Integration | Reassemble each frame in order; no frame bytes should be skipped or combined incorrectly. |
| 7 | Disconnect during Generic Header reception | Existing Server test sends a 3-byte partial Header and closes the client. | It does not explicitly observe server-side EOF, but subsequent Server use exercises recovery. | Integration | Stop reading that client, close it, reset state, and resume accept service; no Response is expected. |
| 8 | Disconnect during Payload reception | Existing test sends a complete Header plus 2 Payload bytes, then shuts down/closes. | No explicit assertion for all cleanup details on that same socket. | Integration | Treat as disconnect, close/reset the client context, and accept a later client; no Response is expected. |
| 9 | Invalid Generic Header | Existing tests cover unsupported Protocol Version and mismatched inverse version and assert connection closure. | Other malformed Header combinations may be considered if the Header format gains additional validation. | Integration plus Header unit test | Reject before Payload reception; close without a Routing Activation Response. |
| 10 | Oversized Payload Length | Existing test declares 4097 bytes and verifies the connection closes after the Header. | No additional safety gap identified for the fixed 4096 limit. | Integration | Reject before reading the Payload; close the client without allocating more memory. |
| 11 | Pre-activation idle connection | `test_initial_inactivity_timeout` connects without sending data and observes Server closure. | The 2-second initial timer is tested live; the 5-minute General timer is not waited out in integration. | Loopback plus deadline-helper unit test | Initial timeout closes the client and returns the Server to accept. |
| 12 | Incomplete message followed by timeout | `test_header_timeout_and_different_sa_reconnect`, `test_slow_partial_header_timeout`, `test_partial_payload_timeout`, and `test_slow_partial_payload_timeout` exercise absolute receive deadlines and cleanup. | Slow tests use broad close-observation windows; exact no-slide arithmetic is separately checked with synthetic time. | Loopback and deadline-helper unit tests | Close/reset without dispatching incomplete input; later configured SA `0x0E01` receives `0x10` after Tester A's Header timeout. |
| 13 | Send failure or no-progress timeout | Deadline helper tests verify non-progress does not refresh, positive partial send refreshes only no-progress, and absolute Send remains fixed. | The 17-byte Response does not reliably fill a loopback send buffer; no end-to-end Send stall test is attempted. | Deadline-helper unit test | On timeout or unrecoverable error, abandon any partial Response and use common client cleanup. |
| 14 | Routing Activation state cleanup after disconnect | `test_abrupt_disconnect_resets_routing_activation` activates Tester A with configured SA `0x0E00`, performs an abortive TCP close, then reconnects Tester B with configured SA `0x0E01` and verifies Response Code `0x10`. | The TCP test verifies the observable connection lifecycle; Gateway state reset is also covered by state unit tests. | State unit test plus TCP integration | New client starts from inactive state and can activate with its configured SA. |

## 10. Findings by Confidence

### Confirmed Behaviors and Strengths

- Exact Header/Payload reads are appropriate for the fixed, bounded single-client path and account for short reads.
- The Server does not rely on TCP write boundaries and reads only the current frame's declared byte count.
- Payload Length is bounded before any Payload receive, and memory use is fixed.
- `send_all()` handles partial sends, interrupted/would-block outcomes, and transport failure returns.
- Client cleanup closes the socket and resets Routing Activation state on the observed receive/protocol/send exit paths.
- The 100 ms readiness wait makes stop requests responsive; it is not a network timeout.

### Confirmed Behavior and Remaining Validation Limits

- The Server now bounds idle, incomplete Header/Payload, and Send waits under the selected timer policy.
- Five-minute General Inactivity expiry is verified by synthetic-time helper tests rather than a five-minute integration run. A real loopback Send stall is intentionally not forced because the current Response is only 17 bytes.

### Missing Test Coverage

- End-to-end observation of the full 5-minute General Inactivity interval and deterministic Server Send-stall behavior remain intentionally untested; no public test configuration or production test hook was added.

### Potential Risks Requiring Follow-Up

- General Inactivity and Send-stall behavior depend on the helper and production wiring rather than a long-running loopback stall.
- TCP segmentation cannot be asserted from application-level `send()` calls; tests should assert byte-stream behavior, not packet boundaries.
- A send-failure test may be nondeterministic with the current small Response and should not justify a production test hook without evidence.
- The fixed stack footprint is bounded (two 4104-byte buffers per active Server client-processing call); retain this bound when modifying framing.

## 11. Recommended Minimal Changes

1. **Completed:** Added `test_back_to_back_doip_messages` and `test_multiple_messages_in_small_writes`. Both verify two frame Responses in order; the tests use the configured addresses and existing Phase 1.1 behavior (`0x10` for the first activation, then `0x02` for a different SA on the same socket).
2. **Completed:** Added `test_abrupt_disconnect_resets_routing_activation`, which activates with `0x0E00`, uses Winsock abortive close, then reconnects with configured SA `0x0E01` and verifies first-activation success (`0x10`).
3. **Completed:** Documented standard and project timer semantics in the Phase 1.2-C design.
4. **Completed:** Added private monotonic deadline arithmetic and wired the Initial, General, Header, Payload, Send no-progress, and absolute Send limits into the existing Server loop.
5. **Completed:** Added synthetic-time and loopback timeout/cleanup tests, preserving fixed buffers and the current exact-read architecture.
6. **Accepted limitation:** Do not create a test-only API or unreliable loopback send stall. Keep General's five-minute integration wait and Send stall as helper-tested/documented limits.

No multi-client support, worker threads, asynchronous I/O, ring buffer, or unbounded allocation is required by the findings in this assessment.

## 12. Proposed Implementation and Test Sequence

1. **Completed — establish framing regression tests:** Add and run the back-to-back and small-chunk multi-message integration cases using the existing Server test harness.
2. **Completed — strengthen disconnect cleanup evidence:** Add and run the active-client disconnect followed by a different-SA reconnect test.
3. **Completed — agree on timeout semantics:** Use ISO inactivity values and the documented project-specific stage/send budgets.
4. **Completed — implement deadlines:** Keep `receive_exact()` and `send_all()` in the existing synchronous loop; compute waits from absolute monotonic deadlines.
5. **Completed — add timeout and shutdown tests:** Cover pre-activation idle, partial/slow Header and Payload, timeout cleanup/reconnect, stop during a partial receive, and helper-level precedence.
6. **Completed — assess Send testability:** Verify Send deadline arithmetic and progress semantics through deterministic helper tests; do not manufacture a flaky loopback stall.
7. **Completed — run Windows CTest and inspect the diff:** Confirm framing behavior, cleanup, fixed 4096-byte bound, and test timeout limits remain intact.

## 13. Regression Test Follow-Up Results

- Clean Build completed successfully (38 build steps).
- Full CTest passed: 11/11 tests, including the new private deadline unit-test target.
- `test_doip_tcp_server` passed three consecutive final standalone CTest runs (13.08 s, 13.03 s, and 13.02 s).
- The tests use configured Source Addresses `0x0E00` and `0x0E01`, make no assumptions about TCP packet boundaries, and verify initial timeout cleanup followed by a different-SA activation.
- The 5-minute General Inactivity interval is not waited out end-to-end, and no deterministic loopback Send stall is claimed. Synthetic-time tests cover deadline expiration and Send progress rules.

## 14. Out of Scope

- Multi-client service, multiple active Tester connections, worker threads, or asynchronous I/O.
- Ring buffers or dynamic/unbounded Payload storage.
- Changes to the 4096-byte local Payload maximum.
- Routing Activation policy changes from Phase 1.1.
- A new TCP communication framework.
