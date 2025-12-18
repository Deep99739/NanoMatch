#pragma once
#include "order.h"
#include <span>
#include <queue>
#include <vector>
#include <iostream>
#include <unordered_map>
#include <random>
#include <chrono>

struct BuyCompare {
    bool operator()(const Order* a, const Order* b);
};

struct SellCompare {
    bool operator()(const Order* a, const Order* b);
};

class OrderBook {
private:
    // -------------------------------------------------------------------------
    // ZERO ALLOCATION ARCHITECTURE
    // -------------------------------------------------------------------------
    // We pre-allocate all potential orders at startup to avoid heap allocation 
    // during the trading phase. 'orderPool' acts as a slab allocator.
    // -------------------------------------------------------------------------
    static const int MAX_ORDERS = 1000001; 
    std::vector<Order> orderPool;          
    std::vector<bool> activeFlags;         
    
    // -------------------------------------------------------------------------
    // PRICE-TIME PRIORITY QUEUES
    // -------------------------------------------------------------------------
    // We store Order* (pointers) to avoid copying 40 bytes of Order data.
    // - Buy Orders: Max-Heap (Highest Price First)
    // - Sell Orders: Min-Heap (Lowest Price First)
    // -------------------------------------------------------------------------
    std::priority_queue<Order*, std::vector<Order*>, BuyCompare> buyOrders;
    std::priority_queue<Order*, std::vector<Order*>, SellCompare> sellOrders;

    int orderId = 0;

public:
    OrderBook(); // Constructor for reserving memory
    int addOrder(Side side, OrderType type, double price, int quantity, bool log = true);
    void addOrders(std::span<const Order> orders);
    void cancelOrder(int id);
    void printOrderBook(int depth = 5);
    void runStressTest(int N);

private:
    void matchBuy(Order* order, bool log);
    void matchSell(Order* order, bool log);
    void matchMarketBuy(Order* order, bool log);
    void matchMarketSell(Order* order, bool log);
};
