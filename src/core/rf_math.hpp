#pragma once
#include <cmath>
#include <string>
#include "calc_result.hpp"

namespace Vektorix::RFCalc {

    inline CalcResult fspl(double distanceKm, double frequencyMhz) {
        CalcResult res;
        if (distanceKm <= 0.0 || frequencyMhz <= 0.0) {
            res.errorMsg = "Distance and frequency must be > 0";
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
            res.errorMsg = "VSWR minimum 1.0";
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
            res.errorMsg = "Invalid input (VF 0-1)";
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

    // --- Telecom Systems ---

    // OFDM Parameters: SCS, symbol duration, CP length
    inline CalcResult ofdmParams(double bandwidthMhz, double fftSize, double cpRatio) {
        CalcResult res;
        if (bandwidthMhz <= 0 || fftSize < 1 || cpRatio < 0 || cpRatio > 1) {
            res.errorMsg = "BW>0, FFT>=1, CP ratio 0-1";
            return res;
        }
        double scsMhz = bandwidthMhz / fftSize;
        double scsKhz = scsMhz * 1000.0;
        double tSymbolUs = 1.0 / scsMhz; // microseconds
        double cpLengthUs = cpRatio * tSymbolUs;
        double totalSymbolUs = tSymbolUs * (1.0 + cpRatio);

        res.value = scsKhz;
        res.unit = "kHz";
        res.formula = "SCS = BW / N_FFT, T_sym = 1/SCS, CP = ratio x T_sym";
        res.note = "SCS = " + fmtNumber(scsKhz, 6) + " kHz\\n"
                 + "T_symbol = " + fmtNumber(tSymbolUs, 6) + " us\\n"
                 + "CP length = " + fmtNumber(cpLengthUs, 6) + " us\\n"
                 + "Total symbol = " + fmtNumber(totalSymbolUs, 6) + " us";
        res.success = true;
        return res;
    }

    // GSM TDMA Time Slot
    inline CalcResult gsmTimeSlot(double slotDurationMs, double guardPeriodUs, double bitsPerSlot) {
        CalcResult res;
        if (slotDurationMs <= 0 || guardPeriodUs < 0 || bitsPerSlot <= 0) {
            res.errorMsg = "Slot duration > 0, bits > 0";
            return res;
        }
        double effectiveMs = slotDurationMs - guardPeriodUs / 1000.0;
        if (effectiveMs <= 0) { res.errorMsg = "Guard period >= slot duration"; return res; }
        double bitRateKbps = bitsPerSlot / effectiveMs; // kbps

        res.value = bitRateKbps;
        res.unit = "kbps";
        res.formula = "Bit rate = Bits_per_slot / (T_slot - T_guard)";
        res.note = "Slot duration = " + fmtNumber(slotDurationMs, 6) + " ms\\n"
                 + "Guard period = " + fmtNumber(guardPeriodUs, 6) + " us\\n"
                 + "Effective data time = " + fmtNumber(effectiveMs, 6) + " ms";
        res.success = true;
        return res;
    }

    // FDMA Channel Capacity
    inline CalcResult fdmaCapacity(double totalBwKhz, double channelSpacingKhz, double guardBandKhz) {
        CalcResult res;
        if (totalBwKhz <= 0 || channelSpacingKhz <= 0 || guardBandKhz < 0) {
            res.errorMsg = "BW > 0, spacing > 0, guard >= 0";
            return res;
        }
        double available = totalBwKhz - guardBandKhz;
        double perChannel = channelSpacingKhz + guardBandKhz;
        if (perChannel <= 0 || available <= 0) { res.errorMsg = "Invalid parameters"; return res; }
        double channels = std::floor(available / perChannel);

        res.value = channels;
        res.unit = "channels";
        res.formula = "N = (BW_total - Guard) / (Spacing + Guard)";
        res.note = "Available BW = " + fmtNumber(available, 6) + " kHz\\n"
                 + "Per channel = " + fmtNumber(perChannel, 6) + " kHz\\n"
                 + "Utilization = " + fmtNumber(channels * perChannel / totalBwKhz * 100.0, 4) + " %";
        res.showEngineering = false;
        res.success = true;
        return res;
    }

    // --- Signal Processing (FFT) ---

    // FFT Parameters: resolution, Nyquist, operations
    inline CalcResult fftParameters(double samplingRateKhz, int fftSize) {
        CalcResult res;
        if (samplingRateKhz <= 0 || fftSize < 2) {
            res.errorMsg = "Fs > 0, FFT size >= 2";
            return res;
        }
        // Validate power of 2
        int n = fftSize;
        while (n > 1 && n % 2 == 0) n /= 2;
        if (n != 1) { res.errorMsg = "FFT size must be power of 2"; return res; }

        double fsHz = samplingRateKhz * 1000.0;
        double resolution = fsHz / fftSize;
        double nyquist = fsHz / 2.0;
        double operations = (double)fftSize * std::log2((double)fftSize);

        res.value = resolution;
        res.unit = "Hz";
        res.formula = "df = Fs / N,  Nyquist = Fs / 2,  ops = N x log2(N)";
        res.note = "Freq resolution = " + fmtNumber(resolution, 6) + " Hz\\n"
                 + "Nyquist freq = " + fmtNumber(nyquist, 6) + " Hz\\n"
                 + "FFT operations = " + fmtNumber(operations, 6) + "\\n"
                 + "Freq bins = " + std::to_string(fftSize / 2 + 1);
        res.success = true;
        return res;
    }

    // --- EMC & Shielding ---

    // Shielding Effectiveness (plane wave, far field approximation)
    // SE (dB) ≈ 20*log10(f_MHz * t_mm) + 20*log10(sigma_r) + 168
    inline CalcResult shieldingEffectiveness(double freqMhz, double thicknessMm, double sigmaRel) {
        CalcResult res;
        if (freqMhz <= 0 || thicknessMm <= 0 || sigmaRel <= 0) {
            res.errorMsg = "f > 0, t > 0, sigma_rel > 0";
            return res;
        }
        double se = 20.0 * std::log10(freqMhz * thicknessMm) + 20.0 * std::log10(sigmaRel) + 168.0;
        if (se < 0) se = 0; // floor at 0

        res.value = se;
        res.unit = "dB";
        res.formula = "SE ≈ 20log(f_MHz x t_mm) + 20log(sigma_rel) + 168 (plane wave)";
        res.note = std::string("Approx. far-field plane-wave shielding.\n") +
                   "Copper sigma_rel = 1.0, Aluminum = 0.61, Steel = 0.17.\n" +
                   "For near-field, use Schelkunoff formula separately.";
        res.success = true;
        return res;
    }

    // Radiated Emission (Loop Antenna) - FCC/CISPR pre-compliance
    // E (uV/m) = 263e-16 * (f^2 * A * I) / r
    // f in MHz, A in cm^2, I in mA, r in meters
    inline CalcResult radiatedEmission(double freqMhz, double loopAreaCm2, double currentMa, double distanceM) {
        CalcResult res;
        if (freqMhz <= 0 || loopAreaCm2 <= 0 || currentMa <= 0 || distanceM <= 0) {
            res.errorMsg = "All inputs must be > 0";
            return res;
        }
        double eUvM = 263e-16 * (freqMhz * freqMhz * loopAreaCm2 * currentMa) / distanceM;

        res.value = eUvM;
        res.unit = "uV/m";
        res.formula = "E = 263e-16 x f^2 x A x I / r  (f MHz, A cm2, I mA, r m)";
        res.note = "Estimasi medan E pada jarak " + fmtNumber(distanceM, 4) + " m.\\n"
                 + "CISPR/FCC limit biasanya ~40-50 dBuV/m pada 3m/10m.";
        res.success = true;
        return res;
    }

    // Crosstalk (Near-End) estimation
    // NEXT (dB) ≈ -20*log10( (Cm/Cself) * (tr/2t) ) for microstrip
    // Simplified: NEXT ≈ 20*log10( (spacing/height) * (trise/tdelay) )
    inline CalcResult crosstalkNext(double spacingMm, double heightMm, double riseTimeNs, double propDelayNs) {
        CalcResult res;
        if (spacingMm <= 0 || heightMm <= 0 || riseTimeNs <= 0 || propDelayNs <= 0) {
            res.errorMsg = "All inputs must be > 0";
            return res;
        }
        double sH = spacingMm / heightMm;
        double ratio = riseTimeNs / (2.0 * propDelayNs);
        if (ratio > 1.0) ratio = 1.0; // clamp
        double nextDb = -20.0 * std::log10(sH * ratio + 1e-12);

        res.value = nextDb;
        res.unit = "dB";
        res.formula = "NEXT ≈ -20log(s/h x tr/(2 x t_pd))";
        res.note = "s/h = " + fmtNumber(sH, 4) + "\\n"
                 + "tr/(2 x t_pd) = " + fmtNumber(ratio, 4) + "\\n"
                 + "Semakin besar (less negatif) = crosstalk more parah.";
        res.success = true;
        return res;
    }

} // namespace Vektorix::RFCalc
