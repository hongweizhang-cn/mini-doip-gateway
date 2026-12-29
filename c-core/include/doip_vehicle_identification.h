#ifndef DOIP_VEHICLE_IDENTIFICATION_H
#define DOIP_VEHICLE_IDENTIFICATION_H

#include <stddef.h>
#include <stdint.h>

#include "doip_header.h"
#include "doip_vehicle_identity.h"

#define DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE ((size_t)33u)

#define DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION ((uint8_t)0xFFu)
#define DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION_INVERSE \
    ((uint8_t)0x00u)

/*
 * Decode a Generic Header for a Vehicle Identification Request carried by
 * UDP Discovery. The standard default version pair is accepted only for
 * Payload Types 0x0001, 0x0002, and 0x0003. This helper is not for TCP or
 * Vehicle Announcement/Identification Response messages.
 */
doip_result_t doip_vehicle_identification_udp_discovery_header_decode(
    const uint8_t *buffer,
    size_t buffer_size,
    doip_header_t *header);

/*
 * Encode only a Vehicle Identification Request Generic Header. It requires
 * the 0xFF/0x00 default-version pair and a supported request Payload Type;
 * the general Generic Header encoder remains strict for ordinary messages.
 */
doip_result_t doip_vehicle_identification_udp_discovery_header_encode(
    const doip_header_t *header,
    uint8_t *buffer,
    size_t buffer_size);

/*
 * The 0x0001 request has no payload bytes. buffer is not accessed and may be
 * NULL; buffer_capacity does not affect the result.
 */
doip_result_t doip_vehicle_identification_request_encode(
    uint8_t *buffer,
    size_t buffer_capacity);

doip_result_t doip_vehicle_identification_request_decode(
    const uint8_t *payload,
    size_t payload_size);

/*
 * EID/VIN input arrays and their destination buffers must not overlap.
 */
doip_result_t doip_vehicle_identification_eid_request_encode(
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE],
    uint8_t *buffer,
    size_t buffer_capacity);

doip_result_t doip_vehicle_identification_eid_request_decode(
    const uint8_t *payload,
    size_t payload_size,
    uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE]);

doip_result_t doip_vehicle_identification_vin_request_encode(
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE],
    uint8_t *buffer,
    size_t buffer_capacity);

doip_result_t doip_vehicle_identification_vin_request_decode(
    const uint8_t *payload,
    size_t payload_size,
    uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE]);

/*
 * The source identity and destination buffer must not overlap.
 */
doip_result_t doip_vehicle_identification_response_encode(
    const doip_vehicle_identity_t *identity,
    uint8_t *buffer,
    size_t buffer_capacity);

doip_result_t doip_vehicle_identification_response_decode(
    const uint8_t *payload,
    size_t payload_size,
    doip_vehicle_identity_t *identity);

#endif /* DOIP_VEHICLE_IDENTIFICATION_H */
