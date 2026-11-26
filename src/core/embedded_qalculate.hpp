#pragma once
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cstdint>
#include <bitset>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <stdexcept>

namespace Vektorix {

// 1. Bitwise & Embedded Number Systems Engine (HEX, BIN, OCT, DEC, Bit Shifts, Masks)
class EmbeddedBitwiseEngine {
public:
    enum class WordSize {
        U8,
        U16,
        U32,
        U64
    };

    static uint64_t maskForSize(WordSize ws) {
        switch (ws) {
            case WordSize::U8:  return 0xFFULL;
            case WordSize::U16: return 0xFFFFULL;
            case WordSize::U32: return 0xFFFFFFFFULL;
            case WordSize::U64: return 0xFFFFFFFFFFFFFFFFULL;
        }
        return 0xFFFFFFFFULL;
    }

    static std::string toHexString(uint64_t val, WordSize ws, bool prefix = true) {
        std::ostringstream oss;
        if (prefix) oss << "0x";
        val &= maskForSize(ws);
        int hexDigits = (ws == WordSize::U8) ? 2 : (ws == WordSize::U16) ? 4 : (ws == WordSize::U32) ? 8 : 16;
        oss << std::uppercase << std::hex << std::setfill('0') << std::setw(hexDigits) << val;
        return oss.str();
    }

    static std::string toBinaryString(uint64_t val, WordSize ws, bool group4 = true) {
        val &= maskForSize(ws);
        int bits = (ws == WordSize::U8) ? 8 : (ws == WordSize::U16) ? 16 : (ws == WordSize::U32) ? 32 : 64;
        std::string raw = std::bitset<64>(val).to_string().substr(64 - bits);
        if (!group4) return "0b" + raw;
        
        std::string formatted = "0b";
        for (int i = 0; i < bits; ++i) {
            if (i > 0 && i % 4 == 0) formatted += " ";
            formatted += raw[i];
        }
        return formatted;
    }

    static std::string toOctalString(uint64_t val, WordSize ws) {
        val &= maskForSize(ws);
        std::ostringstream oss;
        oss << "0o" << std::oct << val;
        return oss.str();
    }

    // Operasi Embedded Registers
    static uint64_t bitwiseAnd(uint64_t a, uint64_t b, WordSize ws) { return (a & b) & maskForSize(ws); }
    static uint64_t bitwiseOr(uint64_t a, uint64_t b, WordSize ws)  { return (a | b) & maskForSize(ws); }
    static uint64_t bitwiseXor(uint64_t a, uint64_t b, WordSize ws) { return (a ^ b) & maskForSize(ws); }
    static uint64_t bitwiseNot(uint64_t a, WordSize ws)             { return (~a) & maskForSize(ws); }
    static uint64_t shiftLeft(uint64_t a, int s, WordSize ws) {
        validateShift(s, ws);
        return (a << s) & maskForSize(ws);
    }
    static uint64_t shiftRight(uint64_t a, int s, WordSize ws) {
        validateShift(s, ws);
        return (a >> s) & maskForSize(ws);
    }
    static uint64_t setBit(uint64_t a, int bit, WordSize ws) {
        validateBit(bit, ws);
        return (a | (1ULL << bit)) & maskForSize(ws);
    }
    static uint64_t clearBit(uint64_t a, int bit, WordSize ws) {
        validateBit(bit, ws);
        return (a & ~(1ULL << bit)) & maskForSize(ws);
    }
    static uint64_t toggleBit(uint64_t a, int bit, WordSize ws) {
        validateBit(bit, ws);
        return (a ^ (1ULL << bit)) & maskForSize(ws);
    }

private:
    static int bitWidth(WordSize ws) {
        switch (ws) {
            case WordSize::U8:  return 8;
            case WordSize::U16: return 16;
            case WordSize::U32: return 32;
            case WordSize::U64: return 64;
        }
        throw std::invalid_argument("Ukuran word tidak valid");
    }

    static void validateShift(int shift, WordSize ws) {
        if (shift < 0 || shift >= bitWidth(ws))
            throw std::out_of_range("Posisi shift di luar rentang ukuran word");
    }

