// Generate golden snapshot: tools/generate_golden.exe > tests/golden_snapshot.txt
// Compile: g++ -std=c++20 -O2 -I src tools/generate_golden.cpp -o tools/generate_golden.exe
#include "core/electrical.hpp"
#include "core/rf_math.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <string>

int main() {
    using namespace Vektorix::ElectricalCalc;
    const auto& specs = calculatorSpecs();
    // Print header
    printf("# golden snapshot: formula|n|in0..in4|expected\n");
    for (const auto& spec : specs) {
        // Use defaults plus a couple of deterministic variants
        double base[5] = {0,0,0,0,0};
        for (int k = 0; k < 5; ++k) base[k] = spec.defaults[k];
        // Variant 1: defaults
        {
            double in[5] = {base[0], base[1], base[2], base[3], base[4]};
            auto r = spec.compute(in, CircuitType::DC, 1.0);
            if (r.success && std::isfinite(r.value)) {
                printf("%s|%d|%.15g|%.15g|%.15g|%.15g|%.15g|%.15g\n",
                       spec.name, spec.inputCount,
                       in[0], in[1], in[2], in[3], in[4], r.value);
            }
        }
        // Variant 2: scale inputs by 2 (where valid)
        {
            double in[5] = {base[0]*2, base[1]*2, base[2]*2, base[3]*2, base[4]*2};
            // avoid zero-division-ish: if any required input becomes 0, skip
            bool ok = true;
            for (int k = 0; k < spec.inputCount; ++k) if (in[k] == 0.0 && spec.defaults[k] != 0.0) ok = false;
            if (ok) {
                auto r = spec.compute(in, CircuitType::DC, 1.0);
                if (r.success && std::isfinite(r.value)) {
                    printf("%s|%d|%.15g|%.15g|%.15g|%.15g|%.15g|%.15g\n",
                           spec.name, spec.inputCount,
                           in[0], in[1], in[2], in[3], in[4], r.value);
                }
            }
        }
    }
    return 0;
}