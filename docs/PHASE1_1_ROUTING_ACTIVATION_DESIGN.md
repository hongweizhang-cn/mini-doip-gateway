# Phase 1.1 — Routing Activation Standards Review and Design Assessment

## Review Scope and Conclusion Labels

This report is based on a review of the current workspace's C99 source code, tests, build files, and the text of the four local ISO 13400 PDFs. Routing Activation behavior is primarily assessed against **ISO 13400-2:2019**; the other parts provide architectural context only within their respective scopes.

Conclusion labels used in this report:

- **ISO Requirement**: Explicitly stated by a clause, table, or Requirement in ISO 13400-2:2019.
- **Project Design Decision**: A simplification or implementation choice made by this project within the scope permitted by the standard.
- **Unverified / Not Supported**: A standards detail not confirmed from the reviewed material, or functionality not supported by the current implementation.

This report is not a declaration of full ISO compliance. It does not reproduce the standard text; references identify the edition, clause, table, and Requirement ID.

## 1. Scope of the Four Standards and Their Relevance to the Project

| Standard | Title, edition, and date | Scope confirmed from Scope / Introduction / contents | Relevance to this project |
|---|---|---|---|
| ISO 13400-1:2011 | *General information and use case definition*; First edition, 2011-10-15 | Describes DoIP use cases, communication scenarios, diagnostic network architecture, and the DoIP Gateway concept. Its OSI-layer context points to Part 2 for the transport/network layer and Part 3 for the physical/data-link layers. | Background and use-case material; not the primary source for Routing Activation fields or response behavior in this phase. Its 2011 Foreword statement that “Part 4 [is] under preparation” reflects the status at that time and does not describe the 2016/2019 state of the series. |
| ISO 13400-2:2019 | *Transport protocol and network layer services*; Second edition, 2019-12 | Specifies secure and non-secure diagnostic communication requirements between client DoIP Entities and in-vehicle servers over IP/TCP/UDP, including discovery, connection, maintenance, Gateway control, message transport, and data routing. Its contents include 12.5 Routing Activation and 12.6 socket handling. | **The primary normative reference for this project's DoIP protocol and Routing Activation.** This report's conclusions about types, addresses, Response Codes, and connection state are based primarily on this part. |
| ISO 13400-3:2016 | *Wired vehicle interface based on IEEE 802.3*; Second edition, 2016-11-15 | Specifies the physical- and data-link-layer interface based on IEEE 802.3 100BASE-TX, including PHY/MAC, Ethernet Activation Line, and cabling requirements. | Physical/data-link and wired vehicle-interface background; it does not determine this project's C99 RA Payload or Response Code policy. |
| ISO 13400-4:2016 | *Ethernet-based high-speed data link connector*; First edition, 2016-03-15 | Specifies minimum requirements for the diagnostic Ethernet connector, vehicle/test-equipment mating connectors, contact assignments, electrical requirements, and two Ethernet pin assignments. It states that the Ethernet Activation Line method is covered in Part 3. | Connector, pin, and electrical-interface reference; it does not directly specify software-level RA behavior. |

**Edition note:** The Foreword of Part 4:2016 lists Part 3 as “under preparation,” while this workspace also contains the Part 3:2016 second-edition PDF, whose text states that it replaces the 2011 edition and has been technically revised. Treat this as an inconsistency in the parts' Foreword status statements; do not use it to merge Part 3 interface requirements into Part 2 protocol requirements. The series description in Part 1:2011 is likewise historical context for that edition.

## 2. Current Implementation and End-to-End Call Chain

### 2.1 Call Chain

For each accepted client socket, the Windows server currently performs:

1. `receive_exact()` receives the 8-byte Generic Header.
2. `doip_header_decode()` validates the Header; the server checks the local maximum Payload Length (4096).
3. `receive_exact()` reads the complete Payload declared by the Header.
4. `doip_gateway_process_message()` validates the complete message again through `doip_message_decode()`.
5. The Gateway handles only the Routing Activation Request Payload Type and calls the Request Body decoder.
6. The Gateway checks output capacity, then calls `doip_routing_activation_state_process_request()`.
7. The RA response builder encodes the 9-byte Response Body and complete DoIP message.
8. The server sends the complete response; it currently does not use the Response Code to decide whether to close the TCP socket.
9. After the client loop returns, the server closes the socket, calls `doip_gateway_reset_routing_activation()`, and returns to the accept loop.

### 2.2 Current Module Behavior

| Module | Current behavior |
|---|---|
| [`c-core/src/doip_routing_activation_request.c`](../c-core/src/doip_routing_activation_request.c) | Encodes a 2-byte big-endian SA, 1-byte Activation Type, and four zero Reserved bytes. Decoding accepts exactly 7 bytes; non-zero Reserved bytes return `DOIP_RESULT_INVALID_HEADER`. No semantic validation is performed for Activation Type or SA. Payloads longer than 7 bytes return `DOIP_RESULT_UNSUPPORTED`. |
| [`c-core/src/doip_routing_activation_response.c`](../c-core/src/doip_routing_activation_response.c) | Encodes/decodes the 9-byte base Response; preserves the Response Code without validation; a 13-byte extension returns `DOIP_RESULT_UNSUPPORTED`. |
| [`c-core/src/doip_routing_activation.c`](../c-core/src/doip_routing_activation.c) | Stateless complete-Response builder; uses the code/entity address supplied by the caller. It does not choose policy. |
| [`c-core/src/doip_routing_activation_state.c`](../c-core/src/doip_routing_activation_state.c) | Contains `INACTIVE` / `ACTIVE` and one SA for the current single-socket context. The first request activates and returns `0x10`; a repeat with the same SA returns `0x10`; a different SA returns `0x02` without replacing the active SA. Type and configured-address policy are checked by Gateway before this module is called. |
| [`c-core/src/doip_gateway.c`](../c-core/src/doip_gateway.c) | Decodes the message and Request, checks output capacity, then checks Type support and exact configured client-SA membership before state processing. It returns `0x06` for unsupported Type, `0x00` for unknown SA, `0x02` for a different configured SA on the same socket, and `0x10` for accepted activation. Semantic denial carries a close-after-response action; no path generates `0x04`. |
| [`c-core/src/doip_tcp_server.c`](../c-core/src/doip_tcp_server.c) | Synchronously serves one accepted client at a time. It sends a complete Gateway Response, closes the current socket when the Gateway action requests it, and resets RA state after disconnect or closure. It does not model a second active socket or generate capacity/duplicate-on-another-socket responses `0x01` / `0x03`. |
| [`c-core/src/doip_tester.c`](../c-core/src/doip_tester.c) | The Tester always sends Activation Type `0x01`, validates the response address, and treats only `0x10` as success. |