    static void validateBit(int bit, WordSize ws) {
        if (bit < 0 || bit >= bitWidth(ws))
            throw std::out_of_range("Posisi bit di luar rentang ukuran word");
    }
};

// 2. Qalculate-style Unit Conversion Engine (Electrical, Embedded, Physical)
struct UnitDefinition {
    std::string symbol;
    std::string name;
    std::string category;
    double toBaseFactor; // Dikali ini untuk menjadi basis SI
    double toBaseOffset = 0.0;
};

class UnitConversionEngine {
public:
    static std::vector<UnitDefinition> getUnits() {
        return {
            // Tegangan & Sinyal
            {"V",   "Volt",           "Voltage", 1.0},
            {"mV",  "Millivolt",      "Voltage", 1e-3},
            {"uV",  "Microvolt",      "Voltage", 1e-6},
            {"kV",  "Kilovolt",       "Voltage", 1e3},

            // Arus
            {"A",   "Ampere",         "Current", 1.0},
            {"mA",  "Milliampere",    "Current", 1e-3},
            {"uA",  "Microampere",    "Current", 1e-6},
            {"nA",  "Nanoampere",     "Current", 1e-9},

            // Resistansi
            {"Ohm", "Ohm",            "Resistance", 1.0},
            {"mOhm","Milliohm",       "Resistance", 1e-3},
            {"kOhm","Kilo-ohm",       "Resistance", 1e3},
            {"MOhm","Mega-ohm",       "Resistance", 1e6},

            // Kapasitansi
            {"F",   "Farad",          "Capacitance", 1.0},
            {"mF",  "Millifarad",     "Capacitance", 1e-3},
            {"uF",  "Microfarad",     "Capacitance", 1e-6},
            {"nF",  "Nanofarad",      "Capacitance", 1e-9},
            {"pF",  "Picofarad",      "Capacitance", 1e-12},

            // Induktansi
            {"H",   "Henry",          "Inductance", 1.0},
            {"mH",  "Millihenry",     "Inductance", 1e-3},
            {"uH",  "Microhenry",     "Inductance", 1e-6},
            {"nH",  "Nanohenry",      "Inductance", 1e-9},

            // Frekuensi
            {"Hz",  "Hertz",          "Frequency", 1.0},
            {"kHz", "Kilohertz",      "Frequency", 1e3},
            {"MHz", "Megahertz",      "Frequency", 1e6},
            {"GHz", "Gigahertz",      "Frequency", 1e9},

            // Waktu (Clock, Delay, Baud)
            {"s",   "Second",         "Time", 1.0},
            {"ms",  "Millisecond",    "Time", 1e-3},
            {"us",  "Microsecond",    "Time", 1e-6},
            {"ns",  "Nanosecond",     "Time", 1e-9},
            {"ps",  "Picosecond",     "Time", 1e-12},

            // Data / Memory Embedded
            {"B",   "Byte",           "Data", 1.0},
            {"KB",  "Kilobyte (SI)",  "Data", 1000.0},
            {"MB",  "Megabyte (SI)",  "Data", 1e6},
            {"GB",  "Gigabyte (SI)",  "Data", 1e9},
            {"bit", "Bit",            "Data", 0.125},

            // Sudut
            {"rad", "Radian",         "Angle", 1.0},
            {"deg", "Degree",         "Angle", 3.14159265358979323846 / 180.0},
            {"grad", "Gradian",       "Angle", 3.14159265358979323846 / 200.0},
            {"turn", "Turn",          "Angle", 2.0 * 3.14159265358979323846},

            // Panjang
            {"m",   "Meter",          "Length", 1.0},
            {"km",  "Kilometer",      "Length", 1e3},
            {"cm",  "Centimeter",     "Length", 1e-2},
            {"mm",  "Millimeter",     "Length", 1e-3},
            {"um",  "Micrometer",     "Length", 1e-6},
            {"mi",  "Mile",           "Length", 1609.344},
            {"yd",  "Yard",           "Length", 0.9144},
            {"ft",  "Foot",           "Length", 0.3048},
            {"in",  "Inch",           "Length", 0.0254},

            // Luas
            {"m2",  "Square meter",   "Area", 1.0},
            {"km2", "Square kilometer", "Area", 1e6},
            {"cm2", "Square centimeter", "Area", 1e-4},
            {"ha",  "Hectare",        "Area", 1e4},
            {"acre", "Acre",          "Area", 4046.8564224},

            // Volume
            {"m3",  "Cubic meter",    "Volume", 1.0},
            {"L",   "Liter",          "Volume", 1e-3},
            {"mL",  "Milliliter",     "Volume", 1e-6},
            {"galUS", "US gallon",     "Volume", 0.003785411784},

            // Massa
            {"kg",  "Kilogram",       "Mass", 1.0},
            {"g",   "Gram",           "Mass", 1e-3},
            {"mg",  "Milligram",      "Mass", 1e-6},
            {"tonne", "Metric tonne", "Mass", 1e3},
            {"lb",  "Pound",          "Mass", 0.45359237},
            {"oz",  "Ounce",          "Mass", 0.028349523125},

            // Waktu
            {"min", "Minute",         "Time", 60.0},
            {"h",   "Hour",           "Time", 3600.0},
            {"day", "Day",            "Time", 86400.0},

            // Kecepatan
            {"m/s", "Meter per second", "Speed", 1.0},
            {"km/h", "Kilometer per hour", "Speed", 1000.0 / 3600.0},
            {"mph", "Mile per hour",  "Speed", 0.44704},
            {"knot", "Knot",          "Speed", 0.514444444444},

            // Tekanan
            {"Pa",  "Pascal",         "Pressure", 1.0},
            {"kPa", "Kilopascal",     "Pressure", 1e3},
            {"MPa", "Megapascal",     "Pressure", 1e6},
            {"bar", "Bar",            "Pressure", 1e5},
            {"atm", "Atmosphere",     "Pressure", 101325.0},
            {"psi", "Pound per square inch", "Pressure", 6894.757293},

            // Energi
            {"J",   "Joule",          "Energy", 1.0},
            {"kJ",  "Kilojoule",      "Energy", 1e3},
            {"MJ",  "Megajoule",      "Energy", 1e6},
            {"cal", "Calorie",        "Energy", 4.184},
            {"kcal", "Kilocalorie",   "Energy", 4184.0},
            {"Wh",  "Watt-hour",      "Energy", 3600.0},
            {"kWh", "Kilowatt-hour",  "Energy", 3.6e6},
            {"eV",  "Electronvolt",   "Energy", 1.602176634e-19},

            // Gaya dan daya
            {"N",   "Newton",         "Force", 1.0},
            {"kN",  "Kilonewton",     "Force", 1e3},
            {"lbf", "Pound-force",    "Force", 4.4482216153},
            {"W",   "Watt",           "Power", 1.0},
            {"kW",  "Kilowatt",       "Power", 1e3},
            {"MW",  "Megawatt",      "Power", 1e6},
            {"hp",  "Horsepower",     "Power", 745.699871582},

            // Suhu, dengan skala basis Kelvin
            {"K",   "Kelvin",         "Temperature", 1.0, 0.0},
            {"degC", "Celsius",       "Temperature", 1.0, 273.15},
            {"degF", "Fahrenheit",    "Temperature", 5.0 / 9.0, 255.3722222222222},
            {"degR", "Rankine",       "Temperature", 5.0 / 9.0, 0.0},

            // Informasi digital (SI decimal and IEC binary prefixes)
            {"kB",  "Kilobyte",       "Data", 1000.0},
            {"KiB", "Kibibyte",       "Data", 1024.0},
            {"MiB", "Mebibyte",       "Data", 1024.0 * 1024.0},
            {"GiB", "Gibibyte",       "Data", 1024.0 * 1024.0 * 1024.0},

            // Besaran listrik yang umum digunakan
            {"C",   "Coulomb",        "Electric charge", 1.0},
            {"mC",  "Millicoulomb",   "Electric charge", 1e-3},
            {"uC",  "Microcoulomb",   "Electric charge", 1e-6},
            {"nC",  "Nanocoulomb",    "Electric charge", 1e-9},
            {"Ah",  "Ampere-hour",    "Electric charge", 3600.0},
            {"S",   "Siemens",         "Conductance", 1.0},
            {"mS",  "Millisiemens",   "Conductance", 1e-3},
            {"uS",  "Microsiemens",   "Conductance", 1e-6},
            {"V/m", "Volt per meter", "Electric field", 1.0},
            {"kV/m", "Kilovolt per meter", "Electric field", 1e3},

            // Cahaya
            {"lm",  "Lumen",          "Luminous flux", 1.0},
            {"klm", "Kilolumen",      "Luminous flux", 1e3},
            {"lx",  "Lux",            "Illuminance", 1.0},
            {"klx", "Kilolux",        "Illuminance", 1e3},
            {"cd",  "Candela",        "Luminous intensity", 1.0},
            {"mcd", "Millicandela",   "Luminous intensity", 1e-3},
            {"nit", "Nit",            "Luminance", 1.0},
            {"fL",  "Foot-lambert",   "Luminance", 3.4262591},

            // Magnetisme
            {"T",   "Tesla",          "Magnetic flux density", 1.0},
            {"mT",  "Millitesla",     "Magnetic flux density", 1e-3},
            {"uT",  "Microtesla",     "Magnetic flux density", 1e-6},
            {"G",   "Gauss",          "Magnetic flux density", 1e-4},
            {"Wb",  "Weber",          "Magnetic flux", 1.0},
            {"mWb", "Milliweber",     "Magnetic flux", 1e-3},
            {"Mx",  "Maxwell",        "Magnetic flux", 1e-8},

            // Aktivitas radioaktif dan dosis serap
            {"Bq",  "Becquerel",      "Radioactivity", 1.0},
            {"kBq", "Kilobecquerel",  "Radioactivity", 1e3},
            {"MBq", "Megabecquerel",  "Radioactivity", 1e6},
            {"Ci",  "Curie",          "Radioactivity", 3.7e10},
            {"mCi", "Millicurie",     "Radioactivity", 3.7e7},
            {"Gy",  "Gray",           "Absorbed dose", 1.0},
            {"mGy", "Milligray",      "Absorbed dose", 1e-3},
            {"rad", "Rad",            "Absorbed dose", 1e-2},
            {"Sv",  "Sievert",        "Equivalent dose", 1.0},
            {"mSv", "Millisievert",   "Equivalent dose", 1e-3},
            {"rem", "Rem",            "Equivalent dose", 1e-2},

            // Rasio dan jumlah zat
            {"ratio", "Ratio",        "Ratio", 1.0},
            {"percent", "Percent",    "Ratio", 1e-2},
            {"ppm", "Parts per million", "Ratio", 1e-6},
            {"ppb", "Parts per billion", "Ratio", 1e-9},
            {"mol", "Mole",           "Amount of substance", 1.0},
            {"mmol", "Millimole",     "Amount of substance", 1e-3},
            {"umol", "Micromole",     "Amount of substance", 1e-6},
            {"kmol", "Kilomole",      "Amount of substance", 1e3},

            // Tipografi, setara panjang fisik
            {"pt",  "Point",          "Length", 0.0254 / 72.0},
            {"pica", "Pica",          "Length", 0.0254 / 6.0},
            {"twip", "Twip",          "Length", 0.0254 / 1440.0}
        };
    }

