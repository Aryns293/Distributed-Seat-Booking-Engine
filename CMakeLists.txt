cmake_minimum_required(VERSION 3.20)
project(SeatForge LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4")
else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
endif()

find_package(Threads REQUIRED)

add_library(hiredis_lib STATIC
    src/hiredis/hiredis.c
    src/hiredis/net.c
    src/hiredis/sds.c
    src/hiredis/read.c
    src/hiredis/async.c
    src/hiredis/dict.c
    src/hiredis/alloc.c
    src/hiredis/sockcompat.c
)
target_include_directories(hiredis_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/hiredis)

add_library(engine_lib STATIC
    src/engine/seat_map.cpp
    src/engine/seat_map_locking.cpp
    src/threadpool/thread_pool.cpp
    src/pipeline/wal.cpp
    src/engine/replay_engine.cpp
    src/registry/venue_registry.cpp
    src/engine/hold_ttl_scheduler.cpp
    src/engine/booking_engine.cpp
    src/engine/risk_checker.cpp
    src/gateway/connection_manager.cpp
    src/gateway/session.cpp
    src/gateway/gateway_server.cpp
    src/gateway/gateway.cpp
    src/ratelimit/redis_client.cpp
    src/ratelimit/rate_limiter.cpp
)
target_include_directories(engine_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src/asio ${CMAKE_CURRENT_SOURCE_DIR}/src/hiredis)
target_compile_definitions(engine_lib PUBLIC ASIO_STANDALONE)
target_link_libraries(engine_lib PUBLIC hiredis_lib Threads::Threads)
if(WIN32)
    target_link_libraries(engine_lib PUBLIC ws2_32 wsock32)
endif()

enable_testing()

add_executable(test_seat_map tests/unit/test_seat_map.cpp)
target_link_libraries(test_seat_map PRIVATE engine_lib Threads::Threads)
add_test(NAME test_seat_map COMMAND test_seat_map)

add_executable(benchmark_runner benchmarks/bench_cas_vs_mutex_seat_hold.cpp)
target_link_libraries(benchmark_runner PRIVATE engine_lib Threads::Threads)

add_executable(test_thread_pool tests/unit/test_thread_pool.cpp)
target_link_libraries(test_thread_pool PRIVATE engine_lib Threads::Threads)
add_test(NAME test_thread_pool COMMAND test_thread_pool)

add_executable(test_spsc_queue tests/unit/test_spsc_queue.cpp)
target_link_libraries(test_spsc_queue PRIVATE engine_lib Threads::Threads)
add_test(NAME test_spsc_queue COMMAND test_spsc_queue)

add_executable(test_wal_replay tests/unit/test_wal_replay.cpp)
target_link_libraries(test_wal_replay PRIVATE engine_lib Threads::Threads)
add_test(NAME test_wal_replay COMMAND test_wal_replay)

add_executable(test_venue_registry tests/unit/test_venue_registry.cpp)
target_link_libraries(test_venue_registry PRIVATE engine_lib Threads::Threads)
add_test(NAME test_venue_registry COMMAND test_venue_registry)

add_executable(test_ttl_scheduler tests/unit/test_ttl_scheduler.cpp)
target_link_libraries(test_ttl_scheduler PRIVATE engine_lib Threads::Threads)
add_test(NAME test_ttl_scheduler COMMAND test_ttl_scheduler)

add_executable(test_booking_engine tests/unit/test_booking_engine.cpp)
target_link_libraries(test_booking_engine PRIVATE engine_lib Threads::Threads)
add_test(NAME test_booking_engine COMMAND test_booking_engine)

add_executable(test_risk_checker tests/unit/test_risk_checker.cpp)
target_link_libraries(test_risk_checker PRIVATE engine_lib Threads::Threads)
add_test(NAME test_risk_checker COMMAND test_risk_checker)

add_executable(test_gateway tests/unit/test_gateway.cpp)
target_link_libraries(test_gateway PRIVATE engine_lib Threads::Threads)
add_test(NAME test_gateway COMMAND test_gateway)

add_executable(test_rate_limiter tests/unit/test_rate_limiter.cpp)
target_link_libraries(test_rate_limiter PRIVATE engine_lib Threads::Threads)
add_test(NAME test_rate_limiter COMMAND test_rate_limiter)

add_executable(booking_demo src/demo/demo_main.cpp)
target_link_libraries(booking_demo PRIVATE engine_lib Threads::Threads)

add_executable(booking_client src/client/booking_client.cpp)
target_include_directories(booking_client PRIVATE src src/asio)
target_compile_definitions(booking_client PRIVATE ASIO_STANDALONE)
if(WIN32)
    target_link_libraries(booking_client PRIVATE ws2_32 wsock32)
endif()

add_executable(stress_runner src/client/stress_runner.cpp src/client/booking_client.cpp)
target_include_directories(stress_runner PRIVATE src src/asio)
target_compile_definitions(stress_runner PRIVATE ASIO_STANDALONE STRESS_RUNNER_LINK)
target_link_libraries(stress_runner PRIVATE Threads::Threads)
if(WIN32)
    target_link_libraries(stress_runner PRIVATE ws2_32 wsock32)
endif()

