#include "light_spread.h"
#include "parallel_rows.h"

#include <algorithm>

namespace film {

namespace {

Rgb operator+(Rgb a, Rgb b) { return {a.r+b.r, a.g+b.g, a.b+b.b}; }
Rgb operator-(Rgb a, Rgb b) { return {a.r-b.r, a.g-b.g, a.b-b.b}; }
Rgb operator/(Rgb a, float d) { return {a.r/d, a.g/d, a.b/d}; }

// Two separable box passes approximate smooth light scatter.
template <typename Sample>
void spreadSamples(std::vector<Sample>& mask, int width, int height, int radius) {
    std::vector<Sample> scratch(mask.size());
    auto pass = [radius](const auto& source, auto& target, int count,
                         int length, std::size_t stride, std::size_t lineStride) {
        parallelRows(count, source.size(), [&](int first, int last) {
            for (int line = first; line < last; ++line) {
                const auto base = line * lineStride;
                auto at = [&](int p) {
                    return source[base + std::clamp(p, 0, length-1)*stride];
                };
                Sample sum{};
                for (int p = -radius; p <= radius; ++p) sum = sum+at(p);
                for (int p = 0; p < length; ++p) {
                    target[base + p*stride] = sum / (2*radius+1);
                    sum = sum+(at(p+radius+1)-at(p-radius));
                }
            }
        });
    };
    for (int repeat = 0; repeat < 2; ++repeat) {
        pass(mask, scratch, height, width, 1, width);
        pass(scratch, mask, width, height, width, 1);
    }
}

}  // namespace

void spread(std::vector<float>& mask, int width, int height, int radius) {
    spreadSamples(mask, width, height, radius);
}

void spread(std::vector<Rgb>& mask, int width, int height, int radius) {
    spreadSamples(mask, width, height, radius);
}

}  // namespace film
