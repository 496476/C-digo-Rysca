#include "lib/ipv4.h"
#include "lib/ipv4_config.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        printf("Wrong number of arguments passed.\nUsage: %s <config> <route_table>\n", argv[0]);
        return 1;
    }

    char iface_name[IFACE_NAME_MAX_LENGTH];
    ipv4_addr_t my_ip;
    ipv4_addr_t netmask;
    if (ipv4_config_read(argv[1], iface_name, my_ip, netmask) != 0) {
        return 1;
    }

    ipv4_iface_t* iface = ipv4_open(argv[1], argv[2]);
    if (iface == NULL) {
        return 1;
    }

    char raw_my_ip[IPv4_STR_MAX_LENGTH];
    ipv4_addr_str(my_ip, raw_my_ip);
    printf("IP server started on %s for IP %s\n", iface_name, raw_my_ip);

    while (1) {
        char buff[100];
        ipv4_addr_t dest_addr;
        ipv4_addr_t sender_ip;
        int len = ipv4_recv(iface, 1, NULL, dest_addr, sender_ip, (unsigned char*) buff, sizeof(char) * 100, -1);
        if (len == -1) {
            break;
        }

        if (memcmp(dest_addr, my_ip, IPv4_ADDR_SIZE) != 0) {
            // Not for us
            continue;
        }

        char raw_ip[IPv4_STR_MAX_LENGTH];
        ipv4_addr_str(sender_ip, raw_ip);
        printf("Received %d bytes from %s => '%s'\n", len, raw_ip, buff);
    }

    ipv4_close(iface);
    return 0;
}
