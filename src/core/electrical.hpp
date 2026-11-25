#pragma once
#include <complex>
#include <cmath>
#include <string>
#include <sstream>
#include <iomanip>
#include <vector>
#include <numbers>

namespace Vektorix {

struct ComplexPhasor {
    std::complex<double> z;

    ComplexPhasor() : z(0.0, 0.0) {}
    ComplexPhasor(double r, double i) : z(r, i) {}
    ComplexPhasor(const std::complex<double>& c) : z(c) {}

    static ComplexPhasor fromPolar(double magnitude, double phaseDeg) {
        double rad = phaseDeg * (3.14159265358979323846 / 180.0);
        return ComplexPhasor(magnitude * std::cos(rad), magnitude * std::sin(rad));
    }

    double real() const { return z.real(); }
    double imag() const { return z.imag(); }
    double magnitude() const { return std::abs(z); }
    double phaseRad() const { return std::arg(z); }
    double phaseDeg() const { return std::arg(z) * (180.0 / 3.14159265358979323846); }

    ComplexPhasor operator+(const ComplexPhasor& o) const { return ComplexPhasor(z + o.z); }
    ComplexPhasor operator-(const ComplexPhasor& o) const { return ComplexPhasor(z - o.z); }
    ComplexPhasor operator*(const ComplexPhasor& o) const { return ComplexPhasor(z * o.z); }
    ComplexPhasor operator/(const ComplexPhasor& o) const { return ComplexPhasor(z / o.z); }

    // Z1 || Z2 = (Z1 * Z2) / (Z1 + Z2)
    static ComplexPhasor parallel(const ComplexPhasor& z1, const ComplexPhasor& z2) {
        std::complex<double> denom = z1.z + z2.z;
        if (std::abs(denom) < 1e-15) return ComplexPhasor(0.0, 0.0);
        return ComplexPhasor((z1.z * z2.z) / denom);
    }

    std::string toRectString(int precision = 4) const {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision);
        oss << z.real();
        if (z.imag() >= 0) oss << " + " << z.imag() << "j";
        else oss << " - " << -z.imag() << "j";
        return oss.str();
    }

    std::string toPolarString(int precision = 4) const {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision);
        oss << magnitude() << " < " << phaseDeg() << " deg";
        return oss.str();
    }
};

class ElectricalEngine {
public:
    // Konstanta Fisika dan Elektro
    static constexpr double EPSILON_0 = 8.8541878128e-12; // F/m
    static constexpr double MU_0      = 1.25663706212e-6;  // H/m
    static constexpr double Q_E       = 1.602176634e-19;   // Coulomb
    static constexpr double H_PLANCK  = 6.62607015e-34;    // J*s
    static constexpr double H_BAR     = 1.054571817e-34;   // J*s
    static constexpr double K_B       = 1.380649e-23;      // J/K
    static constexpr double C_LIGHT   = 299792458.0;       // m/s
    static constexpr double MASS_ELECTRON = 9.1093837015e-31;  // kg (massa elektron)
    static constexpr double MASS_PROTON   = 1.67262192369e-27;  // kg (massa proton)

    // Reaktansi & Impedansi
    static double inductiveReactance(double freqHz, double L_Henry) {
        return 2.0 * 3.14159265358979323846 * freqHz * L_Henry;
    }

    static double capacitiveReactance(double freqHz, double C_Farad) {
        if (freqHz <= 0.0 || C_Farad <= 0.0) return 0.0;
        return 1.0 / (2.0 * 3.14159265358979323846 * freqHz * C_Farad);
    }

    // Resonansi RLC Seri/Paralel: f0 = 1 / (2 * pi * sqrt(L * C))
    struct ResonanceResult {
        double f0 = 0.0;       // Hz
        double omega0 = 0.0;   // rad/s
        double Q = 0.0;        // Quality factor
        double bandwidth = 0.0;// Hz
    };

    static ResonanceResult rlcResonance(double R, double L, double C) {
        ResonanceResult res;
        if (L <= 0.0 || C <= 0.0) return res;
        res.omega0 = 1.0 / std::sqrt(L * C);
        res.f0 = res.omega0 / (2.0 * 3.14159265358979323846);
        if (R > 0.0) {
            res.Q = (res.omega0 * L) / R;
            res.bandwidth = res.f0 / res.Q;
        }
        return res;
    }

    // Analisis Daya AC (Single Phase)
    struct ACPowerResult {
        double realPower = 0.0;     // P (Watt)
        double reactivePower = 0.0; // Q (VAR)
        double apparentPower = 0.0; // S (VA)
        double powerFactor = 0.0;   // cos(phi)
        bool isLagging = true;      // Induktif (lagging) atau Kapasitif (leading)
    };

    static ACPowerResult calculateACPower(double Vrms, double Irms, double phaseDiffDeg) {
        ACPowerResult res;
        double rad = phaseDiffDeg * (3.14159265358979323846 / 180.0);
        res.apparentPower = Vrms * Irms;
        res.realPower = res.apparentPower * std::cos(rad);
        res.reactivePower = res.apparentPower * std::sin(rad);
        res.powerFactor = std::abs(std::cos(rad));
        res.isLagging = (phaseDiffDeg >= 0.0);
        return res;
    }

    // Konversi Wye (Y) ke Delta (Delta)
    // R_A = (R1*R2 + R2*R3 + R3*R1)/R1, dst
    struct DeltaWyeResult {
        double r1 = 0.0, r2 = 0.0, r3 = 0.0; // Wye
        double ra = 0.0, rb = 0.0, rc = 0.0; // Delta
    };

    static DeltaWyeResult wyeToDelta(double r1, double r2, double r3) {
        DeltaWyeResult res;
        res.r1 = r1; res.r2 = r2; res.r3 = r3;
        double num = r1 * r2 + r2 * r3 + r3 * r1;
        if (r1 > 0) res.ra = num / r1;
        if (r2 > 0) res.rb = num / r2;
        if (r3 > 0) res.rc = num / r3;
        return res;
    }

    static DeltaWyeResult deltaToWye(double ra, double rb, double rc) {
        DeltaWyeResult res;
        res.ra = ra; res.rb = rb; res.rc = rc;
        double denom = ra + rb + rc;
        if (denom > 0) {
            res.r1 = (rb * rc) / denom;
            res.r2 = (ra * rc) / denom;
            res.r3 = (ra * rb) / denom;
        }
        return res;
    }

    // Helper format Engineering Notation (Prefix SI)
    static std::string toEngineeringString(double val, const std::string& unit = "") {
        if (val == 0.0) return "0 " + unit;
        if (!std::isfinite(val)) return "NaN";

        const char* prefixes[] = {"f", "p", "n", "u", "m", "", "k", "M", "G", "T"};
        int exp3 = 0;
        double absVal = std::abs(val);

        if (absVal >= 1.0) {
            while (absVal >= 1000.0 && exp3 < 4) {
                absVal /= 1000.0;
                exp3++;
            }
        } else {
            while (absVal < 1.0 && exp3 > -5) {
                absVal *= 1000.0;
                exp3--;
            }
        }

        int index = exp3 + 5;
        if (index < 0) index = 0;
        if (index > 9) index = 9;

        double scaled = val / std::pow(10.0, exp3 * 3);
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(3) << scaled << " " << prefixes[index] << unit;
        return oss.str();
    }
};

} // namespace Vektorix
