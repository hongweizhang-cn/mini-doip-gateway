# Phase 0 - Existing Implementation Review

Review date: 2026-12-27

Scope: All source files, headers, build configuration, tests, documentation, and available Git state in the current `mini-doip-gateway` workspace. This was a read-only review; no source files, headers, tests, or build configuration were modified.

## 1. Executive Summary

The current project is neither a complete DoIP gateway nor a complete DoIP Tester. It is a Windows, single-connection demonstration implementation focused on **Generic Header encoding/decoding and Routing Activation exchange**, with corresponding unit tests and TCP integration tests. The project roadmap is maintained in [DOIP_PROJECT_ROADMAP.md](./DOIP_PROJECT_ROADMAP.md).

- Core conclusion: The project provides basic DoIP message encoding and decoding, fixed-length TCP send/receive, a single-context Routing Activation implementation, and Tester validation.
- Implementation status at the time of this review: the roadmap placed the project in the early foundational implementation stage of Phase 1. This Phase 0 review should not be interpreted as evidence that the broader Phase 1 or V1.0 scope is complete.
- Largest capability gaps: Vehicle Identification, Alive Check, Diagnostic Message/ACK/NACK, multiple TCP connections, receive idle timeout, multi-ECU routing, UDS, and security mechanisms are not implemented.
- Testing: All 10 CTest tests in the existing build directory passed. Coverage primarily includes protocol encoding/decoding, Routing Activation state, and the Windows Winsock flow; these are not ISO compliance tests.
- Architecture: The protocol core and Windows TCP transport are mostly separated at the source level, supporting incremental development. However, the routing object is coupled to single-connection gateway state, so the project does not yet support multi-ECU or multi-connection expansion.

## 2. Repository Structure

### 2.1 Observed Directory Tree

```text
.
├── CMakeLists.txt
├── README.md
├── docs/
│   ├── DOIP_PROJECT_ROADMAP.md
│   ├── PHASE0_IMPLEMENTATION_REVIEW.md
│   ├── PROJECT_INTERVIEW_NOTES.md
│   └── technical-guide/
│       ├── cn/
│       └── en/
├── scripts/
│   └── demo-doip.ps1
├── c-core/
│   ├── CMakeLists.txt
│   ├── include/
│   │   ├── doip_gateway.h
│   │   ├── doip_header.h
│   │   ├── doip_message.h
│   │   ├── doip_payload.h
│   │   ├── doip_payload_type.h
│   │   ├── doip_routing_activation.h
│   │   ├── doip_routing_activation_request.h
│   │   ├── doip_routing_activation_response.h
│   │   ├── doip_routing_activation_state.h
│   │   ├── doip_tcp_server.h
│   │   ├── doip_tester.h
│   └── src/
│   │   ├── doip_gateway.c
│   │   ├── doip_header.c
│   │   ├── doip_message.c
│   │   ├── doip_payload.c
│   │   ├── doip_routing_activation.c
│   │   ├── doip_routing_activation_request.c
│   │   ├── doip_routing_activation_response.c
│   │   ├── doip_routing_activation_state.c
│   │   ├── doip_tcp_server.c
│   │   ├── doip_tcp_server_main.c
│   │   ├── doip_tester.c
│   │   └── doip_tester_main.c
│   └── tests/
│       ├── CMakeLists.txt
│       └── test_doip_*.c
├── python-tests/
└── build/ (existing build artifacts; not a source directory)
```

The `python-tests/` and `test-results` subdirectories are present in the workspace snapshot, but this review found no references to them as CMake test entry points or project feature implementations.

### 2.2 Directory Structure Assessment

