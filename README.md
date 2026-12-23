# Distributed Seat Booking Engine

A C++20 seat booking engine with concurrent seat holds, durable write-ahead logging and replay, venue registration, gateway networking, and Redis-backed rate limiting.

Maintainer: Aryan Sharma  
Field: Software Engineering

## Requirements

- CMake 3.20 or newer
- A C and C++ compiler with C++20 support
- Redis 6 or newer for distributed rate limiting (the server fails open if Redis is unavailable)

Asio and hiredis are included in `src/`, so they do not need separate installation.

## macOS: build and run

Install CMake and Redis with Homebrew if needed:

```sh
brew install cmake redis
brew services start redis
```

Then build and run from the repository root:

```sh
cmake -S . -B build
cmake --build build
./build/booking_demo
```

In another terminal, send a sample request:

```sh
./build/booking_client 127.0.0.1 8080 hold 5 1000
```

The server listens on port 8080 and Redis defaults to `127.0.0.1:6379`. See [docs/DEMO.md](docs/DEMO.md) for more details and Windows notes.
