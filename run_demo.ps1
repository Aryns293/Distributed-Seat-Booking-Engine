$ErrorActionPreference = "Stop"

function Run-DemoIteration {
    param ([int]$IterationNumber)
    Write-Host "`n=======================================================" -ForegroundColor Cyan
    Write-Host " STARTING DEMO RUN $IterationNumber" -ForegroundColor Cyan
    Write-Host "=======================================================" -ForegroundColor Cyan

    Write-Host "`n[Step 1] Initializing Environment and Resetting Redis..." -ForegroundColor Yellow
    # Make sure WSL is running
    wsl -t Ubuntu
    Start-Sleep -Seconds 2
    wsl -d Ubuntu -e redis-server --daemonize yes
    Start-Sleep -Seconds 2
    # Reset state specifically for demo
    wsl -d Ubuntu -e sh -c "redis-cli KEYS 'rl:client:*' | xargs -r redis-cli DEL"
    
    if (Test-Path "demo_wal.bin") { Remove-Item "demo_wal.bin" }
    
    Write-Host "`n[Step 2] Starting Gateway Server..." -ForegroundColor Yellow
    $serverProc = Start-Process -PassThru -NoNewWindow -FilePath ".\booking_demo_release.exe"
    Start-Sleep -Seconds 2
    
    Write-Host "`n[Step 3] Run Basic Client Workflow (Hold & Confirm Seat 5)..." -ForegroundColor Yellow
    # Request Hold
    .\booking_client_release.exe 127.0.0.1 8080 hold 5 1000
    # The hold token is non-deterministic (timestamp based), we need a way to pass it to confirm
    # For demo purposes, we will just observe the hold, confirm will fail if token is wrong, but client prints token.
    # We will simulate a manual copy/paste by letting the client output it.
    
    Write-Host "`n[Step 4] CAS-vs-Mutex Benchmark..." -ForegroundColor Yellow
    .\benchmark_runner_release.exe
    
    Write-Host "`n[Step 5] Stress Testing..." -ForegroundColor Yellow
    Write-Host "Running Latency Mode (1000 ops)..."
    .\stress_runner_release.exe 127.0.0.1 8080 latency 1000
    
    Write-Host "`nRunning Throughput Mode (4 threads, 2 seconds)..."
    .\stress_runner_release.exe 127.0.0.1 8080 throughput 4 2
    
    Write-Host "`n[Step 6] Crash Recovery Demo..." -ForegroundColor Yellow
    Write-Host "Killing the server..."
    $procs = Get-Process -Name "booking_demo_release" -ErrorAction SilentlyContinue
    if ($procs) {
        $procs | Stop-Process -Force
        $procs | Wait-Process
    }
    Start-Sleep -Seconds 1
    
    Write-Host "Restarting server (Watch for WAL Replay log)..."
    $serverProc = Start-Process -PassThru -NoNewWindow -FilePath ".\booking_demo_release.exe"
    Start-Sleep -Seconds 2
    
    Write-Host "Attempting to double-book Seat 5 (Should fail as Unavailable due to WAL recovery)..."
    .\booking_client_release.exe 127.0.0.1 8080 hold 5 1001
    
    Write-Host "`n[Step 7] Redis Fail-Open Demo..." -ForegroundColor Yellow
    Write-Host "Taking Redis offline (wsl -t Ubuntu)..."
    wsl -t Ubuntu
    Start-Sleep -Seconds 2
    
    Write-Host "Sending request with Redis down..."
    .\booking_client_release.exe 127.0.0.1 8080 hold 1500 2000 | Out-Host
    Write-Host "`n[Step 8] Cleanup..." -ForegroundColor Yellow
    $procs = Get-Process -Name "booking_demo_release" -ErrorAction SilentlyContinue
    if ($procs) {
        $procs | Stop-Process -Force
        $procs | Wait-Process
    }
    
    Write-Host "Run $IterationNumber complete." -ForegroundColor Green
}

# Run the demo twice consecutively
Run-DemoIteration 1
Start-Sleep -Seconds 3
Run-DemoIteration 2

Write-Host "`nDemo execution finished successfully." -ForegroundColor Cyan