- Public interfaces are in `c-core/include/`, implementations are in `c-core/src/`, and tests are in `c-core/tests/`; the boundaries are generally clear.
- Responsibilities are generally separated appropriately across Header, Message, Payload, Routing Activation, Gateway, TCP Server, and Tester.
- No obvious duplicate protocol implementation was found; some lower-level encoding/decoding is reused across the `doip_routing_activation*.c` modules.
- No large source file with heavily mixed responsibilities was identified, although `doip_tcp_server.c` handles socket lifecycle, single-connection I/O, and protocol message processing.
- Independent modules are missing for Vehicle Identification, Alive Check, Diagnostic Message, ECU configuration/routing, UDS, logging, and configuration.
- No clearly unused source file could be identified by filename alone. Some feature headers declare separate modules, but the actual implementation scope must be assessed from the code.

## 3. Current Architecture

The observed call chain is:

```text
Tester -> Winsock TCP -> exact Header/Payload receive
       -> Gateway process_message
       -> Message/Header/Payload decode
       -> Routing Activation Request decode
       -> Routing Activation State
       -> Routing Activation Response encode
       -> Winsock send
```

Evidence:

- Tester send entry points: `doip_tester.c:234`, `doip_tester.c:291`.
- TCP receive entry points: `doip_tcp_server.c:182`, `doip_tcp_server.c:197`, `doip_tcp_server.c:226`.
- Gateway dispatch entry point: `doip_gateway.c:44`.
- The single-thread and single-context constraints are explicitly documented in [doip_gateway.h](../c-core/include/doip_gateway.h) and [doip_tcp_server.h](../c-core/include/doip_tcp_server.h).

## 4. DoIP Protocol Implementation Review

### 4.1 Generic Header

| Feature | Status | Evidence |
|---|---|---|
| 8-byte Header structure and encoding | Implemented | `doip_header.h:10-15` defines the 8-byte layout and fields; `doip_header.c:12-40` encodes Big-Endian |
| 8-byte Header decoding | Implemented | `doip_header.c:42-75` |
| Protocol/Inverse validation | Implemented | `doip_header.c:24-27`, `doip_header.c:57-60`; supports only `0x02/0xFD` |
| Payload Length encoding/decoding | Implemented | `doip_header.c:28-31`, `doip_header.c:64-68` |
| Message length consistency | Implemented | `doip_message.c:50-81` rejects shorter or trailing payload data |
| Payload Type validation | Partially Implemented | Header decoding does not reject unknown Payload Types; the Gateway rejects types other than the supported Routing Activation type |
| Incomplete Header/message | Partially Implemented | TCP uses exact 8-byte and exact payload reads; `doip_message_decode` returns an error when the buffer is insufficient |
| Valid Payload Length range | Partially Implemented | TCP applies a local limit of 4096; core checks for short or excess message data, but has no more complete protocol-level range policy |
| Integer overflow/out-of-bounds risk | Implemented | Existing fixed buffers and bounds checks cover implemented paths; no obvious integer overflow was found |

Risk notes:

- `doip_header_decode()` does not validate Payload Type; it leaves that decision to the upper layer.
- `doip_payload_copy()` copies in a `uint32_t i` loop. Payload length is checked against capacity first, but the upper layer must ensure that the source buffer is at least as large as the declared length. See `doip_payload_copy.c:14-31`.
- `doip_message_decode()` returns `INVALID_LENGTH` when `available_payload_size > decoded_header.payload_length`, which is appropriate for a complete-message view but not for consecutive messages in a TCP stream. The TCP layer first reads each message according to its declared length.

### 4.2 Vehicle Identification

Status: **Not Implemented**.

- `doip_payload_type.h:8-11` defines only Vehicle Identification Request/Response Payload Type constants; corresponding encoding, decoding, response, and UDP implementations are absent.
- A search of `c-core` found no implementation of VIN/EID/GID, Vehicle Announcement, logical address configuration, or discovery flow.
- No related workflow was found in the README or tests.

### 4.3 Routing Activation

