#include "lib/arp.h"
#include "lib/eth.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        printf("Wrong number of arguments passed.\nUsage: %s <interface> <ip>\n", argv[0]);
        return 1;
    }

    char* iface_name = argv[1];
    char* raw_my_ip = argv[2];

    ipv4_addr_t my_ip;
    if (ipv4_str_addr(raw_my_ip, my_ip) != 0) {
        printf("Invalid IP passed: %s\n", raw_my_ip);
        return 1;
    }

    ipv4_eth_iface_t* iface = ipv4_eth_open(iface_name, my_ip);
    if (iface == NULL) {
        return 1;
    }

    arp_frame frame = {0};
    char mac_str[MAC_STR_LENGTH] = {0};
    char ip_str[IPv4_STR_MAX_LENGTH] = {0};

    printf("ARP server running on %s for IP %s\n", iface_name, raw_my_ip);

    while (1) {
        if (arp_recv(iface, NULL, &frame, -1) == -1) {
            break;
        }

        if (!(frame.op == ARP_OP_REQUEST && memcmp(my_ip, frame.target_prot_addr, IPv4_ADDR_SIZE) == 0)) {
            continue;
        }

        ipv4_addr_str(frame.sender_prot_addr, ip_str);
        mac_addr_str(frame.sender_hw_addr, mac_str);
        printf("Responding to ARP request from %s (%s)\n", ip_str, mac_str);

        if (arp_send(iface, ARP_OP_REPLY, frame.sender_hw_addr, frame.sender_hw_addr, frame.sender_prot_addr) == -1) {
            break;
        }
    }

    ipv4_eth_close(iface);
    return 0;
}
