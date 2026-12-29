#include "doip_udp_ipv4.h"

#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>

doip_result_t doip_udp_ipv4_collect_interfaces(
    uint32_t *addresses_host_order,
    uint32_t *netmasks_host_order,
    size_t interface_capacity,
    size_t *interface_count,
    int *system_error)
{
    union {
        uint64_t alignment;
        uint8_t bytes[
            sizeof(MIB_IPADDRTABLE) +
            (DOIP_UDP_IPV4_MAX_INTERFACES * sizeof(MIB_IPADDRROW))];
    } table_buffer;
    PMIB_IPADDRTABLE table;
    ULONG table_size = (ULONG)sizeof(table_buffer.bytes);
    DWORD query_result;
    DWORD i;

    if ((addresses_host_order == NULL) ||
        (netmasks_host_order == NULL) ||
        (interface_count == NULL) ||
        (interface_capacity == 0u) ||
        (interface_capacity > DOIP_UDP_IPV4_MAX_INTERFACES)) {
        return DOIP_RESULT_INVALID_ARGUMENT;
    }

    *interface_count = 0u;
    if (system_error != NULL) {
        *system_error = 0;
    }

    query_result = GetIpAddrTable(
        (PMIB_IPADDRTABLE)table_buffer.bytes, &table_size, FALSE);
    if (query_result != NO_ERROR) {
        if (system_error != NULL) {
            *system_error = (int)query_result;
        }
        return DOIP_RESULT_UNSUPPORTED;
    }

    table = (PMIB_IPADDRTABLE)table_buffer.bytes;
    if ((size_t)table->dwNumEntries > interface_capacity) {
        if (system_error != NULL) {
            *system_error = (int)ERROR_BUFFER_OVERFLOW;
        }
        return DOIP_RESULT_BUFFER_TOO_SMALL;
    }

    for (i = 0u; i < table->dwNumEntries; ++i) {
        addresses_host_order[i] = (uint32_t)ntohl(table->table[i].dwAddr);
        netmasks_host_order[i] = (uint32_t)ntohl(table->table[i].dwMask);
    }
    *interface_count = (size_t)table->dwNumEntries;
    return DOIP_RESULT_OK;
}
