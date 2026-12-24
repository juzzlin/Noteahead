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

#include "effects_test.hpp"

#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/parameter_mapper.hpp"
#include "../../common/utils.hpp"
#include "../../domain/dsp/audio_context.hpp"
#include "../../domain/dsp/cascaded_svf.hpp"
#include "../../domain/dsp/high_pass_filter.hpp"
#include "../../domain/dsp/low_pass_filter.hpp"
#include "../../domain/dsp/panning.hpp"
#include "../../domain/dsp/svf_filter.hpp"
#include "../../domain/dsp/volume.hpp"
#include "../../domain/effects/effect_factory.hpp"
#include "../../plugins/effects/chorus/chorus.hpp"
#include "../../plugins/effects/clipper/clipper.hpp"
#include "../../plugins/effects/delay/delay.hpp"
#include "../../plugins/effects/drive/drive.hpp"
#include "../../plugins/effects/early_reflections/early_reflections.hpp"
#include "../../plugins/effects/endless_reverb/endless_reverb.hpp"
#include "../../plugins/effects/eq_8_band_parametric/eq_8_band_parametric.hpp"
#include "../../plugins/effects/eq_8_band_parametric/eq_8_band_parametric_keys.hpp"
#include "../../plugins/effects/limiter/limiter.hpp"
#include "../../plugins/effects/reverb/reverb.hpp"
#include "../../plugins/effects/reverb/reverb_keys.hpp"
#include "../../plugins/effects/saturator/saturator.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <random>
#include <set>

namespace noteahead {

void EffectsTest::test_volumeEffect_shouldApplyGainToSignal()
{
    Volume effect;
    double left = 1.0;
    double right = 1.0;
    effect.setVolume(0.5f);
    effect.process(left, right);

    QCOMPARE(left, 0.5f);
    QCOMPARE(right, 0.5f);

    effect.setVolume(0.0f);
    left = 1.0f;
    right = 1.0f;
    effect.process(left, right);
    QCOMPARE(left, 0.0f);
    QCOMPARE(right, 0.0f);
}

void EffectsTest::test_panningEffect_shouldDistributeSignalToChannels()
{
    Panning effect;

    // Center: constant-power pan gives cos(π/4) on both channels
    {
        double left = 1.0;
        double right = 1.0;
        effect.setPan(0.5f);
        effect.process(left, right);
        const double angle = static_cast<double>(0.5f) * std::numbers::pi * 0.5;
        QCOMPARE(left, std::cos(angle));
        QCOMPARE(right, std::sin(angle));
    }

    // Full Left
    {
        double left = 1.0;
        double right = 1.0;
        effect.setPan(0.0f);
        effect.process(left, right);
        QCOMPARE(left, 1.0f);
        QCOMPARE(right, 0.0f);
    }

    // Full Right
    {
        double left = 1.0;
        double right = 1.0;
        effect.setPan(1.0f);
        effect.process(left, right);
        QCOMPARE(left, 0.0f);
        QCOMPARE(right, 1.0f);
    }
}

void EffectsTest::test_lowPassFilterEffect_shouldProcessAudioStablely()
{
    LowPassFilter effect;
    double left = 1.0;
    double right = 1.0;
    // Cutoff 1.0 (bypass)
    effect.setCutoff(1.0f);
    effect.process(left, right);
    QCOMPARE(left, 1.0f);
    QCOMPARE(right, 1.0f);

    // Filter processing stability
    effect.setCutoff(0.5f);
    for (int i = 0; i < 100; ++i) {
        left = 1.0f;
        right = 1.0f;
        effect.process(left, right);
        QVERIFY(!std::isnan(left));
        QVERIFY(!std::isnan(right));
    }
}

void EffectsTest::test_highPassFilterEffect_shouldProcessAudioStablely()
{
    HighPassFilter effect;

    // Cutoff 0.0 (bypass)
    {
        double left = 1.0;
        double right = 1.0;
        effect.setCutoff(0.0f);
        effect.process(left, right);
        QCOMPARE(left, 1.0f);
        QCOMPARE(right, 1.0f);
    }

    // Stability and NaN check
    effect.setCutoff(0.5f);
    for (int i = 0; i < 100; ++i) {
        double left = 1.0;
        double right = 1.0;
        effect.process(left, right);
        QVERIFY(!std::isnan(left));
        QVERIFY(!std::isnan(right));
    }

    // Extreme cutoff stability
    effect.setCutoff(0.99f);
    for (int i = 0; i < 100; ++i) {
        double left = 1.0;
        double right = 1.0;
        effect.process(left, right);
        QVERIFY(!std::isnan(left));
        QVERIFY(!std::isnan(right));
    }
}

namespace {

//! An effect that replaces the signal with a constant, so what the Mix law does with it is obvious.
class ConstantEffect : public Effect
{
public:
    explicit ConstantEffect(float mixDefault, MixLaw law)
    {
        addMixParameter(mixDefault, law);
        addSoloParameter();
    }

    std::string type() const override
    {
        return "constant";
    }

    std::string typeId() const override
    {
        return "constant";
    }

    void setMix(float value)
    {
        if (auto parameter = this->parameter(Constants::NahdXml::xmlKeyMix().toStdString()); parameter) {
            parameter->get().setValue(value);
        }
    }

    void setSolo(bool value)
    {
        if (auto parameter = this->parameter(Constants::NahdXml::xmlKeySolo().toStdString()); parameter) {
            parameter->get().setValue(value ? 1.0f : 0.0f);
        }
    }

protected:
    void processSample(double & left, double & right) override
    {
        left = 1.0;
        right = 1.0;
    }
};

} // namespace

void EffectsTest::test_mixLaw_crossfade_shouldBlendDryAgainstWet()
{
    ConstantEffect effect { 1.0f, Effect::MixLaw::Crossfade };
    effect.setMix(0.25f);

    double left = 0.4;
    double right = 0.4;
    effect.process(left, right);

    // 0.4 * 0.75 + 1.0 * 0.25
    QVERIFY(std::abs(left - 0.55) < 1.0e-9);
    QVERIFY(std::abs(right - 0.55) < 1.0e-9);
}

void EffectsTest::test_mixLaw_additive_shouldKeepTheDryWhole()
{
    ConstantEffect effect { 1.0f, Effect::MixLaw::Additive };
    effect.setMix(0.25f);

    double left = 0.4;
    double right = 0.4;
    effect.process(left, right);

    // 0.4 + 1.0 * 0.25: the dry is untouched, which is what a reverb's Mix has to do.
    QVERIFY(std::abs(left - 0.65) < 1.0e-9);
    QVERIFY(std::abs(right - 0.65) < 1.0e-9);
}

void EffectsTest::test_mixLaw_internal_shouldBeLeftToTheEffect()
{
    // An effect that shapes at an oversampled rate has to blend its own Mix, against a dry delayed
    // by the same resampling filters. This class must not blend a second time on top of that.
    ConstantEffect effect { 1.0f, Effect::MixLaw::Internal };
    effect.setMix(0.25f);

    double left = 0.4;
    double right = 0.4;
    effect.process(left, right);

    QVERIFY(std::abs(left - 1.0) < 1.0e-9);
    QVERIFY(std::abs(right - 1.0) < 1.0e-9);
}

void EffectsTest::test_mixLaw_afterCopy_shouldStillBlend()
{
    // Mix and Solo are resolved once and held as pointers into the parameter map, so a copy has to
    // point at its own map rather than at the original's.
    ConstantEffect original { 1.0f, Effect::MixLaw::Additive };
    original.setMix(0.25f);

    ConstantEffect copy { original };
    copy.setMix(0.5f);

    double left = 0.4;
    double right = 0.4;
    copy.process(left, right);

    // The copy reads its own Mix, not the one it was copied from.
    QVERIFY(std::abs(left - 0.9) < 1.0e-9);
    QVERIFY(std::abs(right - 0.9) < 1.0e-9);
}

void EffectsTest::test_mixLaw_blockForm_shouldMatchPerSampleForm()
{
    constexpr uint32_t frameCount = 64;

    ConstantEffect perSample { 1.0f, Effect::MixLaw::Crossfade };
    perSample.setMix(0.25f);
    ConstantEffect block { 1.0f, Effect::MixLaw::Crossfade };
    block.setMix(0.25f);

    std::vector<double> expected;
    std::vector<double> buffer;
    expected.reserve(frameCount * 2);
    buffer.reserve(frameCount * 2);
    for (uint32_t i = 0; i < frameCount; i++) {
        double left = 0.1 * i;
        double right = -0.1 * i;
        buffer.push_back(left);
        buffer.push_back(right);
        perSample.process(left, right);
        expected.push_back(left);
        expected.push_back(right);
    }

    AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, 48000 };
    block.process(context);

    // The block form resolves Mix once for the whole block instead of once per sample, which must
    // not change a sample of what comes out.
    for (uint32_t i = 0; i < frameCount * 2; i++) {
        QCOMPARE(buffer.at(i), expected.at(i));
    }
}

void EffectsTest::test_reverb_mix_shouldApplyEffectBasedOnMixLevel()
{
    Reverb reverb;
    reverb.setSampleRate(44100);
    reverb.setMix(0.0f);
    reverb.setLpfCutoff(1.0f);
    reverb.setHpfCutoff(0.0f);
    reverb.sync();

    double l = 1.0;
    double r = 1.0;

    // Process many samples to ensure any internal state is active
    // Reverb tail needs some samples to build up
    for (int i = 0; i < 5000; i++) {
        double tl = 1.0;
        double tr = 1.0;
        reverb.process(tl, tr);
    }

    reverb.process(l, r);

    // With mix 0, output should be exactly equal to input
    QCOMPARE(l, 1.0f);
    QCOMPARE(r, 1.0f);

    reverb.setMix(1.0f);
    reverb.sync();

    // Reverb tail needs some samples to build up
    for (int i = 0; i < 5000; i++) {
        double tl = 1.0;
        double tr = 1.0;
        reverb.process(tl, tr);
    }

    l = 1.0;
    r = 1.0;
    reverb.process(l, r);

    // With mix 1.0, output should be different from input
    QVERIFY(l != 1.0f || r != 1.0f);

    // With additive mix 1.0 and DC input, at least one decorrelated wet channel should add energy.
    QVERIFY(std::abs(l) > 1.0f || std::abs(r) > 1.0f);
}

void EffectsTest::test_reverb_filters_shouldShapeWetSignal()
{
    auto measureDcWetEnergy = [](float hpfCutoff) {
        Reverb reverb;
        reverb.setSampleRate(44100);
        reverb.setMix(1.0f);
        reverb.setSize(0.6f);
        reverb.setDecay(0.5f);
        reverb.setDamping(0.2f);
        reverb.setPreDelay(0.0f);
        reverb.setLpfCutoff(1.0f);
        reverb.setHpfCutoff(hpfCutoff);
        reverb.sync();

        double energy = 0.0;
        for (int i = 0; i < 12000; ++i) {
            double l = 1.0;
            double r = 1.0;
            reverb.process(l, r);
            if (i > 6000) {
                energy += std::abs(l - 1.0f) + std::abs(r - 1.0f);
            }
        }
        return energy;
    };

    const double openEnergy = measureDcWetEnergy(0.0f);
    const double highPassedEnergy = measureDcWetEnergy(0.8f);

    QVERIFY(openEnergy > 1.0);
    QVERIFY(highPassedEnergy < openEnergy * 0.25);
}