    static bool convert(double val, const std::string& fromUnit, const std::string& toUnit, double& outResult) {
        if (!std::isfinite(val)) return false;
        auto units = getUnits();
        const UnitDefinition* uFrom = nullptr;
        const UnitDefinition* uTo = nullptr;

        for (const auto& from : units) {
            if (from.symbol != fromUnit) continue;
            for (const auto& to : units) {
                if (to.symbol == toUnit && from.category == to.category) {
                    uFrom = &from;
                    uTo = &to;
                    break;
                }
            }
            if (uFrom) break;
        }

        if (!uFrom || !uTo) return false;

        double baseValue = val * uFrom->toBaseFactor + uFrom->toBaseOffset;
        const double converted = (baseValue - uTo->toBaseOffset) / uTo->toBaseFactor;
        if (!std::isfinite(converted)) return false;
        outResult = converted;
        return true;
    }
};

// 3. Embedded System Helper: Baud Rate, Timer Prescaler, ADC/DAC & Decibel
class EmbeddedCalculators {
public:
    // Timer Period: T = (Prescaler + 1) * (Period + 1) / F_CLK
    static double timerFrequency(double fclkHz, uint32_t prescaler, uint32_t period) {
        double denom = (double)(prescaler + 1) * (double)(period + 1);
        if (denom <= 0.0) return 0.0;
        return fclkHz / denom;
    }