| Feature | Status | Evidence |
|---|---|---|
| Request 7-byte codec | Implemented | `doip_routing_activation_request.c:3-34` encode; `:36-68` decode |
| Response 9-byte codec | Implemented | `doip_routing_activation_response.c:3-34` encode; `:36-77` decode |
| State management | Implemented | `doip_routing_activation_state.c:16-53` |
| Repeated request | Implemented | A repeated activation request with the same address succeeds |
| Conflicting Logical Address | Partially Implemented | Preserves the active address and returns a configurable conflict code |
| Activation Type validation | Partially Implemented | Request decoding stores `activation_type`, but state handling does not check the supported range; it accepts the request and decides based on address state |
| Source Logical Address validation | Partially Implemented | Does not check whether the address is valid or authorized; accepts any 16-bit source address |
| Standard response-code coverage | Not Implemented | Full standard response-code policy is not implemented; the conflict code is supplied by configuration |

Evidence:

- Initial and repeated activation: `doip_routing_activation_state.c:16-53`.
- The Gateway supports only the Routing Activation Request Payload Type: `doip_gateway.c:69-78`.
- Requests and responses are limited to the basic 7-byte/9-byte payload forms.

### 4.4 Alive Check

Status: **Not Implemented**.

- No Alive Check Request/Response Payload Types or codecs are present.
- The server has no idle timeout, Alive Check timer, or cleanup for unresponsive connections.
- Routing Activation is reset when TCP disconnects: `doip_tcp_server.c:467-477`.

### 4.5 Diagnostic Message

Status: **Not Implemented**.

- No Diagnostic Message, ACK, or NACK Payload Types were found.
- The Gateway returns `DOIP_RESULT_UNSUPPORTED` for any Payload Type other than Routing Activation Request: `doip_gateway.c:69-78`.
- Source/Target Address validation, Unknown Target handling, error status, and ECU forwarding are not implemented.

### 4.6 Additional DoIP Messages

- Entity Status: **Not Implemented**.
- Diagnostic Power Mode: **Not Implemented**.
- Corresponding Payload Types are not defined in `doip_payload_type.h`.

## 5. TCP/IP Communication Review

### 5.1 TCP Server

| Item | Status | Evidence |
|---|---|---|
| WSAStartup/socket/bind/listen/accept | Implemented | `doip_tcp_server.c:299-401`, `:403-487` |
| Single-client handling | Implemented | `doip_tcp_server.c:403-487` accepts and handles one client synchronously at a time |
| Short-read handling | Implemented | `receive_exact()` receive loop: `doip_tcp_server.c:99-132` |
| Short-send handling | Implemented | `send_all()` send loop: `doip_tcp_server.c:142-177` |
| Staged Header/Payload reads | Implemented | `doip_tcp_server.c:197-230` |
| TCP fragmentation/coalescing | Partially Implemented | Exact reads support fragmentation and consecutive messages, but there is no general stream buffer or arbitrary partial/coalesced-read test |
| Multiple Tester connections | Not Implemented | Handles only one client at a time |
| Idle timeout/Alive Check | Not Implemented | TCP receive has no idle timeout |
| Resource cleanup | Implemented/Mostly | Closes listener, client, and Winsock normally; error paths perform staged cleanup |

The receive logic reads the 8-byte Header first, then reads the declared Payload length; it does not assume that one `recv()` returns a complete message.

Consecutive messages are also handled in a Header/Payload loop. The current implementation has no general receive ring buffer, but it works for this fixed per-message processing flow.

### 5.2 Risks

- The TCP server has no idle timeout for its single client: a client that remains connected without sending data occupies the only connection.
- A protocol error closes the current connection and resumes listening. This is reasonably robust, but there is no DoIP error response or log accounting.
- The listener and client bind only to numeric IPv4 addresses.
- The Winsock Server/Tester are compiled only on Windows; CMake does not build these targets on other platforms.
- No obvious buffer overflow was found; the local payload limit is 4096, and `receive_exact` enforces the exact byte count.

## 6. Multi-ECU Gateway Review

Status: **Not Implemented**.