void EffectsTest::test_reverb_gate_shouldCutTail()
{
    Reverb reverb;
    reverb.setSampleRate(44100.0);

    const auto setParam = [&](const QString & key, float value) {
        if (const auto p = reverb.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    setParam(Constants::NahdXml::xmlKeyMix(), 1.0f); // Fully wet
    setParam(Constants::NahdXml::xmlKeySize(), 0.6f);
    setParam(Constants::NahdXml::xmlKeyDecay(), 0.8f); // Long natural tail (~8 s)
    setParam(Constants::NahdXml::xmlKeyPreDelay(), 0.0f);
    setParam(Constants::NahdXml::xmlKeyGated(), 1.0f);
    setParam(Constants::NahdXml::xmlKeyThreshold(), 0.333f); // ~ -40 dB
    setParam(Constants::NahdXml::xmlKeyHold(), 0.05f); // 50 ms
    setParam(Constants::NahdXml::xmlKeyRelease(), 0.4f); // ~21 ms (fast chop)
    reverb.sync();

    // A loud impulse opens the gate; then silence.
    double left = 1.0;
    double right = 1.0;
    reverb.process(left, right);

    double earlyEnergy = 0.0;
    double lateEnergy = 0.0;
    for (int i = 0; i < 20000; i++) {
        double l = 0.0;
        double r = 0.0;
        reverb.process(l, r);
        QVERIFY(std::isfinite(l));
        const double e = l * l + r * r;
        if (i >= 200 && i < 2000) {
            earlyEnergy += e; // Gate open (within the 50 ms hold)
        } else if (i >= 12000) {
            lateEnergy += e; // Gate long closed
        }
    }

    QVERIFY(earlyEnergy > 0.0); // The reverb bloomed while the gate was open.
    QVERIFY(lateEnergy < 0.001 * earlyEnergy); // ...and the tail was chopped off.
}

void EffectsTest::test_reverb_gate_disabled_shouldNotCutTail()
{
    Reverb reverb;
    reverb.setSampleRate(44100.0);

    const auto setParam = [&](const QString & key, float value) {
        if (const auto p = reverb.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    setParam(Constants::NahdXml::xmlKeyMix(), 1.0f);
    setParam(Constants::NahdXml::xmlKeySize(), 0.6f);
    setParam(Constants::NahdXml::xmlKeyDecay(), 0.8f);
    setParam(Constants::NahdXml::xmlKeyPreDelay(), 0.0f);
    // Gate defaults to off.
    reverb.sync();

    double left = 1.0;
    double right = 1.0;
    reverb.process(left, right);

    double lateEnergy = 0.0;
    for (int i = 0; i < 14000; i++) {
        double l = 0.0;
        double r = 0.0;
        reverb.process(l, r);
        if (i >= 12000) {
            lateEnergy += l * l + r * r;
        }
    }

    QVERIFY(lateEnergy > 0.0); // Without the gate, the long tail persists.
}

void EffectsTest::test_delayEffect_shouldProcessSignalAndHandleSampleRateChanges()
{
    Delay effect;
    effect.setSampleRate(44100.0);
    effect.setBpm(120.0);
    effect.setSync(true);
    effect.setSyncDivision(0.25f); // 1/4 note

    // 120 BPM, 1/4 note = 0.5 seconds.
    // At 44100 Hz, 0.5 seconds = 22050 samples.

    // We can't easily check internal state, but we can verify it doesn't crash
    // and produces audio if we feed it something.
    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);
    QVERIFY(!std::isnan(left));
    QVERIFY(!std::isnan(right));

    // Test sample rate change
    effect.setSampleRate(48000.0);
    left = 1.0f;
    right = 1.0f;
    effect.process(left, right);
    QCOMPARE(effect.sampleRate(), 48000.0);
}

void EffectsTest::test_delayEffect_shouldProduceDelayedSignal()
{
    Delay effect;
    const float sampleRate = 44100.0f;
    effect.setSampleRate(sampleRate);
    effect.setMix(1.0f); // 100% wet
    effect.setFeedback(0.0f); // No feedback for simplicity
    effect.setTime(0.1f); // 100ms delay = 4410 samples
    effect.setSync(false);

    // Initial output should be silence (buffer is empty)
    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);
    QCOMPARE(left, 0.0f);
    QCOMPARE(right, 0.0f);

    // Process enough samples to reach the delay time
    const int delaySamples = static_cast<int>(0.1f * sampleRate);
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }

    // Feedback governs the recirculated signal only, so even at 0 the input still makes it into the
    // delay line once and comes back at the level it went in at.
    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    QVERIFY(std::abs(left - 1.0f) < 1.0e-3f);
    QVERIFY(std::abs(right - 1.0f) < 1.0e-3f);

    // And that single repeat is all there is: nothing recirculates at feedback 0.
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }
    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    QVERIFY(std::abs(left) < 1.0e-3f);
    QVERIFY(std::abs(right) < 1.0e-3f);

    // Now re-feed with feedback 1.0 to test delayed signal
    effect.reset();
    effect.setFeedback(1.0f);
    left = 1.0f;
    right = 1.0f;
    effect.process(left, right);

    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }

    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    QVERIFY(std::abs(left - 1.0f) < 1.0e-3f);
    QVERIFY(std::abs(right - 1.0f) < 1.0e-3f);

    // Test synced delay
    effect.reset();
    effect.setSync(true);
    effect.setFeedback(1.0f);
    effect.setBpm(120.0f);
    effect.setSyncDivision(0.25f); // 120 BPM, 1/4 note = 0.5s = 22050 samples
    const int syncDelaySamples = static_cast<int>(0.5f * sampleRate);

    left = 1.0f;
    right = 1.0f;
    effect.process(left, right);

    for (int i = 0; i + 1 < syncDelaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }

    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    QVERIFY(std::abs(left - 1.0f) < 1.0e-3f);
    QVERIFY(std::abs(right - 1.0f) < 1.0e-3f);
}

void EffectsTest::test_delayEffect_shouldMaintainFeedbackLoop()
{
    Delay effect;
    const float sampleRate = 44100.0f;
    effect.setSampleRate(sampleRate);
    effect.setMix(1.0f); // 100% wet
    effect.setFeedback(0.5f); // 50% feedback
    effect.setTime(0.1f); // 100ms delay = 4410 samples
    effect.setSync(false);

    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    // Feed a pulse of 1.0
    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);
    // Output should be silence (mix is wet, buffer empty)
    QCOMPARE(left, 0.0f);

    // Wait for 1st echo
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }
    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    // 1st echo is the input itself: feedback has not been round the loop yet.
    QVERIFY(std::abs(left - 1.0f) < 1.0e-3f);

    // Wait for 2nd echo
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }
    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    // 2nd echo is one pass round the loop: 1.0 * feedback.
    QVERIFY(std::abs(left - 0.5f) < 1.0e-3f);

    // Wait for 3rd echo
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }
    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    // 3rd echo should be 0.125 (0.5 * 0.5 * 0.5)
    QVERIFY(std::abs(left - 0.25f) < 1.0e-3f);
}

void EffectsTest::test_delayEffect_shouldMaintainStereoFeedback()
{
    Delay effect;
    const float sampleRate = 44100.0f;
    effect.setSampleRate(sampleRate);
    effect.setType(Delay::Type::Stereo);
    effect.setMix(1.0f); // 100% wet
    effect.setFeedback(0.9f); // 90% feedback
    effect.setTime(0.1f); // 100ms delay = 4410 samples
    effect.setSync(false);

    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    // Feed a pulse of 1.0 to LEFT channel only
    double left = 1.0;
    double right = 0.0;
    effect.process(left, right);

    int echoes = 0;

    // Process 1 second (10 echoes expected)
    for (int i = 0; i < 1 * 44100; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);

        if ((i + 1) % delaySamples == 0) {
            if (l > 0.001f) {
                echoes++;
            }
            // In stereo mode, right channel should remain silent if only left was pulsed
            QCOMPARE(r, 0.0f);
        }
    }

    QCOMPARE(echoes, 10);
}

void EffectsTest::test_delayEffect_shouldProduceDecayingSeriesOfEchoes()
{
    Delay effect;
    const float sampleRate = 44100.0f;
    effect.setSampleRate(sampleRate);
    effect.setMix(1.0f); // 100% wet
    effect.setFeedback(0.9f); // 90% feedback
    effect.setTime(0.1f); // 100ms delay = 4410 samples
    effect.setSync(false);

    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    // Feed a pulse of 1.0
    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);

    int echoes = 0;
    float lastEchoVal = 1.1f;

    // Process 2 seconds
    for (int i = 0; i < 2 * 44100; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);

        // If we see a pulse, count it and verify it's decaying
        if (l > 0.001f) {
            // Pulse should be around delaySamples multiples
            if ((i + 1) % delaySamples == 0) {
                echoes++;
                QVERIFY(l < lastEchoVal); // Decay check
                lastEchoVal = l;
            }
        }
    }

    // We should have seen 20 echoes
    QCOMPARE(echoes, 20);
    // Echo 1 was 1.0, Echo 2 was 0.9, ..., Echo 20 was 0.9^19
    QVERIFY(std::abs(lastEchoVal - std::pow(0.9f, 19.0f)) < 0.05f);
}

void EffectsTest::test_delayEffect_shouldProcessMonoMode()
{
    Delay effect;
    const float sampleRate = 44100.0f;
    effect.setSampleRate(sampleRate);
    effect.setType(Delay::Type::Mono);
    effect.setMix(1.0f);
    effect.setFeedback(1.0f);
    effect.setTime(0.1f);

    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    // Feed a pulse to LEFT channel only
    double left = 1.0;
    double right = 0.0;
    effect.process(left, right);

    // Wait for 1st echo
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }

    left = 0.0;
    right = 0.0;
    effect.process(left, right);

    // In Mono mode, the left-only input should be summed and distributed to both channels
    // (1.0 + 0.0) * 0.5 = 0.5 expected on both channels
    QVERIFY(std::abs(left - 0.5f) < 1.0e-3f);
    QVERIFY(std::abs(right - 0.5f) < 1.0e-3f);
}

