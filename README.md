# Distributed Seat Booking Engine

A C++20 seat booking engine with concurrent seat holds, durable write-ahead logging and replay, venue registration, gateway networking, and Redis-backed rate limiting.

Maintainer: Aryan Sharma  
Field: Software Engineering

## Build

This project uses CMake. Configure and build from the repository root:

```sh
cmake -S . -B build
cmake --build build
```

See [docs/DEMO.md](docs/DEMO.md) for the Windows demo workflow.
