# Phase 1.3-B - Vehicle Identification Message Codec Design

## 1. Scope and Objectives

Phase 1.3-B adds C99 payload codecs for:

- Vehicle Identification Request (`0x0001`);
- Vehicle Identification Request with EID (`0x0002`);
- Vehicle Identification Request with VIN (`0x0003`);
- Vehicle Announcement / Vehicle Identification Response (`0x0004`).

It also provides a narrow Generic Header decode helper for default-version Vehicle Identification Requests. It does not implement UDP sockets, Gateway request handling, Tester discovery, announcements, or synchronization behavior.

## 2. ISO 13400-2:2019 References

- Clause 7.4, `REQ 8.DoIP-046`, Table 2: request without message parameters.
- Clause 7.4, `REQ 8.DoIP-047`, Table 3: EID request with a 6-byte EID.
- Clause 7.4, `REQ 8.DoIP-048`, Table 4: VIN request with a 17-byte VIN.
- Clause 7.4, `REQ 8.DoIP-049`, Table 5: common 33-byte Announcement/Identification Response body.
- Clause 9.2, Table 16, `REQ 7.DoIP-036` and `REQ 7.DoIP-037`: Generic Header format and handling.
- Clause 9.2, Table 16, `REQ 7.DoIP-156`: support and ignore the default protocol-version value in Vehicle Identification Request messages.
- Clause 7.4, Table 1: unset VIN, EID, GID, and Logical Address values may be represented by their specified invalidity patterns.

The standard assigns protocol version `0xFF` as the default specifically for Vehicle Identification Request messages. Its inverse is `0x00`. `REQ 7.DoIP-156` does not extend this treatment to the `0x0004` response/announcement message.

## 3. Payload Layout

| Payload Type | Message | Payload Length | Body |
|---:|---|---:|---|
| `0x0001` | Vehicle Identification Request | 0 | No payload |
| `0x0002` | Vehicle Identification Request with EID | 6 | EID bytes |
| `0x0003` | Vehicle Identification Request with VIN | 17 | VIN bytes |
| `0x0004` | Vehicle Announcement / Vehicle Identification Response | 33 | Table 5 fields |

Table 5 byte offsets:

| Field | Offset | Length |
|---|---:|---:|
| VIN | 0 | 17 |
| Logical Address | 17 | 2, big-endian |
| EID | 19 | 6 |
| GID | 25 | 6 |
| Further Action Required | 31 | 1 |
| VIN/GID Synchronization Status | 32 | 1 |

The response codec uses `doip_vehicle_identity_t`; it does not define another identity type. It preserves all field bytes as provided, including Table 1 invalidity patterns, and does not invoke configuration validation while decoding.

## 4. API Design

`doip_vehicle_identification.h` provides:

- `doip_vehicle_identification_request_encode()` / `_decode()` for the zero-length request;
- `doip_vehicle_identification_eid_request_encode()` / `_decode()`;
- `doip_vehicle_identification_vin_request_encode()` / `_decode()`;
- `doip_vehicle_identification_response_encode()` / `_decode()`;
- `doip_vehicle_identification_udp_discovery_header_decode()` for the narrowly scoped Discovery Header rule.

The payload APIs take caller-owned buffers and lengths/capacities. No dynamic allocation is used. VIN, EID, and GID remain fixed-size arrays, and no C string functions are used.

## 5. Generic Header Version Handling

`doip_header_decode()` remains unchanged and accepts only the ordinary
ISO 13400-2:2019 pair `0x03/0xFC`. The earlier Phase 1.3-B implementation used
`0x02/0xFD`, the ISO 13400-2:2012 version; the Phase 1.3-E standard review
corrected this mismatch.

The separate `doip_vehicle_identification_udp_discovery_header_decode()` helper:

1. Requires a complete 8-byte Generic Header.
2. Uses the existing `doip_header_decode()` for the ordinary `0x03/0xFC` case.
3. Accepts `0xFF/0x00` only when the decoded Payload Type is `0x0001`, `0x0002`, or `0x0003`.
4. Rejects `0xFF/0x00` for `0x0004`, Routing Activation, and other Payload Types.
5. Rejects malformed inverse-version pairs.

This helper is explicitly for Vehicle Identification Request headers received in UDP Discovery context. A transport caller must not use it to process TCP headers. This module has no socket layer and therefore cannot independently inspect the actual transport.

## 6. Validation and Error Handling

- Request payload length must be exactly 0, 6, or 17 bytes as applicable.
- Response payload length must be exactly 33 bytes.
- Too-small encoding capacity returns `DOIP_RESULT_BUFFER_TOO_SMALL`.
- Null required pointers return `DOIP_RESULT_INVALID_ARGUMENT`.
- Incorrect fixed payload lengths return `DOIP_RESULT_INVALID_LENGTH`.
- Response decode does not apply VIN/EID/GID configuration validation, status policy, or ISO 3779 format checks. Those are separate from wire payload preservation.
- Response Logical Address uses explicit big-endian byte operations.

## 7. Unit Test Coverage

`test_doip_vehicle_identification` checks:

- zero-length request encode/decode and nonzero-length rejection;
- EID and VIN request byte preservation and exact-length rejection;
- Table 5 offsets, big-endian Logical Address, status positions, and round trips;
- 32-/34-byte response rejection and insufficient encode capacity;
- null argument handling;
- all-zero and all-`0xFF` VIN/EID/GID payload fields;
- arbitrary raw VIN bytes without ISO 3779 assumptions;
- normal Header handling, default request version handling, wrong inverse, and rejection for non-request Payload Type;
- regression that the general Header decoder still rejects the default version and accepts its ordinary `0x03/0xFC` format.

## 8. Limitations and Deferred Items

This implementation does not add:

- UDP transport or an event loop;
- Gateway discovery matching or response scheduling;
- Vehicle Announcement timing/count behavior;
- Tester discovery or result storage;
- VIN/GID synchronization;
- IPv6;
- central-security actions;
- multi-Entity support.

These are reserved for later Phase 1.3 work packages. Passing codec tests does not establish full ISO 13400-2 compliance.
