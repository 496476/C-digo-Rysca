#include "lib/ipv4.h"
#include "lib/ipv4_route_table.h"
#include "lib/ripv2.h"
#include "lib/ripv2_route_table.h"
#include "lib/udp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define UPDATE_JITTER_MIN 1000
#define UPDATE_JITTER_MAX 5000

int send_ripv2_table_update(
    udp_iface_t* iface,
    ripv2_route_table_t* table,
    ipv4_addr_t dest_ip,
    uint16_t dest_port,
    char triggered_update,
    char update_state
) {
    char* iface_name = udp_getifname(iface);

    ripv2_frame_t frame;
    frame.type = RIPV2_TYPE_RESPONSE;
    frame.version = 2;

    // IMPROVEMENT: Support sending more than 25 routes
    //   Split it up in smaller packets or 25 routes each
    int entries_count = 0;
    for (int i = 0; i < RIPV2_ROUTE_TABLE_SIZE; i++) {
        ripv2_route_t* route = ripv2_route_table_get(table, i);
        // IMPROVEMENT: (2) Triggered updates
        if (route == NULL || (triggered_update && !route->updated)) {
            continue;
        }

        frame.entries[entries_count].family = ntohs(AF_INET);
        frame.entries[entries_count].padding = 0;
        memcpy(frame.entries[entries_count].addr, route->subnet_addr, IPv4_ADDR_SIZE);
        memcpy(frame.entries[entries_count].netmask, route->subnet_mask, IPv4_ADDR_SIZE);
        memcpy(frame.entries[entries_count].next_hop, IPv4_ZERO_ADDR, IPv4_ADDR_SIZE);

        if (strcmp(route->iface, iface_name) == 0) {
            // IMPROVEMENT: Split-Horizon + Poison Reverse
            frame.entries[entries_count].metric = ntohl(RIPV2_METRIC_INF);
        } else {
            frame.entries[entries_count].metric = ntohl(route->metric);
        }

        // Reset triggered update state, as we are already sending it
        if (update_state) {
            route->updated = 0;
        }

        entries_count++;
        if (entries_count >= RIPV2_MAX_ENTRIES) {
            if (udp_send(iface, dest_ip, dest_port, (unsigned char*) &frame, RIPV2_MAX_PACKET_SIZE) == -1) {
                printf("Failed to send response\n");
                return -1;
            };
            entries_count = 0;
        }
    }

    if (entries_count == 0) {
        return 0;
    }

    int len = RIPV2_HEADER_SIZE + entries_count * RIPV2_ENTRY_SIZE;
    if (udp_send(iface, dest_ip, dest_port, (unsigned char*) &frame, len) == -1) {
        printf("Failed to send response\n");
        return -1;
    };
    return 0;
}

int handle_request_packet(
    udp_iface_t* iface,
    ripv2_route_table_t* table,
    ripv2_frame_t* frame,
    int entries_count,
    ipv4_addr_t sender_ip,
    uint16_t sender_port
) {
    frame->type = RIPV2_TYPE_RESPONSE;

    // IMPROVEMENT: Implement both types of RIP Request
    //   - Full table request
    //   - Specific routes request
    if (entries_count == 1 && frame->entries[0].family == 0 && ntohl(frame->entries[0].metric) == 16) {
        // Request for the full table
        printf("Received request for full table\n");
        return send_ripv2_table_update(iface, table, sender_ip, sender_port, 0, 0);
    }

    // Resolve and return the specific routes
    // Here we shouldn't do Split-Horizon nor Poison Reverse, just resolve as it is
    printf("Received request to resolve specific routes\n");

    for (int i = 0; i < entries_count; i++) {
        ripv2_entry_t* entry = &frame->entries[i];

        int index = ripv2_route_table_find(table, entry->addr, entry->netmask);
        if (index < 0) {
            entry->metric = htonl(RIPV2_METRIC_INF);
        } else {
            ripv2_route_t* route = ripv2_route_table_get(table, index);
            entry->metric = htonl(route->metric);
        }
    }

    int response_len = RIPV2_HEADER_SIZE + entries_count * RIPV2_ENTRY_SIZE;
    if (udp_send(iface, sender_ip, sender_port, (unsigned char*) frame, response_len) == -1) {
        printf("Failed to send response\n");
        return -1;
    };

    return 0;
}

