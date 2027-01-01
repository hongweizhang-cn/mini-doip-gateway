#include "doip_vehicle_identity.h"

#include <stdio.h>
#include <string.h>

static int check_result(
    const char *name,
    doip_result_t expected,
    doip_result_t actual)
{
    if (actual != expected) {
        printf("FAIL: %s: expected %d, got %d\n",
            name, (int)expected, (int)actual);
        return 1;
    }
    return 0;
}

static int test_init_and_defaults(void)
{
    doip_vehicle_identity_t identity;
    size_t i;
    doip_result_t result;

    result = doip_vehicle_identity_init(&identity);
    if (check_result("init", DOIP_RESULT_OK, result) != 0) {
        return 1;
    }
    for (i = 0u; i < DOIP_VEHICLE_IDENTITY_VIN_SIZE; ++i) {
        if (identity.vin[i] != 0x00u) {
            printf("FAIL: init VIN default\n");
            return 1;
        }
    }
    if (identity.doip_entity_logical_address != 0x0000u ||
        identity.further_action_required !=
            DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION ||
        identity.vin_gid_sync_status !=
            DOIP_VEHICLE_VIN_GID_SYNC_STATUS_SYNCHRONIZED ||
        doip_vehicle_identity_vin_is_configured(&identity) ||
        doip_vehicle_identity_eid_is_configured(&identity) ||
        doip_vehicle_identity_gid_is_configured(&identity)) {
        printf("FAIL: init default values\n");
        return 1;
    }
    if (check_result(
            "init null",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_init(NULL)) != 0) {
        return 1;
    }
    return 0;
}

static int test_valid_configuration(void)
{
    doip_vehicle_identity_t identity;
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {
        'W', 'B', 'A', '1', '2', '3', '4', '5', '6', '7',
        '8', '9', 'A', 'B', 'C', 'D', 'E'
    };
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {
        0x02u, 0x00u, 0x5Eu, 0x10u, 0x20u, 0x30u
    };
    const uint8_t gid[DOIP_VEHICLE_IDENTITY_GID_SIZE] = {
        0x10u, 0x20u, 0x30u, 0x40u, 0x50u, 0x60u
    };

    if (doip_vehicle_identity_init(&identity) != DOIP_RESULT_OK ||
        doip_vehicle_identity_set_logical_address(&identity, 0x1000u) !=
            DOIP_RESULT_OK ||
        doip_vehicle_identity_set_vin(&identity, vin) != DOIP_RESULT_OK ||
        doip_vehicle_identity_set_eid(&identity, eid) != DOIP_RESULT_OK ||
        doip_vehicle_identity_set_gid(&identity, gid) != DOIP_RESULT_OK ||
        doip_vehicle_identity_set_further_action_required(
            &identity,
            DOIP_VEHICLE_FURTHER_ACTION_ROUTING_ACTIVATION) !=
            DOIP_RESULT_OK ||
        doip_vehicle_identity_set_vin_gid_sync_status(
            &identity,
            DOIP_VEHICLE_VIN_GID_SYNC_STATUS_INCOMPLETE) !=
            DOIP_RESULT_OK) {
        printf("FAIL: valid configuration\n");
        return 1;
    }
    if (identity.doip_entity_logical_address != 0x1000u ||
        !doip_vehicle_identity_vin_is_configured(&identity) ||
        !doip_vehicle_identity_eid_is_configured(&identity) ||
        !doip_vehicle_identity_gid_is_configured(&identity) ||
        doip_vehicle_identity_validate(&identity) != DOIP_RESULT_OK) {
        printf("FAIL: valid configuration fields\n");
        return 1;
    }
    return 0;
}

static int test_invalidity_patterns(void)
{
    doip_vehicle_identity_t identity;
    uint8_t zero_vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    uint8_t ff_eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
    uint8_t zero_gid[DOIP_VEHICLE_IDENTITY_GID_SIZE];
    size_t i;

    if (doip_vehicle_identity_init(&identity) != DOIP_RESULT_OK ||
        doip_vehicle_identity_set_logical_address(&identity, 0x1000u) !=
            DOIP_RESULT_OK) {
        printf("FAIL: invalidity setup\n");
        return 1;
    }
    memset(zero_vin, 0x00u, sizeof(zero_vin));
    memset(ff_eid, 0xFFu, sizeof(ff_eid));
    memset(zero_gid, 0x00u, sizeof(zero_gid));

    if (doip_vehicle_identity_set_vin(&identity, zero_vin) !=
            DOIP_RESULT_OK ||
        doip_vehicle_identity_set_eid(&identity, ff_eid) !=
            DOIP_RESULT_OK ||
        doip_vehicle_identity_set_gid(&identity, zero_gid) !=
            DOIP_RESULT_OK) {
        printf("FAIL: invalidity configuration\n");
        return 1;
    }
    if (doip_vehicle_identity_vin_is_configured(&identity) ||
        doip_vehicle_identity_eid_is_configured(&identity) ||
        doip_vehicle_identity_gid_is_configured(&identity) ||
        doip_vehicle_identity_validate(&identity) != DOIP_RESULT_OK) {
        printf("FAIL: invalidity patterns should remain valid unconfigured data\n");
        return 1;
    }

    memset(identity.vin, 0xFFu, sizeof(identity.vin));
    memset(identity.eid, 0x00u, sizeof(identity.eid));
    memset(identity.gid, 0xFFu, sizeof(identity.gid));
    if (doip_vehicle_identity_vin_is_configured(&identity) ||
        doip_vehicle_identity_eid_is_configured(&identity) ||
        doip_vehicle_identity_gid_is_configured(&identity)) {
        printf("FAIL: alternate invalidity patterns\n");
        return 1;
    }

    for (i = 0u; i < sizeof(identity.vin); ++i) {
        identity.vin[i] = (uint8_t)i;
    }
    if (!doip_vehicle_identity_vin_is_configured(&identity)) {
        printf("FAIL: VIN configured by non-invalidity bytes\n");
        return 1;
    }
    return 0;
}

