#include "lib/ipv4_config.h"
#include "lib/ipv4_route_table.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char* argv[]) {
    if (argc != 5) {
        printf("Wrong number of arguments passed.\nUsage: %s <config> <route_table> <dest_addr> <message>\n", argv[0]);
        return 1;
    }
    srand(time(NULL));

    ipv4_addr_t dest_addr;
    if (ipv4_str_addr(argv[3], dest_addr) != 0) {
        printf("Invalid IP passed %s\n", argv[3]);
        return 1;
    }

    ipv4_iface_t* iface = ipv4_open(argv[1], argv[2]);
    if (iface == NULL) {
        return 1;
    }

    char* message = argv[4];
    uint16_t len = strlen(message) * sizeof(char) + 1;
    if (ipv4_send(iface, 1, dest_addr, (unsigned char*) message, len) != 0) {
        return 1;
    };

    ipv4_close(iface);
    return 0;
}
