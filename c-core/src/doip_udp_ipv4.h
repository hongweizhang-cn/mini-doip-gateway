#ifndef DOIP_UDP_IPV4_H
#define DOIP_UDP_IPV4_H

#include <stddef.h>
#include <stdint.h>

#include "doip_types.h"

#define DOIP_UDP_IPV4_MAX_INTERFACES ((size_t)128u)

doip_result_t doip_udp_ipv4_collect_interfaces(
    uint32_t *addresses_host_order,
    uint32_t *netmasks_host_order,
    size_t interface_capacity,
    size_t *interface_count,
    int *system_error);

#endif /* DOIP_UDP_IPV4_H */
