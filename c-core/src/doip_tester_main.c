#include "doip_tester.h"
#include "doip_tester_discovery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_unsigned(
    const char *text,
    int base,
    unsigned long maximum,
    unsigned long *value)
{
    char *end_pointer;
    unsigned long parsed;

    if ((text == NULL) || (*text == '\0')) {
        return 0;
    }
    parsed = strtoul(text, &end_pointer, base);
    if ((*end_pointer != '\0') || (parsed > maximum)) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int parse_hex_bytes(
    const char *text,
    uint8_t *bytes,
    size_t byte_count)
{
    size_t i;
    if ((text == NULL) || (bytes == NULL) ||
        (strlen(text) != byte_count * 2u)) {
        return 0;
    }
    for (i = 0u; i < byte_count; ++i) {
        unsigned long value;
        char pair[3];
        pair[0] = text[i * 2u];
        pair[1] = text[(i * 2u) + 1u];
        pair[2] = '\0';
        if (!parse_unsigned(pair, 16, 255ul, &value)) {
            return 0;
        }
        bytes[i] = (uint8_t)value;
    }
    return 1;
}

static void print_hex_bytes(const uint8_t *bytes, size_t byte_count)
{
    size_t i;
    for (i = 0u; i < byte_count; ++i) {
        printf("%02X", (unsigned int)bytes[i]);
    }
}

static void print_entity(
    size_t index,
    const doip_tester_discovered_entity_t *entity)
{
    const uint32_t address = entity->ipv4_address_host_order;

    printf("[%lu] %lu.%lu.%lu.%lu  LA=0x%04X  EID=",
        (unsigned long)index,
        (unsigned long)((address >> 24) & 0xFFu),
        (unsigned long)((address >> 16) & 0xFFu),
        (unsigned long)((address >> 8) & 0xFFu),
        (unsigned long)(address & 0xFFu),
        (unsigned int)entity->identity.doip_entity_logical_address);
    print_hex_bytes(entity->identity.eid, DOIP_VEHICLE_IDENTITY_EID_SIZE);
    printf("  VIN=");
    print_hex_bytes(entity->identity.vin, DOIP_VEHICLE_IDENTITY_VIN_SIZE);
    printf("  further-action=0x%02X  vin-gid-sync=0x%02X  "
        "response-count=%lu\n",
        (unsigned int)entity->identity.further_action_required,
        (unsigned int)entity->identity.vin_gid_sync_status,
        (unsigned long)entity->response_count);
}

static int run_discovery(int argc, char **argv)
{
    const char *destination_ipv4 = argv[2];
    unsigned long udp_port = 13400ul;
    unsigned long tester_address = 0x0E00ul;
    const char *selector = "generic";
    int udp_port_set = 0;
    int tester_address_set = 0;
    int selector_set = 0;
    int listen_for_announcements = 1;
    doip_tester_discovery_t discovery;
    doip_tester_discovery_request_t request;
    doip_result_t result;
    unsigned long selected_index;
    char selection_text[32];
    size_t i;
    doip_routing_activation_response_t routing_response;
    const doip_tester_discovered_entity_t *selected_entity;
    char selected_ipv4[DOIP_TESTER_DISCOVERY_ADDRESS_SIZE];

    for (i = 3u; i < (size_t)argc; ++i) {
        if (strcmp(argv[i], "--no-announcements") == 0) {
            listen_for_announcements = 0;
        } else if ((strcmp(argv[i], "generic") == 0) ||
            (strncmp(argv[i], "eid:", 4u) == 0) ||
            (strncmp(argv[i], "vin:", 4u) == 0)) {
            if (selector_set) {
                fprintf(stderr, "Only one Discovery selector is allowed.\n");
                return EXIT_FAILURE;
            }
            selector = argv[i];
            selector_set = 1;
        } else if (!udp_port_set) {
            if (!parse_unsigned(argv[i], 10, 65535ul, &udp_port)) {
                fprintf(stderr, "Invalid UDP port: %s\n", argv[i]);
                return EXIT_FAILURE;
            }
            udp_port_set = 1;
        } else if (!tester_address_set) {
            if (!parse_unsigned(argv[i], 0, 65535ul, &tester_address)) {
                fprintf(stderr, "Invalid Tester Logical Address: %s\n",
                    argv[i]);
                return EXIT_FAILURE;
            }
            tester_address_set = 1;
        } else {
            fprintf(stderr, "Unexpected discovery argument: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
    }
    if (udp_port == 0ul) {
        fprintf(stderr, "UDP port must be between 1 and 65535.\n");
        return EXIT_FAILURE;
    }

    (void)memset(&request, 0, sizeof(request));
    if (strcmp(selector, "generic") == 0) {
        request.type = DOIP_TESTER_DISCOVERY_REQUEST_GENERIC;
    } else if (strncmp(selector, "eid:", 4u) == 0) {
        request.type = DOIP_TESTER_DISCOVERY_REQUEST_EID;
        if (!parse_hex_bytes(
                selector + 4u, request.value.eid,
                DOIP_VEHICLE_IDENTITY_EID_SIZE)) {
            fprintf(stderr, "EID selector must contain exactly 12 hex digits.\n");
            return EXIT_FAILURE;
        }
    } else if (strncmp(selector, "vin:", 4u) == 0) {
        request.type = DOIP_TESTER_DISCOVERY_REQUEST_VIN;
        if (!parse_hex_bytes(
                selector + 4u, request.value.vin,
                DOIP_VEHICLE_IDENTITY_VIN_SIZE)) {
            fprintf(stderr, "VIN selector must contain exactly 34 hex digits.\n");
            return EXIT_FAILURE;
        }
    } else {
        fprintf(stderr, "Discovery selector must be generic, eid:<hex>, or vin:<hex>.\n");
        return EXIT_FAILURE;
    }

    result = doip_tester_discovery_init(
        &discovery, NULL, listen_for_announcements);
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "Cannot initialize UDP Discovery (DoIP result %d, socket error %d, "
            "system error %d).\n",
            (int)result, discovery.last_socket_error,
            discovery.last_system_error);
        return EXIT_FAILURE;
    }
    printf("Sending Vehicle Identification Request from UDP port %u; "
        "collecting responses for %u ms...\n",
        (unsigned int)discovery.request_source_port,
        (unsigned int)DOIP_TESTER_DISCOVERY_COLLECTION_MS);
    result = doip_tester_discovery_run(
        &discovery,
        destination_ipv4,
        (uint16_t)udp_port,
        &request);
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "UDP Discovery failed (DoIP result %d, socket error %d).\n",
            (int)result, discovery.last_socket_error);
        (void)doip_tester_discovery_close(&discovery);
        return EXIT_FAILURE;
    }
    (void)doip_tester_discovery_close(&discovery);

    printf("Discovered %lu DoIP Entity/Entities.\n",
        (unsigned long)discovery.entity_count);
    for (i = 0u; i < discovery.entity_count; ++i) {
        print_entity(i, &discovery.entities[i]);
    }
    if (discovery.entity_count == 0u) {
        printf("No usable Vehicle Identification Responses received.\n");
        return EXIT_FAILURE;
    }

    printf("Select an Entity index explicitly (q to cancel): ");
    if (fgets(selection_text, sizeof(selection_text), stdin) == NULL) {
        fprintf(stderr, "Unable to read Entity selection.\n");
        return EXIT_FAILURE;
    }
    if ((selection_text[0] == 'q') || (selection_text[0] == 'Q')) {
        printf("Selection cancelled; no TCP connection was opened.\n");
        return EXIT_SUCCESS;
    }
    selection_text[strcspn(selection_text, "\r\n")] = '\0';
    if (!parse_unsigned(
            selection_text,
            10,
            (unsigned long)(discovery.entity_count - 1u),
            &selected_index)) {
        fprintf(stderr, "Invalid Entity index.\n");
        return EXIT_FAILURE;
    }
    result = doip_tester_discovery_select_by_index(
        &discovery, (size_t)selected_index);
    if ((result != DOIP_RESULT_OK) ||
        (doip_tester_discovery_get_selected(
            &discovery, &selected_entity) != DOIP_RESULT_OK)) {
        fprintf(stderr, "Unable to select discovered Entity.\n");
        return EXIT_FAILURE;
    }
    if (selected_entity->identity.further_action_required !=
        DOIP_VEHICLE_FURTHER_ACTION_NO_ACTION) {
        fprintf(stderr,
            "Selected Entity requires unsupported further action 0x%02X; "
            "TCP Routing Activation was not attempted.\n",
            (unsigned int)selected_entity->identity.further_action_required);
        return EXIT_FAILURE;
    }

    (void)snprintf(
        selected_ipv4,
        sizeof(selected_ipv4),
        "%lu.%lu.%lu.%lu",
        (unsigned long)((selected_entity->ipv4_address_host_order >> 24) &
            0xFFu),
        (unsigned long)((selected_entity->ipv4_address_host_order >> 16) &
            0xFFu),
        (unsigned long)((selected_entity->ipv4_address_host_order >> 8) &
            0xFFu),
        (unsigned long)(selected_entity->ipv4_address_host_order & 0xFFu));
    result = doip_tester_run(
        selected_ipv4,
        (uint16_t)13400u,
        (uint16_t)tester_address,
        selected_entity->identity.doip_entity_logical_address,
        &routing_response);
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "TCP Routing Activation failed (DoIP result %d).\n",
            (int)result);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
    const char *server_ipv4 = "127.0.0.1";
    unsigned long server_port = 13400ul;
    unsigned long tester_address = 0x0E00ul;
    unsigned long entity_address = 0x1000ul;
    doip_routing_activation_response_t response;
    doip_result_t result;

    if ((argc == 2) &&
        ((strcmp(argv[1], "-h") == 0) || (strcmp(argv[1], "--help") == 0))) {
        printf("Usage:\n"
            "  %s [server-ipv4] [tcp-port] [tester-logical-address] "
            "[entity-logical-address]\n"
            "  %s --discover <destination-ipv4> [udp-port] "
            "[tester-logical-address] [generic|eid:<12 hex digits>|"
            "vin:<34 hex digits>] [--no-announcements]\n"
            "Discovery collects responses for 2 seconds and requires an "
            "explicit Entity selection before TCP Routing Activation.\n",
            argv[0], argv[0]);
        return EXIT_SUCCESS;
    }
    if ((argc >= 2) && (strcmp(argv[1], "--discover") == 0)) {
        if ((argc < 3) || (argc > 7)) {
            fprintf(stderr,
                "Usage: %s --discover <destination-ipv4> [udp-port] "
                "[tester-logical-address] [generic|eid:<hex>|vin:<hex>] "
                "[--no-announcements]\n",
                argv[0]);
            return EXIT_FAILURE;
        }
        return run_discovery(argc, argv);
    }

    if (argc > 5) {
        fprintf(stderr,
            "Usage: %s [server-ipv4] [tcp-port] [tester-logical-address] "
            "[entity-logical-address]\n",
            argv[0]);
        return EXIT_FAILURE;
    }
    if ((argc >= 2) && (argv[1][0] != '\0')) {
        server_ipv4 = argv[1];
    }
    if ((argc >= 3) &&
        !parse_unsigned(argv[2], 10, 65535ul, &server_port)) {
        fprintf(stderr, "Invalid TCP port: %s\n", argv[2]);
        return EXIT_FAILURE;
    }
    if ((argc >= 4) &&
        !parse_unsigned(argv[3], 0, 65535ul, &tester_address)) {
        fprintf(stderr, "Invalid Tester Logical Address: %s\n", argv[3]);
        return EXIT_FAILURE;
    }
    if ((argc >= 5) &&
        !parse_unsigned(argv[4], 0, 65535ul, &entity_address)) {
        fprintf(stderr, "Invalid Entity Logical Address: %s\n", argv[4]);
        return EXIT_FAILURE;
    }
    if (server_port == 0ul) {
        fprintf(stderr, "TCP port must be between 1 and 65535.\n");
        return EXIT_FAILURE;
    }

    result = doip_tester_run(
        server_ipv4,
        (uint16_t)server_port,
        (uint16_t)tester_address,
        (uint16_t)entity_address,
        &response);
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr, "Tester failed (DoIP result %d).\n", (int)result);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
