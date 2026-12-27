# Mini DoIP Diagnostic Gateway — Project Roadmap

> A lightweight automotive DoIP diagnostic gateway and tester simulator implemented in C99, based on selected functionalities of ISO 13400-2.

**Repository:** `mini-doip-gateway`  
**Language:** C99  
**Protocol:** DoIP (ISO 13400-2)  
**Project Type:** Personal Automotive Ethernet / Vehicle Diagnostics Learning Project

---

## Current Project Status

- **Current stage:** Phase 0 — Existing Implementation Review is Completed; Phase 1 development is Pending.
- **Completed work:** The Phase 0 implementation review is documented in [PHASE0_IMPLEMENTATION_REVIEW.md](./PHASE0_IMPLEMENTATION_REVIEW.md). The existing implementation provides Generic Header encoding/decoding and Protocol Version/Inverse Version validation, basic Routing Activation Request/Response codecs and state management, a Windows Winsock TCP Server and Tester, basic TCP short-read/short-write handling, and a C99/CMake/CTest setup.
- **Test baseline:** The existing build directory's CTest run passed 10/10 tests. A clean rebuild was not performed, so this is not a Clean Build verification.
- **Major remaining gaps:** Vehicle Identification and UDP Discovery, Alive Check, Diagnostic Message and ACK/NACK, ECU configuration and routing tables, multi-ECU routing, UDS service integration, complete diagnostic security mechanisms, and systematic fuzzing/security testing are not implemented.
- **Next focus:** Begin Phase 1 with TCP stream framing, connection lifecycle and timeout coverage, and Routing Activation validation; then implement the DoIP message flows and ECU routing in dependency order. Planned features remain pending until implemented and tested.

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

- [ ] Use C99 exclusively.
- [ ] Avoid C++ and Python in the project implementation.
- [ ] Do not use C bitfields for protocol structures.
- [ ] Use fixed-width integer types (`uint8_t`, `uint16_t`, `uint32_t`, etc.).
- [ ] Implement network byte order explicitly (Big-Endian).
- [ ] Use explicit byte-level encoding and decoding.
- [ ] Define a unified result type: `doip_result_t`.
- [ ] Keep protocol handling, transport handling, routing, and diagnostic services modular.
- [ ] Ensure the implementation is portable across supported development environments.

### 2.2 Engineering Requirements

- [ ] Maintain clear module boundaries.
- [ ] Keep public interfaces and internal implementation separate.
- [ ] Add meaningful error handling.
- [ ] Add unit tests for protocol functions.
- [ ] Add integration tests for communication workflows.
- [ ] Document important design decisions.
- [ ] Use Git for version control and maintain meaningful commit messages.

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

**Status:** Pending. The checklist below describes planned work; the current baseline has only a subset of the Generic Header, Routing Activation, and single-client TCP functionality.

### 1.1 DoIP Generic Header

**Status: Pending**

- [ ] Implement Generic Header structure.
- [ ] Implement header encoding.
- [ ] Implement header decoding.
- [ ] Validate Protocol Version.
- [ ] Validate Inverse Protocol Version.
- [ ] Validate Payload Type.
- [ ] Validate Payload Length.
- [ ] Handle invalid headers.
- [ ] Handle unsupported payload types.
- [ ] Handle invalid payload lengths.

**Expected result:** Reliable DoIP message header processing.

### 1.2 Vehicle Identification

**Status: Pending**

Implement the main vehicle identification mechanisms.

- [ ] Vehicle Identification Request.
- [ ] Vehicle Identification Request with EID.
- [ ] Vehicle Identification Request with VIN.
- [ ] Vehicle Announcement Message.
- [ ] Vehicle Identification Response.
- [ ] Implement VIN handling.
- [ ] Implement EID handling.
- [ ] Implement GID handling.
- [ ] Implement logical address configuration.
- [ ] Implement the required UDP Discovery request/response path.

**Expected result:** A tester can discover a simulated DoIP vehicle and obtain its identification information.

### 1.3 Routing Activation

**Status: Pending**

- [ ] Implement Routing Activation Request.
- [ ] Implement Routing Activation Response.
- [ ] Support routing activation type validation.
- [ ] Support source logical address validation.
- [ ] Validate supported activation types and reject unsupported activation requests.
- [ ] Define and test the policy for valid, invalid, repeated, and conflicting Tester Logical Addresses.
- [ ] Maintain routing activation status.
- [ ] Reject invalid activation requests.
- [ ] Handle repeated activation requests.
- [ ] Handle unsupported activation types.

**Expected result:** A tester can establish a valid diagnostic routing connection.

### 1.4 Alive Check

**Status: Pending**

- [ ] Implement Alive Check Request.
- [ ] Implement Alive Check Response.
- [ ] Track tester connection status.
- [ ] Handle Alive Check timeout.
- [ ] Release inactive connections.
- [ ] Handle unexpected connection termination.

**Expected result:** The gateway can monitor and manage tester connection status.

### 1.5 Diagnostic Message Handling

**Status: Pending**

- [ ] Implement Diagnostic Message.
- [ ] Implement Diagnostic Message Positive Acknowledgement.
- [ ] Implement Diagnostic Message Negative Acknowledgement.
- [ ] Validate source logical address.
- [ ] Validate target logical address.
- [ ] Validate diagnostic payload length.
- [ ] Handle invalid diagnostic messages.
- [ ] Handle unsupported diagnostic targets.

