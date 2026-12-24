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

#include "shimmer_reverb_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/shimmer_reverb_core.hpp"
#include "../../shimmer_reverb.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace noteahead {

namespace {

namespace C = Constants::NahdXml;

constexpr double Rate = 48000.0;

void setParameter(ShimmerReverb & effect, const QString & key, float value)
{
    if (const auto p = effect.parameter(key.toStdString()); p) {
        p->get().update(value);
    }
    effect.sync();
}

//! Runs @p stereo through the effect as the rack does, Mix and send mode included.
std::vector<double> render(ShimmerReverb & effect, std::vector<double> stereo)
{
    const auto frames = static_cast<uint32_t>(stereo.size() / 2);
    AudioContext context { std::span(stereo.data(), stereo.size()), frames, static_cast<uint32_t>(Rate) };
    effect.process(context);
    return stereo;
}

std::vector<double> impulse(size_t frames)
{
    std::vector<double> stereo(frames * 2, 0.0);
    stereo[0] = stereo[1] = 1.0;
    return stereo;
}

//! A sine burst of @p burstFrames, then silence up to @p frames.
std::vector<double> burst(double hz, size_t burstFrames, size_t frames)
{
    std::vector<double> stereo(frames * 2, 0.0);
    for (size_t i = 0; i < burstFrames; i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(burstFrames));
        stereo[i * 2] = stereo[i * 2 + 1] = 0.5 * window * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / Rate);
    }
    return stereo;
}

double energy(const std::vector<double> & stereo, size_t fromFrame, size_t toFrame)
{
    double sum = 0.0;
    for (size_t i = fromFrame * 2; i < toFrame * 2 && i < stereo.size(); i++) {
        sum += stereo[i] * stereo[i];
    }
    return sum;
}

//! Power at @p hz in the left channel from @p fromFrame on, by Goertzel.
double powerAt(const std::vector<double> & stereo, double hz, size_t fromFrame)
{
    const double coefficient = 2.0 * std::cos(2.0 * std::numbers::pi * hz / Rate);
    double s1 = 0.0;
    double s2 = 0.0;
    for (size_t i = fromFrame; i < stereo.size() / 2; i++) {
        const double s0 = stereo[i * 2] + coefficient * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return s1 * s1 + s2 * s2 - coefficient * s1 * s2;
}

//! The 0..1 position CascadedSvf's cutoff puts at @p hz.
float cutoffPosition(double hz)
{
    return static_cast<float>(std::log2(hz / 20.0) / std::log2(1000.0));
}

std::unique_ptr<ShimmerReverb> makeReverb(float mix)
{
    auto effect = std::make_unique<ShimmerReverb>();
    effect->setSampleRate(Rate);
    setParameter(*effect, C::xmlKeyMix(), mix);
    return effect;
}

//! The tail alone in send mode: a send's output is the dry plus the wet, so the dry is taken back out.
std::vector<double> renderTail(ShimmerReverb & effect, const std::vector<double> & input)
{
    effect.setSendMode(true);
    auto output = render(effect, input);
    for (size_t i = 0; i < output.size(); i++) {
        output[i] -= input[i];
    }
    return output;
}

//! The tail's power at @p hz after a burst at @p hz, with the filters at the given positions.
double tailPowerAt(double hz, float lpf, float hpf)
{
    const auto effect = makeReverb(1.0f);
    setParameter(*effect, C::xmlKeyShimmer(), 0.0f);
    setParameter(*effect, C::xmlKeyLpfCutoff(), lpf);
    setParameter(*effect, C::xmlKeyHpfCutoff(), hpf);
    const auto tail = renderTail(*effect, burst(hz, 9600, static_cast<size_t>(Rate * 1.5)));
    return powerAt(tail, hz, static_cast<size_t>(Rate * 0.4));
}

} // namespace

void ShimmerReverbTest::test_process_mixZero_shouldLeaveTheSignalAlone()
{
    const auto effect = makeReverb(0.0f);
    const auto input = burst(440.0, 4800, 9600);
    const auto output = render(*effect, input);
    for (size_t i = 0; i < input.size(); i++) {
        QCOMPARE(output[i], input[i]);
    }
}

