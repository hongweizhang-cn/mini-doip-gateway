# Project Interview Notes

## Project Summary

`mini-doip-gateway` is an educational C99 implementation of selected DoIP functions. It combines fixed-size Vehicle Identity and Vehicle Identification codecs, an IPv4 UDP Gateway Discovery/Announcement path, a Tester Discovery and explicit-selection flow, and a Windows Winsock TCP Routing Activation path. The project is intentionally limited in scope and is not a complete ISO 13400 implementation or a certified product.

## Resume Bullet Drafts

- Implemented C99 DoIP Generic Header and Routing Activation Request/Response codecs with explicit big-endian field handling, bounded buffers, and input-length validation.
- Built a simplified Routing Activation Gateway Core and a Windows Winsock TCP server that reads complete messages from a TCP byte stream before passing them to the protocol core.
- Implemented a scoped IPv4 Vehicle Discovery flow with exact payload codecs, UDP datagram validation, scheduled announcements, bounded Tester collection, and explicit Discovery-to-TCP handoff.
- Added a Windows Tester Simulator and automated unit/integration tests covering response validation, partial TCP reads, malformed inputs, timeout behavior, and resource cleanup.

## Technical Interview Topics

1. **Why is TCP stream framing necessary?**  
   TCP provides an ordered byte stream, not message boundaries. The server reads the fixed 8-byte Generic Header first, validates its declared payload size against a local limit, then loops until the complete payload is received.

2. **Why not serialize a C structure by copying its memory?**  
   Structure padding, alignment, and host byte order are implementation-dependent. The codecs write and read each protocol field explicitly, including big-endian multi-byte values.

3. **How is the Generic Header validated?**  
   The ordinary decoder requires an 8-byte header and accepts ISO 13400-2:2019 version `0x03` with inverse `0xFC`. A separate Discovery Request decoder accepts `0xFF/0x00` only for Vehicle Identification Request payload types `0x0001` through `0x0003`.

4. **How does the Gateway handle Routing Activation state?**  
   It tracks one simplified logical-client context. The first request activates it, a repeat from the same address succeeds, and a different address receives the configured conflict code without replacing the stored address.

5. **How are buffer boundaries protected?**  
   Message and payload APIs check declared lengths and destination capacities before copying. The TCP server enforces its fixed 4096-byte local payload bound before reading the body.

6. **How are partial sends, partial receives, and timeouts handled by the Tester?**  
   Nonblocking Winsock operations are retried in loops. Connection establishment is bounded to 3 seconds; the complete send operation and each exact-read stage use a 5-second deadline, recalculated as remaining time for `select()`.

7. **Why are Gateway Core and TCP Server separate?**  
   Gateway Core consumes a complete encoded DoIP message and applies protocol/state logic; the Windows transport layer owns sockets, stream framing, connection lifecycle, and delivery of complete messages.

8. **What is the trade-off of the single-client server?**  
   It keeps connection ownership and Gateway state simple for a learning/demo project, but it does not support concurrent or multiple active clients.

9. **What would be needed to add Diagnostic Message forwarding?**  
   It would require defining and validating the relevant payload representation, adding a Gateway processing path and response/error behavior, and integrating a real downstream transport or ECU interface. Those behaviors are not implemented now.

10. **Which protocol behaviors are deliberately out of scope?**  
    The project does not implement the complete ISO 13400 state machine and response-code set, UDP Vehicle Identification, Alive Check, diagnostic forwarding, OEM-specific extensions, or official conformance.

11. **What is the scope of the 4096-byte limit?**  
    It is a local fixed-buffer resource policy used by the server and Tester, not a claim about the general maximum payload size defined by the DoIP standard.

12. **Which platform boundary matters?**  
    The protocol codecs, Gateway, and state model are C99 modules. The current TCP Server, Tester, and their socket integration tests are Windows-specific and use Winsock; a POSIX server port is future work.

## Scope and Limitations

