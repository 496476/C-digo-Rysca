.PHONY: clean format

CC = gcc
#CFLAGS = -Wall -Wextra -Wpedantic -l rawnet -O3
CFLAGS = -Wall -Wextra -Werror -Wpedantic -l rawnet -g

SOURCE_DIR = src
LIB_DIR = $(SOURCE_DIR)/lib
BUILD_DIR = build

# Detect sources
SOURCES = $(shell find $(LIB_DIR) -name *.c)
HEADERS = $(SOURCES:%.c=%.h)

ifdef LAB
OBJECTS = $(SOURCES)

define compile
	rawnetcc /tmp/$(2) $(1) $(3)
endef

else
OBJECTS = $(SOURCES:%.c=$(BUILD_DIR)/%.o)

define compile
	$(CC) $(CFLAGS) $(3) $(1) -o $(2) -lm
endef

endif

# Collect to pass any subdirectories as flags for header detections
INCLUDE_DIRS = $(shell find $(SOURCE_DIR) -type d)
INCLUDE_FLAGS = $(addprefix -I , $(INCLUDE_DIRS))

essential: ripv2_client ripv2_server

all: eth_client eth_server arp_client arp_server ipv4_client ipv4_server udp_client udp_server ripv2_client ripv2_server

# Compile c source when source or header changes
$(BUILD_DIR)/%.o: %.c %.h
	@echo ">> Compiling $<"
	@mkdir -p $(dir $@)
	$(call compile,$<,$@,$(INCLUDE_FLAGS) -c)

# Compile final sources
eth_client: ${SOURCE_DIR}/eth_client.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

eth_server: ${SOURCE_DIR}/eth_server.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

arp_client: ${SOURCE_DIR}/arp_client.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

arp_server: ${SOURCE_DIR}/arp_server.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

ipv4_client: ${SOURCE_DIR}/ipv4_client.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

ipv4_server: ${SOURCE_DIR}/ipv4_server.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

udp_client: ${SOURCE_DIR}/udp_client.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

udp_server: ${SOURCE_DIR}/udp_server.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

ripv2_client: ${SOURCE_DIR}/ripv2_client.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

ripv2_server: ${SOURCE_DIR}/ripv2_server.c $(OBJECTS)
	@echo ">> Compiling final executable $<"
	$(call compile,$<,$@,$(OBJECTS))

gdb: $(TARGET)
	gdb --directory $(SOURCE_DIR) --args ./$(TARGET) $(ARGS)

valgrind: $(TARGET)
	@echo ">> Valgrind output will be written to valgrind-out.txt"
	valgrind --leak-check=full \
			 --show-leak-kinds=all \
			 --track-origins=yes \
			 --log-file=valgrind-out.txt \
			 --verbose \
			 ./$(TARGET) $(ARGS)

clean:
	@echo ">> Deleting build directory"
	rm -rf $(BUILD_DIR)
	rm -f eth_client
	rm -f eth_server
	rm -f arp_server
	rm -f arp_client
	rm -f ipv4_client
	rm -f ipv4_server
	rm -f udp_client
	rm -f udp_server
	rm -f ripv2_client
	rm -f ripv2_server

format:
	@echo ">> Formatting C source and header files"
	clang-format -i $(SOURCES) $(HEADERS) $(SOURCE_DIR)/arp_client.c