There is no ECU configuration, ECU registration/lookup, routing table, Target Address routing, ECU response forwarding, or ECU-unavailable handling.

The most accurate descriptions of the current project are:

- **Single-context Routing Activation protocol implementation**
- **Windows Tester-to-Gateway integration demo**
- **Not a complete DoIP Gateway**
- **Not a Multi-ECU Gateway**
- **Not a UDS ECU simulator**

Evidence: The Gateway structure contains only one Routing Activation context and one entity logical address: `doip_gateway.h:10-17`. The TCP server uses one Gateway instance and handles one client at a time: `doip_tcp_server.h:12-26`, `doip_tcp_server.c:403-487`.

## 7. UDS Integration Review

Status: **Not Implemented**.

- There is no UDS Request/Response interface.
- There is no Service Dispatcher, Diagnostic Session, Security Access, Negative Response, DID, DTC, Routine, or ECU reset state.
- No implementation of SIDs `0x10/0x11/0x14/0x19/0x22/0x27/0x28/0x2E/0x31/0x3E/0x34/0x36/0x37` was found in `c-core` source or headers.
- No distinction between simulated data and partially implemented services is needed because the corresponding module does not exist.

## 8. Architecture and Code Quality Review

### 8.1 C99 and Technical Constraints

- The top-level CMake configuration sets C99, `CMAKE_C_STANDARD_REQUIRED ON`, and disables compiler extensions: `CMakeLists.txt:5-7`.
- No C++ or C bitfields were found.
- Fixed-width types are used extensively.
- Network fields are encoded and decoded using explicit shifts and byte arrays.
- The code uses a shared `doip_result_t` enum: `doip_types.h:7-14`.
- The code uses ISO C types and functions.

Compiler warnings:

- Targets with `-Wall -Wextra -Wpedantic` enabled under GCC/Clang include core, TCP, Tester, and all tests.
- The reviewed build used the existing Ninja/MSYS2 GCC configuration, but no complete warning log was produced; CTest does not enable warnings-as-errors.

### 8.2 Code Quality

Positive aspects:

- Input pointer, buffer capacity, and fixed-length checks are generally thorough.
- Several failure paths preserve state and initialize outputs to zero.
- `doip_gateway_process_message` checks output capacity before state processing.
- Resource cleanup is centralized in `release_server_resources()`.
- Tests generally cover null inputs, small buffers, big-endian encoding, state conflicts, and buffer aliasing.

Issues and limitations:

- TCP connection state and the Gateway Routing Activation context are coupled within the object, which is within the current project scope; they will need separation for multiple connections.
- `doip_result_t` lacks distinct error codes for network errors, timeout, and resource exhaustion; network errors are primarily stored in `last_socket_error`.
- Some result enum names describe execution state rather than protocol errors and could be refined as the relevant modules evolve.
- Tests primarily use a handwritten assertion framework with no external test dependencies, which is appropriate for the current project scale.
- There is no configuration file, logging module, or static-analysis configuration.

## 9. Diagnostic Cybersecurity Preliminary Review

| Security Item | Status |
|---|---|
| Basic Routing Activation access control | Not Implemented |
| Tester Logical Address validation/authorization | Partially Implemented (address conflict and duplicate handling only; no authorization list) |
| Target ECU permission checks | Not Implemented |
| Diagnostic request forwarding restrictions | Not Implemented (no diagnostic forwarding) |
| Request rate limiting | Not Implemented |
| Abnormal request logging | Partially Implemented (some console errors, but no security event log) |
| Buffer safety | Not Implemented (no obvious out-of-bounds access found in implemented paths, but no fuzzing/static verification) |
| Untrusted Payload Length protection | Implemented (server limit is 4096; larger payloads are rejected) |
| Connection exhaustion protection | Not Implemented |
| Sensitive-data logging | Unknown / Not Verified (current logs contain no diagnostic data, but no corresponding module was found) |

## 10. Build and Test Review