void update_rip_entry(ripv2_route_t* rip_route, uint32_t metric, ipv4_addr_t next_hop, char* iface_name) {
    rip_route->metric = metric;
    rip_route->updated = 1;
    strcpy(rip_route->iface, iface_name);
    memcpy(rip_route->next_hop, next_hop, IPv4_ADDR_SIZE);
}

int handle_response_packet(
    udp_iface_t* iface,
    ripv2_route_table_t* rip_table,
    ipv4_route_table_t* ip_table,
    ripv2_frame_t* frame,
    int entries_count,
    ipv4_addr_t sender_ip
) {
    char* iface_name = udp_getifname(iface);

    char str_ip[IPv4_STR_MAX_LENGTH];
    ipv4_addr_str(sender_ip, str_ip);
    printf("Received %d entries on %s from %s\n", entries_count, iface_name, str_ip);

    for (int i = 0; i < entries_count; i++) {
        ripv2_entry_t entry = frame->entries[i];

        // Validate the entry
        uint32_t metric = ntohl(entry.metric);
        if (metric == 0 || metric > RIPV2_METRIC_INF) {
            printf("Received invalid route with metric %d, ignoring...\n", metric);
            continue;
        }

        // Print debugging information
        printf("# Entry %d\n", i);
        ipv4_addr_str(entry.addr, str_ip);
        printf("Addr: %s\n", str_ip);
        ipv4_addr_str(entry.netmask, str_ip);
        printf("Net mask: %s\n", str_ip);
        ipv4_addr_str(entry.next_hop, str_ip);
        printf("Next hop: %s\n", str_ip);
        printf("Metric: %d\n", metric);
        printf("\n");

        metric = metric + RIPV2_COST_DEFAULT;
        if (metric > RIPV2_METRIC_INF) {
            metric = RIPV2_METRIC_INF;
        }

        ipv4_addr_t next_hop;
        if (memcmp(entry.next_hop, IPv4_ZERO_ADDR, IPv4_ADDR_SIZE) == 0) {
            memcpy(next_hop, sender_ip, IPv4_ADDR_SIZE);
        } else {
            memcpy(next_hop, entry.next_hop, IPv4_ADDR_SIZE);
        }

        // Update RIPv2 table
        char needs_ip_update = 0;
        int rip_route_index = ripv2_route_table_find(rip_table, entry.addr, entry.netmask);
        if (rip_route_index < 0) {
            // Doesn't exist, add it
            if (metric >= RIPV2_METRIC_INF) {
                // Useless route, don't add it
                continue;
            }

            ripv2_route_t* rip_route = ripv2_route_create(
                entry.addr, entry.netmask, next_hop, iface_name, metric, RIPV2_TIMEOUT_DEFAULT
            );
            if (rip_route == NULL) {
                return -1;
            }
            needs_ip_update = 1;
            rip_route->updated = 1;

            ripv2_route_table_add(rip_table, rip_route);
        } else {
            ripv2_route_t* rip_route = ripv2_route_table_get(rip_table, rip_route_index);
            // Route exists, update it if needed
            int is_from_same_source = memcmp(rip_route->next_hop, next_hop, IPv4_ADDR_SIZE) == 0;
            if ((is_from_same_source && rip_route->metric != metric) || metric < rip_route->metric) {
                update_rip_entry(rip_route, metric, next_hop, iface_name);
                needs_ip_update = 1;

                if (metric == RIPV2_METRIC_INF) {
                    ripv2_route_start_gc(rip_route);
                } else {
                    ripv2_route_extend(rip_route);
                }
            } else if (is_from_same_source && metric == rip_route->metric) {
                ripv2_route_extend(rip_route);
            } else if (metric == rip_route->metric &&
                       timerms_left(&(rip_route->timeout_timer)) <= RIPV2_TIMEOUT_DEFAULT / 2) {
                // Heuristically choose the new route over the old one, as it is close to timing out
                // See bottom of RFC2453 - Section 3.9.2
                update_rip_entry(rip_route, metric, next_hop, iface_name);
                needs_ip_update = 1;
                ripv2_route_extend(rip_route);
            }
        }

        if (!needs_ip_update) {
            continue;
        }

        // Update IP table
        int ip_route_index = ipv4_route_table_find(ip_table, entry.addr, entry.netmask);
        if (ip_route_index < 0) {
            // Create new route
            if (metric == RIPV2_METRIC_INF) {
                // Makes no sense to add it
                continue;
            }

            ipv4_route_t* ip_route = ipv4_route_create(entry.addr, entry.netmask, iface_name, next_hop, 1);
            if (ip_route == NULL) {
                return -1;
            }

            ipv4_route_table_add(ip_table, ip_route);
        } else {
            // Update existing route
            ipv4_route_t* ip_route = ipv4_route_table_get(ip_table, ip_route_index);
            if (ip_route->rip == 0) {
                // Cannot be touched, ignore
                continue;
            }

            if (metric == RIPV2_METRIC_INF) {
                // Delete it
                ipv4_route_table_remove(ip_table, ip_route_index);
                ipv4_route_free(ip_route);
            } else {
                // Update it
                strcpy(ip_route->iface, iface_name);
                memcpy(ip_route->gateway_addr, next_hop, IPv4_ADDR_SIZE);
                memcpy(ip_route->subnet_addr, entry.addr, IPv4_ADDR_SIZE);
                memcpy(ip_route->subnet_mask, entry.netmask, IPv4_ADDR_SIZE);
            }
        }
    }

    return 0;
}

