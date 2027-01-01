#include "doip_vehicle_identity.h"

#include <string.h>

static int all_bytes_equal(
    const uint8_t *bytes,
    size_t byte_count,
    uint8_t value)
{
    size_t i;

    if (bytes == NULL) {
        return 0;
    }

    for (i = 0u; i < byte_count; ++i) {
        if (bytes[i] != value) {
            return 0;
        }
    }
    return 1;
}

static int vehicle_identity_field_is_invalid(
    const uint8_t *bytes,
    size_t byte_count)
{
    return all_bytes_equal(bytes, byte_count, 0x00u) ||
        all_bytes_equal(bytes, byte_count, 0xFFu);
}

doip_result_t doip_vehicle_identity_init(
    doip_vehicle_identity_t *identity)
{
    if (identity == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    memset(identity, 0, sizeof(*identity));
    identity->further_action_required =
        DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION;
    identity->vin_gid_sync_status =
        DOIP_VEHICLE_VIN_GID_SYNC_STATUS_SYNCHRONIZED;

    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_set_logical_address(
    doip_vehicle_identity_t *identity,
    uint16_t doip_entity_logical_address)
{
    if (identity == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if ((doip_entity_logical_address == 0x0000u) ||
        (doip_entity_logical_address == 0xFFFFu)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    identity->doip_entity_logical_address = doip_entity_logical_address;
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_set_vin(
    doip_vehicle_identity_t *identity,
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE])
{
    if ((identity == NULL) || (vin == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    memcpy(identity->vin, vin, DOIP_VEHICLE_IDENTITY_VIN_SIZE);
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_set_eid(
    doip_vehicle_identity_t *identity,
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE])
{
    if ((identity == NULL) || (eid == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    memcpy(identity->eid, eid, DOIP_VEHICLE_IDENTITY_EID_SIZE);
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_set_gid(
    doip_vehicle_identity_t *identity,
    const uint8_t gid[DOIP_VEHICLE_IDENTITY_GID_SIZE])
{
    if ((identity == NULL) || (gid == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    memcpy(identity->gid, gid, DOIP_VEHICLE_IDENTITY_GID_SIZE);
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_set_further_action_required(
    doip_vehicle_identity_t *identity,
    uint8_t further_action_required)
{
    if (identity == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if ((further_action_required != DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION) &&
        (further_action_required !=
            DOIP_VEHICLE_FURTHER_ACTION_ROUTING_ACTIVATION)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    identity->further_action_required = further_action_required;
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_set_vin_gid_sync_status(
    doip_vehicle_identity_t *identity,
    uint8_t vin_gid_sync_status)
{
    if (identity == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if ((vin_gid_sync_status !=
            DOIP_VEHICLE_VIN_GID_SYNC_STATUS_SYNCHRONIZED) &&
        (vin_gid_sync_status !=
            DOIP_VEHICLE_VIN_GID_SYNC_STATUS_INCOMPLETE)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    identity->vin_gid_sync_status = vin_gid_sync_status;
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_validate(
    const doip_vehicle_identity_t *identity)
{
    if (identity == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if ((identity->doip_entity_logical_address == 0x0000u) ||
        (identity->doip_entity_logical_address == 0xFFFFu)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if ((identity->further_action_required !=
            DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION) &&
        (identity->further_action_required !=
            DOIP_VEHICLE_FURTHER_ACTION_ROUTING_ACTIVATION)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }
    if ((identity->vin_gid_sync_status !=
            DOIP_VEHICLE_VIN_GID_SYNC_STATUS_SYNCHRONIZED) &&
        (identity->vin_gid_sync_status !=
            DOIP_VEHICLE_VIN_GID_SYNC_STATUS_INCOMPLETE)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    return DOIP_RESULT_OK;
}

int doip_vehicle_identity_vin_is_configured(
    const doip_vehicle_identity_t *identity)
{
    if (identity == NULL) {
        return 0;
    }

    return !vehicle_identity_field_is_invalid(
        identity->vin,
        DOIP_VEHICLE_IDENTITY_VIN_SIZE);
}

int doip_vehicle_identity_eid_is_configured(
    const doip_vehicle_identity_t *identity)
{
    if (identity == NULL) {
        return 0;
    }

    return !vehicle_identity_field_is_invalid(
        identity->eid,
        DOIP_VEHICLE_IDENTITY_EID_SIZE);
}

int doip_vehicle_identity_gid_is_configured(
    const doip_vehicle_identity_t *identity)
{
    if (identity == NULL) {
        return 0;
    }

    return !vehicle_identity_field_is_invalid(
        identity->gid,
        DOIP_VEHICLE_IDENTITY_GID_SIZE);
}

doip_result_t doip_vehicle_identity_vin_matches(
    const doip_vehicle_identity_t *identity,
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE],
    int *matches)
{
    if ((identity == NULL) || (vin == NULL) || (matches == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    *matches = 0;
    if (!doip_vehicle_identity_vin_is_configured(identity) ||
        vehicle_identity_field_is_invalid(
            vin,
            DOIP_VEHICLE_IDENTITY_VIN_SIZE)) {
        return DOIP_RESULT_OK;
    }

    *matches =
        memcmp(identity->vin, vin, DOIP_VEHICLE_IDENTITY_VIN_SIZE) == 0;
    return DOIP_RESULT_OK;
}

doip_result_t doip_vehicle_identity_eid_matches(
    const doip_vehicle_identity_t *identity,
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE],
    int *matches)
{
    if ((identity == NULL) || (eid == NULL) || (matches == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    *matches = 0;
    if (!doip_vehicle_identity_eid_is_configured(identity) ||
        vehicle_identity_field_is_invalid(
            eid,
            DOIP_VEHICLE_IDENTITY_EID_SIZE)) {
        return DOIP_RESULT_OK;
    }

    *matches =
        memcmp(identity->eid, eid, DOIP_VEHICLE_IDENTITY_EID_SIZE) == 0;
    return DOIP_RESULT_OK;
}