| Item | Status | Evidence / Result |
|---|---|---|
| Build | Clean Rebuild Not Verified | Existing `build/` uses CMake + Ninja + MSYS2 GCC; no clean rebuild was run during this review. |
| C99 Compliance | Implemented | Top-level CMake sets C99/required/no extensions |
| Unit Tests | Implemented | 8 portable/protocol unit-test targets; 10 CTest tests include 2 Windows integration targets |
| Integration Tests | Partially Implemented | TCP server and Tester tests were run and passed; they primarily use loopback and simulated peers, with no real ECU |
| Test Runner | Implemented | CMake/CTest; 10 tests by default |
| Automation script | Implemented | `scripts/demo-doip.ps1` supports startup, health checks, Tester execution, and cleanup |
| GitHub Actions CI | Not Implemented | No `.github/workflows` directory was found in the workspace |
| Static Analysis | Not Implemented | No static-analysis configuration or tool script was found |
| Robustness/Fuzz | Not Implemented | No fuzz entry point, sanitizer configuration, or separate malformed-input/fuzz suite was found |

Executed:

- `ctest --test-dir build -V`
- Result: 10/10 passed.
- `test_tcp_server` and `test_tester` both passed.
- Test duration was approximately 10.86 seconds.

Not executed:

- Clean rebuild; CTest results from the existing build directory do not constitute clean-build verification.
- Sanitizer, Valgrind, static-analysis, standard fuzz, or real-hardware testing.
- No cleanup or deletion operations were performed during this review.

## 11. Overall Implementation Status

| Module | Feature | Status | Evidence | Remarks |
|---|---|---|---|---|
| DoIP Core | Generic Header | Implemented | `doip_header.c:12-75` | only project version `0x02/0xFD` |
| DoIP Core | Vehicle Identification | Not Implemented | only constants in `doip_payload_type.h:8-11` | no VIN/EID/GID/UDP workflow |
| DoIP Core | Routing Activation | Partially Implemented | request/response/state/gateway | activation type and address authorization incomplete |
| DoIP Core | Alive Check | Not Implemented | no payload or timer | server lacks idle timeout |
| DoIP Core | Diagnostic Message | Not Implemented | gateway rejects unsupported payload | no forwarding |
| DoIP Core | ACK / NACK | Not Implemented | no Diagnostic ACK/NACK payload | no distinct DoIP diagnostic status |
| DoIP Core | Entity Status | Not Implemented | no module or payload type |  |
| DoIP Core | Power Mode | Not Implemented | no module or payload type |  |
| TCP/IP | TCP Server | Implemented | `doip_tcp_server.c:299-487` | Windows/IPv4 only |
| TCP/IP | TCP Connection Management | Partially Implemented | single client, accept/close/reset | no idle timeout or multiple clients |
| TCP/IP | TCP Fragmentation / Coalescing | Partially Implemented | exact header/payload reads | no generalized stream buffer |
| Gateway | ECU Configuration | Not Implemented | no ECU config module |  |
| Gateway | Logical Address Management | Partially Implemented | entity and tester addresses in RA exchange | no ECU table or validation |
| Gateway | Multi-ECU Routing | Not Implemented | no routing table/forwarding |  |
| UDS | Service Dispatcher | Not Implemented | no UDS module |  |
| UDS | Session Management | Not Implemented | no session state |  |
| UDS | Security Access | Not Implemented | no SID `0x27` |  |
| UDS | Diagnostic Services | Not Implemented | no SID implementation |  |
| UDS | ECU Reprogramming | Not Implemented | no `0x34/0x36/0x37` |  |
| Security | Access Control | Not Implemented | no authorization policy | only state conflict behavior |
| Security | Rate Limiting | Not Implemented | no request counting |  |
| Testing | Unit Tests | Implemented | 8 protocol/core test executables | hand-written assertions |
| Testing | Integration Tests | Partially Implemented | TCP server/tester loopback tests | no real ECU or full workflow |
| Testing | Robustness Tests | Partially Implemented | malformed, length and boundary tests | no stream timeout/fuzz suite |
| Testing | Fuzz Testing | Not Implemented | no fuzz entry point |  |
| CI | GitHub Actions | Not Implemented | no `.github/workflows` |  |

