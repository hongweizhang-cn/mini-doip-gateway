# Phase 1.3-E - Cross-Phase Integration Review

## 1. Executive Summary

The Phase 1.3-A through 1.3-D implementation forms a working, scoped IPv4
Vehicle Discovery flow: the Tester sends a Vehicle Identification Request,
the Gateway returns a matching Vehicle Identification Response, the Tester
collects and displays the Entity, the user explicitly selects it, and the
existing TCP Routing Activation exchange follows.

The review found and corrected a standards-version mismatch in ordinary
Generic Headers, a Tester dynamic-port edge case, weak response admission and
Entity deduplication behavior, unsupported further-action handoff, and
duplicated TCP Server Logical Address state. A real Gateway UDP-to-TCP
loopback scenario was added to the existing Tester Discovery integration
target.

This closes Phase 1.3 as a project-scoped feature set only. The implementation
does not claim full ISO 13400-2:2019 conformance or certification.

## 2. Review Scope and Evidence

The review covered the Roadmap, README, Phase 1.3-A/B/C/D design documents,
the earlier Vehicle Identification assessment, identity and codec modules,
Gateway UDP scheduling and transport, Tester Discovery and CLI, TCP Server,
TCP Tester, Routing Activation, and their CMake-registered tests. The local
`docs/standards/ISO 13400-2-2019.pdf` was used as the normative reference.
The standard PDF was not modified.

At review start the working tree was clean. The reviewed baseline was commit
`ea593e8` (Phase 1.3-D). No commit was created during this review.

## 3. Integrated Architecture

- `doip_gateway_t.vehicle_identity` is the authoritative Gateway VIN, EID,
  GID, Entity Logical Address, Further Action Required, and synchronization
  status. The TCP and UDP paths use this same Gateway-owned identity.
- The UDP Server borrows the identity as read-only for its lifetime. Gateway
  configuration is complete before its worker starts; Routing Activation
  changes only Routing Activation state.
- The Vehicle Identification codec owns the fixed-size payload layouts and
  narrowly scoped default-version Request Header decode. The UDP and TCP
  transports share protocol codecs but retain distinct datagram and stream
  framing rules.
- Ordinary DoIP messages use the ISO 13400-2:2019 Generic Header version pair
  `0x03/0xFC`. The general Header decoder and TCP path remain strict. The
  Discovery-specific Header helper accepts `0xFF/0x00` only for Vehicle
  Identification Request Payload Types `0x0001`, `0x0002`, and `0x0003`;
  Identification Responses and ordinary TCP messages do not use that default
  version pair.
- The Gateway executable runs the synchronous TCP Server and an independent
  UDP worker. The Tester uses a bound dynamic-port request socket and an
  optional listener socket on UDP_DISCOVERY port 13400.
- Tester Discovery records are bounded, retain decoded raw identity bytes, and
  are never selected automatically. An explicit selection passes the
  discovered IPv4 address and Logical Address to the existing TCP Tester.

### End-to-End Flow

1. Tester Discovery binds its request socket before sending.
2. It sends one complete `0x0001`, `0x0002`, or `0x0003` DoIP datagram.
3. Gateway UDP validates the complete datagram, Header, request length, and
   source address; EID/VIN requests are matched against the current identity.
4. Gateway encodes a `0x0004` Table 5 body from the same Gateway identity.
   The response destination is the request source IP and source UDP port.
5. Tester collects responses for its 2 s `A_DoIP_Ctrl` window and also checks
   its separate listener for unsolicited Announcements when enabled.
6. Tester validates the decoded identity, saves a usable Entity, and presents
   the results. Ambiguous VIN/EID selection is reported rather than silently
   choosing a record.
7. The user selects an Entity explicitly. Unsupported nonzero Further Action
   prevents the normal Routing Activation handoff.
8. Tester connects to the selected IPv4 address and sends Routing Activation
   to TCP port 13400; the Gateway responds using the same Entity Logical
   Address configuration.