**Expected result:** The tester can transmit diagnostic messages through the gateway and receive appropriate DoIP responses.

### 1.6 Additional DoIP Messages

**Status: Pending**

- [ ] Implement Entity Status Request.
- [ ] Implement Entity Status Response.
- [ ] Implement Diagnostic Power Mode Information Request.
- [ ] Implement Diagnostic Power Mode Information Response.
- [ ] Support relevant status and power mode fields.

**Expected result:** The tester can query basic gateway status and diagnostic power mode information.

### 1.7 TCP Connection Management

**Status: Pending**

- [ ] Implement TCP server initialization.
- [ ] Implement tester connection acceptance.
- [ ] Implement connection termination handling.
- [ ] Support multiple tester connections where appropriate.
- [ ] Handle TCP stream fragmentation.
- [ ] Handle TCP message coalescing.
- [ ] Implement receive buffering.
- [ ] Implement message boundary reconstruction.
- [ ] Implement connection timeout handling.
- [ ] Implement resource cleanup.
- [ ] Add bounded stream framing for fragmented and coalesced DoIP messages.
- [ ] Add tests for partial Headers, partial Payloads, multiple messages in one TCP stream, idle clients, and unexpected disconnects.

**Expected result:** Stable TCP-based DoIP communication.

### 1.8 Multi-ECU Gateway

**Status: Pending**

- [ ] Define ECU configuration structure.
- [ ] Support multiple simulated ECUs.
- [ ] Assign unique logical addresses to ECUs.
- [ ] Implement ECU registration.
- [ ] Implement logical address lookup.
- [ ] Implement diagnostic routing table.
- [ ] Route diagnostic requests to the correct ECU.
- [ ] Return diagnostic responses to the original tester.
- [ ] Handle unknown ECU addresses.
- [ ] Handle unavailable ECU connections.
- [ ] Handle routing errors.
- [ ] Implement basic routing timeout management.

**Expected result:** One DoIP gateway can manage multiple simulated ECUs and route diagnostic requests correctly.

### 1.9 V1.0 Integration Testing

**Status: Pending**

- [ ] Test vehicle identification workflow.
- [ ] Test routing activation workflow.
- [ ] Test Alive Check workflow.
- [ ] Test diagnostic message transmission.
- [ ] Test diagnostic positive acknowledgement.
- [ ] Test diagnostic negative acknowledgement.
- [ ] Test communication with multiple ECUs.
- [ ] Test invalid logical addresses.
- [ ] Test connection termination.
- [ ] Test timeout scenarios.

**V1.0 Release Criteria:**

- [ ] Core DoIP communication is functional.
- [ ] Vehicle identification is functional.
- [ ] Routing activation is functional.
- [ ] TCP connection management is stable.
- [ ] Multiple simulated ECUs are supported.
- [ ] Diagnostic messages can be routed correctly.
- [ ] Basic integration tests pass.
- [ ] README and architecture documentation are updated.

**Release:** `v1.0.0`

---

## Phase 2 — UDS Integration and Basic Diagnostic Security (V2.0)

**Objective:** Integrate UDS diagnostic services and simulate realistic ECU diagnostic and reprogramming workflows.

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
| Phase 1 | DoIP Core Protocol and Gateway | Pending | v1.0.0 |
| Phase 2 | UDS Integration and Basic Security | Not Started | v2.0.0 |
| Phase 3 | Engineering Quality and Robustness | Not Started | v3.0.0 |
| Documentation | Technical Documentation and Demo | Not Started | — |

**Status definitions:**

- `Pending` — Planned work has not started.
- `Not Started` — Work has not started.
- `In Progress` — Currently being implemented.
- `Testing` — Implementation completed and under verification.
- `Completed` — Acceptance criteria satisfied.

Update this table whenever a phase or major milestone changes.

---

# 6. Recommended Development Priority

To avoid unnecessary complexity, Phase 1 should address the reviewed baseline and its dependencies in this order:

1. Establish focused boundary and TCP stream tests using the existing CMake/CTest setup; do not treat the current 10/10 run as a clean rebuild.
2. Complete Generic Header and message validation, including unsupported Payload Type and payload-length behavior.
3. Validate Routing Activation type and Tester Logical Address, and define repeated/conflicting activation behavior.
4. Add bounded TCP stream framing, connection lifecycle/idle-timeout handling, and resource cleanup tests; then extend connection support where appropriate.
5. Implement Vehicle Identification, including the planned UDP Discovery flow and VIN/EID/GID handling.
6. Define ECU configuration and logical-address lookup, then implement the routing table and multi-ECU diagnostic request/response path.
7. Implement Alive Check and the Diagnostic Message Positive/Negative Acknowledgement behavior required by the supported diagnostic flow.
8. Complete Phase 1 integration tests for discovery, activation, timeouts, disconnects, invalid addresses, and multi-ECU routing.
9. Update the README and architecture/protocol documentation to describe only behavior that has been implemented and tested.
10. After Phase 1 acceptance, integrate the UDS diagnostic framework.
11. Implement selected UDS services and the ECU reprogramming simulation.
12. Add basic diagnostic cybersecurity mechanisms, then continue automated robustness testing and project demonstration work.

**Development principle:** Prioritize a working, testable implementation over adding a large number of protocol features without sufficient validation.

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

**Last Updated:** 2026-12-27  
**Current Version:** Planning  
**Next Milestone:** Phase 1 — DoIP Core Protocol and Gateway