### 2.3 Existing Test Coverage and Gaps

- [`c-core/tests/test_doip_routing_activation_request.c`](../c-core/tests/test_doip_routing_activation_request.c): Basic byte order, length, Reserved-byte, and decode-output-preservation tests; no Type/SA policy validation.
- [`c-core/tests/test_doip_routing_activation_response.c`](../c-core/tests/test_doip_routing_activation_response.c): Tests arbitrary Response Code preservation, length, and Reserved bytes; policy should not be implemented in the wire codec.
- [`c-core/tests/test_doip_routing_activation_state.c`](../c-core/tests/test_doip_routing_activation_state.c): Initial activation, same-SA repeat, `0x02` for a different SA on the represented socket, and reset/re-activation.
- [`c-core/tests/test_doip_gateway.c`](../c-core/tests/test_doip_gateway.c): Now covers both supported Types, reserved and optional unsupported Types, the explicit SA allow-list, same-SA Type switching, active-state preservation on unsupported Type, and `0x00` / `0x02` / `0x06` actions.
- [`c-core/tests/test_doip_tcp_server.c`](../c-core/tests/test_doip_tcp_server.c): Adds real TCP checks for `0x00` / `0x02` / `0x06` response delivery, close-after-response, and reconnect cleanup; it does not simulate a second active socket.
- [`c-core/tests/test_doip_routing_activation.c`](../c-core/tests/test_doip_routing_activation.c): Tests the stateless response builder using a caller-supplied code; it is not a Gateway activation-policy test.
- Tests continue to use existing CTest targets and local helpers; no need for a new test framework is indicated.

## 3. ISO 13400-2:2019 Findings

### 3.1 Routing Activation Request: Table 46, REQ 3.DoIP-057

**ISO Requirement —** Clause 12.5, Table 46, and REQ 3.DoIP-057 require a DoIP Entity to support the Routing Activation Request. The base fields are:

| Field | Offset/length | Standard meaning and support |
|---|---|---|
| Source Address (SA) | 0 / 2 bytes | Address of the client DoIP Entity; must match the client SA in subsequent diagnostic messages on the same TCP_DATA socket; allocated according to Table 13; mandatory. |
| Activation Type | 2 / 1 byte | Activation type, which may require different authentication/confirmation; defined in Table 47; mandatory field. |
| Reserved by this document | 3 / 4 bytes | Defaults to all zero; mandatory. |
| Reserved for VM-specific use | 7 / 4 bytes | VM-defined / absent; optional. |

Therefore, the **base Request is 7 bytes**; it may include an additional 4 bytes (11 bytes total) when the optional VM-specific field is used. The current decoder supports only the 7-byte form without the extension. This is a project limitation, not full support for all optional Table 46 extensions.

### 3.2 Activation Type: Table 47, REQ 3.DoIP-100

REQ 3.DoIP-100 requires processing the Request according to Figure 22. Table 47 defines the following types and support attributes:

| Value | ISO 13400-2:2019 definition | Required action | Support | Phase 1.1 decision |
|---|---|---|---|---|
| `0x00` | Default | none | **mandatory** | Must be accepted as a supported type; activation may succeed when SA/socket conditions are valid. |
| `0x01` | Diagnostic communication required by regulation (examples include ISO 27145 and the ISO 20730 series) | none | **mandatory** | Must also be accepted as a supported type. The current Tester uses `0x01`, which is a mandatory type; this does not mean that the project implements all regulated diagnostic application-layer services. |
| `0x02–0xDF` | ISO/SAE reserved | — | Reserved; no project-defined support | The project assigns no meaning to these values. Treat them as unsupported and send `0x06` as required by REQ 3.DoIP-151. |
| `0xE0` | Central security | VM-specific | **optional** | May remain unimplemented; do not infer that it is equivalent to an implemented authentication mechanism based on its name. If the project does not implement it, reject it under the unsupported-type policy. |
| `0xE1–0xFE` | Available for additional VM-specific use | VM-specific | **optional** | Support only when a specific VM/profile defines the value; do not silently accept an undefined value. |
| `0xFF` | Reserved by this document | — | Reserved | Treat as unsupported; return `0x06` under the project policy. |

**Key corrections:** The earlier report's proposal to support only `0x00` does not meet the minimum support required by Table 47 because `0x01` is also mandatory. The earlier description of `0x02` as Central security was also incorrect; in this edition's Table 47, Central security is `0xE0`, while `0x02–0xDF` is ISO/SAE-reserved. REQ 3.DoIP-151 explicitly requires Response Code `0x06` when the received Activation Type is not supported by the DoIP Entity. Since this project does not define or support values in the reserved range, it must treat them as unsupported rather than accepting them or assigning them project-specific meaning.

### 3.3 Logical Address: Table 13 (Clause 7.8)

Table 13 assigns addresses as follows. Their permitted use/validity must be determined from the address category and the specific vehicle allocation, not solely from whether the 16-bit value is non-zero.