void EffectsTest::test_delayEffect_shouldProcessPingPongMode()
{
    Delay effect;
    const float sampleRate = 44100.0f;
    effect.setSampleRate(sampleRate);
    effect.setType(Delay::Type::PingPong);
    effect.setMix(1.0f);
    effect.setFeedback(1.0f);
    effect.setDepth(1.0f); // Max width
    effect.setTime(0.1f);

    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    // Feed a pulse to LEFT channel only
    double left = 1.0;
    double right = 0.0;
    effect.process(left, right);

    // Wait for 1st echo
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }

    left = 0.0;
    right = 0.0;
    effect.process(left, right);

    // Ping-Pong: Left input should first appear on RIGHT channel?
    // Let's check implementation:
    // inL = inputL + inputR * (1.0 - m_depth) = 1.0 + 0.0 = 1.0
    // inR = inputR * (1.0 - m_depth) = 0.0
    // m_bufferL = inL + fbR * m_feedback = 1.0
    // m_bufferR = inR + fbL * m_feedback = 0.0
    // 1st Read (Stereo-like read): outL = bufL, outR = bufR
    // So 1st echo should be Left=1.0, Right=0.0
    QVERIFY(std::abs(left - 1.0f) < 1.0e-3f);
    QVERIFY(std::abs(right - 0.0f) < 1.0e-3f);

    // 2nd echo should bounce: fbL=1.0, fbR=0.0
    // next bufferL = inL + fbR = 0.0 + 0.0 = 0.0
    // next bufferR = inR + fbL = 0.0 + 1.0 = 1.0
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }

    left = 0.0;
    right = 0.0;
    effect.process(left, right);

    QVERIFY(std::abs(left - 0.0f) < 1.0e-3f);
    QVERIFY(std::abs(right - 1.0f) < 1.0e-3f);
}

void EffectsTest::test_delayEffect_shouldProcessTapeMode()
{
    Delay effect;
    const float sampleRate = 44100.0f;
    effect.setSampleRate(sampleRate);
    effect.setType(Delay::Type::Tape);
    effect.setMix(1.0f); // 100% wet
    effect.setFeedback(1.0f);
    effect.setDepth(1.0f); // High saturation
    effect.setTime(0.1f);

    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    // Feed a large signal pulse for 10 samples
    const float pulseVal = 2.0f;
    for (int i = 0; i < 10; i++) {
        double left = pulseVal;
        double right = pulseVal;
        effect.process(left, right);
    }

    bool foundEcho = false;
    // We expect the echo around delaySamples. Let's check a window.
    for (int i = 0; i < delaySamples + 100; i++) {
        double left = 0.0;
        double right = 0.0;
        effect.process(left, right);

        if (left > 0.01f) {
            foundEcho = true;
            if (left >= pulseVal) {
                qDebug() << "Tape mode failed: left =" << left << "pulseVal =" << pulseVal << "i =" << i;
            }
            // In Tape mode, output should be saturated (less than pulseVal)
            QVERIFY(left < pulseVal);
        }
    }

    QVERIFY(foundEcho);
}

void EffectsTest::test_sendMode_everyLaw_shouldKeepTheDryWhole()
{
    // A send bus returns the difference between what came back and what it handed over, so a law
    // that fades the dry out would have that subtracted from the master mix. In send mode they all
    // blend additively instead, and all land on the same answer.
    for (const auto law : { Effect::MixLaw::Crossfade, Effect::MixLaw::Additive, Effect::MixLaw::DualSlope }) {
        ConstantEffect effect { 1.0f, law };
        effect.setMix(0.25f);
        effect.setSendMode(true);

        double left = 0.4;
        double right = 0.4;
        effect.process(left, right);

        // 0.4 + 1.0 * 0.25, whichever law is in force.
        QVERIFY(std::abs(left - 0.65) < 1.0e-9);
        QVERIFY(std::abs(right - 0.65) < 1.0e-9);
        // Which leaves the difference the bus takes as the wet alone.
        QVERIFY(std::abs((left - 0.4) - 0.25) < 1.0e-9);
    }
}

void EffectsTest::test_sendMode_crossfadeAtFullMix_shouldKeepTheDryWhole()
{
    // The case that has no blending to do as an insert -- a crossfade at full Mix is already all
    // wet -- and so used to reach a send bus with the dry missing.
    ConstantEffect effect { 1.0f, Effect::MixLaw::Crossfade };
    effect.setMix(1.0f);

    double insertLeft = 0.4;
    double insertRight = 0.4;
    effect.process(insertLeft, insertRight);
    QVERIFY(std::abs(insertLeft - 1.0) < 1.0e-9);

    effect.setSendMode(true);
    double sendLeft = 0.4;
    double sendRight = 0.4;
    effect.process(sendLeft, sendRight);

    QVERIFY(std::abs(sendLeft - 1.4) < 1.0e-9);
    QVERIFY(std::abs(sendRight - 1.4) < 1.0e-9);
}

void EffectsTest::test_sendMode_solo_shouldNotSubtractTheDryTwice()
{
    // Solo passes only what the effect added, which is what the send bus is already doing by taking
    // the difference. Honouring it here as well would take the dry off twice.
    ConstantEffect effect { 1.0f, Effect::MixLaw::Additive };
    effect.setMix(0.25f);
    effect.setSolo(true);
    effect.setSendMode(true);

    double left = 0.4;
    double right = 0.4;
    effect.process(left, right);

    QVERIFY(std::abs(left - 0.65) < 1.0e-9);
    QVERIFY(std::abs(right - 0.65) < 1.0e-9);
}

void EffectsTest::test_sendMode_outputGain_shouldNotReachTheDry()
{
    // Output gain belongs to the wet path. Applied to the dry as well, it left a scaled copy of the
    // source in the difference the bus takes, at any Mix at all -- including none.
    Drive effect;
    effect.setSampleRate(44100.0);
    const auto set = [&effect](const QString & key, float value) {
        const auto p = effect.parameter(key.toStdString());
        QVERIFY(p.has_value());
        p->get().update(value);
        effect.sync();
    };
    set(Constants::NahdXml::xmlKeyMix(), 0.0f);
    set(Constants::NahdXml::xmlKeyGain(), 1.0f); // +12 dB

    effect.setSendMode(true);
    double left = 0.4;
    double right = 0.4;
    effect.process(left, right);

    // Nothing added at Mix 0, so the bus gets silence rather than a boosted copy of the source.
    QVERIFY(std::abs(left - 0.4) < 1.0e-9);
    QVERIFY(std::abs(right - 0.4) < 1.0e-9);

    // As an insert the output gain still applies to everything, which is what it is there for.
    effect.setSendMode(false);
    left = 0.4;
    right = 0.4;
    effect.process(left, right);
    QVERIFY(left > 1.5);
}

void EffectsTest::test_delayEffect_feedback_shouldNotScaleTheFirstEcho()
{
    // Feedback governs how much comes round again, not how much gets in. The first echo is the
    // input, whatever feedback is set to.
    const float sampleRate = 44100.0f;
    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    for (const float feedback : { 0.25f, 0.75f }) {
        Delay effect;
        effect.setSampleRate(sampleRate);
        effect.setMix(1.0f);
        effect.setFeedback(feedback);
        effect.setTime(0.1f);
        effect.setSync(false);

        double left = 1.0;
        double right = 1.0;
        effect.process(left, right);

        for (int i = 0; i + 1 < delaySamples; i++) {
            double l = 0.0;
            double r = 0.0;
            effect.process(l, r);
        }
        left = 0.0;
        right = 0.0;
        effect.process(left, right);

        QVERIFY(std::abs(left - 1.0) < 1.0e-3);
        QVERIFY(std::abs(right - 1.0) < 1.0e-3);
    }
}

void EffectsTest::test_delayEffect_sendMode_shouldGiveTheWholeMixTravelToTheWet()
{
    const float sampleRate = 44100.0f;
    const int delaySamples = static_cast<int>(0.1f * sampleRate);

    // The echo at the given Mix, plus the dry as it came back on the way past.
    const auto run = [&](float mix, bool sendMode, double & dryOut) {
        Delay effect;
        effect.setSampleRate(sampleRate);
        effect.setMix(mix);
        effect.setFeedback(0.0f);
        effect.setTime(0.1f);
        effect.setSync(false);
        effect.setSendMode(sendMode);

        double left = 1.0;
        double right = 1.0;
        effect.process(left, right);
        dryOut = left;

        for (int i = 0; i + 1 < delaySamples; i++) {
            double l = 0.0;
            double r = 0.0;
            effect.process(l, r);
        }
        left = 0.0;
        right = 0.0;
        effect.process(left, right);
        return left;
    };

    double dry = 0.0;

    // On a send the dry comes back whole at every setting, so the bus returns the echo alone, and
    // the echo follows Mix the whole way up instead of stopping halfway.
    const auto sendHalf = run(0.5f, true, dry);
    QVERIFY(std::abs(dry - 1.0) < 1.0e-9);
    QVERIFY(std::abs(sendHalf - 0.5) < 1.0e-3);

    const auto sendFull = run(1.0f, true, dry);
    QVERIFY(std::abs(dry - 1.0) < 1.0e-9);
    QVERIFY(std::abs(sendFull - 1.0) < 1.0e-3);

    // As an insert the unity-dry crossfade is unchanged: the wet is already at full halfway up, and
    // the rest of the travel fades the dry out.
    const auto insertHalf = run(0.5f, false, dry);
    QVERIFY(std::abs(dry - 1.0) < 1.0e-9);
    QVERIFY(std::abs(insertHalf - 1.0) < 1.0e-3);

    const auto insertFull = run(1.0f, false, dry);
    QVERIFY(std::abs(dry) < 1.0e-9);
    QVERIFY(std::abs(insertFull - 1.0) < 1.0e-3);
}

void EffectsTest::test_delayEffect_shouldSyncParameters()
{
    Delay effect;
    effect.setSampleRate(44100.0);

    // Initial check (defaults)
    QCOMPARE(effect.feedbackLpf(), 1.0);
    QCOMPARE(effect.feedbackHpf(), 0.0);

    // Test Discrete Type
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDelayType().toStdString()); p) {
        p->get().setFromXml(2); // PingPong
        effect.sync();
    }

    // Test Continuous Time
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDelayTime().toStdString()); p) {
        p->get().setValue(0.123f); // 1.23 seconds because of * 10.0 scaling
        effect.sync();
    }

    // Test Feedback LPF/HPF which have getters
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString()); p) {
        p->get().setValue(0.456f);
        effect.sync();
        QCOMPARE(effect.feedbackLpf(), 0.456f);
    }

    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString()); p) {
        p->get().setValue(0.789f);
        effect.sync();
        QCOMPARE(effect.feedbackHpf(), 0.789f);
    }
}

