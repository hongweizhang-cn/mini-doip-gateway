#include "doip_tcp_server.h"

#include <stdio.h>
#include <stdlib.h>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <windows.h>

#include "doip_udp_server.h"

#define DEFAULT_BIND_ADDRESS "127.0.0.1"
#define DEFAULT_PORT 13400u
#define DEFAULT_ENTITY_LOGICAL_ADDRESS 0x1000u
#define UDP_DISCOVERY_BIND_ADDRESS "0.0.0.0"

static const uint16_t configured_client_logical_addresses[] = {
    0x0E00u,
    0x0E01u
};

static const uint8_t demo_entity_identification[DOIP_VEHICLE_IDENTITY_EID_SIZE] = {
    0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u
};
static const uint8_t demo_group_identification[DOIP_VEHICLE_IDENTITY_GID_SIZE] = {
    0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u
};

static doip_tcp_server_t *active_server;
static doip_udp_server_t *active_udp_server;

static DWORD WINAPI run_udp_server_thread(void *argument)
{
    doip_udp_server_t *udp_server = (doip_udp_server_t *)argument;
    doip_result_t result = doip_udp_server_run(udp_server);

    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "DoIP UDP Discovery Server stopped after a socket error %d "
            "(result %d).\n",
            udp_server->last_socket_error, (int)result);
    }
    return (DWORD)result;
}

static BOOL WINAPI console_control_handler(DWORD control_type)
{
    if ((control_type == CTRL_C_EVENT) ||
        (control_type == CTRL_BREAK_EVENT) ||
        (control_type == CTRL_CLOSE_EVENT)) {
        if (active_server != NULL) {
            doip_tcp_server_request_stop(active_server);
        }
        if (active_udp_server != NULL) {
            doip_udp_server_request_stop(active_udp_server);
        }
        return TRUE;
    }
    return FALSE;
}

static int parse_port(const char *text, uint16_t *port)
{
    char *end_pointer;
    unsigned long parsed_port;

    parsed_port = strtoul(text, &end_pointer, 10);
    if ((*text == '\0') || (*end_pointer != '\0') ||
        (parsed_port > 65535ul)) {
        return 0;
    }

    *port = (uint16_t)parsed_port;
    return 1;
}

int main(int argc, char **argv)
{
    doip_tcp_server_t server;
    doip_udp_server_t udp_server;
    HANDLE udp_thread;
    DWORD udp_thread_result;
    const char *bind_address = DEFAULT_BIND_ADDRESS;
    uint16_t port = (uint16_t)DEFAULT_PORT;
    doip_result_t result;

    if (argc > 3) {
        fprintf(stderr, "Usage: %s [IPv4-address] [port]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc >= 2) {
        bind_address = argv[1];
    }
    if ((argc == 3) && !parse_port(argv[2], &port)) {
        fprintf(stderr, "Invalid TCP port: %s\n", argv[2]);
        return EXIT_FAILURE;
    }

    result = doip_tcp_server_init(
        &server,
        bind_address,
        port,
        (uint16_t)DEFAULT_ENTITY_LOGICAL_ADDRESS,
        configured_client_logical_addresses,
        sizeof(configured_client_logical_addresses) /
            sizeof(configured_client_logical_addresses[0]));
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr, "Server configuration is invalid (result %d).\n", (int)result);
        return EXIT_FAILURE;
    }

    result = doip_vehicle_identity_set_eid(
        &server.gateway.vehicle_identity, demo_entity_identification);
    if (result == DOIP_RESULT_OK) {
        result = doip_vehicle_identity_set_gid(
            &server.gateway.vehicle_identity, demo_group_identification);
    }
    if (result == DOIP_RESULT_OK) {
        result = doip_vehicle_identity_set_vin_gid_sync_status(
            &server.gateway.vehicle_identity,
            DOIP_VEHICLE_VIN_GID_SYNC_STATUS_INCOMPLETE);
    }
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "Could not configure the demo Vehicle Identity (result %d).\n",
            (int)result);
        return EXIT_FAILURE;
    }

    result = doip_tcp_server_start(&server);
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "Could not start DoIP TCP Server (result %d, Winsock error %d).\n",
            (int)result, server.last_socket_error);
        return EXIT_FAILURE;
    }

    result = doip_udp_server_init(
        &udp_server,
        UDP_DISCOVERY_BIND_ADDRESS,
        DOIP_UDP_SERVER_DISCOVERY_PORT,
        &server.gateway.vehicle_identity);
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "Could not configure DoIP UDP Discovery Server (result %d).\n",
            (int)result);
        doip_tcp_server_stop(&server);
        return EXIT_FAILURE;
    }
    result = doip_udp_server_start(&udp_server);
    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "Could not start DoIP UDP Discovery Server (result %d, "
            "Winsock error %d, system error %d).\n",
            (int)result, udp_server.last_socket_error,
            udp_server.last_system_error);
        doip_udp_server_stop(&udp_server);
        doip_tcp_server_stop(&server);
        return EXIT_FAILURE;
    }

    udp_thread = CreateThread(
        NULL, 0u, run_udp_server_thread, &udp_server, 0u, NULL);
    if (udp_thread == NULL) {
        fprintf(stderr, "Could not create UDP Discovery worker (error %lu).\n",
            (unsigned long)GetLastError());
        doip_udp_server_stop(&udp_server);
        doip_tcp_server_stop(&server);
        return EXIT_FAILURE;
    }

    active_server = &server;
    active_udp_server = &udp_server;
    if (!SetConsoleCtrlHandler(console_control_handler, TRUE)) {
        fprintf(stderr, "Could not register console stop handler (error %lu).\n",
            (unsigned long)GetLastError());
        doip_udp_server_request_stop(&udp_server);
        WaitForSingleObject(udp_thread, INFINITE);
        CloseHandle(udp_thread);
        doip_tcp_server_stop(&server);
        return EXIT_FAILURE;
    }

    printf("DoIP TCP Server listening on %s:%u.\n",
        bind_address, (unsigned int)server.bound_port);
    printf("DoIP UDP Discovery Server listening on 0.0.0.0:%u.\n",
        (unsigned int)udp_server.bound_port);
    printf("Demo Vehicle Identity: no VIN, EID/GID configured; "
        "VIN/GID synchronization incomplete.\n");
    printf("Press Ctrl+C to stop the servers.\n");
    result = doip_tcp_server_run(&server);
    SetConsoleCtrlHandler(console_control_handler, FALSE);
    active_server = NULL;
    active_udp_server = NULL;
    doip_udp_server_request_stop(&udp_server);
    WaitForSingleObject(udp_thread, INFINITE);
    if (!GetExitCodeThread(udp_thread, &udp_thread_result)) {
        fprintf(stderr, "Could not read UDP worker exit status (error %lu).\n",
            (unsigned long)GetLastError());
        udp_thread_result = (DWORD)DOIP_RESULT_UNSUPPORTED;
    }
    CloseHandle(udp_thread);

    if (result != DOIP_RESULT_OK) {
        fprintf(stderr,
            "DoIP TCP Server stopped after a socket error %d (result %d).\n",
            server.last_socket_error, (int)result);
        return EXIT_FAILURE;
    }
    if (udp_thread_result != (DWORD)DOIP_RESULT_OK) {
        fprintf(stderr, "DoIP UDP Discovery Server did not stop cleanly.\n");
        return EXIT_FAILURE;
    }

    printf("DoIP TCP and UDP servers stopped.\n");
    return EXIT_SUCCESS;
}
