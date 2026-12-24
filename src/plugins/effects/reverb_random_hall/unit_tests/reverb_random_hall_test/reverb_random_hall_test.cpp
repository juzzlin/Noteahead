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

#include "reverb_random_hall_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/svf_filter.hpp"
#include "../../reverb_random_hall.hpp"
#include "../../reverb_random_hall_keys.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <random>
#include <vector>

namespace noteahead {

namespace {

namespace C = Constants::NahdXml;

void setParam(ReverbRandomHall & effect, const QString & key, float value)
{
    if (const auto p { effect.parameter(key.toStdString()) }; p) {
        p->get().update(value);
    }
    effect.sync();
}

std::vector<double> renderWet(ReverbRandomHall & effect, std::vector<double> stereo, double rate)
{
    const auto frames { static_cast<uint32_t>(stereo.size() / 2) };
    AudioContext context { std::span(stereo.data(), stereo.size()), frames, static_cast<uint32_t>(rate) };
    effect.processBlock(context);
    return stereo;
}

std::vector<double> impulseInput(size_t frames)
{
    std::vector<double> stereo(frames * 2, 0.0);
    stereo[0] = 0.5;
    stereo[1] = 0.5;
    return stereo;
}

std::vector<double> noiseInput(size_t frames, double amplitude, uint32_t seed)
{
    std::mt19937 rng { seed };
    std::normal_distribution<double> dist { 0.0, amplitude };
    std::vector<double> stereo(frames * 2, 0.0);
    for (auto & s : stereo) {
        s = dist(rng);
    }
    return stereo;
}

double energyOf(const std::vector<double> & stereo, size_t fromFrame, size_t toFrame)
{
    double sum { 0.0 };
    const size_t end { std::min(stereo.size() / 2, toFrame) };
    for (size_t f = fromFrame; f < end; f++) {
        sum += stereo[f * 2] * stereo[f * 2] + stereo[f * 2 + 1] * stereo[f * 2 + 1];
    }
    return sum;
}

double filteredBandEnergy(const std::vector<double> & stereo, double freqHz, bool highPass, double rate, size_t fromFrame)
{
    SvfFilter filtL;
    SvfFilter filtR;
    if (highPass) {
        filtL.calculateLowCut(freqHz, rate, 0.7071);
        filtR.calculateLowCut(freqHz, rate, 0.7071);
    } else {
        filtL.calculateHighCut(freqHz, rate, 0.7071);
        filtR.calculateHighCut(freqHz, rate, 0.7071);
    }
    double sum { 0.0 };
    const size_t frames { stereo.size() / 2 };
    for (size_t f = 0; f < frames; f++) {
        const double l { filtL.process(stereo[f * 2]) };
        const double r { filtR.process(stereo[f * 2 + 1]) };
        if (f >= fromFrame) {
            sum += l * l + r * r;
        }
    }
    return sum;
}

} // namespace

void ReverbRandomHallTest::test_impulseAndDecay_shouldScaleWithRt60AndSettleCleanly()
{
    constexpr double Rate { 48000.0 };
    ReverbRandomHall shortHall;
    ReverbRandomHall longHall;
    shortHall.setSampleRate(Rate);
    longHall.setSampleRate(Rate);
    setParam(shortHall, C::xmlKeyPreDelay(), 0.0f);
    setParam(longHall, C::xmlKeyPreDelay(), 0.0f);
    setParam(shortHall, C::xmlKeyDecay(), ReverbRandomHall::decayPosition(0.45));
    setParam(longHall, C::xmlKeyDecay(), ReverbRandomHall::decayPosition(5.0));

    const auto outShort { renderWet(shortHall, impulseInput(48000), Rate) };
    const auto outLong { renderWet(longHall, impulseInput(48000), Rate) };

    for (double s : outLong) {
        QVERIFY(std::isfinite(s));
        QVERIFY(std::abs(s) < 2.0);
    }

    const double lateShort { energyOf(outShort, 16000, 48000) };
    const double lateLong { energyOf(outLong, 16000, 48000) };
    QVERIFY(lateLong > lateShort * 4.0);
    QVERIFY(!longHall.isSettled());

    // Short hall settles cleanly after sufficient silence
    std::vector<double> silence(48000 * 6, 0.0);
    renderWet(shortHall, silence, Rate);
    QVERIFY(shortHall.isSettled());
}

void ReverbRandomHallTest::test_bassMultiplyAndDamping_shouldShapeSpectralDecay()
{
    constexpr double Rate { 48000.0 };
    const auto excitation { noiseInput(4096, 0.25, 42u) };
    std::vector<double> input(48000 * 2, 0.0);
    std::copy(excitation.begin(), excitation.end(), input.begin());

    ReverbRandomHall lowBass;
    ReverbRandomHall highBass;
    lowBass.setSampleRate(Rate);
    highBass.setSampleRate(Rate);
    setParam(lowBass, C::xmlKeyPreDelay(), 0.0f);
    setParam(highBass, C::xmlKeyPreDelay(), 0.0f);
    setParam(lowBass, C::xmlKeyCrossoverFreq(0), ReverbRandomHall::crossoverPosition(600.0));
    setParam(highBass, C::xmlKeyCrossoverFreq(0), ReverbRandomHall::crossoverPosition(600.0));
    setParam(lowBass, C::xmlKeyBassMultiply(), ReverbRandomHall::bassMultiplyPosition(0.3));
    setParam(highBass, C::xmlKeyBassMultiply(), ReverbRandomHall::bassMultiplyPosition(1.9));

    const auto outLowBass { renderWet(lowBass, input, Rate) };
    const auto outHighBass { renderWet(highBass, input, Rate) };
    const double lowTailA { filteredBandEnergy(outLowBass, 350.0, false, Rate, 12000) };
    const double lowTailB { filteredBandEnergy(outHighBass, 350.0, false, Rate, 12000) };
    QVERIFY(lowTailB > lowTailA * 1.5);

    ReverbRandomHall dark;
    ReverbRandomHall bright;
    dark.setSampleRate(Rate);
    bright.setSampleRate(Rate);
    setParam(dark, C::xmlKeyPreDelay(), 0.0f);
    setParam(bright, C::xmlKeyPreDelay(), 0.0f);
    setParam(dark, C::xmlKeyDamping(), ReverbRandomHall::dampingPosition(1500.0));
    setParam(bright, C::xmlKeyDamping(), ReverbRandomHall::dampingPosition(18000.0));

    const auto outDark { renderWet(dark, input, Rate) };
    const auto outBright { renderWet(bright, input, Rate) };
    const double hfDark { filteredBandEnergy(outDark, 5000.0, true, Rate, 8000) };
    const double hfBright { filteredBandEnergy(outBright, 5000.0, true, Rate, 8000) };
    QVERIFY(hfBright > hfDark * 2.0);
}

void ReverbRandomHallTest::test_shapeSpreadAndSpinWander_shouldAffectEnvelopeAndModulation()
{
    constexpr double Rate { 48000.0 };

    // Shape & Spread bloom shifts onset energy later
    ReverbRandomHall fastOnset;
    ReverbRandomHall bloomOnset;
    fastOnset.setSampleRate(Rate);
    bloomOnset.setSampleRate(Rate);
    setParam(fastOnset, C::xmlKeyPreDelay(), 0.0f);
    setParam(bloomOnset, C::xmlKeyPreDelay(), 0.0f);
    setParam(fastOnset, C::xmlKeyShape(), 0.0f);
    setParam(fastOnset, C::xmlKeySpread(), 0.0f);
    setParam(bloomOnset, C::xmlKeyShape(), 1.0f);
    setParam(bloomOnset, C::xmlKeySpread(), 1.0f);

    const auto outFast { renderWet(fastOnset, impulseInput(24000), Rate) };
    const auto outBloom { renderWet(bloomOnset, impulseInput(24000), Rate) };
    const double fastEarly { energyOf(outFast, 0, 2400) };
    const double bloomEarly { energyOf(outBloom, 0, 2400) };
    const double bloomLater { energyOf(outBloom, 4800, 14000) };
    QVERIFY(bloomLater > 0.001);
    QVERIFY((bloomEarly / bloomLater) < (fastEarly / std::max(1e-9, energyOf(outFast, 4800, 14000))));

    // Spin & Wander change late tail compared to static delay tank
    ReverbRandomHall staticTank;
    ReverbRandomHall randomTank;
    staticTank.setSampleRate(Rate);
    randomTank.setSampleRate(Rate);
    setParam(staticTank, C::xmlKeyWander(), 0.0f);
    setParam(randomTank, C::xmlKeySpin(), 0.85f);
    setParam(randomTank, C::xmlKeyWander(), 0.90f);

    const auto outStatic { renderWet(staticTank, impulseInput(24000), Rate) };
    const auto outRandom { renderWet(randomTank, impulseInput(24000), Rate) };
    double diffSq { 0.0 };
    for (size_t i = 8000; i < outStatic.size(); i++) {
        QVERIFY(std::isfinite(outRandom[i]));
        const double d { outRandom[i] - outStatic[i] };
        diffSq += d * d;
    }
    QVERIFY(diffSq > 1e-4);
}

void ReverbRandomHallTest::test_stereoWidthDepthVintageAndReset_shouldBeDeterministicAndStable()
{
    constexpr double Rate { 48000.0 };

    // Width = 0 collapses wet stereo into identical mono L/R
    ReverbRandomHall monoHall;
    monoHall.setSampleRate(Rate);
    setParam(monoHall, C::xmlKeyWidth(), 0.0f);
    const auto outMono { renderWet(monoHall, impulseInput(8192), Rate) };
    for (size_t f = 0; f < 8192; f++) {
        QVERIFY(std::abs(outMono[f * 2] - outMono[f * 2 + 1]) < 1e-9);
    }

    // Width = 1 decorrelates stereo channels
    ReverbRandomHall wideHall;
    wideHall.setSampleRate(Rate);
    setParam(wideHall, C::xmlKeyWidth(), 1.0f);
    const auto outWide { renderWet(wideHall, impulseInput(8192), Rate) };
    double sideEnergy { 0.0 };
    for (size_t f = 0; f < 8192; f++) {
        const double diff { outWide[f * 2] - outWide[f * 2 + 1] };
        sideEnergy += diff * diff;
    }
    QVERIFY(sideEnergy > 0.01);

    // Vintage mode attenuates >15 kHz band and remains deterministic after reset()
    ReverbRandomHall modernHall;
    ReverbRandomHall vintageHall;
    modernHall.setSampleRate(Rate);
    vintageHall.setSampleRate(Rate);
    setParam(modernHall, C::xmlKeyVintage(), 0.0f);
    setParam(vintageHall, C::xmlKeyVintage(), 1.0f);

    const auto excit { noiseInput(4096, 0.2, 99u) };
    const auto outMod { renderWet(modernHall, excit, Rate) };
    const auto outVint1 { renderWet(vintageHall, excit, Rate) };
    const double hfMod { filteredBandEnergy(outMod, 15000.0, true, Rate, 256) };
    const double hfVint { filteredBandEnergy(outVint1, 15000.0, true, Rate, 256) };
    QVERIFY(hfVint < hfMod * 0.65);

    // Deterministic reset() must produce bit-exact identical output
    renderWet(vintageHall, noiseInput(2048, 0.3, 123u), Rate);
    vintageHall.reset();
    const auto outVint2 { renderWet(vintageHall, excit, Rate) };
    QCOMPARE(outVint1, outVint2);
}

void ReverbRandomHallTest::test_factoryPresetsAndSampleRates_shouldStayFiniteAndAudible()
{
    ReverbRandomHall hall;
    QCOMPARE(QString::fromStdString(hall.type()), Constants::RackEffectType::reverbRandomHall());

    const auto & presets { hall.factoryPresets() };
    QVERIFY(presets.size() >= 10);

    for (double rate : { 44100.0, 48000.0, 96000.0 }) {
        for (const auto & preset : presets) {
            ReverbRandomHall instance;
            instance.setSampleRate(rate);
            for (const auto & [paramKey, paramVal] : preset.parameters) {
                if (const auto p { instance.parameter(paramKey) }; p) {
                    p->get().update(paramVal);
                }
            }
            instance.sync();

            std::vector<double> stereo(static_cast<size_t>(rate * 0.4) * 2, 0.0);
            const auto click { noiseInput(1024, 0.3, 7u) };
            std::copy(click.begin(), click.end(), stereo.begin());
            const auto out { renderWet(instance, std::move(stereo), rate) };

            double maxAbs { 0.0 };
            for (double s : out) {
                QVERIFY2(std::isfinite(s), qPrintable(QString::fromStdString(preset.name)));
                maxAbs = std::max(maxAbs, std::abs(s));
            }
            QVERIFY2(maxAbs > 0.005 && maxAbs < 3.0, qPrintable(QString::fromStdString(preset.name)));
        }
    }
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(reverb_random_hall_test, noteahead::ReverbRandomHallTest)