## 4. Review Findings and Changes

| Finding | Impact | Resolution |
|---|---|---|
| Ordinary Generic Headers used `0x02/0xFD`, which Table 16 assigns to ISO 13400-2:2012, not the 2019 edition. | All ordinary TCP messages and `0x0004` responses used the wrong edition's version pair. | Changed the strict ordinary version to `0x03/0xFC`; updated encoders, normal fixtures, and regression tests. The Discovery-only `0xFF/0x00` rule remains restricted to Request payload types `0x0001`-`0x0003`. |
| Tester relied on `bind(port=0)` and failed if the OS selected a port below 49152. | A valid OS ephemeral assignment could prevent conforming Discovery startup. | Added fallback binding over the 49152-65535 range when the OS-assigned port is out of range; the selected socket is bound before sending. |
| Tester accepted decoded identities without validating Logical Address or status values. | Invalid Table 5 fields could enter the collection and be selected. | Tester admission now applies identity validation before checking configured VIN or EID/GID identity data. |
| Entity deduplication could merge records when one had configured EID and the other did not. | Distinct identity records at the same endpoint could be lost. | Deduplication now requires matching EID-configuration state; the missing-EID case uses endpoint/Logical Address fallback only when both records lack EID. |
| Identity validation rejected reserved `0x01`-`0x0F` Further Action values but accepted other unknown values. | Unsupported values could be treated as valid identity configuration. | Validation now accepts only `0x00` and `0x10`, the values represented by this project's Table 6 scope. Unknown values are rejected. |
| CLI could attempt ordinary Routing Activation after selecting an Entity requiring further action. | Central Security or another unsupported action could be silently bypassed. | CLI displays Further Action and synchronization status and stops before TCP handoff unless Further Action is `0x00`. Gateway discovery admission also remains limited to the supported no-action case. |
| TCP Server stored an unused duplicate Entity Logical Address beside the Gateway identity. | There was a second apparent source of truth. | Removed the redundant field; Gateway identity remains authoritative. |
| Tester integration coverage used a fake UDP responder for the discovery/handoff chain. | It did not prove the real Gateway UDP service interoperated with Tester Discovery and TCP Routing Activation. | Added an end-to-end loopback test using the real Gateway UDP and TCP Server modules. |
| Phase 1.3-C documentation described Table 17 as a port mapping. | The citation obscured the distinct payload-type and port tables. | Corrected the documentation: Table 17 is the Payload Type summary; Clause 9.4 Table 20 and Clause 11.2 Table 41 cover relevant port roles/assignments. |

No broad architecture rewrite was required. The existing UDP worker, scheduler,
Tester collection, and TCP Server lifecycle were retained.

## 5. ISO 13400-2:2019 Cross-Check

The table below distinguishes what the implementation exercises from
standardized functionality that remains outside this project's scope.

