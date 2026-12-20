cmake_minimum_required(VERSION 3.20)
project(AetherCore VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(aether_sdk INTERFACE)
target_include_directories(aether_sdk INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/core/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/logging/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/http/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/routing/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/database/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/orm/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/auth/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/security/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/ai/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/queue/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/websocket/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/cache/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/storage/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/events/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/testing/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/flags/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/workflows/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/metrics/include
    ${CMAKE_CURRENT_SOURCE_DIR}/packages/webhooks/include
    ${CMAKE_CURRENT_SOURCE_DIR}/modules
)
target_link_libraries(aether_sdk INTERFACE Threads::Threads)
if (WIN32)
    target_link_libraries(aether_sdk INTERFACE ws2_32)
endif()

# Core Services
add_executable(aether-api apps/api-server/main.cpp)
target_link_libraries(aether-api PRIVATE aether_sdk)

add_executable(aether-worker apps/worker/main.cpp)
target_link_libraries(aether-worker PRIVATE aether_sdk)

add_executable(aether-realtime apps/realtime-server/main.cpp)
target_link_libraries(aether-realtime PRIVATE aether_sdk)

add_executable(aether-scheduler apps/scheduler/main.cpp)
target_link_libraries(aether-scheduler PRIVATE aether_sdk)

# Testing
enable_testing()
add_executable(aether_unit_tests tests/unit/unit_tests.cpp)
target_link_libraries(aether_unit_tests PRIVATE aether_sdk)
add_test(NAME AetherUnitTests COMMAND aether_unit_tests)
