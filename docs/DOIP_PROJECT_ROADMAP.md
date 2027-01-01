# Mini DoIP Diagnostic Gateway — Project Roadmap

> A lightweight automotive DoIP diagnostic gateway and tester simulator implemented in C99, based on selected functionalities of ISO 13400-2.

**Repository:** `mini-doip-gateway`  
**Language:** C99  
**Protocol:** DoIP (ISO 13400-2)  
**Project Type:** Personal Automotive Ethernet / Vehicle Diagnostics Learning Project

---

## Current Project Status

- **Current Stage:** Phase 0 and the scoped Phase 1.3 Vehicle Discovery work are Completed. Phase 1 remains In Progress; Phase 1.4 and later remain pending.
- **Phase 1.3 Status:** Phase 1.3-A, 1.3-B, 1.3-C, 1.3-D, and 1.3-E are Completed (scoped).
- **Completed Work:** The Phase 0 review is documented in [PHASE0_IMPLEMENTATION_REVIEW.md](./PHASE0_IMPLEMENTATION_REVIEW.md), Phase 1.1 Routing Activation decisions and limitations are documented in [PHASE1_1_ROUTING_ACTIVATION_DESIGN.md](./PHASE1_1_ROUTING_ACTIVATION_DESIGN.md), Phase 1.2 TCP behavior and timeout implementation are recorded in [PHASE1_2_TCP_COMMUNICATION_ASSESSMENT.md](./PHASE1_2_TCP_COMMUNICATION_ASSESSMENT.md) and [PHASE1_2_TCP_TIMEOUT_DESIGN.md](./PHASE1_2_TCP_TIMEOUT_DESIGN.md), Phase 1.3-A is recorded in [PHASE1_3_A_VEHICLE_IDENTITY_DESIGN.md](./PHASE1_3_A_VEHICLE_IDENTITY_DESIGN.md), Phase 1.3-B is recorded in [PHASE1_3_B_VEHICLE_IDENTIFICATION_CODEC_DESIGN.md](./PHASE1_3_B_VEHICLE_IDENTIFICATION_CODEC_DESIGN.md), Phase 1.3-C is recorded in [PHASE1_3_C_GATEWAY_UDP_DISCOVERY_DESIGN.md](./PHASE1_3_C_GATEWAY_UDP_DISCOVERY_DESIGN.md), Phase 1.3-D is recorded in [PHASE1_3_D_TESTER_UDP_DISCOVERY_DESIGN.md](./PHASE1_3_D_TESTER_UDP_DISCOVERY_DESIGN.md), and the final integration review is [PHASE1_3_E_CROSS_PHASE_INTEGRATION_REVIEW.md](./PHASE1_3_E_CROSS_PHASE_INTEGRATION_REVIEW.md). The project has twelve portable/protocol unit-test targets and four Windows integration-test targets.
- **Implementation Baseline:**

  | Area | Status | Existing Capability |
  |---|---|---|
  | Generic Header | Partially Implemented | 8-byte encoding/decoding, Protocol Version and Inverse Version validation, and basic Payload Length encoding/decoding and checks. |
  | Routing Activation | Phase 1.1 Completed (scoped implementation) | Supports Activation Types `0x00` and `0x01`, exact configured client-SA validation, response codes `0x00`, `0x02`, `0x06`, and `0x10`, same-socket/same-SA retries, explicit close-after-response behavior, and disconnect state reset. This is not complete ISO 13400-2 coverage. |
  | TCP Communication | Phase 1.2 Completed (scoped implementation) | Windows Winsock single-client synchronous Server/Tester, byte-stream framing regression coverage, 2 s Initial and 5 min General Inactivity timers, project Header/Payload receive deadlines, and Send no-progress/absolute deadlines. This is not complete ISO 13400-2 coverage. |
  | Build and Tests | Already Implemented | C99, CMake, CTest, twelve portable/protocol unit-test targets, and four Windows integration-test targets. |
  | Vehicle Identity Data Model | Phase 1.3-A Completed | Fixed-size VIN/EID/GID, Gateway-owned logical address, invalidity handling, status validation, and exact VIN/EID matching. |
  | Vehicle Identification and UDP Discovery | Phase 1.3-A/B/C/D/E Completed (scoped) | IPv4 Gateway discovery/announcements, Tester request collection, explicit Entity selection, UDP-to-TCP Routing Activation handoff, and cross-phase integration review are complete. |
  | Alive Check | Not Implemented | No Alive Check messages or timeout handling. |
  | Diagnostic Message / ACK / NACK | Not Implemented | No DoIP diagnostic message transport or acknowledgement handling. |
  | ECU Configuration and Multi-ECU Routing | Not Implemented | No ECU configuration, routing table, or multi-ECU diagnostic routing. |
  | UDS Service Integration | Not Implemented | No UDS service dispatcher or service implementation. |
  | Diagnostic Security and Systematic Fuzzing | Not Implemented | No complete diagnostic security mechanisms or systematic fuzz/security testing. |

