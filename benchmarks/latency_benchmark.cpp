#include <chrono>
#include <iostream>
#include <fstream>
#include <vector>
#include <thread>
#include <atomic>
#include <random>
#include <algorithm> // for sort
#include <iomanip>

// Project headers
#include "../include/order.h"
#include "../include/orderbook.h"
#include "../include/LockFreeQueue.h"

int main() {
    // 1. Setup global constants and data
    const int NUM_ORDERS = 1000000;
    
    // 2. Pre-allocate a vector of 1,000,000 random Order objects
    std::vector<Order> orders;
    orders.reserve(NUM_ORDERS);

    std::mt19937 gen(42); 
    std::uniform_int_distribution<> sideDist(0, 1);
    std::uniform_int_distribution<> typeDist(0, 1);
    std::uniform_real_distribution<> priceDist(10.0, 1000.0);
    std::uniform_int_distribution<> qtyDist(1, 100);

    for(int i = 0; i < NUM_ORDERS; ++i) {
         Order o;
         o.id = i; 
         o.side = (sideDist(gen) == 0) ? Side::BUY : Side::SELL;
         o.type = (typeDist(gen) == 0) ? OrderType::LIMIT : OrderType::MARKET;
         o.price = priceDist(gen);
         o.quantity = qtyDist(gen);
         o.timestamp = 0; 
         orders.push_back(o);
    }
    
    // 3. Instantiate the LockFreeQueue (RingBuffer) and OrderBook
    RingBuffer<Order, 1024> queue; 
    OrderBook orderBook;
    
    // Storage for latencies (pre-allocate)
    std::vector<long long> latencies;
    latencies.reserve(NUM_ORDERS);
    
    std::cout << "Starting benchmark with " << NUM_ORDERS << " orders..." << std::endl;

    auto start = std::chrono::high_resolution_clock::now();

    // 5. Launch a 'Producer' thread and a 'Consumer' thread
    std::thread producer([&]() {
        for(auto& o : orders) {
            // Timestamp immediately before pushing
            o.timestamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
            while(!queue.push(o)) {
                std::this_thread::yield(); 
            }
        }
    });

    std::thread consumer([&]() {
        int processedCount = 0;
        Order o;
        while(processedCount < NUM_ORDERS) {
            // Pops and calls OrderBook::addOrder
            if(queue.pop(o)) {
                orderBook.addOrder(o.side, o.type, o.price, o.quantity, false);
                
                // Calculate latency
                auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
                long long lat = now - o.timestamp;
                // This is safe because single consumer
                latencies.push_back(lat);

                processedCount++;
            } else {
                std::this_thread::yield(); 
            }
        }
    });

    producer.join();
    consumer.join();

    auto end = std::chrono::high_resolution_clock::now();

    // 6. Calculate metrics
    auto durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    double seconds = durationMs / 1000.0;
    double throughput = (seconds > 0) ? (NUM_ORDERS / seconds) : 0.0;
    
    // Percentiles
    std::sort(latencies.begin(), latencies.end());
    long long p50 = latencies[NUM_ORDERS * 0.50];
    long long p99 = latencies[NUM_ORDERS * 0.99];
    long long p99_9 = latencies[NUM_ORDERS * 0.999];
    
    double avgLatency = 0;
    for(auto l : latencies) avgLatency += l;
    avgLatency /= NUM_ORDERS;

    // 7. Write results
    std::string report = "Total Orders: " + std::to_string(NUM_ORDERS) + "\n" +
                         "Total Execution Time: " + std::to_string(durationMs) + " ms\n" +
                         "Throughput: " + std::to_string(throughput) + " orders/sec\n" +
                         "Average Latency: " + std::to_string(avgLatency) + " ns\n" +
                         "p50 Latency: " + std::to_string(p50) + " ns\n" +
                         "p99 Latency: " + std::to_string(p99) + " ns\n" +
                         "p99.9 Latency: " + std::to_string(p99_9) + " ns\n";

    std::cout << "========================================" << std::endl;
    std::cout << "   Benchmark Results (Updated)" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << report;

    std::ofstream outFile("benchmark_results.txt");
    outFile << report;
    outFile.close();

    return 0;
}
