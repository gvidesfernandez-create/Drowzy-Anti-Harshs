#pragma once
// Envoltorio mínimo de PFFFT (FFT real con SIMD).
#include <pffft/pffft.h>
#include <new>
#include <utility>

namespace dah
{
class AlignedBuffer
{
public:
    AlignedBuffer() = default;
    ~AlignedBuffer() { release(); }
    AlignedBuffer (const AlignedBuffer&) = delete;
    AlignedBuffer& operator= (const AlignedBuffer&) = delete;
    AlignedBuffer (AlignedBuffer&& o) noexcept { *this = std::move (o); }
    AlignedBuffer& operator= (AlignedBuffer&& o) noexcept
    {
        std::swap (ptr, o.ptr);
        std::swap (len, o.len);
        return *this;
    }

    void resize (int n)
    {
        release();
        ptr = static_cast<float*> (pffft_aligned_malloc (sizeof (float) * static_cast<size_t> (n)));
        if (ptr == nullptr)
            throw std::bad_alloc();
        len = n;
        clear();
    }

    void clear() noexcept { for (int i = 0; i < len; ++i) ptr[i] = 0.0f; }
    float* data() noexcept { return ptr; }
    const float* data() const noexcept { return ptr; }
    float& operator[] (int i) noexcept { return ptr[i]; }
    int size() const noexcept { return len; }

private:
    void release() { if (ptr != nullptr) pffft_aligned_free (ptr); ptr = nullptr; len = 0; }
    float* ptr = nullptr;
    int len = 0;
};

class RealFft
{
public:
    RealFft() = default;
    ~RealFft() { if (setup != nullptr) pffft_destroy_setup (setup); }
    RealFft (const RealFft&) = delete;
    RealFft& operator= (const RealFft&) = delete;

    void prepare (int n)
    {
        if (setup != nullptr)
            pffft_destroy_setup (setup);
        setup = pffft_new_setup (n, PFFFT_REAL);
        if (setup == nullptr)
            throw std::bad_alloc();
        work.resize (n);
    }

    // Formato ordenado: [DC, Nyquist, re1, im1, re2, im2, ...]
    void forward (const float* in, float* out) noexcept  { pffft_transform_ordered (setup, in, out, work.data(), PFFFT_FORWARD); }
    void inverse (const float* in, float* out) noexcept  { pffft_transform_ordered (setup, in, out, work.data(), PFFFT_BACKWARD); }

private:
    PFFFT_Setup* setup = nullptr;
    AlignedBuffer work;
};
} // namespace dah