- **Latest Verification:** Clean CMake configure and full build passed; full CTest passed 16/16. TCP Server, Gateway UDP Server, Tester, and Tester Discovery integration targets each passed three consecutive repeat runs. `git diff --check` passed. These results validate the selected implementation and tests only; they do not establish complete protocol, security, or ISO conformance.
- **Phase 1.2 Validation Limits:** The 5-minute General Inactivity timer and Server Send-stall deadlines are tested with synthetic-time helper tests, not long or timing-sensitive loopback stalls. No public timeout configuration API or test-only production hook was introduced.
- **Major Remaining Gaps:** Routing Activation Response Code `0x01` capacity rejection and `0x03` cross-socket duplicate-SA handling; complete `A_Vehicle_Discovery_Timer` retry behavior; VIN/GID synchronization procedures; IPv6 discovery; Alive Check; Diagnostic Message/ACK/NACK; ECU Configuration and Routing Table; Multi-ECU Routing; UDS Service Integration; complete diagnostic security mechanisms; and systematic fuzz/security testing.
- **Next Focus:**
  1. Phase 1.4 — ECU Configuration and Routing.
  2. Phase 1.5 — Diagnostic Message Handling.
  3. Phase 1.6 — Alive Check and Additional Messages.
  4. Phase 1.7 — V1.0 Integration Testing.

---

## 1. Project Objectives

The objective of this project is to develop a relatively complete DoIP diagnostic gateway and tester simulator, demonstrating practical knowledge of:

- Automotive Ethernet and DoIP communication.
- TCP-based diagnostic communication.
- DoIP protocol implementation based on ISO 13400-2.
- UDS diagnostic services based on ISO 14229.
- ECU routing and diagnostic communication management.
- Basic automotive diagnostic cybersecurity concepts.
- Embedded C software architecture and engineering practices.

The project is intended to demonstrate practical engineering capabilities in automotive diagnostics, vehicle communication, and embedded software development.

**Scope limitation:** This is an educational implementation of selected protocol functionalities. It does not claim full ISO 13400-2 or ISO 14229 compliance, nor production-level cybersecurity certification.

---

## 2. Development Principles

The following principles apply throughout the project.

### 2.1 Programming Requirements

- Use C99 exclusively.
- Avoid C++ and Python in the project implementation.
- Do not use C bitfields for protocol structures.
- Use fixed-width integer types (`uint8_t`, `uint16_t`, `uint32_t`, etc.).
- Implement network byte order explicitly (Big-Endian).
- Use explicit byte-level encoding and decoding.
- Define a unified result type: `doip_result_t`.
- Keep protocol handling, transport handling, routing, and diagnostic services modular.
- Ensure the implementation is portable across supported development environments.

### 2.2 Engineering Requirements

- Maintain clear module boundaries.
- Keep public interfaces and internal implementation separate.
- Add meaningful error handling.
- Add unit tests for protocol functions.
- Add integration tests for communication workflows.
- Document important design decisions.
- Use Git for version control and maintain meaningful commit messages.