void perform_garbage_collect(ripv2_route_table_t* table, ipv4_route_table_t* ip_table) {
    for (int i = 0; i < RIPV2_ROUTE_TABLE_SIZE; i++) {
        ripv2_route_t* route = ripv2_route_table_get(table, i);
        if (route == NULL) {
            continue;
        }

        if (route->marked_for_deletion && timerms_left(&(route->gc_timer)) == 0) {
            // GC expired, delete
            ripv2_route_table_remove(table, i);
            ripv2_route_free(route);
            continue;
        }

        if (timerms_left(&(route->timeout_timer)) == 0) {
            // Timed-out, mark for deletion
            ripv2_route_start_gc(route);
            route->updated = 1;

            // Update IP table
            int ip_route_index = ipv4_route_table_find(ip_table, route->subnet_addr, route->subnet_mask);
            if (ip_route_index > 0) {
                ipv4_route_t* ip_route = ipv4_route_table_get(ip_table, ip_route_index);
                if (ip_route->rip == 1) {
                    ipv4_route_table_remove(ip_table, ip_route_index);
                    ipv4_route_free(ip_route);
                }
            }
        }
    }
}

long int lowest_timeout(
    ripv2_route_table_t* rip_table,
    timerms_t* ripv2_update_timer,
    timerms_t* ripv2_triggered_update_timer,
    bool* triggered_updates
) {
    // Timeout will be the lowest between:
    //   1. Lowest GC-collect time
    //   2. Lowest timeout time
    //   3. RIPv2 Update timer
    //   4. Triggered update timer (if needed)
    long int lowest_time = timerms_left(ripv2_update_timer);
    long int update_timer = timerms_left(ripv2_triggered_update_timer);
    for (int i = 0; i < RIPV2_ROUTE_TABLE_SIZE; i++) {
        if (lowest_time == 0) {
            break;
        }

        ripv2_route_t* route = ripv2_route_table_get(rip_table, i);
        if (route == NULL) {
            continue;
        }

        if (route->updated && update_timer >= 0 && update_timer < lowest_time) {
            lowest_time = update_timer;
            *triggered_updates = 1;
        }

        long int route_timeout;
        if (route->marked_for_deletion) {
            route_timeout = timerms_left(&(route->gc_timer));
        } else {
            route_timeout = timerms_left(&(route->timeout_timer));
        }

        if (route_timeout >= 0 && route_timeout < lowest_time) {
            lowest_time = route_timeout;
        }
    }

    return lowest_time;
}

