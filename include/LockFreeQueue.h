#ifndef LOCKFREEQUEUE_H
#define LOCKFREEQUEUE_H

#include <atomic>
#include <array>
#include <stdexcept>

template <typename T, size_t Size>
class RingBuffer {
public:
    /**
     * @brief Pushes an item into the buffer using Release semantics.
     * 
     * Uses std::memory_order_relaxed for loading head to avoid unnecessary fencing,
     * as this thread is the exclusive writer to 'head'.
     * Uses std::memory_order_acquire for 'tail' to ensure we see the most up-to-date
     * consumer index published by the consumer thread.
     * Finally stores 'head' with std::memory_order_release to ensure the data write
     * to 'buffer' is visible to the consumer before the new head index is seen.
     *
     * @param item The item to copy into the ring buffer.
     * @return true if successful, false if buffer is full.
     */
    bool push(const T& item) {
        size_t next = (head.load(std::memory_order_relaxed) + 1) % (Size + 1);
        
        // Acquire ensures we see the latest 'tail' update from the consumer.
        if (next == tail.load(std::memory_order_acquire)) {
            return false; // Buffer is full
        }
        
        buffer[head.load(std::memory_order_relaxed)] = item;
        
        // Release ensures the 'buffer' write happens BEFORE 'head' is updated.
        head.store(next, std::memory_order_release);
        return true;
    }

    /**
     * @brief Pops an item from the buffer using Acquire semantics.
     *
     * Uses std::memory_order_acquire for 'head' to ensure we see the latest 
     * data written by the producer associated with that head index.
     *
     * @param item Reference to store the popped item.
     * @return true if an item was retrieved, false if empty.
     */
    bool pop(T& item) {
        // Acquire synchronizes with the Producer's Release-store to 'head'.
        if (tail.load(std::memory_order_relaxed) == head.load(std::memory_order_acquire)) {
            return false; // Buffer is empty
        }
        
        item = buffer[tail.load(std::memory_order_relaxed)];
        size_t next = (tail.load(std::memory_order_relaxed) + 1) % (Size + 1);
        
        // Publish new tail. Release is technically overkill for single-consumer tail 
        // unless we had multiple producers checking tail, but consistent with lock-free patterns.
        tail.store(next, std::memory_order_release);
        return true;
    }

    // Debug helpers (Relaxed is sufficient for metrics/logging)
    size_t get_head() const { return head.load(std::memory_order_relaxed); }
    size_t get_tail() const { return tail.load(std::memory_order_relaxed); }

private:
    std::array<T, Size + 1> buffer; 
    
    // CACHE LINE ALIGNMENT (Critical for Performance)
    // Align head and tail to independent 64-byte cache lines to prevent False Sharing.
    // Without this, the Producer writing 'head' would invalidate the Consumer's cache line for 'tail'.
    alignas(64) std::atomic<size_t> head{0}; 
    alignas(64) std::atomic<size_t> tail{0}; 
};

#endif // LOCKFREEQUEUE_H