---

# 3. Development Roadmap

## Phase 0 — Existing Implementation Review

**Objective:** Establish the current implementation baseline before expanding functionality.

- **Status:** Completed
- [x] Review the existing repository structure.
- [x] Identify implemented DoIP message types.
- [x] Review Generic Header encoding and decoding.
- [x] Review TCP connection handling.
- [x] Review existing tester simulation functionality.
- [x] Review existing gateway functionality.
- [x] Review error handling and result definitions.
- [x] Identify missing functionality and architectural issues.
- [x] Create an implementation status checklist.

**Deliverable:**
- [x] Existing implementation review: [PHASE0_IMPLEMENTATION_REVIEW.md](./PHASE0_IMPLEMENTATION_REVIEW.md).
- [x] Updated development priorities based on the review.
- [x] Confirmed baseline for Phase 1: the existing build directory's CTest run passed 10/10 tests; a clean rebuild has not been performed.

---

## Phase 1 — DoIP Core Protocol and Gateway (V1.0)

**Objective:** Implement the essential DoIP communication mechanisms and build a functional multi-ECU diagnostic gateway.

**Status:** In Progress. Phases 1.1 and 1.2, and the scoped Phase 1.3 work, are complete; Phases 1.4 through 1.7 remain pending. Existing Generic Header, Routing Activation, and single-client TCP capabilities are a baseline to validate and improve, not features to reimplement from scratch.

### 1.1 Routing Activation Improvements

**Status: Completed**

Completed implementation:

- [x] Validate Activation Type; support `0x00` and `0x01`.
- [x] Validate Tester Source Address against the exact configured client-SA list; unknown/unconfigured SAs receive Response Code `0x00`.
- [x] Reject unsupported Activation Types with Response Code `0x06`; transmit the complete Response before closing the TCP_DATA socket.
- [x] Accept same-socket, same-SA repeated requests with either supported Type, including switching between `0x00` and `0x01`.
- [x] Return `0x02` when a different configured SA is requested on the already activated socket; preserve the existing SA binding until socket cleanup.
- [x] Define centralized Response Code and connection-action policy for implemented scenarios.
- [x] Reset Routing Activation state after disconnection or socket closure.
- [x] Add unit and Windows TCP integration tests for supported/unsupported Types, address policy, repeated/conflicting requests, state reset, Response Codes, and close behavior.
- [x] Defer Response Code `0x04`; no authentication or pending-authentication state is implemented.

**Implementation summary:** The Gateway validates message structure and output capacity, then checks Activation Type, configured SA membership, and current single-socket state. It generates Response Codes `0x00`, `0x02`, `0x06`, and `0x10` for the supported scenarios and explicitly tells the TCP Server whether to keep or close the connection.

**Verification:** Clean Build passed (35 build steps); CTest passed 10/10; `git diff --check` passed. No claim of full ISO 13400-2 compliance is made.

**Known protocol coverage limitations:**

- **Response Code `0x01`** is not generated or end-to-end tested. The synchronous Server does not accept a contender while an active client is being serviced. Activation Type `0x01` is supported; it is a separate field and must not be confused with Response Code `0x01`.
- **Response Code `0x03`** is not generated or end-to-end tested because the current architecture cannot represent two TCP_DATA sockets. It is reserved for the same SA already active on a different socket. A different configured SA on the same socket receives `0x02`.
- Multiple concurrent Tester connections, authentication/`0x04`, TLS, in-vehicle confirmation, inactivity timers, and Alive Check remain unimplemented.

### 1.2 TCP Communication Improvements

**Status: Completed**

Existing baseline:

- Windows Winsock TCP Server and Tester.
- Basic single-client synchronous communication.
- `receive_exact()` handling for TCP short reads.
- `send_all()` handling for TCP short writes.
- Generic Header reception followed by Payload reception based on Payload Length.

Completed work:

