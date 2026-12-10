// This file is part of Noteahead.
// Copyright (C) 2026 Jussi Lind <jussi.lind@iki.fi>
//
// Noteahead is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// Noteahead is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Noteahead. If not, see <http://www.gnu.org/licenses/>.

#include "magic_master_calibrator.hpp"

#include "../../../domain/dsp/linkwitz_riley_crossover.hpp"
#include "../../../domain/utility/loudness_analyzer.hpp"
#include "../../../domain/utility/spectrum_analyzer.hpp"
#include "magic_master.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <future>

namespace noteahead {

namespace {

LoudnessAnalyzer::Result measureLoudness(std::span<const float> interleavedStereo, double sr)
{
    LoudnessAnalyzer inputLoudness { sr };
    inputLoudness.process(interleavedStereo.data(), interleavedStereo.size());
    return inputLoudness.calculate();
}

SpectrumAnalyzer::Result measureSpectrum(std::span<const float> interleavedStereo, double sr)
{
    SpectrumAnalyzer spectrum { sr, 2 };
    spectrum.process(interleavedStereo.data(), interleavedStereo.size());
    return spectrum.calculate();
}

std::array<double, 3> computeMultibandRefRmsDb(std::span<const float> interleavedStereo, double sr, const SongContext & ctx)
{
    const double bpm { ctx.hasSongData ? std::clamp(ctx.bpm, 40.0, 300.0) : 128.0 };
    const double lowMidHz { ctx.hasSubOr808 ? 125.0 : (bpm >= 145.0 ? 150.0 : 140.0) };
    const double midHighHz { ctx.hasBrightOrFmSynths ? 2800.0 : 3000.0 };

    LinkwitzRileyCrossover lowSplitL;
    LinkwitzRileyCrossover highSplitL;
    LinkwitzRileyCrossover lowAllPassL;
    LinkwitzRileyCrossover lowSplitR;
    LinkwitzRileyCrossover highSplitR;
    LinkwitzRileyCrossover lowAllPassR;
    for (auto * flt : { &lowSplitL, &highSplitL, &lowAllPassL, &lowSplitR, &highSplitR, &lowAllPassR }) {
        flt->setSampleRate(sr);
    }
    lowSplitL.setCutoff(lowMidHz);
    lowAllPassL.setCutoff(midHighHz);
    highSplitL.setCutoff(midHighHz);
    lowSplitR.setCutoff(lowMidHz);
    lowAllPassR.setCutoff(midHighHz);
    highSplitR.setCutoff(midHighHz);

    std::array<double, 3> powerSum {};
    std::array<size_t, 3> activeCount {};
    const size_t totalFrames { interleavedStereo.size() / 2 };

    for (size_t i = 0; i < totalFrames; i++) {
        const double l { static_cast<double>(interleavedStereo[i * 2]) };
        const double r { static_cast<double>(interleavedStereo[i * 2 + 1]) };

        double lowL { 0.0 };
        double midHighL { 0.0 };
        double midL { 0.0 };
        double highL { 0.0 };
        lowSplitL.process(l, lowL, midHighL);
        lowL = lowAllPassL.processAllPass(lowL);
        highSplitL.process(midHighL, midL, highL);

        double lowR { 0.0 };
        double midHighR { 0.0 };
        double midR { 0.0 };
        double highR { 0.0 };
        lowSplitR.process(r, lowR, midHighR);
        lowR = lowAllPassR.processAllPass(lowR);
        highSplitR.process(midHighR, midR, highR);

        const std::array<double, 3> e {
            0.5 * (lowL * lowL + lowR * lowR),
            0.5 * (midL * midL + midR * midR),
            0.5 * (highL * highL + highR * highR),
        };
        for (size_t b = 0; b < 3; b++) {
            if (e[b] > 3.16e-5) { // > -45 dBFS gated active RMS
                powerSum[b] += e[b];
                activeCount[b]++;
            }
        }
    }

    std::array<double, 3> refDb { -18.0, -18.0, -20.0 };
    for (size_t b = 0; b < 3; b++) {
        if (activeCount[b] > 0) {
            const double meanPow { powerSum[b] / static_cast<double>(activeCount[b]) };
            refDb[b] = std::clamp(10.0 * std::log10(std::max(1.0e-10, meanPow)), -36.0, -6.0);
        }
    }
    return refDb;
}

double computeCalibratedSubDb(const SpectrumAnalyzer::Result & specResult, double activeSubHpfHz)
{
    const double minSubHz { std::max(30.0, activeSubHpfHz) };
    constexpr double MaxSubHz { 55.0 };

    double powerSum { 0.0 };
    size_t count { 0 };
    for (const auto & band : specResult.bands) {
        if (band.centerHz >= minSubHz && band.centerHz <= MaxSubHz) {
            powerSum += std::pow(10.0, static_cast<double>(band.levelDb) / 10.0);
            count++;
        }
    }
    if (count == 0) {
        return static_cast<double>(specResult.subDb);
    }
    return 10.0 * std::log10(std::max(1.0e-12, powerSum / static_cast<double>(count)));
}

} // namespace

MasterCalibration MagicMasterCalibrator::calibrate(const MagicMaster & source, std::span<const float> interleavedStereo, uint32_t sampleRate)
{
    MasterCalibration result {};
    const size_t totalFrames { interleavedStereo.size() / 2 };
    if (totalFrames == 0 || sampleRate == 0) {
        return result;
    }

    const double sr { static_cast<double>(sampleRate) };
    const SongContext ctx { source.songContext() };
    const bool runParallel { totalFrames >= static_cast<size_t>(sampleRate) * 5 };

    LoudnessAnalyzer::Result inputStats {};
    SpectrumAnalyzer::Result specResult {};
    std::array<double, 3> mbRefDb { -18.0, -18.0, -20.0 };

    if (runParallel) {
        auto specFuture { std::async(std::launch::async, measureSpectrum, interleavedStereo, sr) };
        auto mbFuture { std::async(std::launch::async, computeMultibandRefRmsDb, interleavedStereo, sr, ctx) };
        inputStats = measureLoudness(interleavedStereo, sr);
        // Always join both background tasks before inspecting results or returning on silent audio.
        specResult = specFuture.get();
        mbRefDb = mbFuture.get();
        result.measuredInputLufs = static_cast<double>(inputStats.integratedLoudness);
        if (result.measuredInputLufs <= -60.0) {
            // Silence or near-silence: leave calibration invalid so live mode stays active safely
            return result;
        }
    } else {
        inputStats = measureLoudness(interleavedStereo, sr);
        result.measuredInputLufs = static_cast<double>(inputStats.integratedLoudness);
        if (result.measuredInputLufs <= -60.0) {
            // Silence or near-silence: leave calibration invalid so live mode stays active safely
            return result;
        }
        specResult = measureSpectrum(interleavedStereo, sr);
        mbRefDb = computeMultibandRefRmsDb(interleavedStereo, sr, ctx);
    }

    double peakLin { 0.0 };
    for (const float s : interleavedStereo) {
        peakLin = std::max(peakLin, std::abs(static_cast<double>(s)));
    }
    result.measuredInputPeakDb = peakLin > 1.0e-10 ? 20.0 * std::log10(peakLin) : -70.0;
    const double rawTrimDb { MagicMaster::TargetCalibratedInputLufs - result.measuredInputLufs };
    const double peakCapDb { MagicMaster::CalibratedInputPeakCapDb - result.measuredInputPeakDb };
    const double clampedTrimDb { std::clamp(std::min(rawTrimDb, peakCapDb), -MagicMaster::MaxInputGainDb, MagicMaster::MaxInputGainDb) };
    result.recommendedInputTrimDb = std::round(clampedTrimDb * 10.0) / 10.0;

    if (specResult.isValid) {
        result.hasMeasuredSpectrum = true;
        result.measuredBandRelDb = {
            computeCalibratedSubDb(specResult, MagicMaster::computeSubHpfHz(ctx)),
            static_cast<double>(specResult.bassDb),
            static_cast<double>(specResult.lowMidDb),
            static_cast<double>(specResult.midDb),
            static_cast<double>(specResult.upperMidDb),
            static_cast<double>(specResult.highDb),
            static_cast<double>(specResult.airDb),
        };
        result.autoEqBandDb = MagicMaster::computeAutoEqGains(result.measuredBandRelDb, source.eqProfile(), ctx, MagicMaster::CalibratedEqSlope, source.eqStrength());
    }
    result.multibandRefRmsDb = mbRefDb;
    result.valid = true;
    return result;
}

} // namespace noteahead