void EffectsTest::test_delayEffect_typeParameter_shouldSelectPingPong()
{
    // Regression: selecting a mode via the parameter system (as the UI does) must actually change the mode.
    // delayType is a discrete parameter whose value is the raw enum index; PingPong is index 2.
    Delay effect;
    effect.setSampleRate(44100.0);

    const auto setParam = [&](const QString & key, float value) {
        if (const auto p = effect.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };

    setParam(Constants::NahdXml::xmlKeyDelayType(), 2.0f); // PingPong
    setParam(Constants::NahdXml::xmlKeyDelayMix(), 1.0f); // Fully wet
    setParam(Constants::NahdXml::xmlKeyDelayFeedback(), 1.0f);
    setParam(Constants::NahdXml::xmlKeyDelayDepth(), 1.0f); // Max width
    setParam(Constants::NahdXml::xmlKeyDelayTime(), 0.01f); // 0.01 * 10s = 0.1s
    effect.sync();

    const int delaySamples = static_cast<int>(0.1 * 44100.0);

    // Feed a pulse to the LEFT channel only.
    double left = 1.0;
    double right = 0.0;
    effect.process(left, right);

    // First echo appears on the LEFT (same side as input).
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }
    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    QVERIFY(std::abs(left - 1.0) < 1.0e-3);
    QVERIFY(std::abs(right) < 1.0e-3);

    // Second echo bounces to the RIGHT: this only happens in PingPong mode.
    for (int i = 0; i + 1 < delaySamples; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
    }
    left = 0.0;
    right = 0.0;
    effect.process(left, right);
    QVERIFY(std::abs(left) < 1.0e-3);
    QVERIFY(std::abs(right - 1.0) < 1.0e-3);
}

void EffectsTest::test_limiterEffect_shouldLimitPeaksToCeiling()
{
    Limiter effect;
    effect.setSampleRate(44100.0);

    // Defaults: Threshold 0dB, Ceiling -0.3dB, Boost off, Lookahead 5ms, Release ~100ms.
    const double ceilingLin = Utils::Dsp::dbToLinear(-0.3f);

    // Feed a full-scale signal; the limiter must pull it down to the ceiling. Process long enough for
    // the lookahead delay line to flush and the envelope to settle.
    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < 4000; i++) {
        left = 1.0;
        right = 1.0;
        effect.process(left, right);
        // The brickwall backstop guarantees the output never exceeds the ceiling.
        QVERIFY(std::abs(left) <= ceilingLin + 1e-6);
        QVERIFY(std::abs(right) <= ceilingLin + 1e-6);
    }

    // After settling the output should sit right at the ceiling and gain reduction should be reported.
    QVERIFY(std::abs(std::abs(left) - ceilingLin) < 1e-3);
    QVERIFY(effect.reductionDb() < 0.0f);

    // Drive it hard: a full-scale signal against a -12dB threshold must show ~12dB of real gain reduction
    // (not a token amount), which confirms the smooth limiter gain — not just the brickwall clamp — is working.
    {
        effect.reset();
        if (auto p = effect.parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
            p->get().setValue(0.5f); // -12dB
        }
        effect.sync();

        for (int i = 0; i < 4000; i++) {
            left = 1.0;
            right = 1.0;
            effect.process(left, right);
        }

        QVERIFY(effect.reductionDb() < -11.0f);
        QVERIFY(effect.reductionDb() > -13.0f);
        // Output limited to the -12dB threshold (below the ceiling, so no boost make-up).
        QVERIFY(std::abs(std::abs(left) - Utils::Dsp::dbToLinear(-12.0f)) < 1e-2);
    }
}

void EffectsTest::test_limiterEffect_slidingWindow_shouldTrackPeaksAcrossWraps()
{
    // The sliding-window peak maximum behind the lookahead is a monotonic deque held in a fixed
    // ring. This drives it far past a single wrap of that ring, with a signal that makes the window
    // both fill and drain, so that a mistracked front or back shows up as a peak getting through.
    Limiter effect;
    effect.setSampleRate(44100.0);

    const double ceilingLin = Utils::Dsp::dbToLinear(-0.3f);
    std::mt19937 rng { 12345 };
    std::uniform_real_distribution<double> dist { 0.0, 1.0 };

    for (int i = 0; i < 200000; i++) {
        // Long quiet stretches drain the window; isolated full-scale spikes are what a stale window
        // maximum would let past, and the runs of noise in between keep it partly filled.
        double sample = 0.0;
        if (i % 997 == 0) {
            sample = 1.0;
        } else if ((i / 500) % 3) {
            sample = dist(rng);
        }

        double left = sample;
        double right = -sample;
        effect.process(left, right);

        QVERIFY(std::abs(left) <= ceilingLin + 1e-6);
        QVERIFY(std::abs(right) <= ceilingLin + 1e-6);
    }
}

void EffectsTest::test_limiterEffect_shouldBoostToCeiling()
{
    Limiter effect;
    effect.setSampleRate(44100.0);

    // Threshold -12dB, Boost on: a -12dB signal should be lifted so it peaks at the ceiling (-0.3dB).
    if (auto p = effect.parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(0.5f); // -24 + 0.5 * 24 = -12dB
    }
    if (auto p = effect.parameter(Constants::NahdXml::xmlKeyBoost().toStdString()); p) {
        p->get().setValue(1.0f); // On
    }
    effect.sync();

    const double ceilingLin = Utils::Dsp::dbToLinear(-0.3f);
    const double val = Utils::Dsp::dbToLinear(-12.0f);

    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < 2000; i++) {
        left = val;
        right = val;
        effect.process(left, right);
    }

    // Boost make-up brings -12dB up to the -0.3dB ceiling without gain reduction (signal sits at threshold).
    QVERIFY(std::abs(std::abs(left) - ceilingLin) < 1e-3);
    QVERIFY(std::abs(std::abs(right) - ceilingLin) < 1e-3);
}

void EffectsTest::test_limiterEffect_factoryPresets_shouldStartWithInitAndHaveUniqueNames()
{
    Limiter effect;
    const auto & presets = effect.factoryPresets();
    QVERIFY(presets.size() > 1);
    QCOMPARE(presets.front().name, std::string { "Init" });

    std::set<std::string> names;
    for (size_t i = 0; i < presets.size(); i++) {
        QVERIFY2(names.insert(presets[i].name).second, presets[i].name.c_str());
        QVERIFY(effect.applyFactoryPreset(i));
    }

    // Init is the way back to the defaults
    QVERIFY(effect.applyFactoryPreset(0));
    for (const auto & [key, value] : presets.back().parameters) {
        if (const auto p = effect.parameter(key); p) {
            QCOMPARE(p->get().value(), p->get().defaultValue());
        }
    }
}

void EffectsTest::test_limiterEffect_masterLoudPreset_shouldBoostToItsCeiling()
{
    Limiter effect;
    effect.setSampleRate(44100.0);
    const auto & presets = effect.factoryPresets();
    const auto preset = std::ranges::find_if(presets, [](const auto & p) { return p.name == "Master Loud"; });
    QVERIFY(preset != presets.end());
    QVERIFY(effect.applyFactoryPreset(static_cast<size_t>(std::distance(presets.begin(), preset))));
    effect.sync();

    // -14.5 dB threshold, -1.2 dB ceiling: a signal at the threshold comes out at the ceiling
    const double val = Utils::Dsp::dbToLinear(-14.5f);
    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < 2000; i++) {
        left = val;
        right = val;
        effect.process(left, right);
    }
    QVERIFY(std::abs(left - Utils::Dsp::dbToLinear(-1.2f)) < 1e-3);
}

void EffectsTest::test_limiterEffect_latencyFrames_shouldMatchImpulseDelay()
{
    for (const double sampleRate : { 44100.0, 48000.0 }) {
        for (const float lookahead : { 0.0f, 0.03f, 0.5f, 1.0f }) {
            Limiter effect;
            effect.setSampleRate(sampleRate);
            if (auto p = effect.parameter(Constants::NahdXml::xmlKeyLookahead().toStdString()); p) {
                p->get().setValue(lookahead);
            }
            effect.sync();

            const auto latency = effect.latencyFrames(sampleRate);
            std::optional<size_t> arrival;
            for (size_t i = 0; i < 1000 && !arrival; i++) {
                double left = i == 0 ? 0.5 : 0.0;
                double right = left;
                effect.process(left, right);
                if (left != 0.0) {
                    arrival = i;
                }
            }
            QVERIFY(arrival);
            QCOMPARE(*arrival, latency);
        }
    }
}

void EffectsTest::test_limiterEffect_latencyFrames_shouldReturnZeroForInvalidSampleRate()
{
    Limiter effect;
    QCOMPARE(effect.latencyFrames(0.0), size_t { 0 });
    QCOMPARE(effect.latencyFrames(-48000.0), size_t { 0 });
}

void EffectsTest::test_limiterEffect_attack_shouldRampOverLookahead()
{
    Limiter effect;
    effect.setSampleRate(48000.0);
    if (auto p = effect.parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(0.5f); // -12 dB
    }
    effect.sync();
    const double thresholdLin = Utils::Dsp::dbToLinear(-12.0f);
    const auto latency = effect.latencyFrames(48000.0);

    // A level under the threshold, then a step far over it: the gain must already be all the way
    // down when the step comes out, and get there smoothly rather than in one jump
    const size_t stepAt = 2000;
    double previous = 0.0;
    double largestRampStep = 0.0;
    for (size_t i = 0; i < stepAt + latency + 500; i++) {
        double left = i < stepAt ? 0.2 : 1.0;
        double right = left;
        effect.process(left, right);
        if (i > latency && i < stepAt + latency) {
            largestRampStep = std::max(largestRampStep, std::abs(left - previous));
        }
        if (i >= stepAt + latency) {
            // Not the ceiling's clamp: the gain alone holds the threshold
            QVERIFY2(left <= thresholdLin + 1.0e-9, qPrintable(QString::number(left)));
        }
        previous = left;
    }
    // A step to the target gain in one frame would move the output by 0.2 * (1 - 0.25) = 0.15
    QVERIFY2(largestRampStep < 0.005, qPrintable(QString::number(largestRampStep)));
}

void EffectsTest::test_limiterEffect_isSettled_shouldWaitForDelayAndRelease()
{
    Limiter effect;
    effect.setSampleRate(48000.0);
    QVERIFY(effect.isSettled());

    // A quiet click: no gain reduction, but it is in the delay until it comes out
    const auto latency = effect.latencyFrames(48000.0);
    double left = 0.1;
    double right = 0.1;
    effect.process(left, right);
    QVERIFY(!effect.isSettled());
    for (size_t i = 0; i < latency + 1; i++) {
        left = right = 0.0;
        effect.process(left, right);
    }
    QVERIFY(effect.isSettled());

    // Limiting: not settled until the gain is back up after the release
    for (size_t i = 0; i < 2000; i++) {
        left = right = 1.0;
        effect.process(left, right);
    }
    for (size_t i = 0; i < latency + 1; i++) {
        left = right = 0.0;
        effect.process(left, right);
    }
    QVERIFY(!effect.isSettled());
    for (size_t i = 0; i < 96000; i++) {
        left = right = 0.0;
        effect.process(left, right);
    }
    QVERIFY(effect.isSettled());
}

