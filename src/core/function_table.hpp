#pragma once

#include "calculus.hpp"
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Vektorix {

struct FunctionTableRow {
    double x = 0.0;
    double value = 0.0;
    bool success = false;
    std::string errorMessage;
};

class FunctionTable {
public:
    static std::vector<FunctionTableRow> generate(
        const std::shared_ptr<ASTNode>& function, double start, double step, int rowCount,
        Solver& solver, bool degreeMode = false) {
        if (!function) throw std::invalid_argument("Fungsi tabel belum diisi");
        if (!std::isfinite(start) || !std::isfinite(step))
            throw std::invalid_argument("Nilai awal dan langkah harus berupa angka terbatas");
        if (rowCount < 1 || rowCount > 1000)
            throw std::invalid_argument("Jumlah baris harus antara 1 dan 1000");

        std::vector<FunctionTableRow> rows;
        rows.reserve(static_cast<size_t>(rowCount));
        for (int i = 0; i < rowCount; ++i) {
            FunctionTableRow row;
            row.x = start + static_cast<double>(i) * step;
            if (!std::isfinite(row.x)) {
                row.errorMessage = "Nilai x di luar rentang";
                rows.push_back(std::move(row));
                continue;
            }
            try {
                row.value = CalculusEngine::evalAt(function, row.x, solver, degreeMode);
                row.success = true;
            } catch (const std::exception& error) {
                row.errorMessage = error.what();
            }
            rows.push_back(std::move(row));
        }
        return rows;
    }
};

}