- [x] Establish TCP stream handling test coverage before changing the receive architecture.
- [x] Test partial Generic Header reception.
- [x] Test partial Payload reception.
- [x] Test multiple DoIP messages received in one TCP stream, including back-to-back messages and small application writes.
- [x] Implement the standard 2-second Initial and 5-minute General TCP_DATA Inactivity timers.
- [x] Implement project-policy Header Completion, Payload Completion, Send no-progress, and absolute Send deadlines.
- [x] Test timeout cleanup, Server reuse, and different-SA activation after timeout; preserve stop responsiveness.
- [x] Run Clean Build, full CTest, three consecutive TCP Server integration runs, and `git diff --check`.

The 5-minute General Inactivity behavior and Send-stall deadline arithmetic are covered with synthetic-time helper tests rather than long or unreliable loopback tests. No public timeout configuration API or test-only production hook was added. Keep the current single-client architecture; multiple Tester Connections are not a prerequisite for TCP reliability.

**Result:** The existing synchronous TCP path has bounded behavior for partial and coalesced input, timeouts, disconnects, and resource cleanup. This scoped work does not claim complete ISO 13400-2 compliance.

### 1.3 Vehicle Identification

**Status: Completed (scoped)**

#### 1.3-A Vehicle Identity Data Model

**Status: Completed**

- [x] Add fixed-size VIN, EID, GID, and status fields.
- [x] Reuse one Gateway DoIP Entity logical address in the identity model.
- [x] Add initialization, validation, invalidity handling, and exact match helpers.
- [x] Add deterministic unit tests.

#### 1.3-B Vehicle Identification Message Codec

**Status: Completed**

- [x] Implement Vehicle Identification Request, EID/VIN Request, and Table 5 payload codecs.
- [x] Add a UDP Discovery-only default Generic Header version decoder.
- [x] Add codec tests and design documentation.

#### 1.3-C Gateway UDP Discovery and Announcement

**Status: Completed**

- [x] Add an independent IPv4 UDP Discovery endpoint on port 13400.
- [x] Enforce one complete DoIP message per UDP datagram and filter broadcast/multicast source addresses.
- [x] Handle generic, exact EID, and exact VIN Vehicle Identification Requests.
- [x] Send matching Table 5 responses to each requester's source IP and source UDP port.
- [x] Schedule the initial three IPv4 limited-broadcast Announcements with Table 12 wait and interval values.
- [x] Add scheduler unit tests, loopback UDP integration tests, and design documentation.
- [x] Preserve the existing TCP Server and Routing Activation behavior.

#### 1.3-D Tester UDP Discovery

**Status: Completed**

- [x] Send generic, EID, and VIN discovery requests from the Tester using a dynamic UDP source port.
- [x] Collect solicited responses and unsolicited Announcements over the 2 s collection window.
- [x] Store and display multiple discovered Entity records with bounded capacity and duplicate handling.
- [x] Require explicit Entity selection and hand the selected IPv4 address and Logical Address to the existing TCP/Routing Activation flow.
- [x] Add loopback tests for request payloads, response collection, listener behavior, selection, cancellation, and UDP-to-TCP handoff.
- [x] Document standard port/timing references, implementation policy, and limitations.

#### 1.3-E Discovery Integration and Documentation

**Status: Completed**

- [x] Integrate the real Gateway UDP and TCP services with Tester Discovery through explicit Entity selection.
- [x] Review ordinary/default Header versions, payload formats, endpoint rules, identity validation, deduplication, and resource lifecycle against the local ISO 13400-2:2019 document.
- [x] Correct cross-phase defects, document differences and limitations, and update user-facing documentation without claiming full ISO conformance.
- [x] Run a clean CMake configure/build, the complete CTest suite, three repeats of each TCP/UDP integration target, and `git diff --check`.

**Expected Result:** The scoped Tester can discover the simulated Gateway Entity through UDP, collect and explicitly select its identity, and then use the existing TCP Routing Activation flow. Phase 1.3 is complete for this selected scope; this does not claim complete ISO 13400-2 coverage.