void EffectsTest::test_endlessReverb_shouldProduceStableWetTail()
{
    EndlessReverb effect;
    effect.setSampleRate(44100.0);

    const auto setParam = [&](const QString & key, float value) {
        if (const auto p = effect.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    setParam(Constants::NahdXml::xmlKeyMix(), 1.0f); // Fully wet
    setParam(Constants::NahdXml::xmlKeySize(), 0.5f);
    setParam(Constants::NahdXml::xmlKeyDecay(), 0.6f);
    effect.sync();

    // Feed a single impulse, then process silence and collect the tail.
    double left = 1.0;
    double right = 1.0;
    effect.process(left, right);

    double energy = 0.0;
    double maxAbs = 0.0;
    for (int i = 0; i < 20000; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
        QVERIFY(std::isfinite(l));
        QVERIFY(std::isfinite(r));
        energy += l * l + r * r;
        maxAbs = std::max(maxAbs, std::max(std::abs(l), std::abs(r)));
    }

    QVERIFY(energy > 0.0); // A reverberant tail was produced.
    QVERIFY(maxAbs < 10.0); // ...and it stayed bounded/stable.
}

void EffectsTest::test_endlessReverb_mixZero_shouldPassDrySignal()
{
    EndlessReverb effect;
    effect.setSampleRate(44100.0);
    effect.sync(); // Mix defaults to 0 (fully dry).

    double left = 0.7;
    double right = -0.3;
    effect.process(left, right);

    QVERIFY(std::abs(left - 0.7) < 1.0e-9);
    QVERIFY(std::abs(right + 0.3) < 1.0e-9);
}

namespace {

//! Solo has to leave exactly what the reverb adds: the same reverb without it, less the dry. Checked
//! both a sample at a time and a block at a time, the second being the path the rack takes.
template<typename ReverbType>
void verifySoloPassesOnlyTheTail()
{
    const auto make = [](bool solo) {
        auto effect = std::make_unique<ReverbType>();
        effect->setSampleRate(44100.0);
        effect->parameter(Constants::NahdXml::xmlKeyMix().toStdString())->get().setValue(0.6f);
        effect->parameter(Constants::NahdXml::xmlKeySolo().toStdString())->get().setValue(solo ? 1.0f : 0.0f);
        effect->sync();
        return effect;
    };
    // Off by default, so a project saved before it existed plays as it did
    {
        ReverbType fresh;
        const auto solo = fresh.parameter(Constants::NahdXml::xmlKeySolo().toStdString());
        QVERIFY(solo.has_value());
        QCOMPARE(solo->get().value(), 0.0f);
    }
    std::vector<double> input(8192 * 2);
    uint32_t seed = 1;
    for (auto && sample : input) {
        seed = seed * 1664525u + 1013904223u;
        sample = (static_cast<double>(seed >> 8) / static_cast<double>(1u << 24) - 0.5) * 0.5;
    }

    {
        auto plain = make(false);
        auto soloed = make(true);
        for (size_t i = 0; i < input.size() / 2; i++) {
            double plainL = input[i * 2];
            double plainR = input[i * 2 + 1];
            double soloL = plainL;
            double soloR = plainR;
            plain->process(plainL, plainR);
            soloed->process(soloL, soloR);
            QVERIFY(std::abs(soloL - (plainL - input[i * 2])) < 1.0e-9);
            QVERIFY(std::abs(soloR - (plainR - input[i * 2 + 1])) < 1.0e-9);
        }
    }
    {
        auto plain = make(false);
        auto soloed = make(true);
        auto plainOut = input;
        auto soloOut = input;
        AudioContext plainContext { std::span(plainOut.data(), plainOut.size()), 8192, 44100 };
        AudioContext soloContext { std::span(soloOut.data(), soloOut.size()), 8192, 44100 };
        plain->process(plainContext);
        soloed->process(soloContext);
        double tail = 0.0;
        for (size_t i = 0; i < input.size(); i++) {
            QVERIFY(std::abs(soloOut[i] - (plainOut[i] - input[i])) < 1.0e-9);
            tail += soloOut[i] * soloOut[i];
        }
        QVERIFY(tail > 0.0);
    }
}

} // namespace

void EffectsTest::test_reverb_solo_shouldPassOnlyTheTail()
{
    verifySoloPassesOnlyTheTail<Reverb>();
}

void EffectsTest::test_endlessReverb_solo_shouldPassOnlyTheTail()
{
    verifySoloPassesOnlyTheTail<EndlessReverb>();
}

void EffectsTest::test_factoryPresets_reverbs_shouldNameRealParameters()
{
    const std::vector<std::shared_ptr<Effect>> effects { std::make_shared<EndlessReverb>(), std::make_shared<EarlyReflections>() };
    for (auto && effect : effects) {
        const auto & presets = effect->factoryPresets();
        QCOMPARE(presets.size(), size_t { 11 });
        QCOMPARE(presets.front().name, std::string { "Init" });
        for (auto && preset : presets) {
            for (auto && [key, value] : preset.parameters) {
                QVERIFY2(effect->parameter(key).has_value(), qPrintable(QString::fromStdString(preset.name + ": " + key)));
                QVERIFY2(value >= 0.0f && value <= 1.0f, qPrintable(QString::fromStdString(preset.name + ": " + key)));
            }
        }
    }
}

void EffectsTest::test_initPreset_reverbs_shouldRestoreTheDefaults()
{
    const std::vector<std::shared_ptr<Effect>> effects { std::make_shared<EndlessReverb>(), std::make_shared<EarlyReflections>() };
    const auto key = Constants::NahdXml::xmlKeySize().toStdString();
    for (auto && effect : effects) {
        const float defaultSize = effect->parameter(key)->get().value();
        QVERIFY(effect->applyFactoryPreset(1));
        QVERIFY(effect->parameter(key)->get().value() != defaultSize);
        QVERIFY(effect->applyFactoryPreset(0));
        QCOMPARE(effect->parameter(key)->get().value(), defaultSize);
    }
}

void EffectsTest::test_endlessReverb_freeze_shouldSustainTail()
{
    EndlessReverb effect;
    effect.setSampleRate(44100.0);

    const auto setParam = [&](const QString & key, float value) {
        if (const auto p = effect.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    setParam(Constants::NahdXml::xmlKeyMix(), 1.0f);
    setParam(Constants::NahdXml::xmlKeySize(), 0.5f);
    setParam(Constants::NahdXml::xmlKeyDecay(), 0.9f);
    effect.sync();

    // Build energy in the network.
    for (int i = 0; i < 8000; i++) {
        double l = (i % 97 < 3) ? 0.8 : 0.0;
        double r = (i % 89 < 3) ? 0.8 : 0.0;
        effect.process(l, r);
    }

    // Engage freeze: the tail should now sustain instead of decaying.
    setParam(Constants::NahdXml::xmlKeyFreeze(), 1.0f);
    effect.sync();

    const auto windowEnergy = [&](int frames) {
        double e = 0.0;
        for (int i = 0; i < frames; i++) {
            double l = 0.0;
            double r = 0.0;
            effect.process(l, r);
            e += l * l + r * r;
        }
        return e;
    };

    const double firstEnergy = windowEnergy(4000);
    for (int i = 0; i < 40000; i++) {
        double l = 0.0;
        double r = 0.0;
        effect.process(l, r);
        QVERIFY(std::isfinite(l));
    }
    const double lastEnergy = windowEnergy(4000);

    QVERIFY(firstEnergy > 0.0);
    // A frozen (lossless) network keeps most of its energy rather than decaying toward silence.
    QVERIFY(lastEnergy > 0.25 * firstEnergy);
}

void EffectsTest::test_eq8BandParametricEffect_shouldApplyBandsAndBeStable()
{
    Eq8BandParametric effect;
    effect.setSampleRate(44100.0);

    // Test defaults
    {
        if (auto p = effect.parameter(Constants::NahdXml::xmlKeyBandQ(0).toStdString()); p) {
            // Maps to Q = 1.414, a bell one octave wide.
            QCOMPARE(p->get().value(), 0.5753f);
        }
    }

    // Test bypass (all bands default to bypass)
    {
        double left = 1.0;
        double right = 1.0;
        effect.process(left, right);
        QCOMPARE(left, 1.0f);
        QCOMPARE(right, 1.0f);
    }

    // Test Bell filter
    {
        effect.reset();
        // Band 1: Bell, 1000Hz, +12dB, Q=1.0
        if (auto p = effect.parameter(Constants::NahdXml::xmlKeyBandType(0).toStdString()); p) {
            p->get().setValue(1.0f); // Bell
        }
        if (auto p = effect.parameter(Constants::NahdXml::xmlKeyBandFreq(0).toStdString()); p) {
            p->get().setValue(0.5f); // 1000Hz approx
        }
        if (auto p = effect.parameter(Constants::NahdXml::xmlKeyBandGain(0).toStdString()); p) {
            p->get().setValue(0.75f); // +12dB
        }
        effect.sync();

        double left = 1.0;
        double right = 1.0;
        effect.process(left, right);

        // At 0Hz (DC), a bell filter at 1000Hz with Q=1.0 should have some gain
        // but not the full +12dB. Output should be > 1.0.
        QVERIFY(left > 1.0f);
        QVERIFY(right > 1.0f);
    }

    // Test stability
    {
        for (int i = 0; i < 1000; i++) {
            double left = 1.0;
            double right = 1.0;
            effect.process(left, right);
            QVERIFY(!std::isnan(left));
            QVERIFY(!std::isinf(left));
        }
    }
}

namespace {
// Configure band 0 as a Low Shelf boosting DC (~10 kHz corner) by +12 dB and select the given stereo mode,
// so a constant (DC) input reaches a clean, boosted steady state on the processed channel.
void configureShelfEq(Eq8BandParametric & eq, float stereoModeValue)
{
    if (auto p = eq.parameter(Constants::NahdXml::xmlKeyBandType(0).toStdString()); p) {
        p->get().setValue(2.0f); // Low Shelf
    }
    if (auto p = eq.parameter(Constants::NahdXml::xmlKeyBandFreq(0).toStdString()); p) {
        p->get().setValue(0.9f); // ~10 kHz, so DC sits well inside the shelf
    }
    if (auto p = eq.parameter(Constants::NahdXml::xmlKeyBandGain(0).toStdString()); p) {
        p->get().setValue(0.75f); // +12 dB
    }
    if (auto p = eq.parameter(Constants::NahdXml::xmlKeyStereoMode().toStdString()); p) {
        p->get().setValue(stereoModeValue);
    }
    eq.sync();
}

void setAutoGain(Effect & effect, bool enabled)
{
    if (auto p = effect.parameter(Constants::NahdXml::xmlKeyAutoGain().toStdString()); p) {
        p->get().setValue(enabled ? 1.0f : 0.0f);
    }
    effect.sync();
}

//! Output over input level, in dB, of four seconds of pink noise through @p effect. The first
//! second is left out, for the filters and the gain ramp to settle. The noise is cut below 20 Hz,
//! where auto gain does not look: the generator puts another octave there, and a low shelf would
//! lift it.
double pinkNoiseGainDb(Effect & effect)
{
    std::mt19937 generator { 1234 };
    std::uniform_real_distribution<double> white { -1.0, 1.0 };
    // Paul Kellet's refined filter: within a fraction of a decibel of -3 dB/octave over the band
    std::array<double, 7> b {};
    // A 24 dB/oct Butterworth
    SvfFilter lowCut1;
    SvfFilter lowCut2;
    lowCut1.calculateLowCut(20.0, 48000.0, 0.5412);
    lowCut2.calculateLowCut(20.0, 48000.0, 1.3066);
    double inputPower = 0.0;
    double outputPower = 0.0;
    constexpr size_t Frames = 192000;
    for (size_t i = 0; i < Frames; i++) {
        const double w = white(generator);
        b[0] = 0.99886 * b[0] + w * 0.0555179;
        b[1] = 0.99332 * b[1] + w * 0.0750759;
        b[2] = 0.96900 * b[2] + w * 0.1538520;
        b[3] = 0.86650 * b[3] + w * 0.3104856;
        b[4] = 0.55000 * b[4] + w * 0.5329522;
        b[5] = -0.7616 * b[5] - w * 0.0168980;
        const double pink = lowCut2.process(lowCut1.process((b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362) * 0.1));
        b[6] = w * 0.115926;
        double left = pink;
        double right = pink;
        effect.process(left, right);
        if (i >= Frames / 4) {
            inputPower += pink * pink;
            outputPower += left * left;
        }
    }
    return 10.0 * std::log10(outputPower / inputPower);
}

} // namespace

namespace {

//! Level in dB at @p hz through a fresh EQ whose first band is a cut at 1 kHz with the given slope.
double eqCutMagnitude(int slope, bool lowCut, double hz)
{
    Eq8BandParametric eq;
    eq.setSampleRate(48000.0);
    const auto set = [&eq](const QString & key, float value) {
        if (auto p = eq.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyBandType(0), static_cast<float>(lowCut ? SvfFilter::Type::LowCut : SvfFilter::Type::HighCut));
    set(Constants::NahdXml::xmlKeyBandFreq(0), static_cast<float>(ParameterMapper::unmapLogFrequency(1000.0, 20.0, 20000.0)));
    set(Constants::NahdXml::xmlKeyBandSlope(0), static_cast<float>(slope));

    double peak = 0.0;
    const size_t settle = 24000;
    const size_t measure = static_cast<size_t>(48000.0 / hz * 20.0);
    for (size_t i = 0; i < settle + measure; i++) {
        double left = std::sin(2.0 * M_PI * hz * static_cast<double>(i) / 48000.0);
        double right = left;
        eq.process(left, right);
        if (i >= settle) {
            peak = std::max(peak, std::abs(left));
        }
    }
    return 20.0 * std::log10(std::max(1e-12, peak));
}

} // namespace

void EffectsTest::test_eq8BandParametricEffect_bell_shouldDefaultToOneOctave()
{
    // A bell's width is read off its half-gain points, and at Q = 1.414 they sit half an octave
    // either side of the centre -- one octave across, which is the width a parametric is expected to
    // open at and the one a musician means by "around this note".
    const auto magnitudeAt = [](double hz) {
        Eq8BandParametric eq;
        eq.setSampleRate(48000.0);
        const auto set = [&eq](const QString & key, float value) {
            if (auto p = eq.parameter(key.toStdString()); p) {
                p->get().setValue(value);
            }
        };
        set(Constants::NahdXml::xmlKeyBandType(0), static_cast<float>(SvfFilter::Type::Bell));
        set(Constants::NahdXml::xmlKeyBandFreq(0), static_cast<float>(ParameterMapper::unmapLogFrequency(1000.0, 20.0, 20000.0)));
        set(Constants::NahdXml::xmlKeyBandGain(0), 0.75f); // +12 dB
        double peak = 0.0;
        for (size_t i = 0; i < 28800; i++) {
            double left = std::sin(2.0 * M_PI * hz * static_cast<double>(i) / 48000.0), right = left;
            eq.process(left, right);
            if (i >= 24000) {
                peak = std::max(peak, std::abs(left));
            }
        }
        return 20.0 * std::log10(std::max(1e-12, peak));
    };

    QVERIFY2(std::abs(magnitudeAt(1000.0) - 12.0) < 0.2, qPrintable(QString::number(magnitudeAt(1000.0))));
    // Half an octave either side of 1 kHz, where half the boost should be left.
    for (auto && hz : { 707.0, 1414.0 }) {
        QVERIFY2(std::abs(magnitudeAt(hz) - 6.0) < 0.5, qPrintable(QString("%1 dB at %2 Hz").arg(magnitudeAt(hz)).arg(hz)));
    }
}

void EffectsTest::test_eq8BandParametricEffect_magnitude_shouldMatchWhatIsHeard_data()
{
    QTest::addColumn<int>("type");
    QTest::addColumn<int>("slope");
    QTest::addColumn<double>("hz");

    QTest::newRow("bell at its centre") << static_cast<int>(SvfFilter::Type::Bell) << 0 << 1000.0;
    QTest::newRow("bell off to one side") << static_cast<int>(SvfFilter::Type::Bell) << 0 << 2000.0;
    QTest::newRow("low shelf below") << static_cast<int>(SvfFilter::Type::LowShelf) << 0 << 200.0;
    QTest::newRow("high shelf above") << static_cast<int>(SvfFilter::Type::HighShelf) << 0 << 5000.0;
    QTest::newRow("low cut in the stop band") << static_cast<int>(SvfFilter::Type::LowCut) << 0 << 250.0;
    QTest::newRow("low cut at 24 dB/oct") << static_cast<int>(SvfFilter::Type::LowCut) << 1 << 250.0;
    QTest::newRow("low cut at 48 dB/oct") << static_cast<int>(SvfFilter::Type::LowCut) << 2 << 400.0;
    QTest::newRow("high cut at 48 dB/oct") << static_cast<int>(SvfFilter::Type::HighCut) << 2 << 2500.0;
    // Beside the notch rather than on it: at the centre both the measurement and the curve are
    // simply "off", and comparing two floors says nothing.
    QTest::newRow("notch beside the notch") << static_cast<int>(SvfFilter::Type::Notch) << 0 << 1300.0;
}

void EffectsTest::test_eq8BandParametricEffect_magnitude_shouldMatchWhatIsHeard()
{
    QFETCH(int, type);
    QFETCH(int, slope);
    QFETCH(double, hz);

    // The drawn curve has to be the curve being heard, so it is checked against a tone actually put
    // through the equalizer rather than against a formula written out a second time.
    Eq8BandParametric eq;
    eq.setSampleRate(48000.0);
    const auto set = [&eq](const QString & key, float value) {
        if (auto p = eq.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyBandType(0), static_cast<float>(type));
    set(Constants::NahdXml::xmlKeyBandFreq(0), static_cast<float>(ParameterMapper::unmapLogFrequency(1000.0, 20.0, 20000.0)));
    set(Constants::NahdXml::xmlKeyBandGain(0), 0.75f); // +12 dB where the type uses gain
    set(Constants::NahdXml::xmlKeyBandSlope(0), static_cast<float>(slope));

    double peak = 0.0;
    for (size_t i = 0; i < 28800; i++) {
        double left = std::sin(2.0 * M_PI * hz * static_cast<double>(i) / 48000.0), right = left;
        eq.process(left, right);
        if (i >= 24000) {
            peak = std::max(peak, std::abs(left));
        }
    }
    const double measured = 20.0 * std::log10(std::max(1e-12, peak));
    const double predicted = eq.magnitudeDbAt(hz);

    QVERIFY2(std::abs(measured - predicted) < 0.5,
             qPrintable(QString("heard %1 dB, drawn %2 dB at %3 Hz").arg(measured).arg(predicted).arg(hz)));
}

void EffectsTest::test_eq8BandParametricEffect_magnitude_shouldBeFlatOnAPathTheStereoModeBypasses_data()
{
    QTest::addColumn<int>("stereoMode");
    QTest::addColumn<int>("bypassedPath");
    QTest::addColumn<int>("shapedPath");

    QTest::newRow("mid only bypasses the side") << static_cast<int>(Eq8BandParametric::StereoMode::Mid)
                                                << static_cast<int>(Eq8BandParametric::Path::Side)
                                                << static_cast<int>(Eq8BandParametric::Path::Mid);
    QTest::newRow("side only bypasses the mid") << static_cast<int>(Eq8BandParametric::StereoMode::Side)
                                                << static_cast<int>(Eq8BandParametric::Path::Mid)
                                                << static_cast<int>(Eq8BandParametric::Path::Side);
}

void EffectsTest::test_eq8BandParametricEffect_magnitude_shouldBeFlatOnAPathTheStereoModeBypasses()
{
    QFETCH(int, stereoMode);
    QFETCH(int, bypassedPath);
    QFETCH(int, shapedPath);

    // A stereo mode that shapes one path wires the other straight through, however deep the band is
    // set. A curve has to say which of the two it is drawing, or a cut taken out of half the image
    // looks exactly like one taken out of all of it.
    Eq8BandParametric eq;
    eq.setSampleRate(48000.0);
    const auto set = [&eq](const QString & key, float value) {
        if (auto p = eq.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyBandType(0), static_cast<float>(SvfFilter::Type::Bell));
    set(Constants::NahdXml::xmlKeyBandFreq(0), static_cast<float>(ParameterMapper::unmapLogFrequency(1000.0, 20.0, 20000.0)));
    set(Constants::NahdXml::xmlKeyBandGain(0), 0.0f); // -24 dB, as deep as a band goes
    set(Constants::NahdXml::xmlKeyStereoMode(), static_cast<float>(stereoMode));

    const auto bypassed = static_cast<Eq8BandParametric::Path>(bypassedPath);
    const auto shaped = static_cast<Eq8BandParametric::Path>(shapedPath);

    QVERIFY(eq.isPathBypassed(bypassed));
    QVERIFY(!eq.isPathBypassed(shaped));
    QCOMPARE(eq.magnitudeDbAt(1000.0, bypassed), 0.0);
    QVERIFY(eq.magnitudeDbAt(1000.0, shaped) < -12.0);

    // The one-argument overload is what a dialog draws boldest, so it has to follow the path that is
    // actually being shaped rather than always reporting the mid one.
    QCOMPARE(eq.magnitudeDbAt(1000.0), eq.magnitudeDbAt(1000.0, shaped));

    // And the wire is a wire: a centred signal through a side-only equalizer comes back as it went
    // in, which is the half of the truth the drawn curve used to leave out.
    double peak = 0.0;
    for (size_t i = 0; i < 28800; i++) {
        double left = std::sin(2.0 * M_PI * 1000.0 * static_cast<double>(i) / 48000.0), right = left;
        eq.process(left, right);
        if (i >= 24000) {
            peak = std::max(peak, std::abs(left));
        }
    }
    const double heardOnTheMidPath = 20.0 * std::log10(std::max(1e-12, peak));
    const double expected = eq.magnitudeDbAt(1000.0, Eq8BandParametric::Path::Mid);
    QVERIFY2(std::abs(heardOnTheMidPath - expected) < 0.5,
             qPrintable(QString("heard %1 dB on the mid path, drawn %2 dB").arg(heardOnTheMidPath).arg(expected)));
}

void EffectsTest::test_eq8BandParametricEffect_defaultQ_shouldFollowTheType_data()
{
    QTest::addColumn<int>("type");
    QTest::addColumn<double>("expectedQ");

    // One default cannot serve every type: Q means a width to a bell, a corner shape to a cut and a
    // depth to a notch.
    QTest::newRow("a bell is one octave across") << static_cast<int>(SvfFilter::Type::Bell) << 1.4142;
    QTest::newRow("a low shelf does not overshoot") << static_cast<int>(SvfFilter::Type::LowShelf) << 0.7071;
    QTest::newRow("a high shelf does not overshoot") << static_cast<int>(SvfFilter::Type::HighShelf) << 0.7071;
    QTest::newRow("a low cut has a flat corner") << static_cast<int>(SvfFilter::Type::LowCut) << 0.7071;
    QTest::newRow("a high cut has a flat corner") << static_cast<int>(SvfFilter::Type::HighCut) << 0.7071;
    QTest::newRow("a notch is narrow") << static_cast<int>(SvfFilter::Type::Notch) << 4.0;
}

void EffectsTest::test_eq8BandParametricEffect_defaultQ_shouldFollowTheType()
{
    QFETCH(int, type);
    QFETCH(double, expectedQ);

    const auto value = Eq8BandParametric::defaultQParameterValue(static_cast<SvfFilter::Type>(type));
    QVERIFY(value.has_value());

    const double q = ParameterMapper::mapExponential(static_cast<double>(*value), 0.1, 10.0);
    QVERIFY2(std::abs(q - expectedQ) < 0.01, qPrintable(QString("Q %1 where %2 was wanted").arg(q).arg(expectedQ)));
}

void EffectsTest::test_eq8BandParametricEffect_defaultQ_shouldBeAbsentWhereNothingIsShaped_data()
{
    QTest::addColumn<int>("type");

    QTest::newRow("bypass") << static_cast<int>(SvfFilter::Type::Bypass);
    QTest::newRow("band pass") << static_cast<int>(SvfFilter::Type::BandPass);
}

void EffectsTest::test_eq8BandParametricEffect_defaultQ_shouldBeAbsentWhereNothingIsShaped()
{
    QFETCH(int, type);

    // Nothing is being shaped, so there is no width to have an opinion about, and the dialog leaves
    // whatever Q the band already had rather than inventing one.
    QVERIFY(!Eq8BandParametric::defaultQParameterValue(static_cast<SvfFilter::Type>(type)).has_value());
}

void EffectsTest::test_eq8BandParametricEffect_cutSlope_shouldDefaultToTwelve()
{
    // 12 dB/oct is what a cut band has always been, so a project that never touches this keeps the
    // curve it was written with.
    Eq8BandParametric eq;
    const auto p = eq.parameter(Constants::NahdXml::xmlKeyBandSlope(0).toStdString());
    QVERIFY(p);
    QCOMPARE(p->get().value(), 0.0f);
}

void EffectsTest::test_eq8BandParametricEffect_cutSlope_shouldSetTheStopBand_data()
{
    QTest::addColumn<int>("slope");
    QTest::addColumn<double>("expectedPerOctave");

    QTest::newRow("12 dB/oct") << 0 << 12.0;
    QTest::newRow("24 dB/oct") << 1 << 24.0;
    QTest::newRow("48 dB/oct") << 2 << 48.0;
}

void EffectsTest::test_eq8BandParametricEffect_cutSlope_shouldSetTheStopBand()
{
    QFETCH(int, slope);
    QFETCH(double, expectedPerOctave);

    // Two octaves below the corner and one below it, which is far enough down for the asymptote to
    // have arrived and not so far that the measurement runs into the noise floor.
    const double lower = eqCutMagnitude(slope, true, 250.0);
    const double upper = eqCutMagnitude(slope, true, 500.0);
    const double measured = upper - lower;

    QVERIFY2(std::abs(measured - expectedPerOctave) < expectedPerOctave * 0.15,
             qPrintable(QString("%1 dB/oct where %2 was asked for").arg(measured).arg(expectedPerOctave)));
}

void EffectsTest::test_eq8BandParametricEffect_cutSlope_shouldHoldTheCorner_data()
{
    QTest::addColumn<int>("slope");

    QTest::newRow("12 dB/oct") << 0;
    QTest::newRow("24 dB/oct") << 1;
    QTest::newRow("48 dB/oct") << 2;
}

void EffectsTest::test_eq8BandParametricEffect_cutSlope_shouldHoldTheCorner()
{
    QFETCH(int, slope);

    // Changing the slope must not move the corner. A cut's level there is the product of its
    // sections' Qs, so applying the band's Q to every section instead of spreading it across them
    // put a Q of 1 three dB up at 24 dB/oct and nine dB up at 48 -- a high pass that boomed at the
    // very frequency it was put there to clear.
    const double atCorner = eqCutMagnitude(slope, true, 1000.0);
    const double reference = eqCutMagnitude(0, true, 1000.0);
    QVERIFY2(std::abs(atCorner - reference) < 1.0,
             qPrintable(QString("%1 dB at the corner against %2 at 12 dB/oct").arg(atCorner).arg(reference)));
}

void EffectsTest::test_eq8BandParametricEffect_cutSlope_shouldNotTouchABell()
{
    // A bell is shaped by its Q and has no slope to set, so the setting must not reach it -- and the
    // dialog greys it out for the same reason.
    const auto makeBell = [](int slope) {
        auto eq = std::make_unique<Eq8BandParametric>();
        eq->setSampleRate(48000.0);
        const auto set = [&eq](const QString & key, float value) {
            if (auto p = eq->parameter(key.toStdString()); p) {
                p->get().setValue(value);
            }
        };
        set(Constants::NahdXml::xmlKeyBandType(0), static_cast<float>(SvfFilter::Type::Bell));
        set(Constants::NahdXml::xmlKeyBandGain(0), 0.75f);
        set(Constants::NahdXml::xmlKeyBandSlope(0), static_cast<float>(slope));
        return eq;
    };

    auto shallow = makeBell(0);
    auto steep = makeBell(2);

    for (int i = 0; i < 512; i++) {
        double a = std::sin(0.1 * i), b = a, c = a, d = a;
        shallow->process(a, b);
        steep->process(c, d);
        QCOMPARE(c, a);
    }
}

void EffectsTest::test_eq8BandParametricEffect_stereoMode_shouldDefaultToMidSide()
{
    Eq8BandParametric effect;
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyStereoMode().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.0f); // 0 == Mid + Side
    }
}

void EffectsTest::test_eq8BandParametricEffect_midMode_shouldAffectMidOnly()
{
    Eq8BandParametric effect;
    effect.setSampleRate(44100.0);
    configureShelfEq(effect, 1.0f); // Mid

    // Pure mid content (L == R) is processed and boosted.
    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < 4000; i++) {
        left = 0.2;
        right = 0.2;
        effect.process(left, right);
    }
    QVERIFY(left > 0.5); // Boosted from 0.2 (+12 dB ~= 0.79)
    QVERIFY(std::abs(left - right) < 1e-9); // Stays balanced (pure mid)

    // Pure side content (L == -R) has zero mid, so it passes through untouched.
    effect.reset();
    for (int i = 0; i < 4000; i++) {
        left = 0.2;
        right = -0.2;
        effect.process(left, right);
    }
    QVERIFY(std::abs(left - 0.2) < 1e-3);
    QVERIFY(std::abs(right + 0.2) < 1e-3);
}

void EffectsTest::test_eq8BandParametricEffect_sideMode_shouldAffectSideOnly()
{
    Eq8BandParametric effect;
    effect.setSampleRate(44100.0);
    configureShelfEq(effect, 2.0f); // Side

    // Pure side content (L == -R) is processed and boosted.
    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < 4000; i++) {
        left = 0.2;
        right = -0.2;
        effect.process(left, right);
    }
    QVERIFY(std::abs(left) > 0.5); // Boosted side
    QVERIFY(std::abs(left + right) < 1e-9); // Stays anti-symmetric (pure side)

    // Pure mid content (L == R) has zero side, so it passes through untouched.
    effect.reset();
    for (int i = 0; i < 4000; i++) {
        left = 0.2;
        right = 0.2;
        effect.process(left, right);
    }
    QVERIFY(std::abs(left - 0.2) < 1e-3);
    QVERIFY(std::abs(right - 0.2) < 1e-3);
}

void EffectsTest::test_eq8BandParametricEffect_midSideMode_shouldAffectBothChannels()
{
    Eq8BandParametric effect;
    effect.setSampleRate(44100.0);
    configureShelfEq(effect, 0.0f); // Mid + Side (default)

    // Pure mid content is boosted.
    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < 4000; i++) {
        left = 0.2;
        right = 0.2;
        effect.process(left, right);
    }
    QVERIFY(left > 0.5);
    QVERIFY(right > 0.5);

    // Pure side content is also boosted (unlike Mid or Side modes, both are processed).
    effect.reset();
    for (int i = 0; i < 4000; i++) {
        left = 0.2;
        right = -0.2;
        effect.process(left, right);
    }
    QVERIFY(std::abs(left) > 0.5);
    QVERIFY(std::abs(right) > 0.5);
}

void EffectsTest::test_eq8BandParametricEffect_autoGain_shouldLevelPinkNoise()
{
    // A +12 dB shelf under 10 kHz lifts nearly everything, so without compensation it is far louder
    Eq8BandParametric effect;
    effect.setSampleRate(48000.0);
    configureShelfEq(effect, 0.0f);
    const double uncompensated = pinkNoiseGainDb(effect);
    QVERIFY2(uncompensated > 6.0, qPrintable(QString::number(uncompensated)));

    effect.reset();
    setAutoGain(effect, true);
    QVERIFY(effect.autoGainDb() < -6.0);
    const double compensated = pinkNoiseGainDb(effect);
    QVERIFY2(std::abs(compensated) < 0.5, qPrintable(QString::number(compensated)));
}

void EffectsTest::test_eq8BandParametricEffect_autoGain_shouldMatchWhatIsHeard()
{
    // The curve includes auto gain, so it has to be heard there too
    Eq8BandParametric effect;
    effect.setSampleRate(48000.0);
    configureShelfEq(effect, 0.0f);
    setAutoGain(effect, true);

    for (const double hz : { 100.0, 1000.0, 15000.0 }) {
        effect.reset();
        double peak = 0.0;
        for (size_t i = 0; i < 28800; i++) {
            double left = std::sin(2.0 * M_PI * hz * static_cast<double>(i) / 48000.0), right = left;
            effect.process(left, right);
            if (i >= 24000) {
                peak = std::max(peak, std::abs(left));
            }
        }
        const double measured = 20.0 * std::log10(peak);
        const double predicted = effect.magnitudeDbAt(hz);
        QVERIFY2(std::abs(measured - predicted) < 0.5,
                 qPrintable(QString("heard %1 dB, drawn %2 dB at %3 Hz").arg(measured).arg(predicted).arg(hz)));
    }
}

void EffectsTest::test_eq8BandParametricEffect_autoGainMidMode_shouldLeaveTheSideAlone()
{
    Eq8BandParametric effect;
    effect.setSampleRate(44100.0);
    configureShelfEq(effect, 1.0f); // Mid
    setAutoGain(effect, true);
    QVERIFY(effect.autoGainDb() < -6.0);
    QCOMPARE(effect.magnitudeDbAt(1000.0, Eq8BandParametric::Path::Side), 0.0);

    // Pure side content is passed through exactly, not turned down with the mid
    for (int i = 0; i < 4000; i++) {
        double left = 0.2;
        double right = -0.2;
        effect.process(left, right);
        QVERIFY(left == 0.2);
        QVERIFY(right == -0.2);
    }
}

void EffectsTest::test_eq8BandParametricEffect_autoGainOff_shouldLeaveOutputUnchanged()
{
    // Switched on and back off, the output is bit for bit that of an equalizer that never had it
    Eq8BandParametric reference;
    Eq8BandParametric toggled;
    for (auto * effect : { &reference, &toggled }) {
        effect->setSampleRate(48000.0);
        configureShelfEq(*effect, 0.0f);
    }
    const auto run = [&](int frames, bool compare) {
        for (int i = 0; i < frames; i++) {
            const double input = std::sin(static_cast<double>(i) * 0.05);
            double referenceLeft = input;
            double referenceRight = -input * 0.5;
            double toggledLeft = referenceLeft;
            double toggledRight = referenceRight;
            reference.process(referenceLeft, referenceRight);
            toggled.process(toggledLeft, toggledRight);
            if (compare) {
                QVERIFY(toggledLeft == referenceLeft);
                QVERIFY(toggledRight == referenceRight);
            }
        }
    };
    setAutoGain(toggled, true);
    run(4800, false);
    setAutoGain(toggled, false);
    QCOMPARE(toggled.autoGainDb(), 0.0);
    // Past the ramp back
    run(960, false);
    run(4800, true);
}

void EffectsTest::test_eq8BandParametricEffect_outputGain_shouldScaleBothPaths()
{
    // The whole output, the path a Mid mode leaves unshaped included, and on the curve as well
    Eq8BandParametric effect;
    effect.setSampleRate(44100.0);
    configureShelfEq(effect, 1.0f); // Mid
    if (auto p = effect.parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
        p->get().setValue(0.25f); // -6 dB
    }
    effect.sync();
    QVERIFY(std::abs(effect.magnitudeDbAt(1000.0, Eq8BandParametric::Path::Side) + 6.0) < 1e-9);

    double left = 0.0;
    double right = 0.0;
    for (int i = 0; i < 4000; i++) {
        left = 0.2;
        right = -0.2;
        effect.process(left, right);
    }
    QVERIFY(std::abs(left - 0.2 * std::pow(10.0, -6.0 / 20.0)) < 1e-9);
}

void EffectsTest::test_clipperEffect_shouldClipSignal()
{
    Clipper effect;

    // Test Hard Clipping
    {
        effect.reset();
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
            p->get().setValue(0.0f); // Hard
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
            p->get().setValue(0.5f); // -12dB approx 0.2511
        }
        effect.sync();

        const auto threshold = Utils::Dsp::dbToLinear(-12.0f);
        auto left = 1.0;
        auto right = 1.0;
        effect.process(left, right);

        QCOMPARE(static_cast<float>(left), threshold);
        QCOMPARE(static_cast<float>(right), threshold);

        left = -1.0;
        right = -1.0;
        effect.process(left, right);
        QCOMPARE(static_cast<float>(left), -threshold);
        QCOMPARE(static_cast<float>(right), -threshold);
    }

    // Test Soft Clipping (Tanh)
    {
        effect.reset();
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
            p->get().setValue(1.0f); // Soft
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
            p->get().setValue(1.0f); // 0dB = 1.0
        }
        effect.sync();

        auto left = 1.0;
        auto right = 1.0;
        effect.process(left, right);

        // tanh(1.0) is approx 0.7615
        QVERIFY(left < 1.0);
        QVERIFY(left > 0.76);
    }

    // Test Gain
    {
        effect.reset();
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
            p->get().setValue(0.0f); // Hard
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
            p->get().setValue(1.0f); // 0dB = 1.0
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
            p->get().setValue(0.75f); // +12dB = 3.98 approx
        }
        effect.sync();

        auto left = 0.5;
        auto right = 0.5;
        effect.process(left, right);

        const auto expected = 0.5 * Utils::Dsp::dbToLinear(12.0f);
        QCOMPARE(static_cast<float>(left), expected);
    }
}