    // ADC Quantization: Voltage = (ADC_VAL / (2^bits - 1)) * VREF
    static double adcToVoltage(uint32_t adcVal, int bits, double vref) {
        uint64_t maxVal = (1ULL << bits) - 1;
        if (maxVal == 0) return 0.0;
        return ((double)adcVal / (double)maxVal) * vref;
    }

    static uint32_t voltageToAdc(double vIn, int bits, double vref) {
        if (vref <= 0.0) return 0;
        uint64_t maxVal = (1ULL << bits) - 1;
        double ratio = std::clamp(vIn / vref, 0.0, 1.0);
        return (uint32_t)std::round(ratio * maxVal);
    }

    // dBm <-> Milliwatt: P(mW) = 10^(dBm / 10), dBm = 10 * log10(P_mW)
    static double dBmToMilliwatt(double dBm) {
        return std::pow(10.0, dBm / 10.0);
    }

    static double milliwattTodBm(double mW) {
        if (mW <= 0.0) return -100.0;
        return 10.0 * std::log10(mW);
    }

};

// 3. IEEE-754 / Embedded calculators
namespace EmbeddedCalc {

    using ElectricalCalc::CalcResult;

    inline CalcResult ieee754FloatToHex(float value) {
        CalcResult res;
        uint32_t rawBits = 0;
        std::memcpy(&rawBits, &value, sizeof(rawBits));
        std::ostringstream oss;
        oss << "0x" << std::uppercase << std::hex << std::setfill('0')
            << std::setw(8) << rawBits;
        res.value = static_cast<double>(rawBits);
        res.unit = "Hex";
        res.formula = "IEEE-754 Float32 Raw Bits";
        res.note = "Nilai float: " + ElectricalCalc::fmtNumber(value) + "\n" +
                   "Hex Raw: " + oss.str() + "\n" +
                   "Gunakan hex ini untuk debugging protokol Modbus/CAN.";
        res.showEngineering = false;
        res.success = true;
        return res;
    }