### 1.4 ECU Configuration and Routing

**Status: Pending**

- [ ] Define an ECU configuration structure.
- [ ] Manage multiple simulated ECUs.
- [ ] Implement ECU registration.
- [ ] Assign Logical Addresses to ECUs.
- [ ] Implement Logical Address lookup.
- [ ] Implement a diagnostic routing table.
- [ ] Route diagnostic requests to the selected ECU.
- [ ] Forward diagnostic responses to the original tester.
- [ ] Handle unknown ECU addresses.
- [ ] Handle unavailable ECUs.
- [ ] Handle routing errors.
- [ ] Implement basic routing timeout management.

**Expected Result:** One DoIP gateway can manage multiple simulated ECUs and route diagnostic requests to the correct ECU based on Logical Addresses, then forward responses to the original tester.

### 1.5 Diagnostic Message Handling

**Status: Pending**

- [ ] Implement Diagnostic Message encoding and decoding.
- [ ] Implement Diagnostic Message Positive Acknowledgement.
- [ ] Implement Diagnostic Message Negative Acknowledgement.
- [ ] Validate Source Logical Address.
- [ ] Validate Target Logical Address.
- [ ] Validate diagnostic payload length.
- [ ] Handle invalid Diagnostic Messages.
- [ ] Handle unsupported Diagnostic Targets.
- [ ] Forward diagnostic requests through the ECU routing layer.
- [ ] Forward diagnostic responses to the originating tester.

This work package covers DoIP-layer Diagnostic Message transport and acknowledgement behavior. UDS service parsing and processing belong to Phase 2 and are not part of Phase 1.

**Expected Result:** Valid DoIP Diagnostic Messages are acknowledged and routed to the selected ECU; invalid or unsupported targets are handled without unintended forwarding.

### 1.6 Alive Check and Additional Messages

**Status: Pending**

- [ ] Implement Alive Check Request.
- [ ] Implement Alive Check Response.
- [ ] Track tester connection status.
- [ ] Handle Alive Check timeouts.
- [ ] Handle inactive connections.
- [ ] Implement Entity Status Request and Response.
- [ ] Implement Diagnostic Power Mode Information Request and Response.
- [ ] Support relevant status and power mode fields.

**Expected Result:** The gateway can monitor tester connection liveness and respond to supported entity status and diagnostic power mode queries.

### 1.7 V1.0 Integration Testing

**Status: Pending**

- [ ] Test the Vehicle Identification workflow.
- [ ] Test the Routing Activation workflow.
- [ ] Test the Alive Check workflow.
- [ ] Test Diagnostic Message transmission.
- [ ] Test Diagnostic Positive Acknowledgement.
- [ ] Test Diagnostic Negative Acknowledgement.
- [ ] Test communication with multiple ECUs.
- [ ] Test invalid Logical Address handling.
- [ ] Test connection termination.
- [ ] Test timeout scenarios.
- [ ] Test Tester-to-Gateway communication.
- [ ] Test Gateway-to-ECU communication.

**V1.0 Release Criteria:**

These criteria remain release-level acceptance gates. Phase 1.1's scoped Routing Activation implementation does not complete the V1.0 end-to-end workflow; keep the criteria unchecked until their full integration scope is verified in Phase 1.7.

- [ ] Core DoIP communication is functional.
- [ ] Vehicle identification is functional.
- [ ] Routing activation is functional.
- [ ] TCP communication is stable.
- [ ] ECU Configuration and Routing are functional.
- [ ] Multiple simulated ECUs are supported.
- [ ] Diagnostic messages can be routed correctly.
- [ ] Basic integration tests pass.
- [ ] README and architecture documentation are updated.

**Release:** `v1.0.0`

---

## Phase 2 — UDS Integration and Basic Diagnostic Security (V2.0)

**Objective:** Integrate UDS diagnostic services and simulate realistic ECU diagnostic and reprogramming workflows.

**Status:** Pending

