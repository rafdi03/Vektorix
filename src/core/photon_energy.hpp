#pragma once

#include "ast.hpp"

#include <cmath>

namespace Vektorix {

class PhotonEnergyEngine {
public:
    static SolveResult energyInElectronVolts(double wavelengthNanometers) {
        SolveResult result;
        if (!std::isfinite(wavelengthNanometers) || wavelengthNanometers <= 0.0) {
            result.success = false;
            result.errorMessage = "Wavelength must be positive and finite.";
            return result;
        }
        constexpr double planck = 6.62607015e-34;
        constexpr double lightSpeed = 2.99792458e8;
        constexpr double elementaryCharge = 1.602176634e-19;
        const double wavelengthMeters = wavelengthNanometers * 1e-9;
        result.finalValue = planck * lightSpeed /
                            (wavelengthMeters * elementaryCharge);
        if (!std::isfinite(result.finalValue)) {
            result.success = false;
            result.errorMessage = "Photon energy out of real number range.";
            return result;
        }
        result.success = true;
        result.steps.push_back("E = h c / lambda");
        result.steps.push_back("Photon energy = " + std::to_string(result.finalValue) + " eV");
        return result;
    }
};

} // namespace Vektorix
