#pragma once
#include <cstdint>

enum class Side : uint8_t {
    BUY,
    SELL
};

enum class OrderType : uint8_t {
    LIMIT,
    MARKET
};

// Basic Order structure
struct Order {
    int id;                 // Unique order ID
    Side side;              // Enum: BUY or SELL
    OrderType type;         // Enum: LIMIT or MARKET
    double price;           // Price (ignored for market orders)
    int quantity;           // Number of units to trade
    long timestamp;         // Simplified timestamp (can use orderId as proxy)
};