void EffectsTest::test_saturatorEffect_shouldShapeSignalPerMode()
{
    Saturator effect;

    // Tape mode: unity drive, full wet, open tone -> plain tanh shaping
    {
        effect.reset();
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
            p->get().setValue(0.0f); // Tape
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString()); p) {
            p->get().setValue(0.0f); // 0dB
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyTone().toStdString()); p) {
            p->get().setValue(1.0f); // Fully open, filter bypassed
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMix().toStdString()); p) {
            p->get().setValue(1.0f); // Fully wet
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
            p->get().setValue(0.5f); // 0dB
        }
        effect.sync();

        auto left = 1.0;
        auto right = 1.0;
        effect.process(left, right);

        QCOMPARE(static_cast<float>(left), static_cast<float>(std::tanh(1.0)));
        QCOMPARE(static_cast<float>(right), static_cast<float>(std::tanh(1.0)));
    }

    // Diode mode: heavy drive should saturate to unity
    {
        effect.reset();
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
            p->get().setValue(2.0f); // Diode
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString()); p) {
            p->get().setValue(1.0f); // +24dB
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyTone().toStdString()); p) {
            p->get().setValue(1.0f);
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMix().toStdString()); p) {
            p->get().setValue(1.0f);
        }
        if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
            p->get().setValue(0.5f);
        }
        effect.sync();

        auto left = 1.0;
        auto right = -1.0;
        effect.process(left, right);

        QCOMPARE(static_cast<float>(left), 1.0f);
        QCOMPARE(static_cast<float>(right), -1.0f);
    }
}

