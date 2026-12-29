#ifndef DOIP_GATEWAY_H
#define DOIP_GATEWAY_H

#include <stddef.h>
#include <stdint.h>

#include "doip_routing_activation_state.h"
#include "doip_types.h"
#include "doip_vehicle_identity.h"

#define DOIP_GATEWAY_MAX_CONFIGURED_CLIENT_ADDRESSES 128u
#define DOIP_ROUTING_ACTIVATION_RESPONSE_CODE_UNKNOWN_SOURCE_ADDRESS \
    ((uint8_t)0x00u)
#define DOIP_ROUTING_ACTIVATION_RESPONSE_CODE_UNSUPPORTED_TYPE \
    ((uint8_t)0x06u)

typedef enum {
    DOIP_GATEWAY_CONNECTION_KEEP_OPEN = 0,
    DOIP_GATEWAY_CONNECTION_CLOSE_AFTER_RESPONSE
} doip_gateway_connection_action_t;

/*
 * Single-threaded core state for one simplified Gateway instance. The source
 * address list is an exact project allocation list, not an ISO address range.
 */
typedef struct {
    doip_routing_activation_context_t routing_activation;
    doip_vehicle_identity_t vehicle_identity;
    uint16_t configured_client_logical_addresses[
        DOIP_GATEWAY_MAX_CONFIGURED_CLIENT_ADDRESSES];
    size_t configured_client_logical_address_count;
} doip_gateway_t;

/*
 * Initialize Gateway configuration and reset Routing Activation state.
 * configured_client_logical_addresses must contain between 1 and
 * DOIP_GATEWAY_MAX_CONFIGURED_CLIENT_ADDRESSES unique, explicitly allocated
 * client addresses. Address allocation remains a project/vehicle
 * configuration responsibility.
 */
doip_result_t doip_gateway_init(
    doip_gateway_t *gateway,
    uint16_t doip_entity_logical_address,
    const uint16_t *configured_client_logical_addresses,
    size_t configured_client_logical_address_count);

/*
 * Clear only the Routing Activation state, retaining Gateway configuration.
 * Safe to call repeatedly.
 */
doip_result_t doip_gateway_reset_routing_activation(doip_gateway_t *gateway);

/*
 * Process exactly one complete DoIP message. Routing Activation Request is
 * the only supported request type. On success, output_message contains the
 * complete encoded Response and *output_size its byte length. When non-NULL,
 * output_size is set to zero on entry and remains zero on failure.
 * connection_action is set to KEEP_OPEN on entry and, on success, reports
 * whether the TCP_DATA socket must close after the complete Response is sent.
 *
 * Input is borrowed and may overlap output_message because it is fully
 * decoded before the response is written, but neither message buffer may
 * overlap gateway. output_size must be a separate size_t object and must not
 * overlap gateway or either message buffer. connection_action must not
 * overlap gateway, output_size, or either message buffer. On validation or
 * capacity failure, output and activation state remain unchanged. After
 * successful state processing, the response encoder is called with
 * prevalidated, fixed-size inputs and sufficient capacity.
 *
 * This component is single-threaded, handles one client context, and does not
 * implement transport, connection management, or a complete DoIP state
 * machine.
 */
doip_result_t doip_gateway_process_message(
    doip_gateway_t *gateway,
    const uint8_t *input_message,
    size_t input_message_size,
    uint8_t *output_message,
    size_t output_message_capacity,
    size_t *output_size,
    doip_gateway_connection_action_t *connection_action);

#endif /* DOIP_GATEWAY_H */
