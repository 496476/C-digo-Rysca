#include "lib/ipv4.h"
#include "lib/ipv4_config.h"
#include "lib/udp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_MESSAGE_LEN 100

int main(int argc, char* argv[]) {
    if (argc != 4) {
        printf("Wrong number of arguments passed.\nUsage: %s <config> <route_table> <port>\n", argv[0]);
        return 1;
    }

    char iface_name[IFACE_NAME_MAX_LENGTH];
    ipv4_addr_t my_ip;
    ipv4_addr_t netmask;
    if (ipv4_config_read(argv[1], iface_name, my_ip, netmask) != 0) {
        return 1;
    }

    uint16_t port = atoi(argv[3]);

    udp_iface_t* iface = udp_open(argv[1], argv[2], port);
    if (iface == NULL) {
        return 1;
    }

    char raw_my_ip[IPv4_STR_MAX_LENGTH];
    ipv4_addr_str(my_ip, raw_my_ip);
    printf("UDP server started on %s for IP %s:%d\n", iface_name, raw_my_ip, port);

    while (1) {
        char buff[MAX_MESSAGE_LEN];
        ipv4_addr_t dest_addr;
        ipv4_addr_t sender_addr;
        uint16_t sender_port;
        int len = udp_recv(
            iface, NULL, dest_addr, sender_addr, &sender_port, (unsigned char*) buff, sizeof(char) * MAX_MESSAGE_LEN, -1
        );
        if (len == -1) {
            printf("Failed to receive UDP message\n");
            break;
        }

        if (memcmp(dest_addr, my_ip, IPv4_ADDR_SIZE) != 0) {
            // Not for us
            continue;
        }

        char raw_ip[IPv4_STR_MAX_LENGTH];
        ipv4_addr_str(sender_addr, raw_ip);
        printf("Received %d bytes from %s:%d => '%s'\n", len, raw_ip, sender_port, buff);

        if (udp_send(iface, sender_addr, sender_port, (unsigned char*) buff, len) <= 0) {
            printf("Failed to send UDP message back\n");
            continue;
        }
        printf("Message successfully returned to client\n");
    }

    udp_close(iface);
    return 0;
}