### 2.1 UDS Diagnostic Framework

- [ ] Define UDS request and response interfaces.
- [ ] Define diagnostic service dispatch mechanism.
- [ ] Implement ECU diagnostic session management.
- [ ] Implement diagnostic security level management.
- [ ] Implement service availability checks.
- [ ] Implement negative response handling.
- [ ] Implement diagnostic request length validation.
- [ ] Implement sub-function validation.

### 2.2 Basic UDS Services

- [ ] SID `0x10` — DiagnosticSessionControl.
- [ ] SID `0x11` — ECUReset.
- [ ] SID `0x14` — ClearDiagnosticInformation.
- [ ] SID `0x19` — ReadDTCInformation.
- [ ] SID `0x22` — ReadDataByIdentifier.
- [ ] SID `0x27` — SecurityAccess.
- [ ] SID `0x28` — CommunicationControl.
- [ ] SID `0x2E` — WriteDataByIdentifier.
- [ ] SID `0x31` — RoutineControl.
- [ ] SID `0x3E` — TesterPresent.

### 2.3 ECU Simulation

- [ ] Define ECU-specific DID configuration.
- [ ] Define ECU-specific DTC configuration.
- [ ] Support simulated ECU data.
- [ ] Support configurable diagnostic sessions.
- [ ] Support service availability by diagnostic session.
- [ ] Support service restrictions by security level.
- [ ] Implement basic ECU state management.

### 2.4 ECU Reprogramming Simulation

Implement a simplified diagnostic flashing workflow.

- [ ] SID `0x34` — RequestDownload.
- [ ] SID `0x36` — TransferData.
- [ ] SID `0x37` — RequestTransferExit.
- [ ] Implement download session state management.
- [ ] Implement transfer block sequence validation.
- [ ] Implement transfer size validation.
- [ ] Implement transfer failure handling.
- [ ] Implement simulated programming status.
- [ ] Implement basic programming workflow testing.

**Expected result:** A tester can execute a simplified ECU reprogramming workflow through DoIP.

### 2.5 Basic Diagnostic Cybersecurity

Focus on understanding and demonstrating diagnostic access control mechanisms.

- [ ] Implement SecurityAccess (`0x27`) state management.
- [ ] Implement a clearly documented educational Seed-Key simulation.
- [ ] Validate security access before protected operations.
- [ ] Implement diagnostic service access control.
- [ ] Restrict selected diagnostic services by session and security level.
- [ ] Implement basic connection access control.
- [ ] Implement routing access control.
- [ ] Add basic diagnostic request rate limiting.
- [ ] Add security-related event logging.
- [ ] Document security limitations and assumptions.

**Important:** The educational Seed-Key implementation is not a production cryptographic solution. It must not be presented as secure against real attacks.

### 2.6 V2.0 Integration Testing

- [ ] Test diagnostic session transitions.
- [ ] Test service availability restrictions.
- [ ] Test SecurityAccess success and failure.
- [ ] Test unauthorized diagnostic requests.
- [ ] Test DTC reading and clearing.
- [ ] Test DID reading and writing.
- [ ] Test RoutineControl.
- [ ] Test TesterPresent.
- [ ] Test ECU reprogramming workflow.
- [ ] Test invalid transfer sequence.
- [ ] Test download interruption.
- [ ] Test routing access control.

**V2.0 Release Criteria:**

- [ ] UDS diagnostic framework is functional.
- [ ] Selected UDS services are implemented.
- [ ] Multiple ECUs support independent diagnostic states.
- [ ] ECU reprogramming simulation is functional.
- [ ] Basic diagnostic access control is implemented.
- [ ] Integration tests pass.
- [ ] UDS and security documentation is updated.

**Release:** `v2.0.0`

---

## Phase 3 — Engineering Quality, Robustness and Security Testing (V3.0)

**Objective:** Improve software quality, protocol robustness, test coverage, and project presentation to demonstrate professional engineering practices.

**Status:** Pending

### 3.1 Unit Testing

