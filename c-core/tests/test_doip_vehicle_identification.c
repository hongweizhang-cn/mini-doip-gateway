#include "doip_vehicle_identification.h"

#include <stdio.h>
#include <string.h>

#include "doip_payload_type.h"

static int check_result(
    const char *name,
    doip_result_t expected,
    doip_result_t actual)
{
    if (expected != actual) {
        printf("FAIL: %s: expected %d, got %d\n",
            name, (int)expected, (int)actual);
        return 1;
    }
    return 0;
}

static int check_bytes(
    const char *name,
    const uint8_t *actual,
    const uint8_t *expected,
    size_t count)
{
    size_t i;

    for (i = 0u; i < count; ++i) {
        if (actual[i] != expected[i]) {
            printf("FAIL: %s at byte %lu: expected 0x%02X, got 0x%02X\n",
                name,
                (unsigned long)i,
                (unsigned int)expected[i],
                (unsigned int)actual[i]);
            return 1;
        }
    }
    return 0;
}

static void set_header(
    uint8_t buffer[DOIP_GENERIC_HEADER_SIZE],
    uint8_t version,
    uint8_t inverse,
    uint16_t payload_type,
    uint32_t payload_length)
{
    buffer[0] = version;
    buffer[1] = inverse;
    buffer[2] = (uint8_t)(payload_type >> 8);
    buffer[3] = (uint8_t)payload_type;
    buffer[4] = (uint8_t)(payload_length >> 24);
    buffer[5] = (uint8_t)(payload_length >> 16);
    buffer[6] = (uint8_t)(payload_length >> 8);
    buffer[7] = (uint8_t)payload_length;
}

static int test_empty_request(void)
{
    uint8_t untouched[2] = {0xA5u, 0x5Au};

    if (check_result(
            "empty request encode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_request_encode(
                untouched, sizeof(untouched))) != 0 ||
        check_result(
            "empty request decode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_request_decode(NULL, 0u)) != 0 ||
        check_result(
            "empty request rejects payload",
            DOIP_RESULT_INVALID_LENGTH,
            doip_vehicle_identification_request_decode(untouched, 1u)) != 0) {
        return 1;
    }
    if (untouched[0] != 0xA5u || untouched[1] != 0x5Au) {
        printf("FAIL: empty request codec modified unrelated payload\n");
        return 1;
    }
    return 0;
}

static int test_eid_request(void)
{
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {
        0x02u, 0x00u, 0x5Eu, 0x10u, 0x20u, 0x30u
    };
    const uint8_t expected[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {
        0x02u, 0x00u, 0x5Eu, 0x10u, 0x20u, 0x30u
    };
    uint8_t encoded[DOIP_VEHICLE_IDENTITY_EID_SIZE];
    uint8_t decoded[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {0u};
    uint8_t extended[DOIP_VEHICLE_IDENTITY_EID_SIZE + 1u] = {
        0x02u, 0x00u, 0x5Eu, 0x10u, 0x20u, 0x30u, 0x99u
    };

    if (check_result(
            "EID encode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_eid_request_encode(
                eid, encoded, sizeof(encoded))) != 0 ||
        check_bytes("EID encoded bytes", encoded, expected, sizeof(expected)) != 0 ||
        check_result(
            "EID decode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_eid_request_decode(
                encoded, sizeof(encoded), decoded)) != 0 ||
        check_bytes("EID decoded bytes", decoded, expected, sizeof(expected)) != 0 ||
        check_result(
            "EID rejects 5 bytes",
            DOIP_RESULT_INVALID_LENGTH,
            doip_vehicle_identification_eid_request_decode(
                encoded, sizeof(encoded) - 1u, decoded)) != 0 ||
        check_result(
            "EID rejects 7 bytes",
            DOIP_RESULT_INVALID_LENGTH,
            doip_vehicle_identification_eid_request_decode(
                extended, sizeof(extended), decoded)) != 0) {
        return 1;
    }
    return 0;
}

