#pragma once
#include "../Core/Common.h"
namespace fx
{
// Look-ahead brickwall peak limiter: sliding minimum of the required gain, then a
// moving average of the same length, so gain is always down before the peak arrives.
class Limiter
{
public:
    static int latencyFor (double sr) { return (int) std::lround (sr * 0.0015); }
    void prepare (double sr)
    {
        n = latencyFor (sr); dl.assign ((size_t) n, 0); dr = dl; box.assign ((size_t) n, 1.0f); qv.assign ((size_t) n + 2, 1.0f); qt.assign ((size_t) n + 2, 0);
        rel = 1.0f - (float) std::exp (-1.0 / (0.08 * sr)); reset();
    }
    void reset() { std::fill (dl.begin(), dl.end(), 0.0f); std::fill (dr.begin(), dr.end(), 0.0f); std::fill (box.begin(), box.end(), 1.0f); sum = n; head = tail = 0; time = 0; w = 0; g = 1; reduction = 1; }
    void process (float* L, float* R, int count, bool active, float ceiling = 0.966f)
    {
        const int cap = (int) qv.size(); float low = 1;
        for (int i = 0; i < count; ++i, ++time)
        {
            const float pk = std::max (std::fabs (L[i]), std::fabs (R[i])), need = active && pk > ceiling ? ceiling / pk : 1.0f;
            while (head != tail && qv[(size_t) ((tail + cap - 1) % cap)] >= need) tail = (tail + cap - 1) % cap;
            qv[(size_t) tail] = need; qt[(size_t) tail] = time; tail = (tail + 1) % cap;
            while (qt[(size_t) head] + n <= time) head = (head + 1) % cap;
            const float m = qv[(size_t) head]; g = m < g ? m : g + rel * (m - g);
            sum += (double) g - (double) box[(size_t) w]; box[(size_t) w] = g;
            const float a = (float) (sum / n), l = dl[(size_t) w], r = dr[(size_t) w]; dl[(size_t) w] = L[i]; dr[(size_t) w] = R[i]; w = (w + 1) % n;
            L[i] = l * a; R[i] = r * a; low = std::min (low, a);
        }
        reduction = low;
    }
    float reduction = 1;
private:
    int n = 1, w = 0, head = 0, tail = 0; int64_t time = 0; double sum = 1; float g = 1, rel = 0.01f; std::vector<float> dl, dr, box, qv; std::vector<int64_t> qt;
};
}