void ShimmerReverbTest::test_process_impulse_shouldLeaveALongStereoTail()
{
    const auto effect = makeReverb(1.0f);
    effect->setSendMode(true);
    const auto output = render(*effect, impulse(static_cast<size_t>(Rate * 2.0)));

    // Still well audible a second and a half on, at the default decay
    const auto late = energy(output, static_cast<size_t>(Rate * 1.5), static_cast<size_t>(Rate * 2.0));
    QVERIFY2(late > 1.0e-6, qPrintable(QString::number(late)));

    // And not the same on both sides
    double difference = 0.0;
    for (size_t i = 0; i < output.size() / 2; i++) {
        difference += std::abs(output[i * 2] - output[i * 2 + 1]);
    }
    QVERIFY(difference > 1.0);
}

void ShimmerReverbTest::test_process_shimmerUp_shouldAddEnergyAnOctaveAbove()
{
    const auto octaveRatio = [](float shimmer) {
        const auto effect = makeReverb(1.0f);
        effect->setSendMode(true);
        setParameter(*effect, C::xmlKeyShimmer(), shimmer);
        const auto output = render(*effect, burst(440.0, 9600, static_cast<size_t>(Rate * 2.0)));
        const auto tailStart = static_cast<size_t>(Rate * 0.5);
        return powerAt(output, 880.0, tailStart) / powerAt(output, 440.0, tailStart);
    };
    const double without = octaveRatio(0.0f);
    const double with = octaveRatio(1.0f);
    QVERIFY2(with > without * 4.0, qPrintable(QString { "%1 vs %2" }.arg(with).arg(without)));
}

void ShimmerReverbTest::test_process_freezeOn_shouldHoldTheTailBounded()
{
    const auto effect = makeReverb(1.0f);
    setParameter(*effect, C::xmlKeyShimmer(), 1.0f);
    // At a device's usual level, around -26 dBFS
    auto input = burst(440.0, 9600, static_cast<size_t>(Rate * 0.5));
    for (auto & sample : input) {
        sample *= 0.1;
    }
    render(*effect, input);

    setParameter(*effect, C::xmlKeyFreeze(), 1.0f);
    const auto held = render(*effect, std::vector<double>(static_cast<size_t>(Rate * 6.0) * 2, 0.0));

    // Within 2 dB from the first second to the sixth, either way
    const auto second = static_cast<size_t>(Rate);
    const double early = energy(held, 0, second);
    const double late = energy(held, 5 * second, 6 * second);
    QVERIFY2(late > early * 0.63 && late < early * 1.58, qPrintable(QString { "%1 vs %2" }.arg(late).arg(early)));
    for (const double sample : held) {
        QVERIFY(std::isfinite(sample));
        QVERIFY(std::abs(sample) < 4.0);
    }
}

void ShimmerReverbTest::test_process_beforeThePreDelay_shouldPassOnlyTheDry()
{
    // The core hands back the wet alone and the base class adds the dry, so before the pre-delay
    // has passed the output is the input once, not twice
    const auto effect = makeReverb(1.0f);
    const auto input = burst(440.0, 480, 480);
    const auto output = render(*effect, input);
    for (size_t i = 0; i < input.size(); i++) {
        QCOMPARE(output[i], input[i]);
    }
}

void ShimmerReverbTest::test_isSettled_shouldWaitForTheTailAndFollowReset()
{
    const auto effect = makeReverb(1.0f);
    QVERIFY(effect->isSettled());
    render(*effect, impulse(4800));
    QVERIFY(!effect->isSettled());
    effect->reset();
    QVERIFY(effect->isSettled());
    const auto silence = render(*effect, std::vector<double>(9600, 0.0));
    QCOMPARE(energy(silence, 0, 4800), 0.0);
}

void ShimmerReverbTest::test_factoryPresets_values_shouldBeKnobPositions()
{
    const ShimmerReverb effect;
    QVERIFY(effect.factoryPresets().size() > 1);
    for (auto && preset : effect.factoryPresets()) {
        for (auto && [key, value] : preset.parameters) {
            QVERIFY2(effect.parameter(key), qPrintable(QString::fromStdString(preset.name + ": " + key)));
            QVERIFY2(value >= 0.0f && value <= 1.0f, qPrintable(QString::fromStdString(preset.name + ": " + key)));
        }
    }
}

