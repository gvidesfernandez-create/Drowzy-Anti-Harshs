#pragma once
// Intercambio sin bloqueos entre un solo escritor y un solo lector.
#include <atomic>

namespace dah
{
template <typename T>
class TripleBuffer
{
public:
    T& writeSlot() noexcept { return slots[back]; }

    void publish() noexcept
    {
        back = middle.exchange (back | kNew, std::memory_order_acq_rel) & kMask;
    }

    // true si había datos nuevos
    bool update() noexcept
    {
        if ((middle.load (std::memory_order_acquire) & kNew) == 0)
            return false;
        front = middle.exchange (front, std::memory_order_acq_rel) & kMask;
        return true;
    }

    const T& readSlot() const noexcept { return slots[front]; }

private:
    static constexpr int kNew = 4, kMask = 3;
    T slots[3] {};
    int back = 0, front = 2;
    std::atomic<int> middle { 1 };
};
} // namespace dah
