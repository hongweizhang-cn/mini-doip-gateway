# mini-doip-gateway

A lightweight C99 learning and demonstration project for a DoIP Gateway and Tester Simulator.

The project explores selected Automotive Ethernet and DoIP mechanisms defined by ISO 13400-2:2019, including Vehicle Identification over IPv4 UDP, Vehicle Announcement scheduling, TCP stream framing, and Routing Activation. It includes Windows Winsock Gateway and Tester paths, unit tests, and UDP/TCP integration tests.

This is an educational implementation, not a complete ISO 13400 implementation or a certified product.

## Architecture

```mermaid
flowchart LR
    Tester["Tester Simulator"]
    Discovery["Tester UDP Discovery"]
    TCPTester["Tester TCP Client"]
    UDP["Windows UDP Discovery Server"]
    TCP["Windows TCP Server"]
    Gateway["Gateway Core + Vehicle Identity"]
    RA["Routing Activation"]
    Codecs["Vehicle Identification + RA Codecs"]
    Message["DoIP Message Codec"]
    Header["Generic Header Codec"]

    Tester --> Discovery
    Discovery -->|"UDP: Identification Request"| UDP
    UDP -->|"UDP: Response / Announcement"| Discovery
    Discovery -->|"explicit selection"| TCPTester
    TCPTester -->|"TCP: Routing Activation Request"| TCP
    TCP -->|"complete DoIP message"| Gateway
    Gateway --> RA
    Gateway --> UDP
    Gateway --> Message
    RA --> Codecs
    Message --> Header
    Codecs --> Message
```

- **Tester Simulator** can use direct TCP Routing Activation or discover Entities over UDP, collect responses, require explicit selection, and then hand the selected IPv4 address and Logical Address to the existing TCP client.
- **TCP Server** accepts one client at a time. It reads the fixed 8-byte Generic Header first, checks the declared Payload Length against its configured local limit, receives the entire payload, then passes one complete DoIP message to Gateway Core. It sends the complete encoded response using a send loop.
- **UDP Discovery Server** independently receives one complete DoIP message per IPv4 datagram, handles generic/EID/VIN Vehicle Identification Requests, returns matching Table 5 responses to each requester's endpoint, and schedules initial limited-broadcast Announcements.
- **Gateway Core** owns the single Vehicle Identity and Routing Activation state. The UDP server borrows the same identity; it does not change Routing Activation state.
- **Protocol codecs** encode/decode Vehicle Identification and Routing Activation payloads. Generic Header and message framing are shared without conflating UDP datagrams and TCP streams.

## Features

- C99 DoIP Generic Header encoding and decoding for the ISO 13400-2:2019 ordinary version pair `0x03/0xFC`; Vehicle Identification Requests also have a narrowly scoped `0xFF/0x00` default-version decoder.
- Fixed-size Vehicle Identity data model for VIN, EID, GID, Entity Logical Address, Further Action Required, and VIN/GID synchronization status.
- Vehicle Identification Request payload codecs for generic, EID, and VIN requests, plus the 33-byte Vehicle Announcement/Identification Response codec.
- IPv4 Gateway UDP Discovery on port 13400, including request matching, response endpoint handling, limited-broadcast announcement scheduling, and strict datagram framing.
- Tester IPv4 UDP Discovery with a 49152-65535 request source port, response collection, unsolicited Announcement listening, bounded records, and explicit Entity selection.
- Basic Routing Activation Request (7-byte payload) and Response (9-byte payload) encoding and decoding.
- Gateway processing of complete Routing Activation Request messages, including support checks for Activation Types `0x00` and `0x01` and an exact configured client Source Address allow-list.
- A minimal single-socket Routing Activation state model: the first known client request activates routing; a repeat using the same SA and either supported Activation Type succeeds; a different configured SA on that same socket receives `0x02`.
- Response Codes `0x00`, `0x02`, and `0x06` are sent before the current TCP_DATA socket is closed. Successful `0x10` responses keep the socket open.
- A Windows Winsock TCP Server with a single-client service loop, bounded payload buffering, TCP short-read handling, and complete-send handling.
- A Windows Tester Simulator that validates the response Header, Payload Type, Payload Length, Response Body, client/entity logical addresses, and Response Code. It reports success only for Response Code `0x10` and matching logical addresses.
- The Tester uses a 3-second connection timeout and a 5-second total deadline for its send operation and for each exact-read stage (response Header and response Payload).
- Unit tests for protocol, identity, codec, and scheduling modules, plus Windows TCP/UDP Gateway and Tester integration tests.