    inline CalcResult twosComplement(int64_t signedVal, int wordSize) {
        CalcResult res;
        int bits = 32;
        if (wordSize == 8) bits = 8;
        else if (wordSize == 16) bits = 16;
        else if (wordSize == 64) bits = 64;
        uint64_t mask = (bits == 64) ? ~0ULL : ((1ULL << bits) - 1ULL);
        uint64_t rawBits = static_cast<uint64_t>(signedVal) & mask;
        std::ostringstream oss;
        oss << "0x" << std::uppercase << std::hex << std::setfill('0')
            << std::setw(bits / 4) << rawBits;
        res.value = static_cast<double>(rawBits);
        res.unit = "Raw";
        res.formula = "Raw = Signed & ((2^N) - 1)";
        res.note = "Signed " + std::to_string(signedVal) + " -> raw " + oss.str() +
                   "\nWord size: " + std::to_string(bits) + "-bit";
        res.showEngineering = false;
        res.success = true;
        return res;
    }

    inline CalcResult uartBaudRate(double fClkHz, double targetBaud) {
        CalcResult res;
        if (fClkHz <= 0.0 || targetBaud <= 0.0) {
            res.errorMsg = "Input harus > 0";
            return res;
        }
        double usartDiv = fClkHz * 1000.0 / (16.0 * targetBaud);
        uint32_t mantissa = static_cast<uint32_t>(usartDiv);
        uint32_t fraction = static_cast<uint32_t>(std::round((usartDiv - mantissa) * 16.0));
        if (fraction >= 16) { mantissa++; fraction = 0; }
        uint32_t brr = (mantissa << 4) | (fraction & 0xF);
        double actualBaud = fClkHz * 1000.0 / (16.0 * (mantissa + (fraction / 16.0)));
        double errorPct = std::abs((actualBaud - targetBaud) / targetBaud) * 100.0;

        res.value = static_cast<double>(brr);
        res.unit = "BRR";
        res.formula = "USARTDIV = F_clk / (16 x Baud), BRR = (Mantissa << 4) | Fraction";
        res.note = "Target Baud: " + ElectricalCalc::fmtNumber(targetBaud) + "\n" +
                   "Actual Baud: " + ElectricalCalc::fmtNumber(actualBaud) + "\n" +
                   "Error: " + ElectricalCalc::fmtNumber(errorPct) + " %";
        if (errorPct > 2.5) {
            res.note += "\nPERINGATAN: Error > 2.5%. Risiko framing error pada UART!";
        }
        res.showEngineering = false;
        res.success = true;
        return res;
    }

} // namespace EmbeddedCalc
} // namespace Vektorix
