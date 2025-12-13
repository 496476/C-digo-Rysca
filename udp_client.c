#include "lib/ipv4_config.h"
#include "lib/ipv4_route_table.h"
#include "lib/udp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_MESSAGE_LEN 100

int main(int argc, char* argv[]) {
    if (argc != 6) {
        printf(
            "Wrong number of arguments passed.\nUsage: %s <config> <route_table> <dest_addr> <dest_port> <message>\n",
            argv[0]
        );
        return 1;
    }
    srand(time(NULL));

    ipv4_addr_t target_host_addr;
    if (ipv4_str_addr(argv[3], target_host_addr) != 0) {
        printf("Invalid IP passed: %s\n", argv[3]);
        return 1;
    }

    uint16_t dest_port = atoi(argv[4]);

    udp_iface_t* iface = udp_open(argv[1], argv[2], 0);
    if (iface == NULL) {
        return 1;
    }

    // Initial send
    char* message = argv[5];
    uint16_t len = strlen(message) * sizeof(char) + 1;
    if (len > MAX_MESSAGE_LEN) {
        printf("Message is too large to send\n");
        return 1;
    }

    if (udp_send(iface, target_host_addr, dest_port, (unsigned char*) message, len) == -1) {
        printf("Failed to send message\n");
        return 1;
    };

    // Receive response with 5s timeout
    ipv4_addr_t dest_addr;
    ipv4_addr_t sender_addr;
    uint16_t sender_port;
    char recv_buff[MAX_MESSAGE_LEN];
    int recv_len = udp_recv(
        iface,
        target_host_addr,
        dest_addr,
        sender_addr,
        &sender_port,
        (unsigned char*) recv_buff,
        sizeof(char) * MAX_MESSAGE_LEN,
        5000
    );
    if (recv_len == -1) {
        printf("Failed to receive message from server\n");
        return 1;
    }
    if (recv_len == 0) {
        printf("Server didn't respond in time\n");
        return 1;
    }

    char raw_ip[IPv4_STR_MAX_LENGTH];
    ipv4_addr_str(sender_addr, raw_ip);
    printf("Received %d bytes from %s:%d => '%s'\n", recv_len, raw_ip, sender_port, recv_buff);

    udp_close(iface);
    return 0;
}