| Range | Table 13 allocation |
|---|---|
| `0x0000` | ISO/SAE reserved. |
| `0x0001–0x0DFF` | VM-specific. |
| `0x0E00–0x0FFF` | Reserved for client addresses; subdivided into `0x0E00–0x0E7F` for external regulatory diagnostic test equipment; `0x0E80–0x0EFF` for external VM/aftermarket enhanced diagnostic test equipment; `0x0F00–0x0F7F` for in-vehicle data collection/on-board diagnostic equipment; and `0x0F80–0x0FFF` for external prolonged data collection equipment. |
| `0x1000–0x7FFF` | VM-specific. |
| `0x8000–0xCFFF` | ISO/SAE reserved. |
| `0xD000–0xDFFF` | Reserved for the SAE Truck & Bus Control and Communication Committee. |
| `0xE000–0xE3FF` | Logical address definition delegated to a use-case-specific standard (for example, ISO 27145-1 or ISO 20730-1). |
| `0xE400–0xEFFF` | Vehicle-manufacturer-defined functional-group logical addresses. |
| `0xF000–0xFFFF` | ISO/SAE reserved. |

The Table 13 footnote also warns that routing activation/diagnostic communication using some address categories may interrupt other diagnostic activity or affect normal vehicle operation; those categories are not available for arbitrary external Testers.

**Current Demo address assessment and project policy:**

- The default Server configuration recognizes exactly Tester SAs `0x0E00` and `0x0E01`. Both fall in Table 13's `0x0E00–0x0E7F` external regulatory diagnostic test equipment subrange. The allow-list is a project/demo allocation; it does not make these addresses universally valid or imply implementation of regulated diagnostic services.
- DoIP Entity address `0x1000` falls in the VM-specific `0x1000–0x7FFF` category. The demo configures it for this Entity; a real deployment still requires a vehicle/VM allocation.
- Gateway initialization rejects zero client addresses, duplicate configured addresses, and a client address equal to the configured Entity address. Runtime Requests are known only if the SA exactly matches the configured allow-list; other SAs receive `0x00` per REQ 3.DoIP-059. No general range is inferred from the example addresses.

### 3.4 Response Codes: Table 49, REQ 3.DoIP-058, and 3.DoIP-102

REQ 3.DoIP-058 requires support for the Table 48 Response. Table 48 states that denial resets the TCP_DATA connection and that diagnostic messages may be routed on that TCP_DATA connection only after successful activation. REQ 3.DoIP-102 requires the Table 49 action to be performed after each Response is sent.

| Code | Table 49 definition/trigger | Support | Required follow-up action | Phase 1.1 handling |
|---|---|---|---|---|
| `0x00` | Unknown source address; REQ 3.DoIP-059 requires this code when the Request SA is unknown | mandatory | Do not activate; close this TCP_DATA socket | Implemented using the exact project-configured source-address list; send the Response and close. |
| `0x01` | All concurrently supported TCP_DATA sockets are registered and active; REQ 3.DoIP-060: socket unavailable according to 12.6.4 | mandatory | Do not activate; close this TCP_DATA socket | Not generated: the synchronous Server does not accept a contender while the sole supported socket is active. This remains a documented multi-socket limitation, not an arbitrary mapping to another code. |
| `0x02` | Request SA differs from the connection-table entry SA for the **same already activated TCP_DATA socket**; REQ 3.DoIP-149 | mandatory | Do not activate; close this TCP_DATA socket | Implemented for a different configured SA on the current socket. The existing active SA is not overwritten; do not map this to `0x03`. |
| `0x03` | Request SA is already registered and active on **another TCP_DATA socket**; REQ 3.DoIP-150 | mandatory | Do not activate; close the TCP_DATA socket that issued the duplicate request | Not generated: the current single-socket state cannot represent another active socket. No synthetic cross-socket state is added. |
| `0x04` | Missing authentication; REQ 3.DoIP-061 (if supported) | optional | Table 49 says “Do not activate routing and register.” The Table 48 denial/reset and REQ 3.DoIP-128 pending-authentication interaction remains unresolved. | Deferred / Not Implemented. No authentication or pending-authentication state exists, and no code path selects `0x04`. |
| `0x05` | Confirmation rejected; REQ 3.DoIP-105 (if supported) | optional | Do not activate; close this socket | Needed only if confirmation is implemented. No confirmation feature currently exists. |
| `0x06` | Unsupported Activation Type; REQ 3.DoIP-151 | mandatory | Do not activate; close this socket | Implemented for every Type except project-supported `0x00` and `0x01`; close after sending, including when the same SA was previously active. |
| `0x07` | Activation Type requires a secure TLS socket; REQ 3.DoIP-174, applicable to an Entity supporting secure TCP | optional | Do not activate; close this non-TLS TCP_DATA socket | Use only when the TLS feature/profile is supported. TLS is not currently implemented; do not generalize this code to all unknown types. |
| `0x08–0x0F` | Reserved by this document | — | — | Do not send. |
| `0x10` | Routing successfully activated; conditions of REQ 3.DoIP-062 are met | mandatory | Activate routing and register the SA on this socket | Must be supported and the socket kept open; mark routing active only on success. |
| `0x11` | Routing activation confirmation required; REQ 3.DoIP-063 (if supported) | optional | Do not activate routing before confirmation completes | Confirmation is not currently implemented; do not send. If added later, use a pending-confirmation state. |
| `0x12–0xDF` | Reserved by this document | — | — | Do not send. |
| `0xE0–0xFE` | Vehicle-manufacturer specific | optional | VM-defined | Do not send without a project definition. |
| `0xFF` | Reserved by this document | — | — | Do not send. |

