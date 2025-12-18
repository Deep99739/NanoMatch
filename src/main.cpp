#include "../include/orderbook.h"
#include "../include/LockFreeQueue.h"
#include <thread>
#include <atomic>
#include <chrono>
#include <iostream>

/**
 * @file main.cpp
 * @brief Entry point for the High-Frequency Trading (HFT) Matching Engine Simulation.
 *
 * This file sets up a classical Producer-Consumer architecture:
 * - Producer Thread: Simulates a Network Interface Card (NIC) or FIX Gateway pushing orders.
 * - Consumer Thread: The main Matching Engine processing the limit order book.
 *
 * The communication happens via a Lock-Free Ring Buffer to ensure minimal latency variance (jitter).
 */

// Atomic flag to control the lifecycle of the application threads.
std::atomic<bool> running(true);

// -----------------------------------------------------------------------------------------
// LOCK-FREE RING BUFFER
// -----------------------------------------------------------------------------------------
// Size 1024 is chosen to fit within typical L2 cache sizes when populated, preventing
// Last Level Cache (LLC) thrashing. In a real production system, this might be 
// significantly larger (e.g., 65536) to handle micro-bursts from exchanges.
// -----------------------------------------------------------------------------------------
RingBuffer<Order, 1024> orderQueue;

/**
 * @brief Simulates an institutional order flow (Market Maker / Algo Trader).
 * 
 * Generates orders with pseudo-random parameters and pushes them to the lock-free queue.
 * In a real-world scenario, this function would be replaced by:
 * 1. Kernel-bypass networking (Solarflare OpenOnload / DPDK).
 * 2. Binary parsing (OUCH/SBE).
 * 3. Validation and writing to the RingBuffer.
 */
void producer() {
    int orderIdCounter = 1000;
    while (running) {
        // Stack allocation for zero overhead
        Order order;
        order.id = orderIdCounter++;
        order.side = (order.id % 2 == 0) ? Side::BUY : Side::SELL;
        order.type = OrderType::LIMIT;
        
        // Generate price variability to trigger matching
        order.price = 100.0 + (order.id % 10);
        order.quantity = 10;
        
        // High-resolution timestamping for latency tracking
        order.timestamp = std::chrono::system_clock::now().time_since_epoch().count();

        // Busy-Spin Strategy:
        // If the buffer is full, we spin. In HFT, blocking/sleeping is too expensive 
        // (context switch > 1-2 microseconds). We yield only to play nice with the OS scheduler
        // in this simulation. In production, this thread would likely be pinned to an isolated core.
        while (!orderQueue.push(order) && running) {
            std::this_thread::yield(); 
        }
        
        // Throttle simulation to ~10,000 orders/second
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
}

int main() {
    std::cout << "Starting NanoMatch Engine [Lock-Free, Zero-Allocation]..." << std::endl;

    // Launch Producer using C++20 std::jthread for automatic joining and cancellation support.
    std::jthread prodThread(producer);

    // -------------------------------------------------------------------------------------
    // MAIN MATCHING LOOP (Consumer)
    // -------------------------------------------------------------------------------------
    // Ideally, this thread should be pinned to a specific CPU core (e.g., Core 0) 
    // to maximize L1/L2 cache hits and prevent OS migration.
    // -------------------------------------------------------------------------------------
    OrderBook ob;
    Order order;
    
    // Warmup phase would typically go here to populate the TLB and Branch Predictor.

    auto start = std::chrono::steady_clock::now();
    
    std::cout << "Engine Online: polling SPSC Queue..." << std::endl;

    while (true) {
        // Polling loop (Busy Wait)
        // We constantly check the Ring Buffer. If an order is found, it is processed immediately.
        // This 'Hot Loop' architecture minimizes the "Time-to-Reaction".
        if (orderQueue.pop(order)) {
            // Hot Path: Add to Book -> Match -> Fill
            ob.addOrder(order.side, order.type, order.price, order.quantity, true);
        } else {
            // Empty Queue Strategy:
            // Yielding saves energy but adds latency (~500ns wakeup).
            // For pure HFT, we would replace this with `_mm_pause()` or a tight spin.
            std::this_thread::yield();
        }

        // Run for 2 seconds to demonstrate stability
        if (std::chrono::steady_clock::now() - start > std::chrono::seconds(2)) {
            running = false;
            break;
        }
    }

    // Graceful Shutdown: Drain the queue to ensure data integrity
    std::cout << "Shutdown signal received. Draining queue..." << std::endl;
    while (orderQueue.pop(order)) {
         ob.addOrder(order.side, order.type, order.price, order.quantity, true);
    }

    std::cout << "NanoMatch Shutdown Complete." << std::endl;
    return 0;
}
