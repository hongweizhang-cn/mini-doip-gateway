#include "doip_vehicle_identification.h"

#include <string.h>

#include "doip_payload_type.h"

#define DOIP_VEHICLE_IDENTIFICATION_EID_REQUEST_PAYLOAD_SIZE \
    DOIP_VEHICLE_IDENTITY_EID_SIZE
#define DOIP_VEHICLE_IDENTIFICATION_VIN_REQUEST_PAYLOAD_SIZE \
    DOIP_VEHICLE_IDENTITY_VIN_SIZE

static uint16_t read_u16_be(const uint8_t *bytes)
{
    return (uint16_t)(((uint16_t)bytes[0] << 8) | (uint16_t)bytes[1]);
}

static uint32_t read_u32_be(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) |
        ((uint32_t)bytes[1] << 16) |
        ((uint32_t)bytes[2] << 8) |
        (uint32_t)bytes[3];
}

doip_result_t doip_vehicle_identification_udp_discovery_header_encode(
    const doip_header_t *header,
    uint8_t *buffer,
    size_t buffer_size)
{
    doip_header_t normal_header;
    uint32_t expected_payload_length;
    doip_result_t result;

    if ((header == NULL) || (buffer == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (buffer_size < DOIP_GENERIC_HEADER_SIZE) {
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }
    if ((header->protocol_version !=
            DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION) ||
        (header->inverse_protocol_version !=
            DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION_INVERSE)) {
        return DOIP_RESULT_INVALID_HEADER;
    }

    if (header->payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST) {
        expected_payload_length = 0u;
    } else if (header->payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) {
        expected_payload_length =
            (uint32_t)DOIP_VEHICLE_IDENTIFICATION_EID_REQUEST_PAYLOAD_SIZE;
    } else if (header->payload_type ==
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN) {
        expected_payload_length =
            (uint32_t)DOIP_VEHICLE_IDENTIFICATION_VIN_REQUEST_PAYLOAD_SIZE;
    } else {
        return DOIP_RESULT_INVALID_HEADER;
    }
    if (header->payload_length != expected_payload_length) {
        return DOIP_RESULT_INVALID_LENGTH;
    }

    normal_header = *header;
    normal_header.protocol_version = DOIP_PROTOCOL_VERSION;
    normal_header.inverse_protocol_version = DOIP_PROTOCOL_VERSION_INVERSE;
    result = doip_header_encode(&normal_header, buffer, buffer_size);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    buffer[0] = DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION;
    buffer[1] =
        DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION_INVERSE;
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_udp_discovery_header_decode(
    const uint8_t *buffer,
    size_t buffer_size,
    doip_header_t *header)
{
    doip_header_t decoded_header;
    doip_result_t result;

    if ((buffer == NULL) || (header == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (buffer_size < DOIP_GENERIC_HEADER_SIZE) {
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }

    if ((buffer[0] == DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION) &&
        (buffer[1] ==
            DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION_INVERSE)) {
        decoded_header.protocol_version = buffer[0];
        decoded_header.inverse_protocol_version = buffer[1];
        decoded_header.payload_type = read_u16_be(&buffer[2]);
        decoded_header.payload_length = read_u32_be(&buffer[4]);

        if ((decoded_header.payload_type !=
                DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST) &&
            (decoded_header.payload_type !=
                DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID) &&
            (decoded_header.payload_type !=
                DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN)) {
            return DOIP_RESULT_INVALID_HEADER;
        }

        *header = decoded_header;
        return DOIP_RESULT_OK;
    }

    result = doip_header_decode(buffer, buffer_size, &decoded_header);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    *header = decoded_header;
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_request_encode(
    uint8_t *buffer,
    size_t buffer_capacity)
{
    (void)buffer;
    (void)buffer_capacity;
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_request_decode(
    const uint8_t *payload,
    size_t payload_size)
{
    (void)payload;
    if (payload_size != 0u) {
        return DOIP_RESULT_INVALID_LENGTH;
    }
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_eid_request_encode(
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE],
    uint8_t *buffer,
    size_t buffer_capacity)
{
    if ((eid == NULL) || (buffer == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (buffer_capacity < DOIP_VEHICLE_IDENTIFICATION_EID_REQUEST_PAYLOAD_SIZE) {
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }

    memcpy(buffer, eid, DOIP_VEHICLE_IDENTIFICATION_EID_REQUEST_PAYLOAD_SIZE);
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_eid_request_decode(
    const uint8_t *payload,
    size_t payload_size,
    uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE])
{
    if ((payload == NULL) || (eid == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (payload_size != DOIP_VEHICLE_IDENTIFICATION_EID_REQUEST_PAYLOAD_SIZE) {
        return DOIP_RESULT_INVALID_LENGTH;
    }

    memcpy(eid, payload, DOIP_VEHICLE_IDENTITY_EID_SIZE);
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_vin_request_encode(
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE],
    uint8_t *buffer,
    size_t buffer_capacity)
{
    if ((vin == NULL) || (buffer == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (buffer_capacity < DOIP_VEHICLE_IDENTIFICATION_VIN_REQUEST_PAYLOAD_SIZE) {
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }

    memcpy(buffer, vin, DOIP_VEHICLE_IDENTIFICATION_VIN_REQUEST_PAYLOAD_SIZE);
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_vin_request_decode(
    const uint8_t *payload,
    size_t payload_size,
    uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE])
{
    if ((payload == NULL) || (vin == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (payload_size != DOIP_VEHICLE_IDENTIFICATION_VIN_REQUEST_PAYLOAD_SIZE) {
        return DOIP_RESULT_INVALID_LENGTH;
    }

    memcpy(vin, payload, DOIP_VEHICLE_IDENTITY_VIN_SIZE);
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_response_encode(
    const doip_vehicle_identity_t *identity,
    uint8_t *buffer,
    size_t buffer_capacity)
{
    if ((identity == NULL) || (buffer == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (buffer_capacity < DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE) {
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }

    memcpy(&buffer[0], identity->vin, DOIP_VEHICLE_IDENTITY_VIN_SIZE);
    buffer[17] = (uint8_t)(
        (identity->doip_entity_logical_address >> 8) & 0xFFu);
    buffer[18] = (uint8_t)(identity->doip_entity_logical_address & 0xFFu);
    memcpy(&buffer[19], identity->eid, DOIP_VEHICLE_IDENTITY_EID_SIZE);
    memcpy(&buffer[25], identity->gid, DOIP_VEHICLE_IDENTITY_GID_SIZE);
    buffer[31] = identity->further_action_required;
    buffer[32] = identity->vin_gid_sync_status;

    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identification_response_decode(
    const uint8_t *payload,
    size_t payload_size,
    doip_vehicle_identity_t *identity)
{
    doip_vehicle_identity_t decoded_identity;

    if ((payload == NULL) || (identity == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if (payload_size != DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE) {
        return DOIP_RESULT_INVALID_LENGTH;
    }

    memcpy(decoded_identity.vin, &payload[0], DOIP_VEHICLE_IDENTITY_VIN_SIZE);
    decoded_identity.doip_entity_logical_address = read_u16_be(&payload[17]);
    memcpy(decoded_identity.eid, &payload[19], DOIP_VEHICLE_IDENTITY_EID_SIZE);
    memcpy(decoded_identity.gid, &payload[25], DOIP_VEHICLE_IDENTITY_GID_SIZE);
    decoded_identity.further_action_required = payload[31];
    decoded_identity.vin_gid_sync_status = payload[32];
    *identity = decoded_identity;

    return DOIP_RESULT_OK;
}