**Socket-close behavior:** The current code sends `0x00`, `0x02`, and `0x06`, then closes the TCP_DATA socket after the complete Response. `0x10` keeps the socket open. Codes `0x01` and `0x03` have the Table 49 close action but are not generated because the current Server cannot accept/represent a contender socket. `0x04`, `0x05`, `0x07`, and `0x11` are deferred and not generated. In particular, `0x04` remains optional and deferred because Table 48, Table 49, and REQ 3.DoIP-128 do not establish an unambiguous socket disposition.

### 3.5 Related Socket/Connection Requirements

| ISO 13400-2:2019 reference | Requirement/meaning verified in this review |
|---|---|
| Clause 12.5; Figure 22 | Routing Activation Handler; Tables 46/47/48/49 and their associated Requirements are part of this flow. Figure 22 is relevant to Gateway request handling; use the figure and individual Requirements to determine each stage rather than inferring a standard requirement from project behavior. |
| 3.DoIP-089 | If the Request SA is already assigned to the **same TCP_DATA socket that received the Request**, the Entity shall accept the routing activation. The condition is keyed to the socket and SA; the Requirement does not require the repeated Request to use the same Activation Type. |
| 3.DoIP-090 | If the SA is not assigned to any established TCP_DATA socket and the supported concurrent-socket limit has not been reached, accept and assign the SA to the socket that received the Request. |
| 3.DoIP-106 | If the Request SA differs from the SA currently registered to the TCP_DATA socket that received it, reject; this corresponds to `0x02` in Table 49 / REQ 3.DoIP-149. |
| Clause 12.6.1.2; 3.DoIP-152 | A logical connection is distinguished by its associated SA and socket handle; the socket handle represents source/destination IP address, port, and transport protocol. The Entity must be able to distinguish logical connections accordingly. |
| 3.DoIP-153 | Support connection-specific timers, such as initial/general inactivity timers, per logical connection. |
| 3.DoIP-154 | If authentication/confirmation is implemented, maintain its state per logical connection. |
| 3.DoIP-127–131 | Create a connection-table entry in the initialized state for a newly established TCP socket; associate the SA after RA and enter `Registered [Pending for Authentication]`; without authentication, enter pending confirmation; without confirmation, enter `Registered [Routing Active]`. REQ 3.DoIP-128 also specifies stopping the initial inactivity timer and starting the general inactivity timer when the SA is associated. Do not respond to/route ordinary diagnostic messages before reaching active state. This lifecycle text is relevant to the unresolved `0x04` interaction noted above. |
| 3.DoIP-132, 133 | Initial/general timer expiry, authentication/confirmation rejection, or alive-check failure causes the connection to enter Finalize; then close/reset the socket, release resources, and return to listening. |
| 3.DoIP-079–082 | Each supported TCP_DATA socket requires a general inactivity timer; the current implementation has no per-socket timer. See Section 10 for phase planning. |
| 3.DoIP-061 | If supported and additional authentication is required before routing activation, send Response Code `0x04`. This is optional; the project does not implement this authentication feature. |

All Requirement IDs requested by the user—`3.DoIP-057` through `3.DoIP-063`, `3.DoIP-089`, `3.DoIP-100`, `3.DoIP-102`, `3.DoIP-106`, `3.DoIP-149` through `3.DoIP-154`, `3.DoIP-151`, and `3.DoIP-174`—were found in the ISO 13400-2:2019 PDF and are relevant to this review. Note that `3.DoIP-105` also directly specifies optional confirmation-rejection code `0x05`.

### 3.6 Priority Recheck and Applied Implementation Decisions

#### Unsupported and Reserved Activation Types

- **ISO evidence:** ISO 13400-2:2019 Table 47 marks `0x00` and `0x01` as mandatory, `0x02–0xDF` as ISO/SAE-reserved, `0xE0–0xFE` as optional VM-specific values, and `0xFF` as reserved. REQ 3.DoIP-151 requires Response Code `0x06` when the DoIP Entity does not support the received Activation Type. Table 49 requires no activation and closure of the TCP_DATA socket for `0x06`.
- **Before implementation:** The Request decoder treated Activation Type as an opaque byte. The state component did not validate it and returned `0x10` for a repeated SA even when the new Type was unsupported.
- **Prior report defect:** The previous wording left the reserved-range application of `0x06` as an item to recheck, despite REQ 3.DoIP-151 specifying the response for an unsupported Type. It also risked conflating reserved values with supported optional VM-specific values.
- **Standard requirement vs. project decision:** Supporting `0x00` and `0x01` is mandatory. The reserved range is not a project extension range. Optional VM-specific values may be supported only when actually defined and implemented. For this project, values it does not support—including the reserved range and undefined VM-specific values—are unsupported and receive `0x06`.
- **Implemented correction and impact:** The Request codec remains structural. Gateway checks Type support before source-address and connection-state decisions. It returns `0x06` and marks close-after-response for unsupported Types. Tests cover both mandatory Types, a reserved Type, an unsupported VM-specific Type, and an unsupported-Type repeat while active. State is unchanged by the Gateway decision; TCP close then resets the context.

#### Response Code `0x04` and TCP_DATA Socket Disposition

- **ISO evidence:** Table 49 defines `0x04` as missing authentication and labels it optional; its listed action is “Do not activate routing and register.” Table 48 states generally that routing-activation denial resets the TCP_DATA connection. REQ 3.DoIP-061 conditionally requires sending `0x04` when the Entity supports additional authentication and it is required. REQ 3.DoIP-128 describes the initialized socket being registered as `Registered [Pending for Authentication]` after successful handling of a Routing Activation message.
- **Current implementation:** There is no authentication branch or pending-authentication state. Gateway has no `0x04` selection path; the TCP Server only acts on the Gateway's close-after-response disposition for implemented denials.
- **Prior report defect:** It concluded that `0x04` does not require closing the socket and recommended following the specific Table 49 action over Table 48. Table 49 does not expressly say to keep the socket open, and the general Table 48 reset statement plus REQ 3.DoIP-128 leave the overall lifecycle unclear.
- **Standard requirement vs. project decision:** The optional status of authentication does not make `0x04` behavior arbitrary when supported. The standard provides both a code-specific registration action and a general denial/reset statement, with a pending-authentication lifecycle requirement. This review cannot establish a single socket disposition that reconciles all three provisions. Excluding authentication and `0x04` from Phase 1.1 is a project scope decision, not a standards interpretation.
- **Implemented decision and impact:** `0x04` is Deferred / Not Implemented. No authentication or pending-authentication state is added. Before a future authentication phase, obtain an authoritative resolution of how Table 48, Table 49, and REQ 3.DoIP-128 interact; then test both registered state and actual socket behavior.