The TCP Server's 4096-byte maximum payload and the Tester's corresponding receive limit are local implementation safety limits, not a claim about the general maximum defined by the DoIP standard.

## Build and Test

The project uses CMake and requires a C99 compiler. On Windows, the TCP Server, Tester, and their socket integration tests use Winsock (`ws2_32`). The CMake configuration only adds those transport-specific targets on Windows; the protocol core and its portable unit tests are separate from the Winsock targets. A Windows C compiler and CMake generator supported by that compiler must be available.

From PowerShell at the repository root:

```powershell
cmake -S . -B build
cmake --build build
ctest --test-dir build -V
```

The `ctest` command runs the tests registered by the configured platform build. On Windows this includes TCP Server, Gateway UDP Server, Tester, and Tester Discovery integration tests; on other platforms, the Windows-only targets are not configured.

## End-to-End Demo

The Windows executables are built under `build\c-core`.

Open two PowerShell terminals in the repository root. In terminal A, start the Gateway (it starts its TCP Server and UDP Discovery worker):

```powershell
.\build\c-core\doip_tcp_server.exe 127.0.0.1 13400
```

The server binds to the provided IPv4 address and port and prints its listening endpoint. Press **Ctrl+C** in terminal A to stop it.

In terminal B, run the Tester:

```powershell
.\build\c-core\doip_tester.exe 127.0.0.1 13400 0x0E00 0x1000
```

The arguments are server IPv4 address, TCP port, Tester Logical Address, and expected DoIP Entity Logical Address. The Tester sends a basic Routing Activation Request and reports success only after receiving and validating a Routing Activation Response with matching logical addresses and Response Code `0x10`. Connection failures, malformed or incomplete responses, mismatched addresses, and non-success Response Codes result in a failure exit status.

To exercise Vehicle Discovery, use the same local endpoint and select an Entity when prompted:

```powershell
.\build\c-core\doip_tester.exe --discover 127.0.0.1 13400 0x0E00 generic --no-announcements
```

`--no-announcements` avoids binding the Tester listener to UDP 13400 on the same host where the Gateway already owns that port. The Tester still receives solicited responses on its bound dynamic request port, then requires explicit selection before opening TCP. The built-in demonstration identity has no VIN and uses simulator EID/GID values; it is not a real vehicle identity.

To run the same local demonstration with managed startup and cleanup, use the Windows PowerShell helper:

```powershell
.\scripts\demo-doip.ps1
```

It defaults to `127.0.0.1:13400`. Use `-ServerAddress` and `-Port` to select another endpoint. The script requires both `doip_tcp_server.exe` and `doip_tester.exe` in `build\c-core`; build first using the commands above.

## Protocol Scope and Limitations

### Implemented

- ISO 13400-2:2019 ordinary Generic Header version `0x03/0xFC`; `0xFF/0x00` handling is limited to the supported Vehicle Identification Request context.
- Vehicle Identification payload types `0x0001` through `0x0004`, with fixed-length byte-preserving codecs.
- IPv4 Gateway UDP request handling and initial Vehicle Announcement scheduling.
- Tester UDP response collection and explicit Discovery-to-TCP handoff.
- A complete-message Gateway path for Routing Activation Request and Response.
- A Windows single-client TCP demonstration path and a Tester for direct or discovery-based handoff.

### Simplifications

- The state manager holds one logical client context, not a multi-connection state table.
- The default server configuration recognizes the explicitly configured Tester Source Addresses `0x0E00` and `0x0E01`. These are project allocations selected from the Table 13 external regulatory diagnostic test equipment range; this is not a claim that either address is universally allocated or that this demo implements regulated diagnostic services.
- Only Activation Types `0x00` and `0x01` are supported. Any other Type is rejected with `0x06`; optional VM-specific Types are not treated as supported merely because ISO 13400 permits VM-specific definitions.
- The same-socket, different-SA case returns `0x02`. The Gateway does not generate `0x03`, which requires the same SA to be active on a different TCP_DATA socket.
- The synchronous server does not accept and reject a contender while another client is active; consequently the socket-capacity `0x01` path is not implemented. The server does not claim support for all concurrent-socket Routing Activation cases.
- Only the selected DoIP functions are implemented; passing the project tests does not establish full ISO conformance.
- The basic request and response forms do not include OEM-specific extension data.
- The TCP Server and Tester use a local 4096-byte payload bound.

