#ifndef DOIP_VEHICLE_IDENTITY_H
#define DOIP_VEHICLE_IDENTITY_H

#include <stddef.h>
#include <stdint.h>

#include "doip_types.h"

#define DOIP_VEHICLE_IDENTITY_VIN_SIZE ((size_t)17u)
#define DOIP_VEHICLE_IDENTITY_EID_SIZE ((size_t)6u)
#define DOIP_VEHICLE_IDENTITY_GID_SIZE ((size_t)6u)

#define DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION ((uint8_t)0x00u)
#define DOIP_VEHICLE_FURTHER_ACTION_ROUTING_ACTIVATION ((uint8_t)0x10u)

#define DOIP_VEHICLE_VIN_GID_SYNC_STATUS_SYNCHRONIZED ((uint8_t)0x00u)
#define DOIP_VEHICLE_VIN_GID_SYNC_STATUS_INCOMPLETE ((uint8_t)0x10u)

/*
 * Fixed-size vehicle identity information for one DoIP Entity.
 *
 * VIN, EID, and GID are byte arrays and are never treated as C strings.
 * Logical address is the single DoIP Entity logical address used by the
 * Gateway. It must not be duplicated in another Gateway configuration field.
 */
typedef struct {
    uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
    uint8_t gid[DOIP_VEHICLE_IDENTITY_GID_SIZE];
    uint16_t doip_entity_logical_address;
    uint8_t further_action_required;
    uint8_t vin_gid_sync_status;
} doip_vehicle_identity_t;

doip_result_t doip_vehicle_identity_init(
    doip_vehicle_identity_t *identity);

doip_result_t doip_vehicle_identity_set_logical_address(
    doip_vehicle_identity_t *identity,
    uint16_t doip_entity_logical_address);

doip_result_t doip_vehicle_identity_set_vin(
    doip_vehicle_identity_t *identity,
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE]);

doip_result_t doip_vehicle_identity_set_eid(
    doip_vehicle_identity_t *identity,
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE]);

doip_result_t doip_vehicle_identity_set_gid(
    doip_vehicle_identity_t *identity,
    const uint8_t gid[DOIP_VEHICLE_IDENTITY_GID_SIZE]);

doip_result_t doip_vehicle_identity_set_further_action_required(
    doip_vehicle_identity_t *identity,
    uint8_t further_action_required);

doip_result_t doip_vehicle_identity_set_vin_gid_sync_status(
    doip_vehicle_identity_t *identity,
    uint8_t vin_gid_sync_status);

doip_result_t doip_vehicle_identity_validate(
    const doip_vehicle_identity_t *identity);

int doip_vehicle_identity_vin_is_configured(
    const doip_vehicle_identity_t *identity);

int doip_vehicle_identity_eid_is_configured(
    const doip_vehicle_identity_t *identity);

int doip_vehicle_identity_gid_is_configured(
    const doip_vehicle_identity_t *identity);

doip_result_t doip_vehicle_identity_vin_matches(
    const doip_vehicle_identity_t *identity,
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE],
    int *matches);

doip_result_t doip_vehicle_identity_eid_matches(
    const doip_vehicle_identity_t *identity,
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE],
    int *matches);

#endif /* DOIP_VEHICLE_IDENTITY_H */