int ripv2_route_table_initial_sync_with_ip_route_table(ripv2_route_table_t* rip_table, ipv4_route_table_t* ip_table) {
    // Import known IP routes as permanent RIP routes
    for (int i = 0; i < IPv4_ROUTE_TABLE_SIZE; i++) {
        ipv4_route_t* ip_route = ipv4_route_table_get(ip_table, i);
        if (ip_route == NULL || ip_route->rip == 1) {
            continue;
        }

        int rip_route_index = ripv2_route_table_find(rip_table, ip_route->subnet_addr, ip_route->subnet_mask);
        if (rip_route_index > 0) {
            continue;
        }

        ripv2_route_t* rip_route = ripv2_route_create(
            ip_route->subnet_addr, ip_route->subnet_mask, ip_route->gateway_addr, ip_route->iface, 1, -1
        );
        if (rip_route == NULL) {
            return -1;
        }

        ripv2_route_table_add(rip_table, rip_route);
    }

    // Add RIP routes as rip IP routes
    for (int i = 0; i < RIPV2_ROUTE_TABLE_SIZE; i++) {
        ripv2_route_t* rip_route = ripv2_route_table_get(rip_table, i);
        if (rip_route == NULL || timerms_left(&(rip_route->timeout_timer)) < -1) {
            continue;
        }

        int ip_route_index = ipv4_route_table_find(ip_table, rip_route->subnet_addr, rip_route->subnet_mask);
        if (ip_route_index > 0) {
            continue;
        }

        ipv4_route_t* ip_route = ipv4_route_create(
            rip_route->subnet_addr, rip_route->subnet_mask, rip_route->iface, rip_route->next_hop, 1
        );
        if (ip_route == NULL) {
            return -1;
        }

        ipv4_route_table_add(ip_table, ip_route);
    }

    return 0;
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        printf(
            "Wrong number of arguments passed.\nUsage: %s <ip_config> <ip_route_table> <ripv2_route_table>\n", argv[0]
        );
        return 1;
    }
    srand(time(NULL));

    udp_iface_t* iface = udp_open(argv[1], argv[2], RIPV2_PORT);
    if (iface == NULL) {
        return 1;
    }

    ipv4_addr_t my_ip;
    udp_getaddr(iface, my_ip);
    ipv4_route_table_t* ip_table = udp_get_routing_table(iface);

    ripv2_route_table_t* rip_table = ripv2_route_table_create();
    if (rip_table == NULL) {
        return 1;
    }

    if (ripv2_route_table_read(argv[3], rip_table) == -1) {
        ripv2_route_table_free(rip_table);
        udp_close(iface);
        return 1;
    }

    ripv2_route_table_initial_sync_with_ip_route_table(rip_table, ip_table);

    if (request_full_list(iface, RIPV2_MULTICAST_ADDR) == -1) {
        printf("Failed to send initial table request\n");
        ripv2_route_table_free(rip_table);
        udp_close(iface);
        return 1;
    }

    // Initialize timers
    timerms_t ripv2_update_timer;
    timerms_t ripv2_triggered_update_timer;
    timerms_reset(&ripv2_update_timer, RIPV2_TIMEOUT_UPDATE);
    timerms_reset(&ripv2_triggered_update_timer, 0);

    while (1) {
        bool triggered_updates = 0;
        long int lowest_time = lowest_timeout(
            rip_table, &ripv2_update_timer, &ripv2_triggered_update_timer, &triggered_updates
        );

        ripv2_route_table_print(rip_table);
        ipv4_route_table_print(ip_table);

        ipv4_addr_t dest_addr;
        ipv4_addr_t sender_ip;
        uint16_t sender_port;
        ripv2_frame_t rip_frame;
        int recv_len = udp_recv(
            iface,
            NULL,
            dest_addr,
            sender_ip,
            &sender_port,
            (unsigned char*) &rip_frame,
            RIPV2_MAX_PACKET_SIZE,
            lowest_time
        );
        if (recv_len == -1) {
            printf("Failed to receive UDP (RIPv2) message\n");
            break;
        }
        if (recv_len == 0) {
            if (triggered_updates && timerms_left(&ripv2_triggered_update_timer) == 0) {
                // IMPROVEMENT: (1) Triggered updates
                // Timeout hit to send out triggered updates
                printf("Sending out triggered updates\n");
                if (send_ripv2_table_update(iface, rip_table, RIPV2_MULTICAST_ADDR, RIPV2_PORT, 1, 1) != 0) {
                    printf("Failed to send out triggered update\n");
                }

                long int sleep_time = RIPV2_TRIGGERED_UPDATE_MIN +
                                      rand() % (RIPV2_TRIGGERED_UPDATE_MAX - RIPV2_TRIGGERED_UPDATE_MIN + 1);
                timerms_reset(&ripv2_triggered_update_timer, sleep_time);
            } else if (timerms_left(&ripv2_update_timer) == 0) {
                // Timeout hit to send out full update
                printf("Sending out full update\n");
                if (send_ripv2_table_update(iface, rip_table, RIPV2_MULTICAST_ADDR, RIPV2_PORT, 0, 1) != 0) {
                    printf("Failed to send out full update\n");
                }

                long int jitter = UPDATE_JITTER_MIN + rand() % (UPDATE_JITTER_MAX - UPDATE_JITTER_MIN + 1);
                timerms_reset(&ripv2_update_timer, RIPV2_TIMEOUT_UPDATE + jitter);
            } else {
                // IMPROVEMENT: Garbage-Collection timer
                // Timeout hit to GC
                printf("Performing GC\n");
                perform_garbage_collect(rip_table, ip_table);
            }
            continue;
        }

        if (!(memcmp(dest_addr, RIPV2_MULTICAST_ADDR, IPv4_ADDR_SIZE) == 0 && sender_port == RIPV2_PORT) &&
            memcmp(dest_addr, my_ip, IPv4_ADDR_SIZE) != 0) {
            // The packet is not for us nor RIPv2 multicast on the specific port => ignore
            continue;
        }

        if (recv_len < RIPV2_HEADER_SIZE) {
            printf("Received RIPv2 packet with too short header: %d\n", recv_len);
            continue;
        }

        if (rip_frame.version != 2) {
            printf("Received non RIPv2 packet (version: %d). Ignoring...\n", rip_frame.version);
            continue;
        }

        u_char entries_count = (recv_len - RIPV2_HEADER_SIZE) / RIPV2_ENTRY_SIZE;
        if (entries_count == 0) {
            // Ignore the packet, as it has no meaningful information
            continue;
        }

        switch (rip_frame.type) {
            case RIPV2_TYPE_REQUEST:
                if (handle_request_packet(iface, rip_table, &rip_frame, entries_count, sender_ip, sender_port) != 0) {
                    char str_ip[IPv4_STR_MAX_LENGTH];
                    ipv4_addr_str(sender_ip, str_ip);
                    printf("Failed to handle request packet from %s\n", str_ip);
                }
                break;

            case RIPV2_TYPE_RESPONSE:
                if (memcmp(sender_ip, my_ip, IPv4_ADDR_SIZE) == 0 || sender_port != RIPV2_PORT) {
                    // Ignore this packet, as suggested by RFC 2453 - Section 3.9.2
                    break;
                }

                if (handle_response_packet(iface, rip_table, ip_table, &rip_frame, entries_count, sender_ip) != 0) {
                    char str_ip[IPv4_STR_MAX_LENGTH];
                    ipv4_addr_str(sender_ip, str_ip);
                    printf("Failed to handle response packet from %s\n", str_ip);
                };
                break;

            default:
                printf("Unknown RIPv2 packet frame received with type %d. Ignoring\n", rip_frame.type);
                break;
        }
    }

    ripv2_route_table_free(rip_table);
    udp_close(iface);
    return 0;
}
