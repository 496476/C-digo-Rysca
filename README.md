# Network Protocol Stack Implementation

## Overview

University networking project focused on the implementation of communication protocols in C.

The project explores how different layers of a network architecture interact, from Ethernet communication to IP routing and transport protocols.

It includes client-server applications, protocol libraries and network configuration files.

## Implemented Protocols

- **Ethernet:** Data link layer communication.
- **ARP:** Address resolution between IP and MAC addresses.
- **IPv4:** Packet transmission and routing.
- **UDP:** Connectionless transport layer communication.
- **RIPv2:** Dynamic routing and routing table management.

## Main Features

- Low-level network programming.
- Packet creation, transmission and reception.
- Client-server communication.
- Static and dynamic routing table management.
- Modular protocol implementation.
- Network topology and router configuration.

## Technologies

- C
- Linux
- TCP/IP networking
- RawNet
- GCC
- Makefile
- GDB
- Valgrind

## Project Structure

- `src/`: Client and server applications.
- `src/lib/`: Network protocol implementations.
- `resources/`: Network topologies and router configuration files.
- `Makefile`: Compilation and debugging automation.

## Compilation

The project requires GCC, Make and the RawNet library.

Compile all protocols:

`make all`

Compile the RIPv2 applications:

`make essential`

Clean generated files:

`make clean`

## Academic Context

Developed as part of a university networking course to gain practical experience in network architectures, communication protocols and low-level programming.
