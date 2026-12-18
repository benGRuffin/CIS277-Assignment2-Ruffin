#ifndef QUEUE_H
#define QUEUE_H

#include <cstddef>
#include <vector>

// A generic FIFO Queue ADT implemented as a fixed-capacity circular
// array. The vector is only used as fixed-size storage: it is sized
// once in the constructor and never grows or shrinks.
//
// front_ is the index of the oldest element and size_ is the number of
// stored elements. The next free slot is (front_ + size_) % capacity(),
// so both ends wrap around to index 0 and nothing is ever shifted.
//
// T must be default-constructible and copy-assignable.
template <typename T>
class Queue
{
public:
    // Creates an empty queue that can hold up to capacity elements.
    explicit Queue(std::size_t capacity)
        : slots_(capacity), front_(0), size_(0)
    {
    }

    // Adds value at the back. Returns false and changes nothing if the
    // queue is full. O(1).
    bool enqueue(const T& value)
    {
        if (full())
        {
            return false;
        }
        slots_[(front_ + size_) % slots_.size()] = value;
        ++size_;
        return true;
    }

    // Copies the oldest element into value and removes it. Returns false
    // and leaves value unchanged if the queue is empty. O(1).
    bool dequeue(T& value)
    {
        if (!front(value))
        {
            return false;
        }
        front_ = (front_ + 1) % slots_.size();
        --size_;
        return true;
    }

    // Copies the oldest element into value without removing it. Returns
    // false and leaves value unchanged if the queue is empty. O(1).
    bool front(T& value) const
    {
        if (empty())
        {
            return false;
        }
        value = slots_[front_];
        return true;
    }

    bool empty() const
    {
        return size_ == 0;
    }

    bool full() const
    {
        return size_ == slots_.size();
    }

    std::size_t size() const
    {
        return size_;
    }

    std::size_t capacity() const
    {
        return slots_.size();
    }

private:
    std::vector<T> slots_;  // fixed-size circular storage
    std::size_t front_;     // index of the oldest element
    std::size_t size_;      // number of elements currently stored
};

#endif // QUEUE_H
