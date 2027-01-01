# Phase 1.3-D - Tester UDP Discovery Design

## 1. Scope and Objectives

Phase 1.3-D adds IPv4 UDP Discovery to the Windows Tester. It sends generic,
EID, or VIN Vehicle Identification Requests, collects all usable responses for
the configured collection window, keeps a bounded set of discovered DoIP
Entities, and requires explicit Entity selection before opening the existing
TCP Tester connection.

The implementation reuses the Phase 1.3-B Vehicle Identification codec and
the Phase 1.3-C UDP source-address filter. The existing direct TCP invocation
and Routing Activation API remain available. This work does not claim complete
ISO 13400-2 compliance.

## 2. ISO 13400-2:2019 References

The local `docs/standards/ISO 13400-2-2019.pdf` is the primary protocol
reference.

| Reference | Requirement / behavior | Implementation |
|---|---|---|
| Clause 7.4, Tables 2-4, REQ 8.DoIP-046/-047/-048 | Generic, EID, and VIN Vehicle Identification Request payloads | Existing Phase 1.3-B codecs encode 0, 6, and 17 payload bytes |
| Clause 7.4, Table 5, REQ 8.DoIP-049 | Vehicle Announcement / Vehicle Identification Response payload | Existing 33-byte response decoder is reused |
| Clause 9.2, Table 16, REQ 7.DoIP-156 | Default Protocol Version `0xFF/0x00` is scoped to Vehicle Identification Requests | Request-specific Header encoder is used; responses use ordinary strict Header decoding |
| Clause 9.3, REQ 7.DoIP-031 | Broadcast/multicast source addresses are ignored for normal processing | Shared IPv4 source filter drops these responses |
| Clause 9.3, REQ 7.DoIP-122 | One complete DoIP message per UDP datagram | Each received datagram is validated independently; exact total length is required |
| Clause 11.2, Table 17, REQ 4.DoIP-010 | Tester listens on `UDP_DISCOVERY` for unsolicited messages | Optional-by-configuration, enabled by default listener socket binds UDP 13400 |
| Clause 11.2, Table 41, REQ 4.DoIP-135 | Tester request source uses a dynamically assigned port in 49152-65535 | Request socket is bound before sending; an out-of-range system ephemeral port triggers a bounded scan of the required range |
| Clause 11.2, Table 41, REQ 4.DoIP-136 | Tester listens on its dynamic request port before transmitting and continues for `A_DoIP_Ctrl` | Bound request socket is active before `sendto`; response collection continues for 2 s |
| Clause 11.2, Table 41, REQ 4.DoIP-137 | Identification responses are addressed to the requester's dynamic port; the response source port may be 13400 or dynamic | Responses are received on the request socket without restricting their source port |
| Table 12, `A_DoIP_Ctrl` | 2 s maximum response collection time for a broadcast discovery operation | A monotonic 2 s deadline is used; the implementation also applies it to EID/VIN queries as a project policy |

The request destination port and response destination port are different
roles. Requests are sent to the configured DoIP UDP discovery endpoint
(normally UDP 13400). A solicited response is received at the Tester request
socket's dynamic source port. Unsolicited Announcements are received on the
separate UDP_DISCOVERY listener at UDP 13400.

## 3. UDP Architecture

`doip_tester_discovery` owns the Tester UDP lifecycle and discovery state.
`doip_udp_ipv4` is a small internal helper shared with the Gateway UDP module
for enumerating local IPv4 addresses and netmasks. The existing
`doip_udp_ipv4_source_is_broadcast_or_multicast()` helper is reused for source
filtering.

Two independent sockets serve different protocol roles:

1. A dynamically bound request socket receives solicited responses and sends
   requests. It is bound before the first request.
2. An optional listener bound to UDP_DISCOVERY port 13400 receives unsolicited
   Vehicle Announcements.

Both sockets use bounded datagram buffers and nonblocking receive with
`select()`. A datagram is accepted only when it contains one complete standard
version `0x0004` message with exactly 33 payload bytes and either a configured
VIN or a configured EID/GID pair. No response source-port assumption is made.
Broadcast/multicast source
addresses and malformed/trailing data are ignored and counted.

The listener is enabled by default in the CLI. On a host where a Gateway
already owns UDP 13400, use `--no-announcements` for a local request/response
demonstration; production Tester/Gateway deployments are expected to use
separate endpoints.

## 4. Socket Lifecycle

Initialization enumerates IPv4 interfaces, starts Winsock, and first binds
the request socket to the selected local address and port zero. If the OS
assigns a port below 49152, it closes that socket and scans the required
49152-65535 range from a monotonic-time-derived starting point. The request
socket is always bound before a request is sent. When requested, it then
binds the independent announcement listener to UDP 13400. Any partial startup
failure closes created sockets and balances Winsock startup.

