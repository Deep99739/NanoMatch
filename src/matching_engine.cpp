#include "../include/orderbook.h"

// Comparator implementations (pointer based)
bool BuyCompare::operator()(const Order* a, const Order* b) {
    return a->price < b->price; // Max-heap: highest price top.
}
bool SellCompare::operator()(const Order* a, const Order* b) {
    return a->price > b->price; // Min-heap: lowest price top.
}

// OrderBook member functions
OrderBook::OrderBook() {
    // Pre-allocate memory to prevent runtime allocations
    orderPool.resize(MAX_ORDERS);
    activeFlags.resize(MAX_ORDERS, false);
    orderId = 0;
}

int OrderBook::addOrder(Side side, OrderType type, double price, int quantity, bool log) {
    // Use the next slot
    int id = ++orderId;
    if (id >= MAX_ORDERS) {
        std::cerr << "Error: OrderPool exhausted! Increase MAX_ORDERS." << std::endl;
        return -1;
    }

    // "Allocation" is just getting a reference to the pre-allocated line
    Order* order = &orderPool[id];
    order->id = id;
    order->side = side;
    order->type = type;
    order->price = price;
    order->quantity = quantity;
    order->timestamp = id; // use id as logical timestamp for simplicity

    activeFlags[id] = true;

    if (order->type == OrderType::MARKET) {
        if (side == Side::BUY) matchMarketBuy(order, log);
        else matchMarketSell(order, log);
    } else {
        if (side == Side::BUY) {
            matchBuy(order, log);
            if (order->quantity > 0) {
                buyOrders.push(order);
            } else {
                activeFlags[id] = false; // Fully filled immediately
            }
        } else {
            matchSell(order, log);
            if (order->quantity > 0) {
                sellOrders.push(order);
            } else {
                activeFlags[id] = false; // Fully filled immediately
            }
        }
    }
    return id;
}

void OrderBook::addOrders(std::span<const Order> orders) {
    for (const auto& order : orders) {
        addOrder(order.side, order.type, order.price, order.quantity, false);
    }
}

void OrderBook::cancelOrder(int id) {
    if (id > 0 && id < MAX_ORDERS && activeFlags[id]) {
        activeFlags[id] = false;
        std::cout << "CANCELLED: OrderID " << id << std::endl;
    } else {
        std::cout << "OrderID " << id << " not found or already idle." << std::endl;
    }
}

void OrderBook::printOrderBook(int depth) {
    std::cout << "----- Order Book (Top " << depth << ") -----" << std::endl;

    // We can't iterate priority_queue non-destructively easily. 
    // We make a copy of the PQ to print it.
    // Since we store pointers, copying the PQ is cheap (vector of pointers).
    
    auto buys = buyOrders; 
    std::cout << "Bids:" << std::endl;
    int count = 0;
    while (!buys.empty() && count < depth) {
        Order* o = buys.top(); buys.pop();
        if (activeFlags[o->id] && o->quantity > 0) {
            std::cout << "  " << o->price << " x " << o->quantity << " (ID " << o->id << ")" << std::endl;
            count++;
        }
    }

    auto sells = sellOrders;
    std::cout << "Asks:" << std::endl;
    count = 0;
    while (!sells.empty() && count < depth) {
        Order* o = sells.top(); sells.pop();
        if (activeFlags[o->id] && o->quantity > 0) {
            std::cout << "  " << o->price << " x " << o->quantity << " (ID " << o->id << ")" << std::endl;
            count++;
        }
    }
    std::cout << "------------------------------" << std::endl;
}