## 12. Architecture and Technical Risk Assessment

### 12.1 Critical

No confirmed Critical risks were found.

- Implemented paths use a fixed 4096-byte payload buffer and exact-length checks; no obvious out-of-bounds access or dynamic-allocation error was found.
- This conclusion does not replace fuzzing or sanitizer-based checks for potential issues.

### 12.2 High

1. **Supports only one Tester / one Routing Activation context**
   - Files: `doip_tcp_server.c:403-487`, `doip_gateway.h:10-17`
   - Issue: A new client cannot be accepted until the existing client finishes or disconnects.
   - Impact: The implementation cannot meet the Phase 1 multi-Tester/multi-connection goal, and one slow connection can block subsequent clients.
   - Recommendation: Establish an explicit connection table/connection state first, then extend the accept loop while retaining the current single-connection core as a foundation.

2. **Routing Activation lacks Activation Type and source-address controls**
   - Files: `doip_routing_activation_request.c:36-68`, `doip_routing_activation_state.c:16-53`
   - Issue: The first request can activate using any source address and any Activation Type.
   - Impact: The implementation cannot distinguish valid from invalid activation requests and lacks a foundation for subsequent diagnostic access control.
   - Recommendation: Add address validity, Activation Type, and configuration-policy checks; start with an explicit configuration table rather than introducing a complex standards policy.

3. **No ECU routing or Diagnostic Message routing**
   - File: `doip_gateway.c:69-78`
   - Issue: The Gateway returns `UNSUPPORTED` for all diagnostic targets and payloads.
   - Impact: Core Multi-ECU Gateway functionality cannot be implemented.
   - Recommendation: Add an ECU logical-address table and a minimal diagnostic request/response frame first, then expand incrementally.

### 12.3 Medium

1. **The server has no idle connection timeout**
   - Files: `doip_tcp_server.c:99-132`, `:182-263`
   - Issue: Only a stop request or connection error can end the loop.
   - Impact: The single connection resource may remain occupied indefinitely, affecting Alive Check and fault recovery.
   - Recommendation: Add an idle timeout and Alive Check state to the server, with disconnect-cleanup tests.

2. **Protocol error results are not sufficiently differentiated**
   - File: `doip_types.h:7-14`
   - Issue: There are no distinct timeout, network, resource, routing, or diagnostic errors.
   - Impact: TCP and Gateway callers must rely on a limited enum and Winsock error numbers.
   - Recommendation: Preserve the existing enum and incrementally add explicit network/protocol/business errors or structured error context during Phase 1.

3. **Generic stream-frame handling needs further development**
   - File: `doip_tcp_server.c:182-263`
   - Issue: Repeated exact receives handle basic TCP fragmentation and coalescing, but there is no reusable receive-buffer state.
   - Impact: Adding multi-message and timeout handling later may duplicate logic.
   - Recommendation: Extract a length-bounded stream-frame parser and add focused tests for coalesced and partial frames.

4. **No CI or static analysis**
   - Files/configuration: No root `.github/workflows`; CMake does not configure sanitizers or static analysis.
   - Impact: Regressions may go undetected, and malformed inputs are not continuously checked.
   - Recommendation: Once the protocol robustness module is stable, configure CMake/CTest, compiler warnings, and at least one sanitizer job.

### 12.4 Low

1. `doip_routing_activation_response_decode()` has a special `UNSUPPORTED` branch for length 13 without a clear comment or corresponding protocol scenario; retain it for clarification in tests and reduce special-case magic lengths.
2. Some logs write directly to stdout/stderr, with no configurable log level or structured security events.
3. The response header in `doip_routing_activation.c:45` uses literal `0x02/0xFD`, although these match the Header constants; use the constants consistently to reduce divergence.

