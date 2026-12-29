#include "doip_gateway.h"

#include "doip_header.h"
#include "doip_message.h"
#include "doip_payload_type.h"
#include "doip_routing_activation.h"
#include "doip_routing_activation_request.h"
#include "doip_routing_activation_response.h"
#include "doip_vehicle_identity.h"

#define DOIP_GATEWAY_RESPONSE_MESSAGE_SIZE \
    (DOIP_GENERIC_HEADER_SIZE + DOIP_ROUTING_ACTIVATION_RESPONSE_PAYLOAD_SIZE)

doip_result_t doip_gateway_init(
    doip_gateway_t *gateway,
    uint16_t doip_entity_logical_address,
    const uint16_t *configured_client_logical_addresses,
    size_t configured_client_logical_address_count)
{
    size_t i;
    size_t j;
    doip_result_t result;

    if ((gateway == NULL) ||
        (configured_client_logical_addresses == NULL) ||
        (configured_client_logical_address_count == 0u) ||
        (configured_client_logical_address_count >
            DOIP_GATEWAY_MAX_CONFIGURED_CLIENT_ADDRESSES) ||
        (doip_entity_logical_address == 0u)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    result = doip_vehicle_identity_init(&gateway->vehicle_identity);
    if (result != DOIP_RESULT_OK) {
        return result;
    }
    result = doip_vehicle_identity_set_logical_address(
        &gateway->vehicle_identity,
        doip_entity_logical_address);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    for (i = 0u; i < configured_client_logical_address_count; ++i) {
        if ((configured_client_logical_addresses[i] == 0u) ||
            (configured_client_logical_addresses[i] ==
                doip_entity_logical_address)) {
            return DOIP_RESULT_INVALID_ARGUMENT;
        }
        for (j = 0u; j < i; ++j) {
            if (configured_client_logical_addresses[i] ==
                configured_client_logical_addresses[j]) {
                return DOIP_RESULT_INVALID_ARGUMENT;
            }
        }
    }

    result = doip_routing_activation_state_reset(&gateway->routing_activation);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    for (i = 0u; i < configured_client_logical_address_count; ++i) {
        gateway->configured_client_logical_addresses[i] =
            configured_client_logical_addresses[i];
    }
    gateway->configured_client_logical_address_count =
        configured_client_logical_address_count;

    return DOIP_RESULT_OK;
}

doip_result_t doip_gateway_reset_routing_activation(doip_gateway_t *gateway)
{
    if (gateway == NULL) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    return doip_routing_activation_state_reset(&gateway->routing_activation);
}

doip_result_t doip_gateway_process_message(
    doip_gateway_t *gateway,
    const uint8_t *input_message,
    size_t input_message_size,
    uint8_t *output_message,
    size_t output_message_capacity,
    size_t *output_size,
    doip_gateway_connection_action_t *connection_action)
{
    doip_message_view_t decoded_request_message;
    doip_routing_activation_request_t activation_request;
    doip_routing_activation_response_parameters_t response_parameters;
    uint8_t response_code;
    doip_result_t result;

    if (output_size != NULL) {
        *output_size = 0u;
    }
    if (connection_action != NULL) {
        *connection_action = DOIP_GATEWAY_CONNECTION_KEEP_OPEN;
    }

    if ((gateway == NULL) ||
        (input_message == NULL) ||
        (output_message == NULL) ||
        (output_size == NULL) ||
        (connection_action == NULL)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    result = doip_message_decode(
        input_message, input_message_size, &decoded_request_message);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    if (decoded_request_message.header.payload_type !=
        DOIP_PAYLOAD_TYPE_ROUTING_ACTIVATION_REQUEST) {
        return DOIP_RESULT_UNSUPPORTED;
    }

    result = doip_routing_activation_request_decode(
        decoded_request_message.payload,
        decoded_request_message.header.payload_length,
        &activation_request);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    /*
     * The response size is fixed. Check capacity before processing the state
     * so a short output buffer cannot activate or otherwise alter the client.
     */
    if (output_message_capacity < DOIP_GATEWAY_RESPONSE_MESSAGE_SIZE) {
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }

    if ((activation_request.activation_type !=
            DOIP_ROUTING_ACTIVATION_TYPE_DEFAULT) &&
        (activation_request.activation_type !=
            DOIP_ROUTING_ACTIVATION_TYPE_REGULATORY)) {
        response_code =
            DOIP_ROUTING_ACTIVATION_RESPONSE_CODE_UNSUPPORTED_TYPE;
        *connection_action = DOIP_GATEWAY_CONNECTION_CLOSE_AFTER_RESPONSE;
    } else {
        size_t address_index;
        int source_address_is_configured = 0;

        for (address_index = 0u;
             address_index < gateway->configured_client_logical_address_count;
             ++address_index) {
            if (gateway->configured_client_logical_addresses[address_index] ==
                activation_request.source_address) {
                source_address_is_configured = 1;
                break;
            }
        }

        if (!source_address_is_configured) {
            response_code =
                DOIP_ROUTING_ACTIVATION_RESPONSE_CODE_UNKNOWN_SOURCE_ADDRESS;
            *connection_action = DOIP_GATEWAY_CONNECTION_CLOSE_AFTER_RESPONSE;
        } else {
            result = doip_routing_activation_state_process_request(
                &gateway->routing_activation,
                &activation_request,
                &response_code);
            if (result != DOIP_RESULT_OK) {
                return result;
            }
            if (response_code ==
                DOIP_ROUTING_ACTIVATION_RESPONSE_CODE_SOURCE_ADDRESS_MISMATCH) {
                *connection_action =
                    DOIP_GATEWAY_CONNECTION_CLOSE_AFTER_RESPONSE;
            }
        }
    }

    response_parameters.doip_entity_logical_address =
        gateway->vehicle_identity.doip_entity_logical_address;
    response_parameters.response_code = response_code;

    result = doip_routing_activation_encode_response_message(
        &activation_request,
        &response_parameters,
        output_message,
        output_message_capacity,
        output_size);
    if (result != DOIP_RESULT_OK) {
        return result;
    }

    return DOIP_RESULT_OK;
}
