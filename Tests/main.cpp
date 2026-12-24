#include "Test.h"
#include <complex>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <new>
std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }
int gFails = 0; std::atomic<bool> gCountAllocs { false }; std::atomic<int> gAllocs { 0 };
void* operator new (std::size_t n) { if (gCountAllocs) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new (std::size_t n, const std::nothrow_t&) noexcept { if (gCountAllocs) ++gAllocs; return std::malloc (n ? n : 1); }
void operator delete (void* p) noexcept { if (gCountAllocs) ++gAllocs; std::free (p); }
void operator delete (void* p, std::size_t) noexcept { if (gCountAllocs) ++gAllocs; std::free (p); }
double pitchOf (const std::vector<float>& x, double sr, double lo, double hi, size_t from, size_t len)
{
    double best = 0, bf = 0;
    for (double f = lo; f < hi; f *= 1.0005) { double c = 0, s = 0; const double w = 2 * fx::kPi * f / sr; const std::complex<double> k = std::polar (1.0, w); std::complex<double> z = 1; for (size_t i = 0; i < len; ++i) { const double h = 0.5 - 0.5 * std::cos (2 * fx::kPi * (double) i / (double) len); c += h * x[from + i] * z.real(); s += h * x[from + i] * z.imag(); z *= k; } const double m = c * c + s * s; if (m > best) { best = m; bf = f; } }
    return bf;
}
int main (int argc, char** argv)
{
    int run = 0, failed = 0;
    for (auto& t : registry())
    {
        if (argc > 1 && std::strcmp (argv[1], t.group) != 0) continue;
        const int before = gFails; const auto a = std::chrono::steady_clock::now(); t.fn(); const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - a).count();
        ++run; failed += gFails != before; std::printf ("[%s] %-10s %-62s %6.0f ms\n", gFails == before ? " ok " : "FAIL", t.group, t.name, ms); std::fflush (stdout);
    }
    std::printf ("%d tests, %d failed\n", run, failed); return failed ? 1 : 0;
}
