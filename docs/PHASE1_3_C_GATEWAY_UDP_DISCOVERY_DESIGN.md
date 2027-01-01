# Phase 1.3-C - Gateway UDP Discovery and Announcement Design

## 1. Scope and Objectives

Phase 1.3-C adds a Windows IPv4 UDP Discovery endpoint for the single DoIP
Entity represented by the Gateway. It receives Vehicle Identification
Requests on UDP port 13400, responds to generic requests after the configured
random wait, answers matching EID/VIN requests, and schedules the initial
Vehicle Announcement sequence.

The implementation reuses `doip_vehicle_identity_t` and the Phase 1.3-B
Vehicle Identification codec. It does not change Routing Activation state or
the synchronous TCP server implementation. A single UDP worker thread is
started by the executable because a UDP receive loop cannot share the existing
blocking TCP accept/client loop without changing its behavior.

This phase does not implement Tester-side discovery, IPv6, multiple Entities,
VIN/GID synchronization, Central Security, or dynamic network-interface
change detection. It does not claim complete ISO 13400-2 compliance.

## 2. ISO 13400-2:2019 References

The local `docs/standards/ISO 13400-2-2019.pdf` is the protocol source used
for this implementation.

| Reference | Relevant behavior |
|---|---|
| Clause 7.4, REQ 8.DoIP-046, Table 2 | Generic Vehicle Identification Request, Payload Type `0x0001`, no payload parameters |
| Clause 7.4, REQ 8.DoIP-047, Table 3 | EID request, Payload Type `0x0002`, six-byte EID |
| Clause 7.4, REQ 8.DoIP-048, Table 4 | VIN request, Payload Type `0x0003`, 17-byte VIN |
| Clause 7.4, REQ 8.DoIP-049, Table 5 | 33-byte Announcement/Identification Response body |
| Clause 7.4, REQ 8.DoIP-050, Table 12 | Initial announcement count and interval |
| Clause 7.4, REQ 8.DoIP-051, Table 12 | Randomly delayed response to a generic identification request |
| Clause 7.4, REQ 8.DoIP-052 / -053 | VIN/EID matching response conditions |
| Clause 7.4, REQ 8.DoIP-123 / -142 | Entity identification and conditional EID/GID support when VIN availability is not guaranteed |
| Clause 9.2, Table 16, REQ 7.DoIP-036 / -037 / -156 | Generic Header and narrow default-version handling |
| Clause 9.3, REQ 7.DoIP-031 / -122 | Ignore broadcast/multicast source addresses; one complete DoIP message per UDP datagram |
| Clause 9.4, Table 19 | Generic Header NACK codes for malformed/unsupported messages |
| Clause 9.4, Table 20; Clause 11.2, Table 41 | UDP/TCP port roles and UDP discovery/test-equipment ports |
| REQ 8.DoIP-125 | IPv4 Vehicle Announcement destination is limited broadcast |
| REQ 8.DoIP-155 | IPv6 announcement behavior, not implemented in this phase |

The requested references to Clauses 8.2 and 8.3 do not describe Vehicle
Identification in this local 2019 edition; those clauses concern the Service
Interface. Vehicle Identification and Announcement behavior is in Clause 7.4.
The implementation and this document use the clause numbering in the local
standard rather than carrying forward the mismatched clause references.

Table 12 defines `A_DoIP_Announce_Wait` as random 0-500 ms,
`A_DoIP_Announce_Interval` as 500 ms, and `A_DoIP_Announce_Num` as three
announcements. The wait applies to the initial announcement sequence and the
response to the generic (no-parameter) Vehicle Identification Request. The
implemented VIN/EID matching responses are immediate: REQ 8.DoIP-052/-053
require an Entity match and do not prescribe applying the generic-request
wait to these parameterized requests.

Table 17 is the DoIP Payload Type summary, not the UDP port mapping. Clause
9.4 Table 20 and Clause 11.2 Table 41 define the relevant port roles: requests
are sent to `UDP_DISCOVERY` port 13400; an Identification Response is sent
back to the request datagram's source IP address and source UDP port; an
Announcement is sent to IPv4 limited broadcast `255.255.255.255`, destination
UDP port 13400. The response destination port is not the server's discovery
port.

## 3. UDP Architecture

`doip_udp_server` owns the Windows UDP socket, datagram receive/send path,
request matching, response dispatch, and scheduler state. It uses:

