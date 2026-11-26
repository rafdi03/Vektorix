#pragma once
#include <cmath>
#include <string>
#include "calc_result.hpp"

namespace Vektorix::RFCalc {

    inline CalcResult fspl(double distanceKm, double frequencyMhz) {
        CalcResult res;
        if (distanceKm <= 0.0 || frequencyMhz <= 0.0) {
            res.errorMsg = "Jarak dan frekuensi harus > 0";
            return res;
        }
        res.value = 20.0 * std::log10(distanceKm) + 20.0 * std::log10(frequencyMhz) + 32.44;
        res.unit = "dB";
        res.formula = "FSPL = 20log(d_km) + 20log(f_MHz) + 32.44";
        res.note = "Path loss ruang bebas (Line of Sight).";
        res.success = true;
        return res;
    }

    inline CalcResult vswrToReturnLoss(double vswr) {
        CalcResult res;
        if (vswr < 1.0) {
            res.errorMsg = "VSWR minimal 1.0";
            return res;
        }
        double gamma = (vswr - 1.0) / (vswr + 1.0);
        res.value = -20.0 * std::log10(gamma);
        res.unit = "dB";
        res.formula = "RL = -20log((VSWR-1)/(VSWR+1))";
        res.note = "Reflection coeff (Gamma) = " + fmtNumber(gamma) + "\n" +
                   "Mismatch loss = " + fmtNumber(-10.0 * std::log10(1.0 - gamma * gamma)) + " dB";
        res.success = true;
        return res;
    }

    inline CalcResult nfToNoiseTemp(double nfDb) {
        CalcResult res;
        double nfLinear = std::pow(10.0, nfDb / 10.0);
        res.value = 290.0 * (nfLinear - 1.0);
        res.unit = "K";
        res.formula = "T = 290 x (10^(NF/10) - 1)";
        res.success = true;
        return res;
    }

    inline CalcResult antennaLength(double freqMhz, double velocityFactor) {
        CalcResult res;
        if (freqMhz <= 0.0 || velocityFactor <= 0.0 || velocityFactor > 1.0) {
            res.errorMsg = "Input tidak valid (VF 0-1)";
            return res;
        }
        double lambdaMeters = (299792458.0 / (freqMhz * 1e6)) * velocityFactor;
        res.value = lambdaMeters;
        res.unit = "m";
        res.formula = "lambda = (c / f) x VF";
        res.note = "Quarter-wave (lambda/4) = " + fmtNumber(lambdaMeters / 4.0) + " m\n" +
                   "Half-wave (lambda/2) = " + fmtNumber(lambdaMeters / 2.0) + " m";
        res.success = true;
        return res;
    }

} // namespace Vektorix::RFCalc