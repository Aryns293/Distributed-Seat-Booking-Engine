# Running the demo

## macOS

Install the build tools and Redis if needed:

```sh
brew install cmake redis
brew services start redis
```

Build from the repository root:

```sh
cmake -S . -B build
cmake --build build
```

Start the server in one terminal:

```sh
./build/booking_demo
```

In a second terminal, submit a hold request:

```sh
./build/booking_client 127.0.0.1 8080 hold 5 1000
```

The demo server listens on port 8080. Redis uses `127.0.0.1:6379`. If Redis is unavailable, the app logs a connection error and continues without distributed rate limiting (fail-open behavior).

To stop Redis after the demo:

```sh
brew services stop redis
```

## Windows

Configure and build with CMake from PowerShell:

```powershell
cmake -S . -B build
cmake --build build
```

Start Redis in WSL (Ubuntu) if it is not already running:

```powershell
wsl -d Ubuntu -e redis-server --daemonize yes
```

Start the server in one PowerShell window:

```powershell
.\build\booking_demo.exe
```

Then send a sample request from another:

```powershell
.\build\booking_client.exe 127.0.0.1 8080 hold 5 1000
```
