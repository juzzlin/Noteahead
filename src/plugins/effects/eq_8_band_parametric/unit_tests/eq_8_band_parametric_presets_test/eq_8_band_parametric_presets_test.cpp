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

#include "eq_8_band_parametric_presets_test.hpp"

#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/parameter_mapper.hpp"
#include "../../../../../domain/dsp/audio_context.hpp"
#include "../../../../../domain/dsp/svf_filter.hpp"
#include "../../../gain/gain.hpp"
#include "../../eq_8_band_parametric.hpp"
#include "../../eq_8_band_parametric_keys.hpp"
#include "../../eq_8_band_parametric_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <set>
#include <vector>

namespace noteahead {

namespace {

constexpr size_t BandCount = 8;
constexpr double SampleRate = 48000.0;

//! One band read back out of an effect in the units the source notes are written in. The whole point
//! of the table is that these come back as the hertz and decibels that went in, so the test reads
//! them the way a user would rather than comparing knob positions.
struct Band
{
    SvfFilter::Type type { SvfFilter::Type::Bypass };
    double hz { 0.0 };
    double db { 0.0 };
    double q { 0.0 };
    int slope { 0 };
};

double parameterOf(const Eq8BandParametric & eq, const QString & key)
{
    const auto p = eq.parameter(key.toStdString());
    return p ? static_cast<double>(p->get().value()) : 0.0;
}

Band bandOf(const Eq8BandParametric & eq, size_t index)
{
    namespace C = Constants::NahdXml;
    return Band {
        static_cast<SvfFilter::Type>(std::lround(parameterOf(eq, C::xmlKeyBandType(index)))),
        ParameterMapper::mapLogFrequency(parameterOf(eq, C::xmlKeyBandFreq(index)), 20.0, 20000.0),
        -24.0 + parameterOf(eq, C::xmlKeyBandGain(index)) * 48.0,
        ParameterMapper::mapExponential(parameterOf(eq, C::xmlKeyBandQ(index)), 0.1, 10.0),
        static_cast<int>(std::lround(parameterOf(eq, C::xmlKeyBandSlope(index))))
    };
}

//! Every band of the named preset that is doing something, in the order the preset put them in.
std::vector<Band> activeBandsOf(const QString & presetName)
{
    const auto & presets = Eq8BandParametricPresets::presets();
    const auto it = std::ranges::find_if(presets, [&](const EffectPreset & preset) {
        return preset.name == presetName.toStdString();
    });
    if (it == presets.end()) {
        return {};
    }

    Eq8BandParametric eq;
    eq.setSampleRate(SampleRate);
    eq.applyFactoryPreset(static_cast<size_t>(std::distance(presets.begin(), it)));

    std::vector<Band> bands;
    for (size_t i = 0; i < BandCount; i++) {
        if (const auto band = bandOf(eq, i); band.type != SvfFilter::Type::Bypass) {
            bands.push_back(band);
        }
    }
    return bands;
}

//! Level the effect passes at \a hz, in dB relative to the input. Measured rather than derived, so
//! it covers the filters actually being configured and not merely the parameters being written.
double responseDb(Eq8BandParametric & eq, double hz)
{
    // Long enough for the filters to settle before anything is measured, and an exact number of
    // cycles of the measured tone so the sum is not biased by a partial one.
    const auto cycles = 200;
    const auto samplesPerCycle = SampleRate / hz;
    const auto settle = static_cast<int>(samplesPerCycle * 50);
    const auto measured = static_cast<int>(samplesPerCycle * cycles);

    double inputSquared = 0.0;
    double outputSquared = 0.0;
    for (int i = 0; i < settle + measured; i++) {
        const auto phase = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / SampleRate;
        const auto sample = std::sin(phase);
        auto left = sample;
        auto right = sample;
        eq.process(left, right);
        if (i >= settle) {
            inputSquared += sample * sample;
            outputSquared += left * left;
        }
    }
    if (inputSquared <= 0.0 || outputSquared <= 0.0) {
        return -200.0;
    }
    return 10.0 * std::log10(outputSquared / inputSquared);
}

std::unique_ptr<Eq8BandParametric> presetLoaded(const QString & presetName)
{
    const auto & presets = Eq8BandParametricPresets::presets();
    const auto it = std::ranges::find_if(presets, [&](const EffectPreset & preset) {
        return preset.name == presetName.toStdString();
    });
    auto eq = std::make_unique<Eq8BandParametric>();
    eq->setSampleRate(SampleRate);
    if (it != presets.end()) {
        eq->applyFactoryPreset(static_cast<size_t>(std::distance(presets.begin(), it)));
    }
    return eq;
}

} // namespace

void Eq8BandParametricPresetsTest::test_presets_shouldNotBeEmpty()
{
    QVERIFY(Eq8BandParametricPresets::presets().size() > 1);
}

void Eq8BandParametricPresetsTest::test_presets_names_shouldBeUniqueAndNonEmpty()
{
    std::set<std::string> seen;
    for (const auto & preset : Eq8BandParametricPresets::presets()) {
        QVERIFY(!preset.name.empty());
        QVERIFY2(seen.insert(preset.name).second, preset.name.c_str());
    }
}

void Eq8BandParametricPresetsTest::test_presets_flat_shouldComeFirst()
{
    // Flat is the way back from any other preset, so it is the one entry whose position matters.
    QCOMPARE(Eq8BandParametricPresets::presets().front().name, std::string { "Flat" });
}

void Eq8BandParametricPresetsTest::test_presets_afterFlat_shouldBeAlphabetical()
{
    const auto & presets = Eq8BandParametricPresets::presets();
    for (size_t i = 2; i < presets.size(); i++) {
        QVERIFY2(presets.at(i - 1).name < presets.at(i).name,
                 (presets.at(i - 1).name + " should sort before " + presets.at(i).name).c_str());
    }
}

void Eq8BandParametricPresetsTest::test_presets_shouldNameOnlyKnownParameters()
{
    // A key the effect does not have is applied to nothing and fails silently, so a typo in the
    // table would otherwise only show up as a preset that does less than it says.
    const Eq8BandParametric eq;
    for (const auto & preset : Eq8BandParametricPresets::presets()) {
        for (const auto & [name, value] : preset.parameters) {
            QVERIFY2(eq.parameter(name).has_value(), (preset.name + ": " + name).c_str());
        }
    }
}

void Eq8BandParametricPresetsTest::test_presets_shouldFitTheAvailableBands()
{
    for (const auto & preset : Eq8BandParametricPresets::presets()) {
        const auto bands = activeBandsOf(QString::fromStdString(preset.name));
        QVERIFY2(bands.size() <= BandCount, preset.name.c_str());
    }
}

void Eq8BandParametricPresetsTest::test_presets_bandsInUse_shouldRunLowToHigh()
{
    // The dialog draws band 1 to band 8 left to right, so a preset whose bands ascend in frequency
    // reads across like the curve it makes.
    for (const auto & preset : Eq8BandParametricPresets::presets()) {
        const auto bands = activeBandsOf(QString::fromStdString(preset.name));
        for (size_t i = 1; i < bands.size(); i++) {
            QVERIFY2(bands.at(i).hz >= bands.at(i - 1).hz * 0.999, preset.name.c_str());
        }
    }
}

void Eq8BandParametricPresetsTest::test_presets_gains_shouldStayWithinAFewDecibels()
{
    // These are starting points, and a starting point should never lock in an aggressive move.
    for (const auto & preset : Eq8BandParametricPresets::presets()) {
        for (const auto & band : activeBandsOf(QString::fromStdString(preset.name))) {
            QVERIFY2(std::abs(band.db) <= 3.0, preset.name.c_str());
        }
    }
}

void Eq8BandParametricPresetsTest::test_presets_lowMidCuts_shouldStayGentleAndFocused()
{
    // Prevent wide, heavy low-mid scoops that cumulatively hollow out a full mix.
    for (const auto & preset : Eq8BandParametricPresets::presets()) {
        for (const auto & band : activeBandsOf(QString::fromStdString(preset.name))) {
            if (band.type == SvfFilter::Type::Bell && band.hz >= 200.0 && band.hz <= 500.0 && band.db < 0.0) {
                QVERIFY2(band.db >= -2.0, preset.name.c_str());
                QVERIFY2(band.q >= 1.35, preset.name.c_str());
            }
        }
    }
}

void Eq8BandParametricPresetsTest::test_flat_shouldBypassEveryBand()
{
    QVERIFY(activeBandsOf("Flat").empty());

    auto eq = presetLoaded("Flat");
    QVERIFY(std::abs(responseDb(*eq, 50.0)) < 0.01);
    QVERIFY(std::abs(responseDb(*eq, 1000.0)) < 0.01);
    QVERIFY(std::abs(responseDb(*eq, 10000.0)) < 0.01);
}

void Eq8BandParametricPresetsTest::test_leadVocal_shouldMatchTheSourceNotes()
{
    // 85 Hz high pass, -1.5 dB at 260 Hz (Q 2.0), +1.5 dB at 3.5 kHz, +1.5 dB shelf at 12 kHz.
    const auto bands = activeBandsOf("Lead Vocal");
    QCOMPARE(bands.size(), size_t { 4 });

    QCOMPARE(bands.at(0).type, SvfFilter::Type::LowCut);
    QVERIFY(std::abs(bands.at(0).hz - 85.0) < 1.0);

    QCOMPARE(bands.at(1).type, SvfFilter::Type::Bell);
    QVERIFY(std::abs(bands.at(1).hz - 260.0) < 2.0);
    QVERIFY(std::abs(bands.at(1).db + 1.5) < 0.05);

    QCOMPARE(bands.at(2).type, SvfFilter::Type::Bell);
    QVERIFY(std::abs(bands.at(2).hz - 3500.0) < 20.0);
    QVERIFY(std::abs(bands.at(2).db - 1.5) < 0.05);

    QCOMPARE(bands.at(3).type, SvfFilter::Type::HighShelf);
    QVERIFY(std::abs(bands.at(3).hz - 12000.0) < 60.0);
    QVERIFY(std::abs(bands.at(3).db - 1.5) < 0.05);
}

void Eq8BandParametricPresetsTest::test_masterBus_shouldMatchTheSourceNotes()
{
    // 25 Hz high pass, +1.0 dB at 75 Hz (Q 0.8), and a gentle +1.0 dB air shelf at 14 kHz.
    const auto bands = activeBandsOf("Master Bus");
    QCOMPARE(bands.size(), size_t { 3 });

    QCOMPARE(bands.at(0).type, SvfFilter::Type::LowCut);
    QVERIFY(std::abs(bands.at(0).hz - 25.0) < 0.5);
    QVERIFY(std::abs(bands.at(1).hz - 75.0) < 1.0);
    QVERIFY(std::abs(bands.at(1).db - 1.0) < 0.05);

    QCOMPARE(bands.at(2).type, SvfFilter::Type::HighShelf);
    QVERIFY(std::abs(bands.at(2).hz - 14000.0) < 70.0);
    QVERIFY(std::abs(bands.at(2).db - 1.0) < 0.05);
}

void Eq8BandParametricPresetsTest::test_highPass_shouldBe12DbPerOctave()
{
    // One EQ band is a second-order section, so the high pass in every preset is 12 dB/octave, with
    // its corner 3 dB down. Measured rather than derived, since a Q other than 0.707 would dip or
    // peak there instead and nothing in the parameters would say so.
    auto eq = presetLoaded("Hi-Hats & Cymbals");

    const auto atCorner = responseDb(*eq, 350.0);
    const auto oneOctaveBelow = responseDb(*eq, 175.0);
    const auto twoOctavesBelow = responseDb(*eq, 87.5);

    QVERIFY2(std::abs(atCorner + 3.0) < 1.0, qPrintable(QString::number(atCorner)));

    const auto secondOctave = oneOctaveBelow - twoOctavesBelow;
    QVERIFY2(secondOctave > 9.0 && secondOctave < 15.0, qPrintable(QString::number(secondOctave)));
}

void Eq8BandParametricPresetsTest::test_highPass_shouldCostOneBand()
{
    // A 24 dB/octave slope would take two bands at two different Q values, which reads in the dialog
    // as a band duplicated by mistake and leaves less room for the moves a starting point is for.
    for (const auto & preset : Eq8BandParametricPresets::presets()) {
        size_t lowCuts = 0;
        for (const auto & band : activeBandsOf(QString::fromStdString(preset.name))) {
            if (band.type == SvfFilter::Type::LowCut) {
                lowCuts++;
            }
        }
        QVERIFY2(lowCuts <= 1, preset.name.c_str());
    }
}

void Eq8BandParametricPresetsTest::test_oneOctaveBell_shouldUseTheQThatSpansAnOctave()
{
    // "A one-octave bell" is Q of about 1.41, not the 1.0 the phrase invites, and every preset that
    // the notes give without a Q depends on that.
    const auto vocalBands = activeBandsOf("Lead Vocal");
    QVERIFY(std::abs(vocalBands.at(2).q - 1.4142) < 0.02);

    const auto kickBands = activeBandsOf("Kick Drum");
    QVERIFY(std::abs(kickBands.at(1).q - 1.4142) < 0.02);
}

void Eq8BandParametricPresetsTest::test_applyFactoryPreset_shouldReachTheAudio()
{
    // A preset that writes parameters but never reaches the filters would pass every check above.
    auto eq = presetLoaded("Hi-Hats & Cymbals");
    // 50 Hz is one seventh of the 350 Hz corner, where a second-order high pass rolls well below -15 dB.
    const auto belowCorner = responseDb(*eq, 50.0);
    QVERIFY2(belowCorner < -15.0, qPrintable(QString::number(belowCorner)));
    QVERIFY(responseDb(*eq, 16000.0) > 1.0);
}

void Eq8BandParametricPresetsTest::test_applyFactoryPreset_shouldReplaceThePreviousPreset()
{
    // A preset is the whole panel: what the next one does not name has to go back to its default,
    // or the two would pile up.
    const auto & presets = Eq8BandParametricPresets::presets();
    const auto indexOf = [&presets](const std::string & name) {
        return static_cast<size_t>(std::distance(presets.begin(), std::ranges::find_if(presets, [&](const EffectPreset & p) {
                                                     return p.name == name;
                                                 })));
    };

    Eq8BandParametric eq;
    eq.setSampleRate(SampleRate);
    QVERIFY(eq.applyFactoryPreset(indexOf("Lead Vocal")));
    QVERIFY(eq.applyFactoryPreset(indexOf("Strings")));

    // Strings uses two bands; the vocal's further two must not have survived into it.
    size_t active = 0;
    for (size_t i = 0; i < BandCount; i++) {
        if (bandOf(eq, i).type != SvfFilter::Type::Bypass) {
            active++;
        }
    }
    QCOMPARE(active, size_t { 2 });

    QVERIFY2(std::abs(responseDb(eq, 3500.0)) < 0.25, "Lead Vocal's 3.5 kHz presence boost must be gone");
}

void Eq8BandParametricPresetsTest::test_applyFactoryPreset_outOfRange_shouldFail()
{
    Eq8BandParametric eq;
    QVERIFY(!eq.applyFactoryPreset(Eq8BandParametricPresets::presets().size()));
}

void Eq8BandParametricPresetsTest::test_factoryPresets_defaultEffect_shouldOfferNone()
{
    // An effect that ships no patches gets an empty list from the base class rather than having to
    // say so, which is what keeps the preset row out of the dialogs that have nothing to show.
    const Gain gain;
    QVERIFY(gain.factoryPresets().empty());
}

void Eq8BandParametricPresetsTest::test_inactiveBands_shouldProduceIdenticalAudio()
{
    namespace C = Constants::NahdXml;
    constexpr uint32_t Frames { 256 };
    const auto setParam = [](Eq8BandParametric & eq, const QString & key, float value) {
        if (const auto p = eq.parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };

    // All flat/inactive types should act as exact identity regardless of band index.
    Eq8BandParametric flatEq;
    flatEq.setSampleRate(SampleRate);
    setParam(flatEq, C::xmlKeyBandType(0), static_cast<float>(SvfFilter::Type::Bypass));
    setParam(flatEq, C::xmlKeyBandType(1), static_cast<float>(SvfFilter::Type::Bell));
    setParam(flatEq, C::xmlKeyBandGain(1), 0.5f); // 0 dB
    setParam(flatEq, C::xmlKeyBandType(2), static_cast<float>(SvfFilter::Type::LowShelf));
    setParam(flatEq, C::xmlKeyBandGain(2), 0.5f);
    setParam(flatEq, C::xmlKeyBandType(3), static_cast<float>(SvfFilter::Type::HighShelf));
    setParam(flatEq, C::xmlKeyBandGain(3), 0.5f);
    flatEq.sync();

    std::vector<double> source(Frames * 2, 0.0);
    for (uint32_t i = 0; i < Frames; i++) {
        source[i * 2] = 0.6 * std::sin(2.0 * std::numbers::pi * 440.0 * i / SampleRate);
        source[i * 2 + 1] = 0.4 * std::cos(2.0 * std::numbers::pi * 1200.0 * i / SampleRate);
    }

    auto flatBuffer = source;
    AudioContext flatCtx;
    flatCtx.buffer = flatBuffer;
    flatCtx.frameCount = Frames;
    flatCtx.sampleRate = static_cast<uint32_t>(SampleRate);
    flatEq.processBlock(flatCtx);
    for (size_t i = 0; i < source.size(); i++) {
        QVERIFY2(std::abs(flatBuffer[i] - source[i]) < 1.0e-12, "Flat inactive bands should pass audio unchanged");
    }

    // Sparse active bands separated by flat/bypassed bands must match compact active bands across all stereo modes.
    for (const int mode : { 0, 1, 2 }) {
        Eq8BandParametric sparseEq;
        sparseEq.setSampleRate(SampleRate);
        setParam(sparseEq, C::xmlKeyStereoMode(), static_cast<float>(mode));
        setParam(sparseEq, C::xmlKeyBandType(0), static_cast<float>(SvfFilter::Type::LowCut));
        setParam(sparseEq, C::xmlKeyBandFreq(0), 0.25f);
        setParam(sparseEq, C::xmlKeyBandType(1), static_cast<float>(SvfFilter::Type::Bell));
        setParam(sparseEq, C::xmlKeyBandGain(1), 0.5f); // 0 dB -> inactive
        setParam(sparseEq, C::xmlKeyBandType(2), static_cast<float>(SvfFilter::Type::Bell));
        setParam(sparseEq, C::xmlKeyBandFreq(2), 0.55f);
        setParam(sparseEq, C::xmlKeyBandGain(2), 0.65f);
        setParam(sparseEq, C::xmlKeyBandType(3), static_cast<float>(SvfFilter::Type::LowShelf));
        setParam(sparseEq, C::xmlKeyBandGain(3), 0.5f); // 0 dB -> inactive
        setParam(sparseEq, C::xmlKeyBandType(4), static_cast<float>(SvfFilter::Type::HighShelf));
        setParam(sparseEq, C::xmlKeyBandFreq(4), 0.75f);
        setParam(sparseEq, C::xmlKeyBandGain(4), 0.35f);
        setParam(sparseEq, C::xmlKeyBandType(5), static_cast<float>(SvfFilter::Type::Bypass));
        setParam(sparseEq, C::xmlKeyBandType(6), static_cast<float>(SvfFilter::Type::Bypass));
        setParam(sparseEq, C::xmlKeyBandType(7), static_cast<float>(SvfFilter::Type::Notch));
        setParam(sparseEq, C::xmlKeyBandFreq(7), 0.65f);
        sparseEq.sync();

        Eq8BandParametric compactEq;
        compactEq.setSampleRate(SampleRate);
        setParam(compactEq, C::xmlKeyStereoMode(), static_cast<float>(mode));
        setParam(compactEq, C::xmlKeyBandType(0), static_cast<float>(SvfFilter::Type::LowCut));
        setParam(compactEq, C::xmlKeyBandFreq(0), 0.25f);
        setParam(compactEq, C::xmlKeyBandType(1), static_cast<float>(SvfFilter::Type::Bell));
        setParam(compactEq, C::xmlKeyBandFreq(1), 0.55f);
        setParam(compactEq, C::xmlKeyBandGain(1), 0.65f);
        setParam(compactEq, C::xmlKeyBandType(2), static_cast<float>(SvfFilter::Type::HighShelf));
        setParam(compactEq, C::xmlKeyBandFreq(2), 0.75f);
        setParam(compactEq, C::xmlKeyBandGain(2), 0.35f);
        setParam(compactEq, C::xmlKeyBandType(3), static_cast<float>(SvfFilter::Type::Notch));
        setParam(compactEq, C::xmlKeyBandFreq(3), 0.65f);
        compactEq.sync();

        auto sparseBuffer = source;
        AudioContext sparseCtx;
        sparseCtx.buffer = sparseBuffer;
        sparseCtx.frameCount = Frames;
        sparseCtx.sampleRate = static_cast<uint32_t>(SampleRate);
        sparseEq.processBlock(sparseCtx);

        auto compactBuffer = source;
        for (uint32_t i = 0; i < Frames; i++) {
            compactEq.process(compactBuffer[i * 2], compactBuffer[i * 2 + 1]);
        }

        for (size_t i = 0; i < source.size(); i++) {
            QVERIFY2(std::abs(sparseBuffer[i] - compactBuffer[i]) < 1.0e-12,
                     qPrintable(QString { "Mismatch at stereo mode %1 sample %2" }.arg(mode).arg(i)));
        }
    }
}

void Eq8BandParametricPresetsTest::test_percussionPresets_shouldExistWithExpectedHighPasses()
{
    const auto rimBands = activeBandsOf("Rim");
    const auto crashBands = activeBandsOf("Crash");
    const auto openHatBands = activeBandsOf("Open Hi-Hat");
    const auto closedHatBands = activeBandsOf("Closed Hi-Hat");

    QVERIFY(!rimBands.empty());
    QVERIFY(!crashBands.empty());
    QVERIFY(!openHatBands.empty());
    QVERIFY(!closedHatBands.empty());

    QCOMPARE(rimBands.at(0).type, SvfFilter::Type::LowCut);
    QCOMPARE(crashBands.at(0).type, SvfFilter::Type::LowCut);
    QCOMPARE(openHatBands.at(0).type, SvfFilter::Type::LowCut);
    QCOMPARE(closedHatBands.at(0).type, SvfFilter::Type::LowCut);

    QCOMPARE(rimBands.at(0).slope, 0);
    QCOMPARE(crashBands.at(0).slope, 0);
    QCOMPARE(openHatBands.at(0).slope, 0);
    QCOMPARE(closedHatBands.at(0).slope, 0);

    const double rimHz { rimBands.at(0).hz };
    const double crashHz { crashBands.at(0).hz };
    const double openHatHz { openHatBands.at(0).hz };
    const double closedHatHz { closedHatBands.at(0).hz };

    QVERIFY(std::abs(rimHz - 200.0) < 1.5);
    QVERIFY(std::abs(crashHz - 300.0) < 2.0);
    QVERIFY(std::abs(openHatHz - 400.0) < 2.5);
    QVERIFY(std::abs(closedHatHz - 500.0) < 3.0);
    QVERIFY(rimHz < crashHz && crashHz < openHatHz && openHatHz < closedHatHz);
}

void Eq8BandParametricPresetsTest::test_kickAndBassPresets_shouldUse24DbPerOctaveHighPass()
{
    for (const QString name : { "808 Kick", "909 Kick", "Kick Drum", "Bass Guitar", "Synth Bass" }) {
        const auto bands { activeBandsOf(name) };
        QVERIFY2(!bands.empty(), qPrintable(name));
        QCOMPARE(bands.at(0).type, SvfFilter::Type::LowCut);
        QCOMPARE(bands.at(0).slope, 1);
    }

    const auto assertNonBassHpf = [](const QString & name, double expectedHz, double toleranceHz) {
        const auto bands { activeBandsOf(name) };
        QVERIFY2(!bands.empty(), qPrintable(name));
        QCOMPARE(bands.at(0).type, SvfFilter::Type::LowCut);
        QCOMPARE(bands.at(0).slope, 0);
        QVERIFY2(std::abs(bands.at(0).hz - expectedHz) < toleranceHz,
                 qPrintable(QString { "%1 hz=%2" }.arg(name).arg(bands.at(0).hz)));
    };
    assertNonBassHpf("Master Bus", 25.0, 0.5);
    assertNonBassHpf("Choir", 150.0, 1.5);
    assertNonBassHpf("Strings", 120.0, 1.5);
    assertNonBassHpf("Snare Drum", 120.0, 1.5);
    assertNonBassHpf("Synth Lead", 150.0, 1.5);
    assertNonBassHpf("Pads", 180.0, 1.5);
    assertNonBassHpf("Clap", 200.0, 1.5);

    // Measure Bass Guitar (35 Hz corner; first bell is far up at 100 Hz) to confirm 24 dB/oct slope.
    auto bassEq { presetLoaded("Bass Guitar") };
    const double atCorner { responseDb(*bassEq, 35.0) };
    const double oneOctaveBelow { responseDb(*bassEq, 17.5) };
    const double firstOctaveDrop { atCorner - oneOctaveBelow };
    QVERIFY2(std::abs(atCorner + 3.0) < 1.0, qPrintable(QString::number(atCorner)));
    QVERIFY2(firstOctaveDrop > 18.0 && firstOctaveDrop < 24.0, qPrintable(QString::number(firstOctaveDrop)));

    // Switching from a 24 dB/oct preset back to a 12 dB/oct preset must reset band 0 slope to 0.
    const auto & presets { Eq8BandParametricPresets::presets() };
    const auto indexOf = [&presets](const std::string & name) {
        return static_cast<size_t>(std::distance(presets.begin(), std::ranges::find_if(presets, [&](const EffectPreset & p) {
                                                     return p.name == name;
                                                 })));
    };
    Eq8BandParametric eq;
    eq.setSampleRate(SampleRate);
    QVERIFY(eq.applyFactoryPreset(indexOf("808 Kick")));
    QCOMPARE(bandOf(eq, 0).slope, 1);
    QVERIFY(eq.applyFactoryPreset(indexOf("Pads")));
    QCOMPARE(bandOf(eq, 0).slope, 0);
}

void Eq8BandParametricPresetsTest::test_kickAndSynthBassPresets_shouldUseUpdatedLowMidCuts()
{
    const auto assertCut = [](const QString & presetName, double expectedHz, double expectedDb, double expectedQ) {
        const auto bands { activeBandsOf(presetName) };
        const auto it { std::ranges::find_if(bands, [](const Band & band) {
            return band.type == SvfFilter::Type::Bell && band.db < 0.0;
        }) };
        QVERIFY2(it != bands.end(), qPrintable(presetName));
        QVERIFY2(std::abs(it->hz - expectedHz) < 2.5, qPrintable(QString { "%1 hz=%2" }.arg(presetName).arg(it->hz)));
        QVERIFY2(std::abs(it->db - expectedDb) < 0.05, qPrintable(QString { "%1 db=%2" }.arg(presetName).arg(it->db)));
        QVERIFY2(std::abs(it->q - expectedQ) < 0.05, qPrintable(QString { "%1 q=%2" }.arg(presetName).arg(it->q)));
    };

    assertCut("808 Kick", 300.0, -2.0, 1.4);
    assertCut("909 Kick", 300.0, -2.0, 1.4);
    assertCut("Kick Drum", 300.0, -2.0, 1.4);
    assertCut("Synth Bass", 350.0, -2.0, 1.4);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(eq_8_band_parametric_presets_test, noteahead::Eq8BandParametricPresetsTest)