`doip_tester_discovery_run()` sends one complete datagram, then collects
responses until its monotonic `GetTickCount64()` deadline. It uses `select()`
with at most 100 ms slices, allowing cancellation without blocking the TCP
path. It does not create a worker thread. `cancel()` requests bounded
cancellation; `close()` must be called after `run()` returns. `clear()` removes
the collection and selection while sockets remain open.

## 5. Vehicle Identification Request Handling

The request API supports:

- Generic Vehicle Identification Request, Payload Type `0x0001`.
- Vehicle Identification Request with EID, Payload Type `0x0002`.
- Vehicle Identification Request with VIN, Payload Type `0x0003`.

All three use the Phase 1.3-B Request-specific `0xFF/0x00` Header encoder.
Request payload bytes are copied from fixed-size arrays; no VIN/EID C-string
handling is used. Each query currently uses the same 2 s collection window.
Applying the window to parameterized queries is a project behavior; the
Table 12 `A_DoIP_Ctrl` value is the standards basis for the broadcast
collection period.

## 6. Response Collection and Selection

The collection has a fixed capacity of 32 records. Records retain IPv4
address, UDP response source port, the complete decoded Table 5 identity,
last-seen monotonic time, and response count. Repeated records with a configured EID and the same Entity Logical Address
are merged. When both records lack a configured EID, the endpoint and Logical
Address are used as fallback, with configured VIN bytes used to distinguish
conflicting identities where available. A record with configured EID is never
merged with one without EID solely because the endpoint, Logical Address, and
VIN match. A full collection does not overwrite prior entries and continues
to the deadline.

Selection is never automatic. The API supports explicit index, exact VIN,
exact EID, and IPv4 plus Entity Logical Address selection. VIN/EID selections
that match more than one Entity return `DOIP_RESULT_AMBIGUOUS`. The CLI lists
the complete fixed-byte VIN/EID and address information and prompts for an
explicit record index; only then does it pass that Entity's IPv4 address and
Logical Address to the existing `doip_tester_run()` TCP/Routing Activation
flow.

## 7. Error Handling

The module follows `doip_result_t` and retains Winsock/system error details
for initialization and runtime failures. Invalid arguments, malformed
requests, unavailable sockets, cancellation, missing selections, ambiguous
matches, and capacity pressure have explicit states/results. A malformed
incoming response is discarded and counted rather than converted to a
success-shaped record. The Gateway's Routing Activation state is unaffected
by Tester Discovery.

## 8. Unit and Integration Test Coverage

The `test_doip_tester_discovery` CTest target uses loopback UDP and TCP:

- Confirms a dynamic request source port is bound before sending.
- Exercises identity validity and keeps same-endpoint records with different
  EID configuration states distinct.
- Runs a real Gateway UDP server through Tester discovery, explicit selection,
  and TCP Routing Activation (in addition to the fake multi-Entity responder
  scenarios).
- Verifies generic, EID, and VIN request Header/payload bytes at a fake UDP
  responder.
- Collects multiple responses throughout the full 2 s window and rejects a
  trailing-byte datagram.
- Receives an unsolicited Announcement through the independent UDP 13400
  listener and verifies duplicate tracking.
- Preserves multiple Entities sharing a VIN, reports VIN selection ambiguity,
  and selects the intended Entity by exact EID.
- Verifies the selected record retains IPv4, source UDP port, and Entity
  Logical Address.
- Exercises explicit index bounds, collection clearing, and cancellation.
- Hands the selected Entity to the existing Gateway TCP Server and verifies a
  successful Routing Activation response.

The listener test sends its unsolicited Table 5 message to loopback UDP 13400;
the production announcement destination remains the Gateway's standard
UDP_DISCOVERY endpoint. No external broadcast reception is required. If UDP
13400 is already occupied on the test host, that listener-specific assertion
is skipped and the remaining dynamic-port discovery/handoff test still runs.

## 9. Limitations and Deferred Items

- IPv4 and Windows Winsock only; no IPv6 multicast discovery.
- No complete `A_Vehicle_Discovery_Timer` retry procedure.
- The fixed 32-Entity capacity is a project limit; overflow is reported and
  existing records are retained.
- No persistent discovery database, live interface-change tracking, or
  multi-network-interface request policy.
- No VIN/GID synchronization, Central Security, or multi-vehicle simulation.
- The 2 s `A_DoIP_Ctrl` collection behavior is implemented, but no broader
  claim of DoIP conformance is made.

Phase 1.3-D validates the selected Tester Discovery and UDP-to-TCP handoff
behavior only. Phase 1.3-E remains responsible for final cross-phase
integration review and documentation.
