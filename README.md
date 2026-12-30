# Multithreaded Chat

Two Win32 exercises cover a socket server with one thread per client and a second application with two windows sharing a synchronized in-process message store.

## Getting started

Build the three C++ files as separate Windows programs. With MinGW, link Server.cpp with `-lws2_32`, Client.cpp with `-mwindows -lws2_32 -lcomctl32` and main.cpp with `-mwindows`. Run the server first and open two clients. The shared-memory exercise runs separately.

## Project files

- Start with `src/Sockets and Multithreading/Server.cpp`.

## Notes

The client connects to localhost on port 54000. Messages are framed and reassembled across TCP reads. Automatic scanning of other computers has been removed.