static int test_vin_request(void)
{
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {
        'W', 'B', 'A', '1', '2', '3', '4', '5', '6',
        '7', '8', '9', 'A', 'B', 'C', 'D', 'E'
    };
    uint8_t encoded[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    uint8_t decoded[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {0u};
    uint8_t extended[DOIP_VEHICLE_IDENTITY_VIN_SIZE + 1u] = {0u};

    if (check_result(
            "VIN encode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_vin_request_encode(
                vin, encoded, sizeof(encoded))) != 0 ||
        check_bytes("VIN encoded bytes", encoded, vin, sizeof(vin)) != 0 ||
        check_result(
            "VIN decode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_vin_request_decode(
                encoded, sizeof(encoded), decoded)) != 0 ||
        check_bytes("VIN decoded bytes", decoded, vin, sizeof(vin)) != 0 ||
        check_result(
            "VIN rejects 16 bytes",
            DOIP_RESULT_INVALID_LENGTH,
            doip_vehicle_identification_vin_request_decode(
                encoded, sizeof(encoded) - 1u, decoded)) != 0 ||
        check_result(
            "VIN rejects 18 bytes",
            DOIP_RESULT_INVALID_LENGTH,
            doip_vehicle_identification_vin_request_decode(
                extended, sizeof(extended), decoded)) != 0) {
        return 1;
    }
    return 0;
}

static int make_sample_identity(doip_vehicle_identity_t *identity)
{
    static const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {
        '1', 'H', 'G', 'C', 'M', '8', '2', '6', '3',
        '3', 'A', '0', '0', '4', '3', '5', '2'
    };
    static const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {
        0x00u, 0x12u, 0x34u, 0x56u, 0x78u, 0xFFu
    };
    static const uint8_t gid[DOIP_VEHICLE_IDENTITY_GID_SIZE] = {
        0xFEu, 0xDCu, 0xBAu, 0x98u, 0x76u, 0x54u
    };

    return (doip_vehicle_identity_init(identity) == DOIP_RESULT_OK) &&
        (doip_vehicle_identity_set_vin(identity, vin) == DOIP_RESULT_OK) &&
        (doip_vehicle_identity_set_eid(identity, eid) == DOIP_RESULT_OK) &&
        (doip_vehicle_identity_set_gid(identity, gid) == DOIP_RESULT_OK) &&
        (doip_vehicle_identity_set_logical_address(identity, 0x1234u) ==
            DOIP_RESULT_OK) &&
        (doip_vehicle_identity_set_further_action_required(identity, 0x10u) ==
            DOIP_RESULT_OK) &&
        (doip_vehicle_identity_set_vin_gid_sync_status(identity, 0x10u) ==
            DOIP_RESULT_OK);
}

static int test_response_layout_and_round_trip(void)
{
    doip_vehicle_identity_t identity;
    doip_vehicle_identity_t decoded;
    uint8_t encoded[DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
    uint8_t reencoded[DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
    const uint8_t expected_address[2] = {0x12u, 0x34u};

    if (!make_sample_identity(&identity)) {
        printf("FAIL: response test setup\n");
        return 1;
    }
    if (check_result(
            "response encode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_response_encode(
                &identity, encoded, sizeof(encoded))) != 0 ||
        check_bytes("response VIN position", encoded, identity.vin,
            DOIP_VEHICLE_IDENTITY_VIN_SIZE) != 0 ||
        check_bytes("response Logical Address big endian",
            &encoded[17], expected_address, sizeof(expected_address)) != 0 ||
        check_bytes("response EID position", &encoded[19], identity.eid,
            DOIP_VEHICLE_IDENTITY_EID_SIZE) != 0 ||
        check_bytes("response GID position", &encoded[25], identity.gid,
            DOIP_VEHICLE_IDENTITY_GID_SIZE) != 0 ||
        encoded[31] != identity.further_action_required ||
        encoded[32] != identity.vin_gid_sync_status) {
        printf("FAIL: response field layout\n");
        return 1;
    }
    if (check_result(
            "response decode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_response_decode(
                encoded, sizeof(encoded), &decoded)) != 0 ||
        check_result(
            "response re-encode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_response_encode(
                &decoded, reencoded, sizeof(reencoded))) != 0 ||
        check_bytes("response encode/decode round trip",
            reencoded, encoded, sizeof(encoded)) != 0 ||
        check_result(
            "response second decode",
            DOIP_RESULT_OK,
            doip_vehicle_identification_response_decode(
                reencoded, sizeof(reencoded), &decoded)) != 0) {
        return 1;
    }
    return 0;
}