| Reference | Standard behavior checked | Current implementation and status |
|---|---|---|
| Clause 7.4, Tables 2-4; REQ 8.DoIP-046/-047/-048 | Generic, EID, and VIN Vehicle Identification Request formats | Implemented with exact 0-, 6-, and 17-byte payload lengths and fixed-size byte arrays. |
| Clause 7.4, Table 5; REQ 8.DoIP-049 | Announcement/Identification Response fields | Implemented as the fixed 33-byte payload; Logical Address is big-endian and identity bytes are preserved. |
| Clause 7.4; REQ 8.DoIP-050/-051 | Initial Announcement timing and delayed generic-request response | Scheduler uses Table 12's random 0-500 ms wait, 500 ms interval, and three sends. Generic request response uses a separate random wait in the specified range. |
| Clause 7.4; REQ 8.DoIP-052/-053 | VIN/EID matching response behavior | Matching configured VIN/EID requests receive a response; non-matches do not receive a fabricated Identification Response. |
| Clause 7.4; REQ 8.DoIP-123/-142; Table 1 | Entity identity and invalidity patterns | Gateway supports a configured VIN, or EID plus GID when VIN is absent. Raw all-zero/all-`0xFF` fields remain codec data, not C strings. Tester filters identities that cannot identify an Entity. Full VIN/GID synchronization is not implemented. |
| Clause 7.4, Tables 6-7 | Further Action and VIN/GID synchronization status | Model validates the supported `0x00`/`0x10` values. Gateway supports no Further Action only; synchronization status is carried, not synchronized by a procedure. |
| Clause 7.4; REQ 8.DoIP-125 | IPv4 Announcement target | Scheduler targets IPv4 limited broadcast `255.255.255.255:13400`; real external broadcast delivery is not used as a CI assertion. |
| REQ 8.DoIP-155 | IPv6 announcement behavior | Not implemented; IPv6 is outside this phase. |
| Clause 9.2, Table 16; REQ 7.DoIP-036/-037 | Generic Header and ordinary version pair | Ordinary ISO 13400-2:2019 messages use strict `0x03/0xFC`. The earlier `0x02/0xFD` project setting was corrected; it corresponds to the 2012 edition. |
| Clause 9.2, Table 16; REQ 7.DoIP-156 | Default Protocol Version for Vehicle Identification Requests | `0xFF/0x00` is accepted only by the Discovery Request Header helper for `0x0001`-`0x0003`; it is not accepted for `0x0004` or ordinary TCP messages. |
| Clause 9.3; REQ 7.DoIP-031 | Ignore datagrams with broadcast/multicast source addresses | Gateway and Tester filter broadcast/multicast source IPv4 addresses before normal processing. All-zero source addresses are additionally discarded as a local defensive policy. |
| Clause 9.3; REQ 7.DoIP-122 | One complete DoIP message per UDP datagram | Implemented: incomplete headers, payload length mismatch, truncation, and trailing bytes are rejected; there is no cross-datagram assembly. |
| Clause 9.4, Table 20; Clause 11.2, Table 41 | UDP/TCP endpoint roles and discovery port assignments | Gateway listens on UDP 13400; solicited response destination is the request source endpoint; Announcement destination is limited broadcast UDP 13400. Table 17 is the Payload Type summary, not the port table. |
| Clause 11.2; REQ 4.DoIP-010 | Tester listens on UDP_DISCOVERY for unsolicited messages | Implemented by the optional-by-configuration listener, enabled by default in CLI. Same-host port conflicts can require `--no-announcements`; this avoids any claim that unsolicited reception is active when disabled. |
| Clause 11.2, Table 41; REQ 4.DoIP-135 | Tester request source port is dynamically assigned in 49152-65535 | Implemented with `bind(port=0)` and an in-range fallback scan. The fallback branch is not forced by the current environment; tests verify the resulting bound port is in range. |
| Clause 11.2, Table 12; REQ 4.DoIP-136 | Listen before sending and collect during `A_DoIP_Ctrl` | Request socket is bound before sending; Tester collects for 2 seconds. |
| Clause 11.2; REQ 4.DoIP-137 | Gateway sends solicited response to dynamic Tester port; response source may be UDP_DISCOVERY or dynamic | Gateway uses the request's source IP/port; Tester accepts responses without restricting source UDP port. |

### Standard/Implementation Boundaries

- The local 2019 edition places Vehicle Identification in Clause 7.4. Earlier
  Phase 1.3-C planning references to Clauses 8.2/8.3 are not used as the
  normative basis for this implementation.
- Table 17 identifies Payload Types. Port roles are documented against Table
  20 and Table 41; Announcement and response destination rules are kept
  distinct.
- The Gateway starts its initial Announcement schedule after its UDP endpoint
  starts with local interfaces enumerated. It does not monitor later DHCP or
  interface changes; a changed address requires a restart to begin a new
  sequence.