void OrderBook::runStressTest(int N) {
    std::cout << "Running stress test with " << N << " orders..." << std::endl;

    auto start = std::chrono::high_resolution_clock::now();

    std::mt19937 rng(42);
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_real_distribution<double> priceDist(95.0, 105.0);
    std::uniform_int_distribution<int> qtyDist(1, 10);

    for (int i = 0; i < N; i++) {
        Side side = sideDist(rng) ? Side::BUY : Side::SELL;
        double price = priceDist(rng);
        int qty = qtyDist(rng);
        addOrder(side, OrderType::LIMIT, price, qty, false);
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    std::cout << "Processed " << N << " orders in "
              << duration.count() << " ms" << std::endl;
}

// --- Private matching functions ---

void OrderBook::matchBuy(Order* order, bool log) {
    while (order->quantity > 0 && !sellOrders.empty()) {
        Order* bestAsk = sellOrders.top();
        
        // Lazy deletion check
        if (!activeFlags[bestAsk->id]) {
            sellOrders.pop();
            continue;
        }

        if (bestAsk->price > order->price) {
            break; // No match
        }

        // Execute Match
        int matchedQty = std::min(order->quantity, bestAsk->quantity);
        if (log) {
            std::cout << "Trade: Buy " << order->id << " matched Sell " << bestAsk->id 
                      << " @ " << bestAsk->price << " (" << matchedQty << ")" << std::endl;
        }

        order->quantity -= matchedQty;
        bestAsk->quantity -= matchedQty;

        if (bestAsk->quantity == 0) {
            activeFlags[bestAsk->id] = false;
            sellOrders.pop();
        }
        // If partial fill, bestAsk remains at top of heap. 
        // We modified the data pointed to by the pointer.
        // Since price didn't change, heap order is preserved.
    }
}

void OrderBook::matchSell(Order* order, bool log) {
    while (order->quantity > 0 && !buyOrders.empty()) {
        Order* bestBid = buyOrders.top();

        if (!activeFlags[bestBid->id]) {
            buyOrders.pop();
            continue;
        }

        if (bestBid->price < order->price) {
            break; // No match
        }

        int matchedQty = std::min(order->quantity, bestBid->quantity);
        if (log) {
            std::cout << "Trade: Sell " << order->id << " matched Buy " << bestBid->id 
                      << " @ " << bestBid->price << " (" << matchedQty << ")" << std::endl;
        }

        order->quantity -= matchedQty;
        bestBid->quantity -= matchedQty;

        if (bestBid->quantity == 0) {
            activeFlags[bestBid->id] = false;
            buyOrders.pop();
        }
    }
}

void OrderBook::matchMarketBuy(Order* order, bool log) {
     while (order->quantity > 0 && !sellOrders.empty()) {
        Order* bestAsk = sellOrders.top();

        if (!activeFlags[bestAsk->id]) {
            sellOrders.pop();
            continue;
        }

        int matchedQty = std::min(order->quantity, bestAsk->quantity);
        if (log) {
            std::cout << "Trade (Market): Buy " << order->id << " matched Sell " << bestAsk->id 
                      << " @ " << bestAsk->price << " (" << matchedQty << ")" << std::endl;
        }

        order->quantity -= matchedQty;
        bestAsk->quantity -= matchedQty;

        if (bestAsk->quantity == 0) {
            activeFlags[bestAsk->id] = false;
            sellOrders.pop();
        }
    }
}

void OrderBook::matchMarketSell(Order* order, bool log) {
     while (order->quantity > 0 && !buyOrders.empty()) {
        Order* bestBid = buyOrders.top();

        if (!activeFlags[bestBid->id]) {
            buyOrders.pop();
            continue;
        }

        int matchedQty = std::min(order->quantity, bestBid->quantity);
        if (log) {
            std::cout << "Trade (Market): Sell " << order->id << " matched Buy " << bestBid->id 
                      << " @ " << bestBid->price << " (" << matchedQty << ")" << std::endl;
        }

        order->quantity -= matchedQty;
        bestBid->quantity -= matchedQty;
        
        if (bestBid->quantity == 0) {
            activeFlags[bestBid->id] = false;
            buyOrders.pop();
        }
    }
}
