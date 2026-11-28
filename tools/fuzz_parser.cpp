// Standalone parser fuzzer. Compile:
//   g++ -std=c++20 -O2 -I src tools/fuzz_parser.cpp src/core/parser.cpp src/core/solver.cpp -o fuzz_parser.exe
// Run: fuzz_parser.exe [iterations] [seed]
#include "core/parser.hpp"
#include "core/solver.hpp"
#include <random>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <csignal>
#include <chrono>

static volatile bool g_stop = false;
static void on_sigint(int) { g_stop = true; }

static std::string mutate(const std::string& seed, std::mt19937& rng) {
    static const char charset[] = "0123456789+-*/^().sincota x,elpgqrb";
    static const int csz = sizeof(charset) - 1;
    std::string s = seed;
    int mutations = 1 + (int)(rng() % 10);
    for (int i = 0; i < mutations; ++i) {
        int op = (int)(rng() % 4);
        if (op == 0 && !s.empty()) {
            s[rng() % s.size()] = charset[rng() % csz];
        } else if (op == 1) {
            s.insert(s.begin() + (rng() % (s.size() + 1)), charset[rng() % csz]);
        } else if (op == 2 && !s.empty()) {
            s.erase(s.begin() + (rng() % s.size()));
        } else {
            s += charset[rng() % csz];
        }
    }
    // occasionally wrap in parens or prepend function
    if (rng() % 5 == 0 && !s.empty()) s = "(" + s + ")";
    return s;
}

int main(int argc, char** argv) {
    long long iters = 1000000;
    unsigned seed = 12345;
    if (argc > 1) iters = std::atoll(argv[1]);
    if (argc > 2) seed = (unsigned)std::stoul(argv[2]);

    std::signal(SIGINT, on_sigint);
    std::mt19937 rng(seed);
    const char* seeds[] = {"sin(x)", "2^3", "1/(x+1)", "sqrt(2)", "(a+b)*c", "log(x)", "x^2+3*x-5", "cos(atan2(y,x))"};
    const int nseeds = 8;

    long long tested = 0, crashed = 0, exceptions = 0, parsed = 0;
    auto t0 = std::chrono::steady_clock::now();

    for (long long i = 0; i < iters && !g_stop; ++i) {
        std::string mutant = mutate(seeds[i % nseeds], rng);
        ++tested;
        try {
            auto ast = Vektorix::Parser::parse(mutant);
            if (ast) {
                ++parsed;
                auto result = Vektorix::Solver{}.evaluate(ast, false);
                (void)result;
            }
        } catch (const std::exception&) {
            ++exceptions;
        } catch (...) {
            fprintf(stderr, "NON-STD EXCEPTION at input: %s\n", mutant.c_str());
            ++crashed;
            if (crashed > 10) break;
        }
        if (i % 100000 == 0) {
            auto now = std::chrono::steady_clock::now();
            double sec = std::chrono::duration<double>(now - t0).count();
            fprintf(stderr, "\r[%lld/%lld] parsed=%lld exc=%lld crash=%lld (%.1f/s)",
                    i, iters, parsed, exceptions, crashed, i / (sec > 0 ? sec : 1));
            fflush(stderr);
        }
    }
    fprintf(stderr, "\nDone: tested=%lld parsed=%lld exceptions=%lld crashes=%lld\n",
            tested, parsed, exceptions, crashed);
    return crashed > 0 ? 1 : 0;
}