#### Same Socket, Same SA, and Activation Type

- **ISO evidence:** REQ 3.DoIP-089 says to accept routing activation when the Request SA is already assigned to the TCP_DATA socket receiving the Request. It does not specify that the repeated Request must use the same Activation Type. Table 47 makes `0x00` and `0x01` mandatory and lists no additional action for either. REQ 3.DoIP-151 separately requires `0x06` for a Type unsupported by the Entity. Figure 22 / REQ 3.DoIP-100 governs the handler flow, including Type-dependent optional authentication/confirmation behavior.
- **Before implementation:** The state component stored one SA but no socket identity or Activation Type. Gateway did not validate Type, so a repeated request with unsupported Type `0x06` could return `0x10`.
- **Prior report defect:** Phrases such as “same-socket/type case” were ambiguous and could be read as requiring Type equality. The duplicate-request recommendation did not explicitly distinguish Type validation from the socket-plus-SA duplicate condition.
- **Standard requirement vs. project decision:** REQ 3.DoIP-089's repeat condition is the same TCP_DATA socket and same assigned SA; it does not add a same-Type condition. In this phase, either mandatory Type `0x00` or `0x01` is supported, so switching between those values for the same SA/socket is accepted. An unsupported Type is still unsupported under REQ 3.DoIP-151. Optional Types may invoke authentication/confirmation processing and are not reduced to this basic repeat rule.
- **Implemented correction and impact:** Gateway validates Type before state handling. Same-socket/same-SA Requests using `0x00` or `0x01`, including Type changes, return `0x10`. Unsupported Type returns `0x06` even when the SA matches; the TCP Server closes after sending. Gateway unit tests assert the active state is not changed by the rejection, and TCP tests verify closure and subsequent reconnect.

## 4. Current Implementation Comparison

| Item | ISO 13400-2:2019 requirement | Current implementation | Issue/risk | Recommended handling | Priority |
|---|---|---|---|---|---|
| Activation Type Validation | Table 47 / REQ 3.DoIP-100 and 3.DoIP-151 | Gateway accepts only `0x00` and `0x01`; all other values return `0x06` | None for the supported project set; optional VM-specific Types remain unsupported | Central Gateway policy check runs before repeated-SA success handling; close after `0x06` | Done |
| Source Address Validation | Table 13; REQ 3.DoIP-059: unknown SA -> `0x00` | Gateway matches against an exact configured address list | Addresses not explicitly configured cannot activate; config must reflect actual vehicle/project allocation | Default demo list is `0x0E00`, `0x0E01`; no general range is inferred; unknown -> `0x00` and close | Done |
| Logical Address Allocation | Clause 7.8 / Table 13; see Section 3.3 | Entity address is configured as `0x1000`; exact client SAs are configured | Project config does not prove a real vehicle allocation | Keep the project list explicit and verify real VM allocation for deployments; never present demo addresses as universally assigned | Done / deployment TBD |
| Request Length | Table 46: 7-byte mandatory base + optional 4-byte VM-specific field | Accepts only 7 bytes; longer requests return `UNSUPPORTED` | 11-byte VM extension is unsupported | Explicitly leave the extension unsupported in this phase; do not treat an optional extension as mandatory; handle malformed lengths as structural errors | P2 |
| Reserved Bytes | Table 46: four document-reserved bytes default to zero and are mandatory | Decoder requires all four bytes to be zero | Current base-request check is consistent | Retain and add Gateway/TCP tests to ensure rejection paths close correctly | P1 |
| Response Format | REQ 3.DoIP-058 / Table 48: 9-byte base + optional 4-byte VM extension | 9 bytes; 13 bytes returns unsupported | Optional VM-specific Response extension is unsupported | Explicitly limit the project to the 9-byte form; do not claim extension compliance | P2 |
| Response Code Mapping | Table 49 / REQ 3.DoIP-102 | Generates `0x00`, `0x02`, `0x06`, and `0x10`; no `0x04` path | `0x01`/`0x03` require contender/cross-socket handling outside the current model | Central Gateway policy returns the defined codes and a connection disposition; preserve the multi-socket limitation | Done / partial standard scope |
| TCP_DATA Socket Identity | 12.6.1.2 / REQ 3.DoIP-152 | The single Gateway context corresponds to the one socket currently being served; no second active socket identity is stored | Cannot represent same SA active on a different socket | Use same-socket state only; do not generate `0x03` without a real second connection context | Partial / architecture limitation |
| Duplicate RA Request | REQ 3.DoIP-089 | Same socket + same configured SA returns `0x10` for either supported Type | No same-Type equality requirement is implemented | Type support check precedes repeat handling; supported `0x00`/`0x01` switching remains accepted | Done |
| Same-Socket SA Conflict | REQ 3.DoIP-106 / 3.DoIP-149 | Different configured SA on the active socket returns `0x02`; server closes after sending | Active context remains until socket cleanup | Do not map to `0x03`; close and reset the same socket context | Done |
| Duplicate SA on Different Socket | REQ 3.DoIP-150 | Not representable in the single-active-socket Gateway | `0x03` cannot be produced or tested end-to-end | Keep as an explicit limitation; add only with real contender connection handling | Not implemented |
| Capacity / More TCP_DATA Connections | REQ 3.DoIP-060 / Table 49 `0x01` | Server does not accept/reject a contender while a client is active | Cannot send `0x01` under current service loop | Keep the synchronous single-client boundary; do not mislabel same-socket conflicts as capacity errors | Not implemented |
| State Management | REQ 3.DoIP-127–133 | One per-Gateway `INACTIVE/ACTIVE` SA context representing the current socket | No connection table, timer states, authentication, or confirmation states | Keep the minimal state; server resets it on socket close/disconnect | Partial / project scope |
| TCP Disconnect | REQ 3.DoIP-132/133 and 12.6 lifecycle | Server closes the socket and resets Gateway state after client processing ends, including close-after-response | Standard inactivity timers/alive-check are not implemented | Preserve cleanup and verify a new socket can activate after disconnect/rejection | Done for implemented lifecycle |
| Rejection Handling | Tables 48/49 and REQ 3.DoIP-102 | Gateway returns `KEEP_OPEN` or `CLOSE_AFTER_RESPONSE`; TCP applies it after full send | No disposition exists for deferred `0x04` because it is not generated | Keep/close is explicit for implemented codes; do not create an auth-related action | Done |
| TLS Activation | Table 47 `E0` optional; REQ 3.DoIP-174 / code `07` optional | TLS is not implemented and TLS socket status is not distinguished | Cannot claim support for secure types or correct `07` behavior | Do not implement TLS in this phase; use `06` for unsupported Types, and do not pretend TLS behavior is supported | P2 |
| OEM-Specific Extension | Tables 46/48: optional 4-byte VM-specific field | Request limited to 7 bytes; Response limited to 9 bytes | Optional extensions are unsupported | Document the limitation; do not add an OEM parser/configuration in this phase | P2 |