- `doip_vehicle_identification_udp_discovery_header_decode()` for Header
  handling, including the `0xFF/0x00` request-only default-version pair;
- the Phase 1.3-B request decoders and
  `doip_vehicle_identification_response_encode()` for payloads;
- the identity instance owned by `doip_gateway_t` as its borrowed, read-only
  source of VIN, EID, GID, status, and Logical Address.

No separate Logical Address or Vehicle Identity copy is introduced. UDP
handling does not invoke Gateway message processing and does not change
Routing Activation state.

The TCP executable runs UDP on one dedicated Windows worker thread. This is
the smallest integration that keeps the current blocking, single-client TCP
loop intact. The UDP loop uses `select()` and monotonic `GetTickCount64()`
deadlines for both receive readiness and scheduled sends; it does not sleep
inside a request handler or block TCP progress.

The public lifecycle is `doip_udp_server_init()`,
`doip_udp_server_start()`, `doip_udp_server_run()`,
`doip_udp_server_request_stop()`, and `doip_udp_server_stop()`. The server
borrows a const pointer to the Gateway identity; callers must keep it alive
and unchanged for the server lifetime.

## 4. Socket Lifecycle

`doip_udp_server_init()` validates the bind address and identity but opens no
socket. `doip_udp_server_start()` independently calls `WSAStartup`, gathers
local IPv4 address/netmask pairs for directed-broadcast source filtering,
creates an IPv4 datagram socket, enables `SO_BROADCAST`, binds the requested
address/port, records the actual port, and starts the initial Announcement
deadline.

The executable binds UDP to `0.0.0.0:13400` and leaves the existing TCP bind
configuration unchanged. Tests use loopback and port zero. `run()` owns socket
and Winsock cleanup. A stop request only sets a thread-safe flag; `run()` sees
it within the bounded receive poll and releases its resources. If `run()` has
not started, `stop()` releases resources directly. Initialization and cleanup
are independent of the TCP Server lifecycle.

The receive buffer can hold the maximum IPv4 UDP payload. Each received
datagram is independently parsed; there is no stream-style exact-read,
cross-datagram assembly, or multi-message splitting. The decoded Header
Payload Length must equal the bytes remaining in that datagram. Trailing and
truncated bytes are not accepted as a second framing unit.

## 5. Vehicle Identification Request Handling

- **`0x0001` generic request:** require an empty payload and enqueue one
  response at a per-request random deadline in the Table 12 range.
- **`0x0002` EID request:** decode exactly six bytes and respond immediately
  only if the exact fixed-size EID matches the configured Entity EID.
- **`0x0003` VIN request:** decode exactly 17 bytes and respond immediately
  only if the exact fixed-size VIN matches the configured VIN.
- A non-matching EID or VIN request produces no Identification Response.
- A well-formed received `0x0004` Announcement is not a request for this
  Entity and is ignored. A malformed `0x0004` length receives a length NACK.
- A short Generic Header cannot be answered because there is no complete
  Header to identify. Broadcast, multicast, directed-broadcast, and unusable
  zero source addresses are ignored.

The identity admission policy accepts a configured VIN, or (when VIN is not
configured) a configured EID and GID. This reflects REQ 8.DoIP-123/-142 while
allowing Table 1 invalidity patterns to remain valid unconfigured data.
Further Action Required must be `0x00` for this server: Central Security and
VM-specific follow-up actions are not implemented. An incomplete VIN/GID
synchronization status is preserved in the payload and is not represented as
a completed synchronization procedure.

## 6. Response Generation

Responses are generated only with the Phase 1.3-B
`doip_vehicle_identification_response_encode()` function and the current
Gateway-owned identity. The 33-byte body retains the codec's Table 5 field
positions and Big-Endian Logical Address.

The response Generic Header uses the ordinary ISO 13400-2:2019 `0x03/0xFC` pair and Payload
Type `0x0004`. `sendto()` targets the source IP and source UDP port of the
request datagram. No response is tied to Routing Activation state.

Malformed Generic Headers receive Generic Header NACK code `0x00`; unknown
Payload Types receive code `0x01`; a full fixed pending-response queue
receives code `0x03`; and incorrect datagram or fixed payload lengths receive
code `0x04`, as defined by Table 19. Incoming Generic Header NACK messages
are ignored. Unsupported message sends are logged rather than converted to a
success result.