void ShimmerReverbTest::test_modRateHz_position_shouldRoundTrip()
{
    QCOMPARE(ShimmerReverb::modRateHz(0.0f), 0.05);
    QCOMPARE(ShimmerReverb::modRateHz(1.0f), 5.0);
    QVERIFY(std::abs(ShimmerReverb::modRateHz(ShimmerReverb::modRatePosition(0.4)) - 0.4) < 1.0e-6);
}

void ShimmerReverbTest::test_process_filtersOpen_shouldMatchTheCore()
{
    // At their defaults the filters pass the tail through, so a project saved before them sounds as it did
    const auto effect = makeReverb(1.0f);
    const auto input = burst(440.0, 4800, static_cast<size_t>(Rate * 0.5));
    const auto tail = renderTail(*effect, input);

    ShimmerReverbCore core;
    core.setSampleRate(Rate);
    core.setMix(1.0);
    // The effect's defaults, which it keeps as floats
    const auto value = [](float position) { return static_cast<double>(position); };
    core.setSize(value(0.72f));
    core.setDecay(value(0.78f));
    core.setDamping(value(0.35f));
    core.setShimmer(value(0.45f));
    core.setPreDelayMs(value(static_cast<float>(20.0 / 250.0)) * 250.0);
    core.setModDepth(value(0.35f));
    core.setModRateHz(ShimmerReverb::modRateHz(ShimmerReverb::modRatePosition(0.4)));
    core.setWidth(value(0.625f) * 2.0);
    double maxDifference = 0.0;
    for (size_t i = 0; i < input.size() / 2; i++) {
        double left = input[i * 2];
        double right = input[i * 2 + 1];
        core.processSample(left, right);
        maxDifference = std::max({ maxDifference, std::abs(tail[i * 2] - left), std::abs(tail[i * 2 + 1] - right) });
    }
    QVERIFY2(maxDifference < 1.0e-12, qPrintable(QString::number(maxDifference)));
}

void ShimmerReverbTest::test_process_hpfUp_shouldCutTheLowEndOfTheTail()
{
    const auto open = tailPowerAt(110.0, 1.0f, 0.0f);
    const auto filtered = tailPowerAt(110.0, 1.0f, cutoffPosition(1000.0));
    QVERIFY2(open > 0.0, qPrintable(QString::number(open)));
    QVERIFY2(filtered < open * 1.0e-3, qPrintable(QString::number(filtered / open)));

    // The tail above the cutoff stays
    const auto high = tailPowerAt(5000.0, 1.0f, cutoffPosition(1000.0)) / tailPowerAt(5000.0, 1.0f, 0.0f);
    QVERIFY2(high > 0.5, qPrintable(QString::number(high)));
}

void ShimmerReverbTest::test_process_lpfDown_shouldCutTheTopOfTheTail()
{
    const auto open = tailPowerAt(5000.0, 1.0f, 0.0f);
    const auto filtered = tailPowerAt(5000.0, cutoffPosition(500.0), 0.0f);
    QVERIFY2(open > 0.0, qPrintable(QString::number(open)));
    QVERIFY2(filtered < open * 1.0e-3, qPrintable(QString::number(filtered / open)));

    // The tail below the cutoff stays
    const auto low = tailPowerAt(110.0, cutoffPosition(500.0), 0.0f) / tailPowerAt(110.0, 1.0f, 0.0f);
    QVERIFY2(low > 0.5, qPrintable(QString::number(low)));
}

void ShimmerReverbTest::test_parameters_filters_shouldDefaultOpen()
{
    // A project saved before the filters has no values for them, and keeps these
    const ShimmerReverb effect;
    const auto lpf = effect.parameter(C::xmlKeyLpfCutoff().toStdString());
    const auto hpf = effect.parameter(C::xmlKeyHpfCutoff().toStdString());
    QVERIFY(lpf && hpf);
    QCOMPARE(lpf->get().value(), 1.0f);
    QCOMPARE(hpf->get().value(), 0.0f);
}
} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(shimmer_reverb_test, noteahead::ShimmerReverbTest)
