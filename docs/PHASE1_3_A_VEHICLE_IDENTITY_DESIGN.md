# Phase 1.3-A - Vehicle Identity Data Model

## Purpose

Phase 1.3-A adds a fixed-size Vehicle Identity model for the single DoIP Entity represented by the current Gateway. The model is independent from Routing Activation state and is prepared for later Vehicle Identification codecs and UDP Discovery.

The implementation does not encode or decode DoIP messages and does not open UDP sockets.

## Field Definitions

`doip_vehicle_identity_t` contains:

| Field | Size | Definition |
|---|---:|---|
| VIN | 17 bytes | Vehicle Identification Number |
| EID | 6 bytes | DoIP Entity identification |
| GID | 6 bytes | Vehicle group identification |
| DoIP Entity Logical Address | 2 bytes | Logical address of the Gateway DoIP Entity |
| Further Action Required | 1 byte | Table 5 further-action code |
| VIN/GID Synchronization Status | 1 byte | Table 5 synchronization status |

VIN, EID, and GID are fixed byte arrays. They are not null-terminated C strings.

## Ownership

The Vehicle Identity instance is stored directly in `doip_gateway_t`. Its `doip_entity_logical_address` field is the single logical-address source of truth. `doip_gateway_init()` configures this field and no separate Gateway logical-address field is maintained.

Routing Activation state remains in `doip_routing_activation_context_t`. It is not moved or synchronized with Vehicle Identity state.

## ISO 13400-2:2019 Checks

The implementation follows the invalidity values identified in Table 1:

- VIN is unconfigured when all 17 bytes are `0x00` or all `0xFF`.
- EID is unconfigured when all 6 bytes are `0x00` or all `0xFF`.
- GID is unconfigured when all 6 bytes are `0x00` or all `0xFF`.
- Logical Address `0x0000` and `0xFFFF` are invalid/unconfigured values.

Table 6 and Table 7 status values are checked according to project scope:

- further action `0x01` through `0x0F` are reserved and rejected;
- further action `0x00` means no further action;
- further action `0x10` means routing activation for a central security approach;
- values `0x11` through `0xFF` are left available as VM-specific values;
- synchronization status accepts only `0x00` and `0x10`;
- other synchronization status values are reserved or unsupported and rejected.

These status rules are project-level validation policy derived from the Table 6 and Table 7 meanings. The module does not implement central-security behavior.

## Project-Level Validation Policy

The module does not implement full ISO 3779 VIN validation. VIN matching is exact fixed-array comparison. No VIN character, length, region, check-digit, or C-string validation is added.

The module does not implement an EID format or infer EID from a MAC address. EID matching is exact fixed-array comparison.

## API Summary

The module provides:

- safe initialization;
- VIN, EID, GID, logical-address, further-action, and synchronization-status setters;
- identity validation;
- configured/unconfigured checks for VIN, EID, and GID;
- exact VIN and EID matching helpers.

All functions use `doip_result_t` and fixed-width types from `<stdint.h>`.

## Limitations

Phase 1.3-A does not implement:

- Vehicle Identification message codecs;
- Vehicle Announcement or Identification Response encoding;
- UDP Discovery;
- VIN/GID synchronization procedures;
- Central Security;
- IPv6;
- multiple DoIP Entities.