static int test_exact_vin_eid_matching(void)
{
    doip_vehicle_identity_t identity;
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {
        'W', 'B', 'A', '0', '0', '0', '0', '0', '0', '0',
        '0', '0', '0', '0', '0', '0', '1'
    };
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {
        0x02u, 0x00u, 0x5Eu, 0x10u, 0x20u, 0x30u
    };
    uint8_t other_vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    uint8_t other_eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
    int matches;

    if (doip_vehicle_identity_init(&identity) != DOIP_RESULT_OK ||
        doip_vehicle_identity_set_logical_address(&identity, 0x1000u) !=
            DOIP_RESULT_OK ||
        doip_vehicle_identity_set_vin(&identity, vin) != DOIP_RESULT_OK ||
        doip_vehicle_identity_set_eid(&identity, eid) != DOIP_RESULT_OK) {
        printf("FAIL: matching setup\n");
        return 1;
    }

    if (doip_vehicle_identity_vin_matches(&identity, vin, &matches) !=
            DOIP_RESULT_OK ||
        matches != 1 ||
        doip_vehicle_identity_eid_matches(&identity, eid, &matches) !=
            DOIP_RESULT_OK ||
        matches != 1) {
        printf("FAIL: exact matching\n");
        return 1;
    }

    memcpy(other_vin, vin, sizeof(other_vin));
    other_vin[sizeof(other_vin) - 1u] ^= 0x01u;
    memcpy(other_eid, eid, sizeof(other_eid));
    other_eid[sizeof(other_eid) - 1u] ^= 0x01u;
    if (doip_vehicle_identity_vin_matches(&identity, other_vin, &matches) !=
            DOIP_RESULT_OK ||
        matches != 0 ||
        doip_vehicle_identity_eid_matches(&identity, other_eid, &matches) !=
            DOIP_RESULT_OK ||
        matches != 0) {
        printf("FAIL: non-matching values\n");
        return 1;
    }

    memset(other_vin, 0xFFu, sizeof(other_vin));
    memset(other_eid, 0x00u, sizeof(other_eid));
    if (doip_vehicle_identity_vin_matches(&identity, other_vin, &matches) !=
            DOIP_RESULT_OK ||
        matches != 0 ||
        doip_vehicle_identity_eid_matches(&identity, other_eid, &matches) !=
            DOIP_RESULT_OK ||
        matches != 0) {
        printf("FAIL: invalidity matching must not match\n");
        return 1;
    }
    return 0;
}

static int test_boundary_and_null_handling(void)
{
    doip_vehicle_identity_t identity;
    int matches = 1;
    uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {0u};
    uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {0u};

    if (doip_vehicle_identity_init(&identity) != DOIP_RESULT_OK) {
        printf("FAIL: boundary setup\n");
        return 1;
    }
    if (check_result(
            "logical address 0",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_logical_address(&identity, 0x0000u)) != 0 ||
        check_result(
            "logical address FFFF",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_logical_address(&identity, 0xFFFFu)) != 0 ||
        check_result(
            "reserved further action",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_further_action_required(&identity, 0x05u)) != 0 ||
        check_result(
            "unknown further action",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_further_action_required(&identity, 0x11u)) != 0 ||
        check_result(
            "reserved sync status",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_vin_gid_sync_status(&identity, 0x05u)) != 0 ||
        check_result(
            "null VIN",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_vin(&identity, NULL)) != 0 ||
        check_result(
            "null EID",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_eid(&identity, NULL)) != 0 ||
        check_result(
            "null GID",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_set_gid(&identity, NULL)) != 0 ||
        check_result(
            "VIN null identity",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_vin_matches(NULL, vin, &matches)) != 0 ||
        check_result(
            "EID null output",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identity_eid_matches(&identity, eid, NULL)) != 0) {
        return 1;
    }
    if (matches != 1) {
        printf("FAIL: null argument output should remain untouched\n");
        return 1;
    }
    if (doip_vehicle_identity_set_logical_address(
            &identity, 0x1000u) != DOIP_RESULT_OK) {
        printf("FAIL: invalid further-action validation setup\n");
        return 1;
    }
    identity.further_action_required = 0x11u;
    if (doip_vehicle_identity_validate(&identity) !=
        DOIP_RESULT_INVALID_ARGUMENT) {
        printf("FAIL: identity validator accepted unknown further action\n");
        return 1;
    }
    return 0;
}

int main(void)
{
    if (test_init_and_defaults() != 0 ||
        test_valid_configuration() != 0 ||
        test_invalidity_patterns() != 0 ||
        test_exact_vin_eid_matching() != 0 ||
        test_boundary_and_null_handling() != 0) {
        return 1;
    }

    printf("All test_doip_vehicle_identity tests passed.\n");
    return 0;
}