void EffectsTest::test_saturatorEffect_shouldRespectMix()
{
    Saturator effect;
    effect.reset();

    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString()); p) {
        p->get().setValue(1.0f); // Heavy drive so wet/dry clearly differ
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMix().toStdString()); p) {
        p->get().setValue(0.0f); // Fully dry
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
        p->get().setValue(0.5f); // 0dB
    }
    effect.sync();

    auto left = 0.3;
    auto right = -0.4;
    effect.process(left, right);

    QCOMPARE(static_cast<float>(left), 0.3f);
    QCOMPARE(static_cast<float>(right), -0.4f);
}

void EffectsTest::test_saturatorEffect_shouldReportSaturationMeter()
{
    Saturator effect;
    effect.reset();

    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
        p->get().setValue(2.0f); // Diode
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString()); p) {
        p->get().setValue(1.0f); // +24dB, drives well past the shaping knee
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMix().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    effect.sync();

    QCOMPARE(effect.saturationDb(), 0.0f);

    auto left = 1.0;
    auto right = 1.0;
    effect.process(left, right);

    QVERIFY(effect.saturationDb() < 0.0f);
}

void EffectsTest::test_filterStability_shouldHandleChangingCutoff()
{
    LowPassFilter lp;
    HighPassFilter hp;

    for (int i = 0; i < 1000; ++i) {
        double left = 1.0;
        double right = 1.0;
        const float cutoff = 0.5f + 0.49f * std::sin(i * 0.1f);

        lp.setCutoff(cutoff);
        hp.setCutoff(cutoff);

        lp.process(left, right);
        hp.process(left, right);

        QVERIFY(!std::isnan(left));
        QVERIFY(!std::isnan(right));
    }
}