## 13. Phase 1 Development Recommendations

### 13.1 Existing Phase 1 Foundation

- Generic Header and complete Message encoding/decoding.
- Basic Routing Activation Request/Response encoding/decoding.
- A single-context Routing Activation state machine.
- Windows single-client TCP server and Tester.
- Short-read/short-write handling.
- Local payload limit and some malformed-message tests.
- C99 CMake + CTest test scaffold.

### 13.2 Work That Can Proceed Directly

- Improve Routing Activation address/type validation.
- Add Routing Activation timeout and duplicate/conflict-policy tests.
- Add generic frame reconstruction and receive timeout handling.
- Add an Entity/ECU logical-address configuration module.
- Add minimal Vehicle Identification and Diagnostic Message implementations.

### 13.3 Small Architectural Adjustments to Make First

Large-scale refactoring is not recommended. Make only the following adjustments:

1. Further decouple single-connection send/receive parsing from server lifecycle using connection/frame helpers.
2. Add a separate ECU/routing table to the Gateway rather than putting ECU addresses and routing state into the Routing Activation state.
3. Preserve compatibility with the existing enum when adding necessary timeout/network/routing categories to `doip_result_t`.

### 13.4 Issues to Address First

1. Routing Activation Activation Type and source-address validation.
2. TCP server connection lifecycle, idle timeout, and multi-connection foundation.
3. Diagnostic payload length, target address, and Unknown Target rules.
4. ECU routing table and request/response association.
5. Standardized tests for malformed headers, oversized payloads, fragmentation/coalescing, and unexpected disconnects.

### 13.5 Recommended Implementation Order

Ordered by dependencies:

1. **Fixed stream buffering and protocol-boundary tests**
   - First address known gaps in coalescing, timeout, and incomplete-frame behavior.
2. **Improve Routing Activation**
   - Activation Type, source address, duplicate/conflict policy, and timeout.
3. **Connection state and resource cleanup**
   - Add a connection object and idle timeout while retaining the current server core.
4. **Minimal Vehicle Identification implementation**
   - Implement selected request/response payloads first; do not expand to broad UDP discovery.
5. **ECU configuration and logical-address table**
   - Provide basic data structures for Diagnostic Message routing.
6. **Diagnostic Message/ACK/NACK**
   - Add source/target/address/payload validation.
7. **Alive Check and multiple Testers**
   - Implement after the basic connection table is stable.
8. **Phase 1 integration tests**
   - Cover Vehicle Identification, RA, diagnostic routing, timeout, disconnect, and invalid target.

Tasks that can be combined:

- TCP server socket lifecycle, short reads, and idle timeout can be combined into one connection-state work package.
- The ECU table and diagnostic routing can be combined into a Gateway routing work package.
- Routing Activation and Vehicle Identification Payload codecs can be combined into one DoIP payload/message encoding work package.

Prerequisites to complete first:

- Robust TCP frame parser.
- Fixed-width ECU address/config data type.
- Routing timeout and error result policy.
- Test helper for client/server loopback.

## 14. Conclusion

The repository has a runnable minimal DoIP loop focused on Routing Activation: Generic Header encoding/decoding, request/response payload encoding/decoding, Gateway state handling, Windows TCP send/receive, and Tester validation. The existing CTest suite reports 10/10 passing.

However, the project has not completed Phase 1. Vehicle Identification, Alive Check, Diagnostic Message/ACK/NACK, Entity Status/Power Mode, multiple clients, multi-ECU routing, UDS, and security are not implemented.

The architecture is generally suitable for incremental expansion. The current protocol-core/Windows-transport boundary is clear; retaining the existing modules and incrementally adding ECU and connection state is preferable to large-scale refactoring. The next phase should first address Routing Activation input validation and TCP stream/timeout/connection state, then add ECU routing and diagnostic messages.