- Only the basic Routing Activation Request and Response payload forms are handled end to end.
- The Gateway state model represents one logical client and applies a simplified activation policy; activation type and full authorization/business policy are not evaluated.
- The TCP Server handles one client at a time, uses a fixed local payload limit, and resets Routing Activation state when a client connection ends.
- The Tester validates the Generic Header, expected Response Payload Type and length, response body, logical addresses, and success Response Code. A non-success Response Code is reported as failure.
- The transport implementation and network integration tests are Windows Winsock-specific. Other platforms have not been established as supported for the TCP Server or Tester.
- The project is an educational implementation; it does not claim complete ISO 13400 behavior, production deployment, performance measurements, or official certification.

## Detailed Technical Documentation

### Chinese Documentation

1. [Project Overview](technical-guide/cn/00_PROJECT_OVERVIEW.md)
2. [System Architecture](technical-guide/cn/01_SYSTEM_ARCHITECTURE.md)
3. [DoIP Protocol and Message Format](technical-guide/cn/02_DOIP_PROTOCOL_AND_MESSAGE_FORMAT.md)
4. [Protocol Core Implementation](technical-guide/cn/03_PROTOCOL_CORE_IMPLEMENTATION.md)
5. [Routing Activation Implementation](technical-guide/cn/04_ROUTING_ACTIVATION_IMPLEMENTATION.md)
6. [TCP Server Implementation](technical-guide/cn/05_TCP_SERVER_IMPLEMENTATION.md)
7. [Tester Implementation](technical-guide/cn/06_TESTER_IMPLEMENTATION.md)
8. [Data Flow and Function Calls](technical-guide/cn/07_DATA_FLOW_AND_FUNCTION_CALLS.md)
9. [Error Handling and Boundary Conditions](technical-guide/cn/08_ERROR_HANDLING_AND_BOUNDARY_CONDITIONS.md)
10. [Build, Test, and Debugging](technical-guide/cn/09_BUILD_TEST_AND_DEBUGGING.md)
11. [Design Decisions and Trade-Offs](technical-guide/cn/10_DESIGN_DECISIONS_AND_TRADE_OFFS.md)
12. [Limitations and Future Improvements](technical-guide/cn/11_LIMITATIONS_AND_FUTURE_IMPROVEMENTS.md)
13. [Interview Q&A](technical-guide/cn/12_INTERVIEW_QA.md)

### English Documentation

1. [Project Overview](technical-guide/en/00_PROJECT_OVERVIEW.md)
2. [System Architecture](technical-guide/en/01_SYSTEM_ARCHITECTURE.md)
3. [DoIP Protocol and Message Format](technical-guide/en/02_DOIP_PROTOCOL_AND_MESSAGE_FORMAT.md)
4. [Protocol Core Implementation](technical-guide/en/03_PROTOCOL_CORE_IMPLEMENTATION.md)
5. [Routing Activation Implementation](technical-guide/en/04_ROUTING_ACTIVATION_IMPLEMENTATION.md)
6. [TCP Server Implementation](technical-guide/en/05_TCP_SERVER_IMPLEMENTATION.md)
7. [Tester Implementation](technical-guide/en/06_TESTER_IMPLEMENTATION.md)
8. [Data Flow and Function Calls](technical-guide/en/07_DATA_FLOW_AND_FUNCTION_CALLS.md)
9. [Error Handling and Boundary Conditions](technical-guide/en/08_ERROR_HANDLING_AND_BOUNDARY_CONDITIONS.md)
10. [Build, Test, and Debugging](technical-guide/en/09_BUILD_TEST_AND_DEBUGGING.md)
11. [Design Decisions and Trade-Offs](technical-guide/en/10_DESIGN_DECISIONS_AND_TRADE_OFFS.md)
12. [Limitations and Future Improvements](technical-guide/en/11_LIMITATIONS_AND_FUTURE_IMPROVEMENTS.md)
13. [Interview Q&A](technical-guide/en/12_INTERVIEW_QA.md)