- [ ] Establish a unit testing framework.
- [ ] Test Generic Header encoding and decoding.
- [ ] Test payload encoding and decoding.
- [ ] Test logical address handling.
- [ ] Test routing table operations.
- [ ] Test diagnostic service dispatch.
- [ ] Test UDS session management.
- [ ] Test security access state management.
- [ ] Test error handling.
- [ ] Test boundary conditions.

### 3.2 Integration Testing

- [ ] Create automated tester-to-gateway tests.
- [ ] Create gateway-to-ECU tests.
- [ ] Test multiple tester connections.
- [ ] Test multiple ECU routing.
- [ ] Test complete diagnostic workflows.
- [ ] Test ECU reprogramming workflows.
- [ ] Test connection interruption and recovery.
- [ ] Test timeout and error scenarios.

### 3.3 Protocol Robustness Testing

- [ ] Test incomplete Generic Headers.
- [ ] Test invalid Protocol Version.
- [ ] Test invalid Inverse Protocol Version.
- [ ] Test unsupported Payload Types.
- [ ] Test oversized payload declarations.
- [ ] Test zero-length payloads where applicable.
- [ ] Test malformed diagnostic messages.
- [ ] Test invalid logical addresses.
- [ ] Test TCP fragmentation.
- [ ] Test TCP coalescing.
- [ ] Test unexpected connection termination.

### 3.4 Fuzz Testing

- [ ] Design a protocol fuzz testing entry point.
- [ ] Generate malformed DoIP Generic Headers.
- [ ] Generate invalid payload lengths.
- [ ] Generate random Payload Types.
- [ ] Generate malformed diagnostic payloads.
- [ ] Test boundary values.
- [ ] Check for crashes and memory corruption.
- [ ] Document discovered issues and fixes.

### 3.5 Memory and Code Quality

- [ ] Review memory allocation and deallocation.
- [ ] Check buffer boundary handling.
- [ ] Check integer overflow risks.
- [ ] Check resource cleanup.
- [ ] Review pointer usage.
- [ ] Enable compiler warnings.
- [ ] Resolve important compiler warnings.
- [ ] Run static analysis where available.
- [ ] Run memory analysis tools where available.

### 3.6 Logging and Configuration

- [ ] Implement configurable logging levels.
- [ ] Add DoIP communication logs.
- [ ] Add diagnostic request and response logs.
- [ ] Add routing activity logs.
- [ ] Add connection lifecycle logs.
- [ ] Add error and security event logs.
- [ ] Implement external configuration files where appropriate.
- [ ] Separate configuration from source code.

### 3.7 Continuous Integration

- [ ] Create GitHub Actions workflow.
- [ ] Configure C99 compilation.
- [ ] Configure automated unit tests.
- [ ] Configure automated integration tests.
- [ ] Configure compiler warning checks.
- [ ] Configure static analysis where available.
- [ ] Ensure CI runs on every pull request or push.

### 3.8 V3.0 Release Criteria

- [ ] Automated unit tests pass.
- [ ] Integration tests pass.
- [ ] Protocol robustness tests pass.
- [ ] Fuzz testing has been performed and results documented.
- [ ] No known critical memory handling issues remain.
- [ ] GitHub Actions CI is functional.
- [ ] Project documentation is complete.
- [ ] Demo workflow is reproducible.

**Release:** `v3.0.0`

---

# 4. Documentation Roadmap

Documentation is an important part of demonstrating engineering capability.

- [ ] `../README.md` — Project overview, features, build instructions, and demo.
- [ ] `ARCHITECTURE.md` — Overall software architecture.
- [ ] `DOIP_PROTOCOL.md` — Implemented DoIP messages and protocol behavior.
- [ ] `UDS_SERVICES.md` — Implemented UDS diagnostic services.
- [ ] `ROUTING_DESIGN.md` — Gateway routing architecture.
- [ ] `SECURITY_DESIGN.md` — Diagnostic access control design.
- [ ] `TEST_PLAN.md` — Test strategy and test cases.
- [ ] `TEST_RESULTS.md` — Test execution results.
- [ ] `BUILD_GUIDE.md` — Build and execution instructions.
- [ ] `PROJECT_LIMITATIONS.md` — Known limitations and standards coverage.