void EffectsTest::test_cascadedSvfStability_shouldHandleRapidParameterChanges()
{
    CascadedSvf filter {};
    filter.setSampleRate(static_cast<uint32_t>(Constants::defaultSampleRate()));

    // Stress test: Rapidly change parameters
    for (int i = 0; i < 1000; ++i) {
        filter.setCutoff(0.5 + 0.49 * std::sin(i * 0.1));
        filter.setResonance(0.5 + 0.49 * std::cos(i * 0.05));

        double out = filter.process(1.0);
        QVERIFY(!std::isnan(out));
        QVERIFY(!std::isinf(out));
    }

    // Check for NaN recovery
    filter.setCutoff(0.5);
    filter.setResonance(0.5);
    double out = filter.process(1.0);
    QVERIFY(!std::isnan(out));
}

void EffectsTest::test_chorusEffect_shouldProcessAudio()
{
    Chorus effect;
    effect.setSampleRate(44100.0);
    effect.setRate(1.0);
    effect.setDepth(0.5);
    effect.setDelay(20.0);
    effect.setMix(1.0); // Wet only

    // Process some silence to initialize
    for (int i = 0; i < 1000; i++) {
        double l = 0.0, r = 0.0;
        effect.process(l, r);
    }

    bool signalDetected = false;
    // Process enough samples to reach the delay (~20ms @ 44.1kHz = 882 samples)
    // plus some extra for modulation and filters
    for (int i = 0; i < 5000; i++) {
        // Use a sine wave to avoid DC issues with HPF
        double input = std::sin(2.0 * M_PI * 440.0 * i / 44100.0);
        double l = input, r = input;
        effect.process(l, r);
        if (i > 1500) {
            if (std::abs(l) > 0.1 || std::abs(r) > 0.1) {
                signalDetected = true;
                break;
            }
        }
    }
    QVERIFY(signalDetected);
}

void EffectsTest::test_parameterDefaults_everyEffect_shouldBeWhereTheEffectStarts()
{
    // A preset starts by resetting every parameter to its default, so a default that is not where
    // the effect starts changes whatever the preset does not set
    EffectFactory::init();
    QStringList mismatches;
    for (auto && typeId : EffectFactory::typeIds()) {
        const auto effect = EffectFactory::createEffect(typeId);
        QVERIFY(effect);
        for (auto && [name, parameter] : effect->parameters()) {
            // In the integer the project saves, so that a default rounded onto it counts as the same
            if (std::abs(parameter.xmlValue() - parameter.xmlDefault()) > 1) {
                mismatches << QString::fromStdString(typeId + "." + name) + QString { ": starts at %1, default %2" }.arg(parameter.value()).arg(parameter.defaultValue());
            }
        }
    }
    QVERIFY2(mismatches.isEmpty(), qPrintable(mismatches.join("\n")));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(effects_test, noteahead::EffectsTest)
