# SeatForge Phase 6 Live Demo

This script demonstrates the end-to-end capabilities of the SeatForge system, including throughput/latency benchmarking, crash recovery, and distributed system fail-open behavior.

## Execution Instructions
You can execute this manually by typing the commands below, or automatically by running `.\run_demo.ps1` in PowerShell.

### Step 1: Environment Reset
Clear all stateful artifacts from previous runs.
```powershell
# Reset Redis narrowly
wsl -d Ubuntu -e sh -c "redis-cli KEYS 'rl:client:*' | xargs -r redis-cli DEL"

# Clear persistent storage
if (Test-Path "demo_wal.bin") { Remove-Item "demo_wal.bin" }
if (Test-Path "gateway_wal.bin") { Remove-Item "gateway_wal.bin" }
```

### Step 2: Start the Gateway Server
```powershell
Start-Process -NoNewWindow -FilePath ".\booking_demo_release.exe"
```

### Step 3: Run Basic Client Workflow
```powershell
.\booking_client_release.exe 127.0.0.1 8080 hold 5 1000
.\booking_client_release.exe 127.0.0.1 8080 confirm 5 1000 1
```

### Step 4: CAS-vs-Mutex Core Benchmark
Direct re-execution of the Phase 1 underlying engine benchmark.
```powershell
.\benchmark_runner_release.exe
```

### Step 5: Stress Testing (Latency and Throughput)
```powershell
.\stress_runner_release.exe 127.0.0.1 8080 latency 1000
.\stress_runner_release.exe 127.0.0.1 8080 throughput 4 2
```

### Step 6: Crash Recovery Demo
Simulate a catastrophic process kill on the gateway server.
```powershell
# Kill the server
taskkill /F /IM booking_demo_release.exe

# Restart it (it will recover state from WAL)
Start-Process -NoNewWindow -FilePath ".\booking_demo_release.exe"

# Try to hold the same seat, it should be RejectedSeatUnavailable
.\booking_client_release.exe 127.0.0.1 8080 hold 5 1001
```

### Step 7: Redis Fail-Open Demo
Simulate a catastrophic Redis outage.
```powershell
# Kill Redis completely
wsl -t Ubuntu

# Traffic continues serving (Bypassing Distributed Limit)
.\booking_client_release.exe 127.0.0.1 8080 hold 1500 2000

# Restart Redis
wsl -d Ubuntu -e redis-server --daemonize yes
```

### Step 8: Cleanup
```powershell
taskkill /F /IM booking_demo_release.exe
```
## Understanding the Metrics

### End-to-End vs Core Op Latency
You will notice a gap between the core SeatMap latency (~100-200ns) in Step 4 and the full end-to-end latency in Step 5 (~200-285μs). This ~1000x gap is expected and intentional. The SeatMap benchmark isolates pure, lock-free memory operations. The end-to-end latency includes the entire network stack overhead: TCP connection handling, asio event loop dispatching, binary payload serialization/deserialization, Windows OS syscalls, and the background thread pool queueing. The SeatMap guarantees the bottleneck will *never* be lock contention in the application code, pushing the ceiling out to the OS/network layer.

### Throughput Capacity
In earlier tests, throughput appeared artificially capped (~4,400 ops/sec) because the stress test hammered a very small pool of seats (100), meaning the vast majority of operations were instantly rejected due to capacity limits. By increasing the pool to 1000 seats, the system spends more time actually doing work (acquiring locks and writing to the WAL), demonstrating the raw capacity of the server rather than just how fast it can say 'no'.