static int test_response_invalidity_bytes_and_lengths(void)
{
    doip_vehicle_identity_t identity;
    doip_vehicle_identity_t decoded;
    uint8_t payload[DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
    uint8_t short_payload[DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE - 1u];
    uint8_t long_payload[DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE + 1u];
    uint8_t output[DOIP_VEHICLE_IDENTIFICATION_RESPONSE_PAYLOAD_SIZE];
    size_t i;

    if (!make_sample_identity(&identity)) {
        printf("FAIL: invalidity test setup\n");
        return 1;
    }

    memset(identity.vin, 0x00u, sizeof(identity.vin));
    memset(identity.eid, 0xFFu, sizeof(identity.eid));
    memset(identity.gid, 0x00u, sizeof(identity.gid));
    if (doip_vehicle_identification_response_encode(
            &identity, payload, sizeof(payload)) != DOIP_RESULT_OK ||
        doip_vehicle_identification_response_decode(
            payload, sizeof(payload), &decoded) != DOIP_RESULT_OK ||
        memcmp(decoded.vin, identity.vin, sizeof(identity.vin)) != 0 ||
        memcmp(decoded.eid, identity.eid, sizeof(identity.eid)) != 0 ||
        memcmp(decoded.gid, identity.gid, sizeof(identity.gid)) != 0) {
        printf("FAIL: all-zero/all-FF fields must be retained on wire\n");
        return 1;
    }

    memset(identity.vin, 0xFFu, sizeof(identity.vin));
    memset(identity.eid, 0x00u, sizeof(identity.eid));
    memset(identity.gid, 0xFFu, sizeof(identity.gid));
    if (doip_vehicle_identification_response_encode(
            &identity, payload, sizeof(payload)) != DOIP_RESULT_OK ||
        doip_vehicle_identification_response_decode(
            payload, sizeof(payload), &decoded) != DOIP_RESULT_OK ||
        memcmp(decoded.vin, identity.vin, sizeof(identity.vin)) != 0 ||
        memcmp(decoded.eid, identity.eid, sizeof(identity.eid)) != 0 ||
        memcmp(decoded.gid, identity.gid, sizeof(identity.gid)) != 0) {
        printf("FAIL: alternate all-zero/all-FF fields must be retained\n");
        return 1;
    }

    memset(short_payload, 0x00u, sizeof(short_payload));
    memset(long_payload, 0x00u, sizeof(long_payload));
    if (check_result(
            "response rejects 32 bytes",
            DOIP_RESULT_INVALID_LENGTH,
            doip_vehicle_identification_response_decode(
                short_payload, sizeof(short_payload), &decoded)) != 0 ||
        check_result(
            "response rejects 34 bytes",
            DOIP_RESULT_INVALID_LENGTH,
            doip_vehicle_identification_response_decode(
                long_payload, sizeof(long_payload), &decoded)) != 0 ||
        check_result(
            "response encode capacity",
            DOIP_RESULT_BUFFER_TOO_SMALL,
            doip_vehicle_identification_response_encode(
                &identity, output, sizeof(output) - 1u)) != 0 ||
        check_result(
            "response decode null",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identification_response_decode(
                NULL, sizeof(payload), &decoded)) != 0 ||
        check_result(
            "response encode null identity",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identification_response_encode(
                NULL, output, sizeof(output))) != 0 ||
        check_result(
            "response encode null output",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identification_response_encode(
                &identity, NULL, sizeof(output))) != 0) {
        return 1;
    }

    for (i = 0u; i < sizeof(payload); ++i) {
        payload[i] = (uint8_t)(i * 13u);
    }
    if (doip_vehicle_identification_response_decode(
            payload, sizeof(payload), &decoded) != DOIP_RESULT_OK ||
        doip_vehicle_identification_response_encode(
            &decoded, output, sizeof(output)) != DOIP_RESULT_OK ||
        check_bytes("arbitrary raw bytes preserved",
            output, payload, sizeof(payload)) != 0) {
        printf("FAIL: codec must not add VIN format validation\n");
        return 1;
    }
    return 0;
}

static int test_header_version_handling(void)
{
    uint8_t header_bytes[DOIP_GENERIC_HEADER_SIZE];
    doip_header_t header;

    set_header(header_bytes, 0x03u, 0xFCu,
        DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT, 33u);
    if (check_result(
            "normal discovery helper header",
            DOIP_RESULT_OK,
            doip_vehicle_identification_udp_discovery_header_decode(
                header_bytes, sizeof(header_bytes), &header)) != 0 ||
        header.protocol_version != DOIP_PROTOCOL_VERSION ||
        header.inverse_protocol_version != DOIP_PROTOCOL_VERSION_INVERSE ||
        header.payload_type != DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT ||
        header.payload_length != 33u) {
        printf("FAIL: normal Header decode fields\n");
        return 1;
    }

    set_header(header_bytes, 0xFFu, 0x00u,
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST, 0u);
    if (check_result(
            "default generic request header",
            DOIP_RESULT_OK,
            doip_vehicle_identification_udp_discovery_header_decode(
                header_bytes, sizeof(header_bytes), &header)) != 0 ||
        header.protocol_version != 0xFFu ||
        header.inverse_protocol_version != 0x00u ||
        header.payload_type != DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST ||
        header.payload_length != 0u) {
        printf("FAIL: default Header decode fields\n");
        return 1;
    }

    set_header(header_bytes, 0xFFu, 0x00u,
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID, 6u);
    if (check_result(
            "default EID request header",
            DOIP_RESULT_OK,
            doip_vehicle_identification_udp_discovery_header_decode(
                header_bytes, sizeof(header_bytes), &header)) != 0) {
        return 1;
    }
    set_header(header_bytes, 0xFFu, 0x00u,
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN, 17u);
    if (check_result(
            "default VIN request header",
            DOIP_RESULT_OK,
            doip_vehicle_identification_udp_discovery_header_decode(
                header_bytes, sizeof(header_bytes), &header)) != 0) {
        return 1;
    }

    set_header(header_bytes, 0xFFu, 0x00u,
        DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT, 33u);
    if (check_result(
            "default version disallowed for response",
            DOIP_RESULT_INVALID_HEADER,
            doip_vehicle_identification_udp_discovery_header_decode(
                header_bytes, sizeof(header_bytes), &header)) != 0) {
        return 1;
    }

    set_header(header_bytes, 0xFFu, 0x00u,
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST, 0u);
    if (check_result(
            "standard Header API rejects default version",
            DOIP_RESULT_INVALID_HEADER,
            doip_header_decode(header_bytes, sizeof(header_bytes), &header)) != 0) {
        return 1;
    }

    set_header(header_bytes, 0xFFu, 0x01u,
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST, 0u);
    if (check_result(
            "default version invalid inverse",
            DOIP_RESULT_INVALID_HEADER,
            doip_vehicle_identification_udp_discovery_header_decode(
                header_bytes, sizeof(header_bytes), &header)) != 0) {
        return 1;
    }
    set_header(header_bytes, 0x03u, 0xFCu,
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST, 0u);
    if (check_result(
            "ordinary Header API regression",
            DOIP_RESULT_OK,
            doip_header_decode(header_bytes, sizeof(header_bytes), &header)) != 0 ||
        header.protocol_version != DOIP_PROTOCOL_VERSION ||
        header.inverse_protocol_version != DOIP_PROTOCOL_VERSION_INVERSE ||
        header.payload_type != DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST) {
        printf("FAIL: ordinary Header behavior changed\n");
        return 1;
    }
    return 0;
}

static int test_udp_discovery_header_encoding(void)
{
    doip_header_t header;
    uint8_t bytes[DOIP_GENERIC_HEADER_SIZE];

    header.protocol_version =
        DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION;
    header.inverse_protocol_version =
        DOIP_VEHICLE_IDENTIFICATION_DEFAULT_PROTOCOL_VERSION_INVERSE;
    header.payload_type = DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST;
    header.payload_length = 0u;
    if (check_result(
            "encode default generic request header",
            DOIP_RESULT_OK,
            doip_vehicle_identification_udp_discovery_header_encode(
                &header, bytes, sizeof(bytes))) != 0 ||
        bytes[0] != 0xFFu || bytes[1] != 0x00u ||
        bytes[2] != 0x00u || bytes[3] != 0x01u ||
        bytes[4] != 0x00u || bytes[7] != 0x00u) {
        printf("FAIL: default Generic Request Header bytes\n");
        return 1;
    }

    header.payload_type =
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_EID;
    header.payload_length = 6u;
    if (check_result(
            "encode default EID request header",
            DOIP_RESULT_OK,
            doip_vehicle_identification_udp_discovery_header_encode(
                &header, bytes, sizeof(bytes))) != 0 ||
        bytes[0] != 0xFFu || bytes[1] != 0x00u ||
        bytes[2] != 0x00u || bytes[3] != 0x02u ||
        bytes[7] != 0x06u) {
        printf("FAIL: default EID Request Header bytes\n");
        return 1;
    }

    header.payload_type =
        DOIP_PAYLOAD_TYPE_VEHICLE_IDENTIFICATION_REQUEST_WITH_VIN;
    header.payload_length = 17u;
    if (check_result(
            "encode default VIN request header",
            DOIP_RESULT_OK,
            doip_vehicle_identification_udp_discovery_header_encode(
                &header, bytes, sizeof(bytes))) != 0 ||
        bytes[0] != 0xFFu || bytes[1] != 0x00u ||
        bytes[2] != 0x00u || bytes[3] != 0x03u ||
        bytes[7] != 0x11u) {
        printf("FAIL: default VIN Request Header bytes\n");
        return 1;
    }

    header.payload_type = DOIP_PAYLOAD_TYPE_VEHICLE_ANNOUNCEMENT;
    header.payload_length = 33u;
    if (check_result(
            "default version rejected for response encode",
            DOIP_RESULT_INVALID_HEADER,
            doip_vehicle_identification_udp_discovery_header_encode(
                &header, bytes, sizeof(bytes))) != 0) {
        return 1;
    }
    return 0;
}

static int test_request_capacity_and_null_arguments(void)
{
    const uint8_t eid[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {1u, 2u, 3u, 4u, 5u, 6u};
    const uint8_t vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE] = {1u};
    uint8_t output[DOIP_VEHICLE_IDENTITY_VIN_SIZE];
    uint8_t decoded_eid[DOIP_VEHICLE_IDENTITY_EID_SIZE];
    uint8_t decoded_vin[DOIP_VEHICLE_IDENTITY_VIN_SIZE];

    if (check_result(
            "EID encode capacity",
            DOIP_RESULT_BUFFER_TOO_SMALL,
            doip_vehicle_identification_eid_request_encode(
                eid, output, sizeof(eid) - 1u)) != 0 ||
        check_result(
            "VIN encode capacity",
            DOIP_RESULT_BUFFER_TOO_SMALL,
            doip_vehicle_identification_vin_request_encode(
                vin, output, sizeof(vin) - 1u)) != 0 ||
        check_result(
            "EID null source",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identification_eid_request_encode(
                NULL, output, sizeof(output))) != 0 ||
        check_result(
            "VIN null destination",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identification_vin_request_decode(
                vin, sizeof(vin), NULL)) != 0 ||
        check_result(
            "Header helper null",
            DOIP_RESULT_INVALID_ARGUMENT,
            doip_vehicle_identification_udp_discovery_header_decode(
                NULL, DOIP_GENERIC_HEADER_SIZE, NULL)) != 0) {
        return 1;
    }
    (void)decoded_eid;
    (void)decoded_vin;
    return 0;
}

int main(void)
{
    if (test_empty_request() != 0 ||
        test_eid_request() != 0 ||
        test_vin_request() != 0 ||
        test_response_layout_and_round_trip() != 0 ||
        test_response_invalidity_bytes_and_lengths() != 0 ||
        test_header_version_handling() != 0 ||
        test_udp_discovery_header_encoding() != 0 ||
        test_request_capacity_and_null_arguments() != 0) {
        return 1;
    }

    printf("All test_doip_vehicle_identification tests passed.\n");
    return 0;
}
