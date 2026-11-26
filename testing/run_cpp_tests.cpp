// Cross-validation runner. Compile:
//   g++ -std=c++20 -O2 -I src testing/run_cpp_tests.cpp -o testing/run_cpp_tests.exe
// Run from project root: testing/run_cpp_tests.exe testing/reference.csv testing/actual.csv
#include "core/electrical.hpp"
#include "core/rf_math.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <iomanip>

using namespace Vektorix::ElectricalCalc;

int main(int argc, char** argv) {
    const char* inPath = (argc > 1) ? argv[1] : "testing/reference.csv";
    const char* outPath = (argc > 2) ? argv[2] : "testing/actual.csv";

    // Build dispatch map: formula name -> spec pointer
    std::map<std::string, const CalculatorSpec*> disp;
    for (const auto& s : calculatorSpecs()) disp[s.name] = &s;

    std::ifstream fin(inPath);
    if (!fin) { fprintf(stderr, "cannot open %s\n", inPath); return 1; }
    std::string line;
    std::getline(fin, line); // header

    std::ofstream fout(outPath);
    fout << "formula,value,success,errorMsg\n";
    fout << std::setprecision(17);

    long n = 0, ok = 0, miss = 0;
    while (std::getline(fin, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::vector<std::string> cols;
        std::string cell;
        // simple CSV (no quoted commas in our data)
        while (std::getline(ss, cell, ',')) cols.push_back(cell);
        if (cols.size() < 5) continue;
        std::string formula = cols[0];
        int nInputs = std::stoi(cols[1]);
        double in[5] = {0,0,0,0,0};
        int idx = 2;
        for (int i = 0; i < nInputs && i < 5; ++i) in[i] = std::stod(cols[idx++]);
        double expected = std::stod(cols[idx++]);
        double tol = std::stod(cols[idx++]);
        (void)expected; (void)tol;

        auto it = disp.find(formula);
        if (it == disp.end()) { ++miss; continue; }
        const CalculatorSpec* spec = it->second;
        auto r = spec->compute(in, CircuitType::DC, 1.0);
        // CSV-escape errorMsg minimally
        std::string err = r.errorMsg;
        for (char& c : err) if (c == ',') c = ';';
        fout << formula << "," << r.value << "," << (r.success ? 1 : 0) << "," << err << "\n";
        ++n;
        if (r.success) ++ok;
    }
    fprintf(stderr, "Evaluated %ld rows, %ld success, %ld missing-formula\n", n, ok, miss);
    return 0;
}