### Demo Materials

- [ ] Prepare a DoIP vehicle identification demo.
- [ ] Prepare a routing activation demo.
- [ ] Prepare a multi-ECU diagnostic communication demo.
- [ ] Prepare a UDS diagnostic demo.
- [ ] Prepare an ECU reprogramming simulation demo.
- [ ] Prepare a short project demonstration video.
- [ ] Add screenshots or terminal logs to the README.

---

# 5. Project Progress Tracker

| Phase | Target | Status | Release |
|---|---|---|---|
| Phase 0 | Existing Implementation Review | Completed | — |
| Phase 1.1 | Routing Activation Improvements | Completed | v1.0.0 |
| Phase 1.2 | TCP Communication Improvements | Completed | v1.0.0 |
| Phase 1 | DoIP Core Protocol and Gateway | In Progress | v1.0.0 |
| Phase 2 | UDS Integration and Basic Security | Pending | v2.0.0 |
| Phase 3 | Engineering Quality and Robustness | Pending | v3.0.0 |
| Documentation | Technical Documentation and Demo | Pending | — |

**Status Definitions:**

| Status | Meaning |
|---|---|
| Pending | Work is planned but has not started. |
| In Progress | Work is currently being implemented. |
| Testing | Implementation is complete and under verification. |
| Completed | Acceptance criteria have been satisfied. |

Update this table whenever a phase or major milestone changes.

---

# 6. Recommended Development Priority

Phases 1.1, 1.2, and the scoped Phase 1.3-A/B/C/D/E work are complete. Phase 1.4 is the next development task. Validate the existing implementation before extending it, and base any transport architecture changes on test results.

1. **ECU Configuration and Routing (Phase 1.4):** Add ECU configuration, registration, Logical Address lookup, routing-table behavior, and diagnostic request/response routing for multiple simulated ECUs.
2. **Diagnostic Message Handling (Phase 1.5):** Add DoIP Diagnostic Message encoding/decoding, address and payload validation, acknowledgements, and forwarding. Keep UDS service parsing and processing in Phase 2.
3. **Alive Check and Additional Messages (Phase 1.6):** Add Alive Check and connection-liveness handling, followed by Entity Status and Diagnostic Power Mode messages.
4. **V1.0 Integration Testing (Phase 1.7):** Verify discovery, activation, TCP behavior, Alive Check, diagnostic acknowledgements and routing, multiple ECUs, disconnects, invalid addresses, and timeout scenarios end to end.

After Phase 1 acceptance, proceed to Phase 2 UDS integration. Prioritize a working, testable implementation over adding a large number of protocol features without sufficient validation.

---

# 7. Final Project Goals

Upon completion of V3.0, the project should demonstrate practical capabilities in:

| Technical Area | Demonstrated Capability |
|---|---|
| Embedded C | Modular C99 software development |
| Automotive Ethernet | Understanding of Ethernet-based vehicle communication |
| DoIP | Protocol implementation and TCP communication |
| Gateway | Multi-ECU diagnostic routing |
| UDS | Diagnostic service implementation |
| ECU Reprogramming | Diagnostic flashing workflow simulation |
| Cybersecurity | Diagnostic access control and basic security concepts |
| Software Quality | Unit testing, integration testing, fuzz testing |
| Engineering Practices | Documentation, CI, version control |

The ultimate goal is to use this project as a practical portfolio demonstrating the transition from traditional automotive ECU diagnostics and embedded software development toward Automotive Ethernet, DoIP, SDV platform integration, and secure vehicle diagnostics.

---

**Last Updated:** 2027-01-01

**Current Version:** Pre-v1.0; Phase 1 In Progress

**Next Milestone:** Phase 1.4 — ECU Configuration and Routing