## 5. Implemented State Model and TCP Socket Boundary

### 5.1 Why SA-Only State Is Insufficient

The same SA on different sockets does not identify the same logical connection; a different SA on the same already activated socket is a different error. REQ 3.DoIP-089 keys repeated-request acceptance to the same socket and assigned SA; it does not specify an equality check on Activation Type. Type support and any applicable authentication/confirmation path remain separate checks under Table 47, Figure 22, and REQ 3.DoIP-100/151. For this phase, both `0x00` and `0x01` are supported and Table 47 specifies no additional action for either, so switching between these two Types on the same socket with the same SA is accepted. At minimum, the implementation must distinguish:

- `same socket + same SA + supported Type`: accept per REQ 3.DoIP-089 after Type validation. For the basic `0x00`/`0x01` Types, return `0x10`; Type equality with the prior Request is not a condition.
- `same socket + same SA + unsupported Type`: return `0x06` per REQ 3.DoIP-151 and follow Table 49's close action; do not treat an existing SA binding as support for an otherwise unsupported Type.
- `same socket + different SA`: return `0x02` per REQ 3.DoIP-106/3.DoIP-149 and close that socket.
- `different socket + same SA already active elsewhere`: return `0x03` per REQ 3.DoIP-150, close the new socket, and preserve the original socket.
- Socket capacity unavailable: return `0x01` per REQ 3.DoIP-060 and close the contender.

### 5.2 Current Minimal State

The implementation retains the synchronous single-client architecture and does not add a connection table or socket identifier to portable core code:

- The Windows transport owns the actual Winsock `SOCKET`, one accepted client at a time, and close operations.
- Gateway keeps one Routing Activation context (`INACTIVE`/`ACTIVE` plus the assigned SA) for the currently served client. The server resets this context after disconnect or close-after-response.
- Gateway validates Activation Type and the exact configured SA list before calling the state module. The state module handles first activation, same-SA repeat, and different-SA-on-current-context.
- No persistent Activation Type, socket identity, authentication, confirmation, or timer state is stored. The current model therefore cannot distinguish or process a second socket that arrives while another is active.

This is a project scope choice, not a complete ISO connection-table model. A later change may add a synchronous contender accept-and-reject path without enabling multiple active routes; until then, `0x01`/`0x03` remain unsupported scenarios.

### 5.3 Current State Transitions

| Current context state | Event/condition | Response/socket action | State/lifecycle result |
|---|---|---|---|
| `INACTIVE` | Valid supported Type and configured SA | `0x10`; assign SA; keep socket | `ACTIVE(SA)` |
| `INACTIVE` | Unsupported Type | `0x06`; send complete Response, then close | Server resets context to `INACTIVE` |
| `INACTIVE` | Unknown SA | `0x00`; send complete Response, then close | Server resets context to `INACTIVE` |
| `ACTIVE(A)` | Supported Type and same SA A | `0x10`; keep socket, including when Type changes between `0x00` and `0x01` | `ACTIVE(A)` |
| `ACTIVE(A)` | Unsupported Type, including same SA A | `0x06`; send complete Response, then close | Server resets context to `INACTIVE` |
| `ACTIVE(A)` | Different configured SA B on current socket | `0x02`; send complete Response, then close | State remains A until socket cleanup, then resets to `INACTIVE` |
| Any state | TCP disconnect, close-after-response, or transport failure | Close socket and reset Routing Activation context | `INACTIVE` |
| Any state | A second socket attempts connection while one client is active | No DoIP Response is produced; Server does not accept a contender | Outside current architecture |

`0x01` and `0x03` transitions are not represented: the current server has no contender socket path or multi-socket registry. Timer expiry, Alive Check, authentication, and confirmation transitions are also outside this implementation.

## 6. Implemented Routing Activation Processing Flow