- The demo EID/GID are configured simulator values. The project does not
  derive EID from a network adapter MAC address and makes no real-vehicle
  identity claim.
- The Tester listener is optional in the CLI for local-host port-conflict
  handling. In deployments where unsolicited Announcements are required, it
  must be enabled and able to bind UDP 13400.

## 6. Resource and Error Handling

- TCP and UDP sockets have independent initialization and stop paths. The
  executable owns the UDP worker thread and signals it to stop before
  returning.
- The UDP worker reads the borrowed identity but does not mutate it. The TCP
  server mutates only Routing Activation state.
- Tester Discovery is synchronous, uses bounded `select()` waits, supports
  cancellation, and closes its request/listener sockets before balancing its
  Winsock startup.
- UDP parsing is datagram-bounded. Tester response parsing rejects invalid
  Header version, wrong Payload Type, wrong exact length, invalid Logical
  Address/status, and unusable identity.
- Dynamic-port fallback is bounded to the finite required port range and
  reports bind/close failures through the existing result/error fields.

## 7. Test Results

On 2027-01-01, `cmake --fresh -S . -B build-phase1-3e` completed
configuration and generation successfully. The prior CTest log remained
intact through reconfiguration. `cmake --build build-phase1-3e --clean-first
--parallel` cleaned the generated build outputs and rebuilt all 54 Ninja
steps successfully. The complete
`ctest --test-dir build-phase1-3e --output-on-failure` run executed all 16
registered targets and passed **16/16**, with zero CTest failures and zero
CTest skips.

The Tester Discovery integration test did not report the UDP 13400
Announcement Listener port-conflict skip; its listener scenario ran in this
test execution. A pre-existing `LastTestsFailed.log` still contains a
2026-12-29 `test_doip_header` failure marker from an earlier run; the current
full CTest run includes and passes `test_doip_header`.

In the earlier 2026-12-29 repeat run, the following Windows integration
targets each passed three consecutive runs. The current full CTest run also
executed each target once:

- `test_doip_tcp_server`
- `test_doip_udp_server`
- `test_doip_tester`
- `test_doip_tester_discovery`

`test_doip_tester_discovery` now includes both fake multi-Entity coverage and a
real Gateway UDP Discovery -> Tester collection -> explicit selection -> TCP
Routing Activation flow. It also checks rejection of an invalid Logical
Address and keeps same-endpoint records with different EID configuration
states distinct.

Announcement timing, count, interval, and limited-broadcast destination are
covered by deterministic scheduler tests. The test suite does not depend on
receiving a real network broadcast. The dynamic-port fallback scan is not
forced under the current Windows port allocator; the regular port-zero path
and bound-range result are exercised.

`git diff --check` passed after final documentation updates. No standard PDF
was changed, and no Git commit was created.

## 8. Known Limitations and Deferred Work

- IPv6 discovery and IPv6 multicast announcements.
- Complete `A_Vehicle_Discovery_Timer` retry behavior.
- VIN/GID synchronization procedure and multi-Entity/multi-vehicle Gateway
  management.
- Central Security or any nonzero Further Action workflow.
- Dynamic network-interface/IP-change notification.
- Tester listener reception when UDP 13400 is unavailable or explicitly
  disabled.
- Real external limited-broadcast delivery under multiple OS/network
  configurations.
- Complete DoIP state machine, diagnostic messages, Alive Check, and
  diagnostic forwarding.

## 9. Phase 1.3 Status

Phases 1.3-A, 1.3-B, 1.3-C, 1.3-D, and this cross-phase review are complete
for the selected single-Entity IPv4 Discovery scope. Phase 1.3 may be marked
**Completed (scoped)**. This status means the implemented workflow and its
tests are integrated; it does not mean full ISO 13400-2:2019 conformance.

The next recommended work package is Phase 1.4 ECU Configuration and Routing.
