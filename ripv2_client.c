#include "lib/ipv4.h"
#include "lib/ripv2.h"
#include "lib/udp.h"

#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int request_specific_list(udp_iface_t* iface, ipv4_addr_t dest_addr, char* ips[], int ips_count) {
    ipv4_addr_t ip;
    ipv4_addr_t mask;

    for (int i = 0; i < ips_count; i++) {
        if (ipv4_str_addr_mask(ips[i], ip, mask) != 0) {
            printf("Invalid IP with prefix passed: %s\n", ips[i]);
            return -1;
        }
    }

    ripv2_frame_t frame;
    frame.type = RIPV2_TYPE_REQUEST;
    frame.version = 2;

    int entries_count = 0;
    for (int i = 0; i < ips_count; i++) {
        // No need to check it, already checked before
        ipv4_str_addr_mask(ips[i], ip, mask);

        frame.entries[entries_count].family = ntohs(AF_INET);
        frame.entries[entries_count].padding = 0;
        frame.entries[entries_count].metric = 0;
        memcpy(frame.entries[entries_count].addr, ip, IPv4_ADDR_SIZE);
        memcpy(frame.entries[entries_count].netmask, mask, IPv4_ADDR_SIZE);
        memcpy(frame.entries[entries_count].next_hop, IPv4_ZERO_ADDR, IPv4_ADDR_SIZE);

        entries_count++;
        if (entries_count >= RIPV2_MAX_ENTRIES) {
            if (udp_send(iface, dest_addr, RIPV2_PORT, (unsigned char*) &frame, RIPV2_MAX_PACKET_SIZE) == -1) {
                return -1;
            };
            entries_count = 0;
        }
    }

    if (entries_count == 0) {
        return 0;
    }

    int len = RIPV2_HEADER_SIZE + entries_count * RIPV2_ENTRY_SIZE;
    return udp_send(iface, dest_addr, RIPV2_PORT, (unsigned char*) &frame, len);
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        printf(
            "Wrong number of arguments passed.\nUsage: %s <ip_config> <ip_route_table> <dest_ripv2_addr> "
            "[<ip_addr>...]\n",
            argv[0]
        );
        return 1;
    }
    srand(time(NULL));

    ipv4_addr_t ripv2_host_addr;
    if (ipv4_str_addr(argv[3], ripv2_host_addr) != 0) {
        printf("Invalid destination IP passed\n");
        return 1;
    }

    udp_iface_t* iface = udp_open(argv[1], argv[2], 0);
    if (iface == NULL) {
        return 1;
    }

    if (argc == 4) {
        if (request_full_list(iface, ripv2_host_addr) == -1) {
            printf("Failed to request full list\n");
            return 1;
        }
    } else {
        if (request_specific_list(iface, ripv2_host_addr, argv + 4, argc - 4) == -1) {
            printf("Failed to request specific list\n");
            return 1;
        }
    }

    ipv4_addr_t expected_ip = {0};
    if (!ipv4_ismulticast(ripv2_host_addr)) {
        memcpy(expected_ip, ripv2_host_addr, IPv4_ADDR_SIZE);
    }

    int recv_count = 0;
    ripv2_frame_t frame;
    while (1) {
        // Receive responses with 1s timeout
        ipv4_addr_t dest_addr;
        ipv4_addr_t sender_addr;
        uint16_t sender_port;
        int recv_len = udp_recv(
            iface,
            expected_ip,
            dest_addr,
            sender_addr,
            &sender_port,
            (unsigned char*) &frame,
            RIPV2_MAX_PACKET_SIZE,
            1000
        );
        if (recv_len == -1) {
            printf("Failed to receive message from server\n");
            return 1;
        }
        if (recv_len == 0) {
            if (recv_count == 0) {
                printf("Server didn't respond in time\n");
                return 1;
            }

            break;
        }

        u_char entries_count = (recv_len - RIPV2_HEADER_SIZE) / RIPV2_ENTRY_SIZE;
        char str_ip[IPv4_STR_MAX_LENGTH];
        ipv4_addr_str(sender_addr, str_ip);
        printf("Received message with %d entries from %s\n", entries_count, str_ip);

        for (int i = 0; i < entries_count; i++) {
            recv_count++;
            ripv2_entry_t entry = frame.entries[i];

            printf("# Entry %d\n", recv_count);
            ipv4_addr_str(entry.addr, str_ip);
            printf("Addr: %s\n", str_ip);
            ipv4_addr_str(entry.netmask, str_ip);
            printf("Net mask: %s\n", str_ip);
            ipv4_addr_str(entry.next_hop, str_ip);
            printf("Next hop: %s\n", str_ip);
            printf("Metric: %d\n", ntohl(entry.metric));
            printf("\n");
        }

        if (entries_count < RIPV2_MAX_ENTRIES) {
            break;
        }
    }

    udp_close(iface);
    return 0;
}
