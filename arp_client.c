#include "lib/arp.h"
#include "lib/eth.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char* argv[]) {
    if (argc != 3 && argc != 4 && argc != 5) {
        printf(
            "Wrong number of arguments passed.\nUsage: %s <interface> <ip> <request count (defaults to 1)> <time "
            "between requests (defaults to 0)>\n",
            argv[0]
        );
        return 1;
    }

    char* iface_name = argv[1];
    char* raw_ip = argv[2];
    int time_between_requests = 0;
    int request_count = 1;

    if (argc >= 4) {
        request_count = atoi(argv[3]);
    }
    if (argc >= 5) {
        time_between_requests = atoi(argv[4]);
    }

    ipv4_addr_t ip;
    if (ipv4_str_addr(raw_ip, ip) != 0) {
        printf("Invalid IP passed: %s\n", raw_ip);
        return 1;
    }

    ipv4_eth_iface_t* iface = ipv4_eth_open(iface_name, IPv4_ZERO_ADDR);
    if (iface == NULL) {
        return 1;
    }

    for (int i = 1; i <= request_count; i++) {
        mac_addr_t resolved_mac;
        printf("Request #%d\n", i);
        if (arp_resolve(iface, ip, resolved_mac) != 1) {
            printf("Unable to resolve IP '%s'\n", raw_ip);
            ipv4_eth_close(iface);
            return 1;
        }

        char mac_str[MAC_STR_LENGTH];
        mac_addr_str(resolved_mac, mac_str);
        printf("%s -> %s\n", raw_ip, mac_str);

        if (time_between_requests != 0 && i != request_count) {
            printf("Sleeping for %d seconds\n", time_between_requests);
            sleep(time_between_requests);
        }
    }

    ipv4_eth_close(iface);
    return 0;
}