### Not implemented

- A complete ISO 13400 state machine, every standardized response code, or official conformance/certification.
- Multiple simultaneous TCP clients, contender rejection, Response Code `0x01`, or cross-socket duplicate-SA handling with `0x03`.
- Additional authentication and Response Code `0x04`, confirmation and Response Codes `0x05`/`0x11`, or TLS and Response Code `0x07`. These optional features are deferred; the project does not create authentication or confirmation state.
- Alive Check, Diagnostic Message handling, or end-to-end diagnostic forwarding.
- IPv6 discovery, complete `A_Vehicle_Discovery_Timer` behavior, VIN/GID synchronization, Central Security, and multiple DoIP Entities.
- Integration with a real vehicle-side ECU or network.
- OEM-specific extension data.
- A POSIX/Linux TCP Server implementation; the current TCP Server and Tester use Windows Winsock.

## Repository Structure

```text
.
├── CMakeLists.txt
├── README.md
├── scripts/
│   └── demo-doip.ps1
└── c-core/
    ├── CMakeLists.txt
    ├── include/
    │   ├── doip_gateway.h
    │   ├── doip_header.h
    │   ├── doip_message.h
    │   ├── doip_payload.h
    │   ├── doip_payload_type.h
    │   ├── doip_routing_activation.h
    │   ├── doip_routing_activation_request.h
    │   ├── doip_routing_activation_response.h
    │   ├── doip_routing_activation_state.h
    │   ├── doip_tcp_server.h
    │   ├── doip_tester.h
    │   ├── doip_tester_discovery.h
    │   ├── doip_types.h
    │   ├── doip_udp_server.h
    │   ├── doip_vehicle_identification.h
    │   └── doip_vehicle_identity.h
    ├── src/
    │   ├── doip_gateway.c
    │   ├── doip_header.c
    │   ├── doip_message.c
    │   ├── doip_payload.c
    │   ├── doip_routing_activation.c
    │   ├── doip_routing_activation_request.c
    │   ├── doip_routing_activation_response.c
    │   ├── doip_routing_activation_state.c
    │   ├── doip_tcp_deadline.c
    │   ├── doip_tcp_deadline.h
    │   ├── doip_tcp_server.c
    │   ├── doip_tcp_server_main.c
    │   ├── doip_tester.c
    │   ├── doip_tester_discovery.c
    │   ├── doip_tester_main.c
    │   ├── doip_udp_ipv4.c
    │   ├── doip_udp_ipv4.h
    │   ├── doip_udp_schedule.c
    │   ├── doip_udp_schedule.h
    │   ├── doip_udp_server.c
    │   ├── doip_vehicle_identity.c
    │   ├── doip_vehicle_identification.c
    │   └── doip_vehicle_identification.c
    └── tests/
        ├── CMakeLists.txt
        ├── test_doip_gateway.c
        ├── test_doip_header.c
        ├── test_doip_message.c
        ├── test_doip_payload.c
        ├── test_doip_tcp_deadline.c
        ├── test_doip_routing_activation.c
        ├── test_doip_routing_activation_request.c
        ├── test_doip_routing_activation_response.c
        ├── test_doip_routing_activation_state.c
        ├── test_doip_tester_discovery.c
        ├── test_doip_tcp_server.c
        ├── test_doip_tester.c
        ├── test_doip_udp_schedule.c
        ├── test_doip_udp_server.c
        ├── test_doip_vehicle_identity.c
        └── test_doip_vehicle_identification.c
```

The TCP Server and Tester source files are included in Windows builds. Their tests are likewise registered only when configuring on Windows.

## Future Work

Potential future work, not included in the current implementation:

- Broader protocol boundary and malformed-message tests.
- Complete `A_Vehicle_Discovery_Timer` behavior, VIN/GID synchronization, IPv6, and multi-Entity discovery.
- Diagnostic Message processing and forwarding.
- More precise protocol error classification.
- A Linux/POSIX TCP Server adaptation.
- Continuous Integration builds and tests across supported compilers/platforms.