1. **TCP receive and Generic Header**: The synchronous Server reads the 8-byte Generic Header, validates it, enforces the local payload-size limit, and receives the complete payload. Framing errors do not become Routing Activation Response Codes.
2. **Message and Request structure**: Gateway decodes the complete DoIP message, requires Payload Type `0x0005`, then decodes the 7-byte base Routing Activation Request. The four reserved-by-document bytes must be zero. Unsupported/invalid structure returns the existing `doip_result_t` error path and does not update Routing Activation state.
3. **Output capacity**: Gateway verifies that the output buffer can hold the fixed 9-byte Response before making any state change.
4. **Activation Type policy**: Gateway accepts `0x00` and `0x01`. Every other value returns `0x06` and sets `CLOSE_AFTER_RESPONSE`. This check precedes the duplicate-SA path.
5. **Source Address policy**: For a supported Type, Gateway checks the exact configured client-SA list. An SA not present in the list returns `0x00` and sets `CLOSE_AFTER_RESPONSE`. The default Server list is `0x0E00`, `0x0E01`; this is project configuration, not a generic Table 13 range validator.
6. **Current context and state**: For a configured SA, an inactive context activates and returns `0x10`; an active context with the same SA returns `0x10` for either supported Type; an active context with a different configured SA returns `0x02` without overwriting the existing SA.
7. **Response encode**: Gateway encodes the 9-byte base Response in big-endian form. The Gateway API returns protocol outcomes as encoded Responses and reports structural/capacity/API failures through `doip_result_t`.
8. **TCP action**: The Server fully sends the Response. It keeps the socket after `0x10`; it closes after `0x00`, `0x02`, or `0x06`. The Server then resets Routing Activation state through the common client cleanup path. Send failures also terminate the client loop and reach cleanup.
9. **Unsupported connection scenarios**: The Server does not accept a contender while servicing an active client. It therefore cannot return `0x01` or `0x03`; it also does not model timers, Alive Check, authentication, confirmation, or multiple connection contexts.

## 7. Phase 1.1 Test Coverage

Core policy and state tests reuse [`test_doip_gateway.c`](../c-core/tests/test_doip_gateway.c) and [`test_doip_routing_activation_state.c`](../c-core/tests/test_doip_routing_activation_state.c). Actual socket behavior is exercised by [`test_doip_tcp_server.c`](../c-core/tests/test_doip_tcp_server.c). The tests use existing request builders and the current single-client server harness; no mock or connection-ID test interface was added.

| Scenario | Expected Response Code | State and TCP expectation | Coverage |
|---|---|---|---|
| First activation using Type `0x00` | `0x10` | Bind configured SA; keep socket | Gateway policy test |
| First activation using Type `0x01` | `0x10` | Bind configured SA; keep socket | Gateway policy test |
| Reserved Type such as `0x02` | `0x06` | Do not activate; close after full Response | Gateway and TCP tests |
| Unsupported VM-specific Type such as `0xE0` | `0x06` | Do not activate; close after full Response | Gateway and TCP tests |
| Unsupported Type on active socket with same SA | `0x06` | Gateway leaves active SA unchanged; transport closes and reset follows | Gateway and TCP tests |
| Configured SA (`0x0E00` / `0x0E01`) | Policy proceeds to state; first activation gives `0x10` | Active; keep socket | Gateway tests |
| SA absent from configured list | `0x00` | Do not activate; close after full Response | Gateway and TCP tests |
| Duplicate/zero/client-equals-Entity initialization entries | No Gateway initialization | Configuration rejected; no connection behavior | Gateway initialization tests |
| Same socket and same SA repeated with same Type | `0x10` | Remain active; keep socket | State/Gateway and TCP tests |
| Same socket and same SA with Type `0x00` then `0x01`, or reverse | `0x10` | Remain active; keep socket | Gateway and TCP tests |
| Same socket with a different configured SA | `0x02` | Existing SA is not overwritten; close after Response, then reset | Gateway and TCP tests |
| Request reserved byte non-zero or malformed Request length | Structural `doip_result_t` error; no RA Response | No activation-state update; server terminates malformed client processing | Existing codec/Gateway tests |
| Disconnect after successful activation; new connection activates | `0x10` for new connection | Old state is reset; new client is not inheriting the old SA | TCP lifecycle test |
| Same SA active on a different socket (`0x03`) | `0x03` | Preserve original socket, close contender | Not testable: no second-socket context/contender path |
| Socket capacity unavailable (`0x01`) | `0x01` | Close contender and preserve current socket | Not testable: server does not accept a contender while active |
| Response Codes `0x04`, `0x05`, `0x07`, `0x11` | Not generated | Deferred features have no state or transport path | No generation path; not an exercised response case |

This coverage verifies response bytes, state, action, and actual close/reconnect behavior for implemented scenarios. The multi-socket `0x01`/`0x03` behaviors remain explicit architecture gaps rather than simulated code paths.

## 8. Implemented Code and Documentation Changes

The implementation and directly affected documentation were updated as follows:

| File | Change |
|---|---|
| [`c-core/include/doip_routing_activation_request.h`](../c-core/include/doip_routing_activation_request.h) | Defines Activation Type values `0x00` and `0x01`. |
| [`c-core/include/doip_gateway.h`](../c-core/include/doip_gateway.h), [`c-core/src/doip_gateway.c`](../c-core/src/doip_gateway.c) | Adds exact client-SA configuration validation; centralizes Type/SA policy; maps unsupported Type to `0x06`, unknown SA to `0x00`, and returns explicit keep/close-after-response action. |
| [`c-core/include/doip_routing_activation_state.h`](../c-core/include/doip_routing_activation_state.h), [`c-core/src/doip_routing_activation_state.c`](../c-core/src/doip_routing_activation_state.c) | Keeps one context; same-SA repeat succeeds; a different SA on the same context returns `0x02` without overwriting the assigned SA. |
| [`c-core/include/doip_tcp_server.h`](../c-core/include/doip_tcp_server.h), [`c-core/src/doip_tcp_server.c`](../c-core/src/doip_tcp_server.c), [`c-core/src/doip_tcp_server_main.c`](../c-core/src/doip_tcp_server_main.c) | Passes the configured client-SA list, sends the complete Response, then applies the explicit close action and resets state on client cleanup. |
| [`c-core/tests/test_doip_gateway.c`](../c-core/tests/test_doip_gateway.c) | Covers Type policy (including active-state rejection), address configuration/unknown SA, repeat Type switching, response action, and reset/re-activation. |
| [`c-core/tests/test_doip_routing_activation_state.c`](../c-core/tests/test_doip_routing_activation_state.c) | Covers first activation, same-SA repeat, different-SA `0x02`, and state preservation/reset. |
| [`c-core/tests/test_doip_tcp_server.c`](../c-core/tests/test_doip_tcp_server.c), [`c-core/tests/test_doip_tester.c`](../c-core/tests/test_doip_tester.c) | Covers response/close behavior, same-connection repeat and Type switching, reconnect after close, and updated server configuration calls. |
| [`README.md`](../README.md) and [`docs/technical-guide/en/`](technical-guide/en/) | Synchronizes supported behavior, configuration, close behavior, and explicit multi-socket/optional-feature limits. |

No CMake target changes or new test framework were required. The public Gateway/server initialization API takes an exact configured client-SA list; Gateway message processing reports `KEEP_OPEN` or `CLOSE_AFTER_RESPONSE`. No portable Winsock handle or synthetic connection ID was added.

## 9. Known Limitations and Deferred Features

- The server is single-client and does not accept a contender while a current client is being serviced. Consequently, capacity rejection `0x01` and cross-socket duplicate-SA rejection `0x03` are not implemented.
- `0x04` (authentication), `0x05` (confirmation rejection), `0x07` (TLS-required activation), and `0x11` (confirmation required) are Deferred / Not Implemented. No related state machine exists and these codes are not generated. Resolve the `0x04` socket disposition before any future authentication implementation.
- TLS, additional authentication, confirmation, and VM-specific Request/Response extensions are not implemented. Base Request/Response forms are supported (7-byte Request and 9-byte Response).
- No per-connection inactivity timers, Alive Check, full connection table, or general DoIP state machine is implemented.
- The project does not establish vehicle-specific address allocation. The configured demo addresses are explicit project inputs; they do not prove a real deployment allocation.
- This is not a complete or certified ISO 13400-2 implementation. Vehicle discovery, general diagnostic message handling/forwarding, the complete Payload Type set, multi-socket behavior, and the optional features above remain outside scope.

## 10. Phase 1.1 Implementation Order and Status

1. **Configure address and Type policy — Completed.** Gateway accepts an explicit unique client-SA list; the demo configures `0x0E00` and `0x0E01`; both mandatory Types `0x00` and `0x01` are supported.
2. **Implement Gateway decision order — Completed.** Decode structure and verify response capacity, then validate Type, validate exact configured SA, and finally inspect/update the single Routing Activation context.
3. **Implement state behavior — Completed.** First valid activation and same-SA repeat return `0x10`; a different configured SA on the same active context returns `0x02` without rebinding.
4. **Implement response/transport lifecycle — Completed for generated codes.** Gateway returns an explicit connection action; Server closes only after fully sending `0x00`, `0x02`, or `0x06`; normal `0x10` keeps the socket open; cleanup resets state.
5. **Add core and Winsock tests — Completed for supported architecture.** Tests cover Type/SA policy, repeats and Type switching, active-state rejection, response action, closure, disconnect/reset, and reactivation.
6. **Record architecture boundaries — Completed.** `0x01`/`0x03`, timers, Alive Check, authentication, confirmation, and TLS remain explicit limitations; no multi-client or asynchronous architecture was introduced.
7. **Future extension (not part of this phase).** If implementing `0x01`/`0x03`, add a real synchronous contender path and tests that preserve the existing socket. Implement optional security/confirmation and timers only with a separately verified standard trace.

## 11. Remaining Verification Items and Decisions

1. **Vehicle address allocation:** Table 13 supplies allocation categories, not this project's vehicle-specific allocation. The demo configures Tester SAs `0x0E00`, `0x0E01`, and Entity SA `0x1000`; a deployment owner must verify these against the applicable VM profile.
2. **Unknown/category-invalid SA classification:** Runtime Gateway policy uses exact configured membership and maps non-members to `0x00`. Whether a specific address is allocated to a Tester role is a vehicle-profile/configuration responsibility; no generic range validator is claimed.
3. **`0x04` lifecycle interpretation:** Table 49, Table 48, and REQ 3.DoIP-128 leave the combined registration/reset/socket disposition unclear in this review. Authentication is optional and deferred; obtain an authoritative interpretation before implementing it.
4. **Multi-socket requirements:** REQ 3.DoIP-060/150 define conditions for `0x01`/`0x03`, but this Server does not accept a contender while the current client is active. Supporting these scenarios requires a deliberately scoped synchronous contender path; it is not implemented here.
5. **Timers and general lifecycle:** REQ 3.DoIP-079–082 and 3.DoIP-127/132/133/153 cover timer/lifecycle behavior beyond the current immediate disconnect/close cleanup. A future connection-lifecycle phase must define timer and Alive Check scope.
6. **VM-specific extensions:** The Request/Response codecs do not implement optional 4-byte VM-specific extension fields from Tables 46/48. Keep this explicit until a concrete VM extension is specified.

The three priority questions are resolved in code and tests for the present scope: mandatory Types `0x00`/`0x01` are accepted; unsupported Types receive `0x06`; `0x04` is not generated; same-socket/same-SA repeat acceptance does not require the Activation Type to match. These project decisions do not imply complete ISO 13400-2 compliance or resolve optional Type-specific security/confirmation behavior.