The pending generic-response queue is fixed at 64 entries. This capacity and
the resulting `0x03` response under queue exhaustion are project-level
resource policies, not ISO timing or capacity requirements.

## 7. Vehicle Announcement

The server schedules the initial Announcement sequence after the UDP endpoint
is started and its local IPv4 interfaces have been enumerated. The first
send has an independently generated wait in `[0, 500]` ms. Three
Announcements are sent to `255.255.255.255:13400`, with each subsequent send
scheduled 500 ms after the preceding send. Each payload is encoded through
the existing Table 5 response codec.

The wait generator is a small non-cryptographic xorshift PRNG seeded from the
Windows tick count. It is used only to spread discovery traffic; it is not a
security random source. The scheduler uses monotonic deadlines and the UDP
loop selects the nearest pending deadline, capped by a 100 ms stop/readiness
poll. Windows scheduling and socket delivery can add runtime jitter; the
implementation does not claim hard real-time transmission.

The Announcement target and timing are tested through deterministic internal
scheduler helpers. The integration test uses loopback for request/response
traffic and does not depend on receiving a real limited-broadcast datagram.
No network-interface-change notification is implemented; a later address
change requires a server restart to begin a new announcement sequence.

## 8. Timing and Scheduling

| Scenario | Implemented behavior | Basis |
|---|---|---|
| Server start after local IP/interface setup | Initial random wait 0-500 ms, then three Announcements separated by 500 ms | Table 12, REQ 8.DoIP-050 |
| Generic `0x0001` request | Independent random response delay 0-500 ms | Table 12, REQ 8.DoIP-051 |
| Matching EID/VIN request | Immediate response | REQ 8.DoIP-052/-053; no extra generic wait added |
| Socket/readiness wait | `select()` uses the earliest deadline and at most 100 ms polling | Project stop-responsiveness policy |
| Tester collection window / discovery retry | Not implemented | Deferred to Phase 1.3-D |

No `Sleep()` is used for discovery delays. Request timing state is independent
from Announcement timing state.

## 9. Error Handling

The module uses `doip_result_t` and records Winsock/system errors for socket
startup and lifecycle failures. Invalid required pointers and malformed
configuration are rejected before socket creation. Partial startup failures
close the socket and balance Winsock startup before returning. Runtime send
failures are reported and do not mutate Gateway or Routing Activation state.

Datagrams from broadcast or multicast source addresses are dropped before
request processing, consistent with REQ 7.DoIP-031. Directed IPv4 broadcast
addresses are recognized using local IPv4 address/netmask pairs; `/31` and
`/32` interfaces are not treated as having a directed broadcast address.

## 10. Unit and Integration Test Coverage

Two CTest targets were added:

- `test_doip_udp_schedule`: random-wait range, announcement deadline/count/
  interval boundaries, limited-broadcast destination and port, and limited,
  directed-broadcast, multicast, unicast, `/31`, and `/32` source-address
  classification.
- `test_doip_udp_server`: loopback socket startup/stop and resource cleanup;
  generic, EID, and VIN requests; standard and default Header versions;
  exact EID/VIN matching and mismatch behavior; source-endpoint response
  delivery and Table 5 payload fields; malformed/trailing/truncated
  datagrams; invalid Header versions; unsupported Payload Types; identity
  admission policy; and unchanged Routing Activation state.

Existing Routing Activation, TCP Server timeout, and Tester integration tests
remain in the full CTest suite.

## 11. Limitations and Deferred Items

- No Tester UDP Discovery client, response collection, Entity record storage,
  selection, or TCP connection handoff.
- No Tester `A_DoIP_Ctrl` response-collection window or complete
  `A_Vehicle_Discovery_Timer` retry procedure.
- No IPv6 discovery or IPv6 multicast announcement.
- No multi-Entity/multi-vehicle matching or scheduling.
- No VIN/GID synchronization procedure or Central Security activation.
- The executable has a demonstration EID/GID and no configured VIN; these
  are simulator values, not a real vehicle identity or interface-MAC claim.
- No live network-interface change handling or hard real-time guarantee.

Phase 1.3-C proves the selected IPv4 Gateway UDP Discovery, response, and
initial announcement behavior and its tests only. It does not establish
complete ISO 13400-2 conformance.
