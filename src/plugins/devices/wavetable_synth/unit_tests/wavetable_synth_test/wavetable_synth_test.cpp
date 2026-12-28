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

#include "wavetable_synth_test.hpp"

#include "../../../../../common/constants/audio_keys.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/parameter_mapper.hpp"
#include "../../../../../common/utils.hpp"
#include "../../../../../domain/dsp/lfo.hpp"
#include "../../../../../domain/dsp/wavetable.hpp"
#include "../../../../../domain/dsp/wavetable_oscillator.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../wavetable_synth_device.hpp"
#include "../../wavetable_synth_keys.hpp"
#include "../../wavetable_synth_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"
#include <QRegularExpression>

#include <QRegularExpression>
#include <QTest>
#include <algorithm>
#include <cmath>
#include <memory>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <utility>
#include <vector>

namespace noteahead {

namespace {

//! Reaches the protected setter that syncs the whole parameter set, which is how a loaded patch
//! takes effect on a device. A test is not a project, so it needs a way in.
class PatchableWavetableSynth : public WavetableSynthDevice
{
public:
    using WavetableSynthDevice::WavetableSynthDevice;

    void applyPatch()
    {
        updatePanParameter(0.5f, true);
    }
};

} // namespace

void WavetableSynthTest::test_lpfSlope_shouldDefaultToTheSlopeItAlwaysHad()
{
    // 24 dB/oct is what these voices have always been, so that is where a device starts and where
    // every project that never touches the setting stays.
    const WavetableSynthDevice device { "Wavetable Synth" };
    QCOMPARE(device.lpfSlope(), 1);
}

void WavetableSynthTest::test_lpfSlope_shallow_shouldKeepMoreOfTheTop()
{
    // Two poles instead of four. Worth asserting per device rather than once: the setting was added
    // to three synths at a stroke and reached the audio path of only one of them, which a test on
    // that one could not notice.
    //
    // Measured at the note's own fundamental with the corner set below it, rather than somewhere up
    // in the stop band: what a patch has up there depends on the patch, and a default one that is
    // close to a sine leaves nothing there to measure but the noise floor.
    const auto magnitudeAtFundamental = [](int slope) {
        WavetableSynthDevice device { "Wavetable Synth" };
        device.setLpfSlope(slope);
        device.setLpfCutoff(0.25f);
        device.setLpfResonance(0.0f);
        device.processMidiNoteOn(60, 127);

        const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
        // Past the attack, so the measurement is of the filter rather than of the envelope.
        std::vector<double> warmUp(2048 * 2, 0.0);
        AudioContext warmUpContext { std::span(warmUp.data(), warmUp.size()), 2048, rate };
        device.processAudio(warmUpContext);

        std::vector<double> buffer(4096 * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), 4096, rate };
        device.processAudio(context);

        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < 4096; i++) {
            const double phase = 2.0 * M_PI * 261.63 * static_cast<double>(i) / Constants::defaultSampleRate();
            re += buffer[i * 2] * std::cos(phase);
            im += buffer[i * 2] * std::sin(phase);
        }
        return std::hypot(re, im) / 4096.0;
    };

    const double steep = magnitudeAtFundamental(1);
    const double shallow = magnitudeAtFundamental(0);
    QVERIFY2(shallow > steep * 2.0, qPrintable(QString("steep %1, shallow %2").arg(steep).arg(shallow)));
}

void WavetableSynthTest::test_name_shouldReturnCorrectName()
{
    const std::string name = "Test Synth";
    const WavetableSynthDevice synth { name };
    QCOMPARE(synth.name(), name);
}

void WavetableSynthTest::test_defaultValues_shouldBeCorrect()
{
    const WavetableSynthDevice synth { "Test Synth" };
    QCOMPARE(synth.osc1Pos(), 0.0f);
    QCOMPARE(synth.osc1Octave(), 0);
    QCOMPARE(synth.osc1Pitch(), 0.5f);
    QCOMPARE(synth.osc1Level(), 1.0f);
    QCOMPARE(synth.osc2Pos(), 0.5f);
    QCOMPARE(synth.osc2Octave(), 0);
    QCOMPARE(synth.osc2Pitch(), 0.5f);
    QCOMPARE(synth.osc2Level(), 0.0f);
    QCOMPARE(synth.osc3Pos(), 1.0f);
    QCOMPARE(synth.osc3Octave(), 0);
    QCOMPARE(synth.osc3Pitch(), 0.5f);
    QCOMPARE(synth.osc3Level(), 0.0f);
    QCOMPARE(synth.noiseLevel(), 0.0f);
    QCOMPARE(synth.lpfCutoff(), 1.0f);
    QCOMPARE(synth.lpfResonance(), 0.0f);
    QCOMPARE(synth.ampSustain(), 1.0f);
    QCOMPARE(synth.voiceMode(), WavetableSynthDevice::VoiceMode::Poly);
    QCOMPARE(synth.pitchBendRange(), 2);
}

void WavetableSynthTest::test_parameterSetting_shouldUpdateValues()
{
    WavetableSynthDevice synth { "Test Synth" };

    synth.setOsc1Pos(0.75f);
    QCOMPARE(synth.osc1Pos(), 0.75f);

    synth.setOsc1Octave(1);
    QCOMPARE(synth.osc1Octave(), 1);

    synth.setLpfCutoff(0.5f);
    QCOMPARE(synth.lpfCutoff(), 0.5f);

    synth.setLfoRate(0.8f);
    QCOMPARE(synth.lfoRate(), 0.8f);

    synth.setModInt(0.4f);
    QCOMPARE(synth.modInt(), 0.4f);

    synth.setVoiceMode(WavetableSynthDevice::VoiceMode::Unison);
    QCOMPARE(synth.voiceMode(), WavetableSynthDevice::VoiceMode::Unison);
}

void WavetableSynthTest::test_polyphony_shouldActiveMultipleVoices()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.processMidiNoteOn(60, 100);
    synth.processMidiNoteOn(64, 100);
    synth.processMidiNoteOn(67, 100);

    const uint32_t frameCount = 128;
    std::vector<double> buffer(frameCount * 2, 0.0);
    AudioContext context { std::span<double> { buffer.data(), buffer.size() }, frameCount, 44100 };

    synth.processAudio(context);

    bool hasAudio = false;
    for (const double sample : buffer) {
        if (std::abs(sample) > 0.0001) {
            hasAudio = true;
            break;
        }
    }
    QVERIFY(hasAudio);
}

void WavetableSynthTest::test_midiCc_shouldUpdateParameters()
{
    WavetableSynthDevice synth { "Test Synth" };

    // CC 7 (Volume)
    synth.processMidiCc(7, 64, 0);
    QCOMPARE(synth.volume(), Device::faderPositionFromMidiCc(64));

    // CC 10 (Pan)
    synth.processMidiCc(10, 32, 0);
    QCOMPARE(synth.pan(), 32.0f / 127.0f);

    // CC 74 (Cutoff)
    synth.processMidiCc(74, 100, 0);
    QCOMPARE(synth.lpfCutoff(), 100.0f / 127.0f);

    // CC 71 (Resonance)
    synth.processMidiCc(71, 50, 0);
    QCOMPARE(synth.lpfResonance(), 50.0f / 127.0f);
}

void WavetableSynthTest::test_reset_shouldRestoreDefaults()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.setOsc1Pos(0.8f);
    synth.setLpfCutoff(0.3f);
    synth.processMidiNoteOn(60, 100);

    synth.reset();

    QCOMPARE(synth.osc1Pos(), 0.0f);
    QCOMPARE(synth.lpfCutoff(), 1.0f);
    QVERIFY(!synth.hasActiveAudio());
}

void WavetableSynthTest::test_serialization_shouldPreserveState()
{
    WavetableSynthDevice synth1 { "Test Synth 1" };
    const float pos = 0.8f;
    const float cutoff = 0.3f;
    const int wtIndex = 1;
    const int pitchBendRange = 7;
    synth1.setOsc1Pos(pos);
    synth1.setLpfCutoff(cutoff);
    synth1.setWavetableIndex(wtIndex);
    synth1.setPitchBendRange(pitchBendRange);

    QString xml;
    NahdXmlWriter writer { xml };
    synth1.serializeToXml(writer);

    WavetableSynthDevice synth2 { "Test Synth 2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }

    QCOMPARE(synth2.osc1Pos(), pos);
    QCOMPARE(synth2.lpfCutoff(), cutoff);
    QCOMPARE(synth2.wavetableIndex(), wtIndex);
    QCOMPARE(synth2.pitchBendRange(), pitchBendRange);
}

void WavetableSynthTest::test_pitchBend_shouldUpdateFrequency()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.processMidiNoteOn(60, 100);

    const uint32_t frameCount = 128;
    std::vector<double> buffer1(frameCount * 2, 0.0);
    AudioContext context1 { std::span<double> { buffer1.data(), buffer1.size() }, frameCount, 44100 };
    synth.processAudio(context1);

    synth.resetAudio();
    synth.processMidiNoteOn(60, 100);
    synth.processMidiPitchBend(16383, 0); // Max pitch bend up

    std::vector<double> buffer2(frameCount * 2, 0.0);
    AudioContext context2 { std::span<double> { buffer2.data(), buffer2.size() }, frameCount, 44100 };
    synth.processAudio(context2);

    // Buffers should be different due to pitch bend
    bool different = false;
    for (size_t i = 0; i < buffer1.size(); i++) {
        if (std::abs(buffer1[i] - buffer2[i]) > 0.0001) {
            different = true;
            break;
        }
    }
    QVERIFY(different);
}

void WavetableSynthTest::test_audio_shouldProcessWhenActive()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.processMidiNoteOn(60, 100);

    const uint32_t frameCount = 128;
    std::vector<double> buffer(frameCount * 2, 0.0);
    AudioContext context { std::span<double> { buffer.data(), buffer.size() }, frameCount, 44100 };

    synth.processAudio(context);

    bool hasAudio = false;
    for (const double sample : buffer) {
        if (std::abs(sample) > 0.0001) {
            hasAudio = true;
            break;
        }
    }
    QVERIFY(hasAudio);
}

void WavetableSynthTest::test_hpf_shouldUpdateParameterAndFilterAudio()
{
    WavetableSynthDevice synth { "Test Synth" };

    // Test parameter setting
    synth.setHpfCutoff(0.5f);
    QCOMPARE(synth.hpfCutoff(), 0.5f);

    // Test MIDI CC
    synth.processMidiCc(81, 64, 0);
    QCOMPARE(synth.hpfCutoff(), 64.0f / 127.0f);

    // Test audio processing with HPF
    synth.setHpfCutoff(0.0f);
    synth.processMidiNoteOn(60, 100);

    const uint32_t frameCount = 512;
    std::vector<double> buffer1(frameCount * 2, 0.0);
    AudioContext context1 { std::span<double> { buffer1.data(), buffer1.size() }, frameCount, 44100 };
    synth.processAudio(context1);

    synth.resetAudio();
    synth.processMidiNoteOn(60, 100);
    synth.setHpfCutoff(0.9f); // High cutoff should significantly change the audio

    std::vector<double> buffer2(frameCount * 2, 0.0);
    AudioContext context2 { std::span<double> { buffer2.data(), buffer2.size() }, frameCount, 44100 };
    synth.processAudio(context2);

    bool different = false;
    for (size_t i = 0; i < buffer1.size(); i++) {
        if (std::abs(buffer1[i] - buffer2[i]) > 0.0001) {
            different = true;
            break;
        }
    }
    QVERIFY(different);
}

void WavetableSynthTest::test_wavetableSelection_shouldUpdateWavetable()
{
    WavetableSynthDevice synth { "Test Synth" };

    const auto names = synth.wavetableNames();
    QVERIFY(names.size() >= 2);
    QCOMPARE(synth.wavetableIndex(), 0);

    synth.setWavetableIndex(1);
    QCOMPARE(synth.wavetableIndex(), 1);

    // Away from the first frame, which two sets can share: Classic Morph and Spectral Additive both
    // start from a sine
    synth.setOsc1Pos(0.6f);

    // Test audio processing with different wavetables
    synth.setWavetableIndex(0);
    synth.processMidiNoteOn(60, 100);

    // Long enough to be past the attack: the first frames of both are all but silent
    const uint32_t frameCount = 4096;
    std::vector<double> buffer1(frameCount * 2, 0.0);
    AudioContext context1 { std::span<double> { buffer1.data(), buffer1.size() }, frameCount, 44100 };
    synth.processAudio(context1);

    synth.resetAudio();
    synth.setWavetableIndex(1);
    synth.processMidiNoteOn(60, 100);

    std::vector<double> buffer2(frameCount * 2, 0.0);
    AudioContext context2 { std::span<double> { buffer2.data(), buffer2.size() }, frameCount, 44100 };
    synth.processAudio(context2);

    bool different = false;
    for (size_t i = 0; i < buffer1.size(); i++) {
        if (std::abs(buffer1[i] - buffer2[i]) > 0.0001) {
            different = true;
            break;
        }
    }
    QVERIFY(different);
}

void WavetableSynthTest::test_lfo2_defaultValues_shouldBeCorrect()
{
    const WavetableSynthDevice synth { "Test Synth" };
    QCOMPARE(synth.lfo2Waveform(), Lfo::Waveform::Triangle);
    QCOMPARE(synth.lfo2Mode(), Lfo::Mode::Normal);
    QCOMPARE(synth.lfo2Rate(), 0.5f);
    QCOMPARE(synth.lfo2Int(), 0.5f);
    QCOMPARE(synth.lfo2Target(), WavetableSynthDevice::LfoTarget::Pitch);
}

void WavetableSynthTest::test_lfo2_parameterSetting_shouldUpdateValues()
{
    WavetableSynthDevice synth { "Test Synth" };

    synth.setLfo2Waveform(Lfo::Waveform::Sine);
    QCOMPARE(synth.lfo2Waveform(), Lfo::Waveform::Sine);

    synth.setLfo2Mode(Lfo::Mode::BPM);
    QCOMPARE(synth.lfo2Mode(), Lfo::Mode::BPM);

    synth.setLfo2Rate(0.75f);
    QCOMPARE(synth.lfo2Rate(), 0.75f);

    synth.setLfo2Int(0.3f);
    QCOMPARE(synth.lfo2Int(), 0.3f);

    synth.setLfo2Target(WavetableSynthDevice::LfoTarget::Cutoff);
    QCOMPARE(synth.lfo2Target(), WavetableSynthDevice::LfoTarget::Cutoff);
}

void WavetableSynthTest::test_lfoEngagement_shouldDefaultToImmediate()
{
    // Zero for both is what makes a project saved before these existed sound exactly as it did.
    const WavetableSynthDevice synth { "Test Synth" };
    QCOMPARE(synth.lfoDelay(), 0.0f);
    QCOMPARE(synth.lfoFade(), 0.0f);
    QCOMPARE(synth.lfo2Delay(), 0.0f);
    QCOMPARE(synth.lfo2Fade(), 0.0f);
}

void WavetableSynthTest::test_lfoEngagement_parameterSetting_shouldUpdateValues()
{
    WavetableSynthDevice synth { "Test Synth" };

    synth.setLfoDelay(0.4f);
    QCOMPARE(synth.lfoDelay(), 0.4f);

    synth.setLfoFade(0.6f);
    QCOMPARE(synth.lfoFade(), 0.6f);

    synth.setLfo2Delay(0.3f);
    QCOMPARE(synth.lfo2Delay(), 0.3f);

    synth.setLfo2Fade(0.7f);
    QCOMPARE(synth.lfo2Fade(), 0.7f);
}

void WavetableSynthTest::test_lfo2_serialization_shouldPreserveState()
{
    WavetableSynthDevice synth1 { "Test Synth 1" };
    synth1.setLfo2Waveform(Lfo::Waveform::Sine);
    synth1.setLfo2Mode(Lfo::Mode::BPM);
    synth1.setLfo2Rate(0.75f);
    synth1.setLfo2Int(0.3f);
    synth1.setLfo2Target(WavetableSynthDevice::LfoTarget::Cutoff);

    QString xml;
    NahdXmlWriter writer { xml };
    synth1.serializeToXml(writer);

    WavetableSynthDevice synth2 { "Test Synth 2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }

    QCOMPARE(synth2.lfo2Waveform(), Lfo::Waveform::Sine);
    QCOMPARE(synth2.lfo2Mode(), Lfo::Mode::BPM);
    QCOMPARE(synth2.lfo2Rate(), 0.75f);
    QCOMPARE(synth2.lfo2Int(), 0.3f);
    QCOMPARE(synth2.lfo2Target(), WavetableSynthDevice::LfoTarget::Cutoff);
}

void WavetableSynthTest::test_lfoWaveform_random_serialization_shouldPreserveState()
{
    WavetableSynthDevice synth1 { "Test Synth 1" };
    synth1.setLfoWaveform(Lfo::Waveform::Random);

    QString xml;
    NahdXmlWriter writer { xml };
    synth1.serializeToXml(writer);

    WavetableSynthDevice synth2 { "Test Synth 2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }

    QCOMPARE(synth2.lfoWaveform(), Lfo::Waveform::Random);
}

void WavetableSynthTest::test_lfo2Waveform_random_serialization_shouldPreserveState()
{
    WavetableSynthDevice synth1 { "Test Synth 1" };
    synth1.setLfo2Waveform(Lfo::Waveform::Random);

    QString xml;
    NahdXmlWriter writer { xml };
    synth1.serializeToXml(writer);

    WavetableSynthDevice synth2 { "Test Synth 2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }

    QCOMPARE(synth2.lfo2Waveform(), Lfo::Waveform::Random);
}

void WavetableSynthTest::test_midiCcModWheel_shouldNotMoveTheIntensityKnob()
{
    // The wheel drives the LFO depth alone: the knob keeps the value the patch gave it.
    WavetableSynthDevice synth { "Test Synth" };
    synth.setLfoInt(0.75f);

    synth.processMidiCc(1, 127, 0);

    QCOMPARE(synth.lfoInt(), 0.75f);
}

static void setupBasicSynth(WavetableSynthDevice & synth)
{
    synth.setOsc1Level(1.0f);
    synth.setOsc2Level(0.0f);
    synth.setNoiseLevel(0.0f);
    synth.setLpfCutoff(0.4f);
    synth.setLpfResonance(0.5f);
    synth.setVolume(1.0f);
    synth.setAmpAttack(0.0f);
    synth.setAmpSustain(1.0f);
    synth.setLfoWaveform(Lfo::Waveform::Sine);
    synth.setLfoRate(0.8f);
}

static std::vector<double> renderBuffer(WavetableSynthDevice & synth)
{
    synth.processMidiNoteOn(60, 100);
    const int frameCount = 4096;
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext ctx { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
    synth.processAudio(ctx);
    return buffer;
}

void WavetableSynthTest::test_midiCcModWheel_atRest_shouldLeaveThePatchAlone()
{
    // The wheel is neutral at zero, like the Synth's: resting it must sound exactly like a patch
    // that never saw the wheel, and only pushing it up may add modulation.
    const auto renderWithWheel = [](int wheel) {
        WavetableSynthDevice synth { "Test Synth" };
        setupBasicSynth(synth);
        synth.setLfoTarget(WavetableSynthDevice::LfoTarget::Volume);
        if (wheel >= 0) {
            synth.processMidiCc(1, static_cast<uint8_t>(wheel), 0);
        }
        return renderBuffer(synth);
    };

    const auto untouched = renderWithWheel(-1);
    const auto atRest = renderWithWheel(0);
    const auto pushedUp = renderWithWheel(127);

    QCOMPARE(atRest, untouched);
    QVERIFY(pushedUp != untouched);
}

void WavetableSynthTest::test_resetAllControllers_shouldTakeBackTheModWheel()
{
    const auto renderAfter = [](bool wheelThenReset) {
        WavetableSynthDevice synth { "Test Synth" };
        setupBasicSynth(synth);
        synth.setLfoTarget(WavetableSynthDevice::LfoTarget::Volume);
        if (wheelThenReset) {
            synth.processMidiCc(1, 127, 0);
            synth.processMidiCc(121, 0, 0);
        }
        return renderBuffer(synth);
    };

    QCOMPARE(renderAfter(true), renderAfter(false));
}

void WavetableSynthTest::test_lfoTarget_volume_shouldModulateAmplitude()
{
    WavetableSynthDevice synthNoMod { "Test Synth" };
    setupBasicSynth(synthNoMod);
    synthNoMod.setLfoInt(0.5f); // zero intensity
    synthNoMod.setLfoTarget(WavetableSynthDevice::LfoTarget::Volume);
    const auto bufNoMod = renderBuffer(synthNoMod);

    WavetableSynthDevice synthWithMod { "Test Synth" };
    setupBasicSynth(synthWithMod);
    synthWithMod.setLfoInt(1.0f);
    synthWithMod.setLfoTarget(WavetableSynthDevice::LfoTarget::Volume);
    const auto bufWithMod = renderBuffer(synthWithMod);

    bool differs = false;
    for (size_t i = 0; i < bufNoMod.size(); i++) {
        if (std::abs(bufNoMod[i] - bufWithMod[i]) > 1e-4) {
            differs = true;
            break;
        }
    }
    QVERIFY(differs);
}

void WavetableSynthTest::test_lfoTarget_resonance_shouldModulateResonance()
{
    WavetableSynthDevice synthNoMod { "Test Synth" };
    setupBasicSynth(synthNoMod);
    synthNoMod.setLfoInt(0.5f);
    synthNoMod.setLfoTarget(WavetableSynthDevice::LfoTarget::Resonance);
    const auto bufNoMod = renderBuffer(synthNoMod);

    WavetableSynthDevice synthWithMod { "Test Synth" };
    setupBasicSynth(synthWithMod);
    synthWithMod.setLfoInt(1.0f);
    synthWithMod.setLfoTarget(WavetableSynthDevice::LfoTarget::Resonance);
    const auto bufWithMod = renderBuffer(synthWithMod);

    bool differs = false;
    for (size_t i = 0; i < bufNoMod.size(); i++) {
        if (std::abs(bufNoMod[i] - bufWithMod[i]) > 1e-4) {
            differs = true;
            break;
        }
    }
    QVERIFY(differs);
}

void WavetableSynthTest::test_lfoTarget_pan_shouldModulatePanning()
{
    WavetableSynthDevice synth { "Test Synth" };
    setupBasicSynth(synth);
    synth.setLfoInt(1.0f);
    synth.setLfoTarget(WavetableSynthDevice::LfoTarget::Pan);
    synth.setPan(0.5f);
    synth.setPanSpread(0.0f);
    synth.setVoiceMode(WavetableSynthDevice::VoiceMode::Unison);

    const auto buf = renderBuffer(synth);

    double sumDiff = 0.0;
    for (size_t i = 0; i < buf.size(); i += 2)
        sumDiff += std::abs(buf[i] - buf[i + 1]);

    QVERIFY2(sumDiff > 0.001, "Pan LFO did not create any stereo difference");
}

namespace {

//! Left and right RMS of one short Poly note, rendered after the previous one has died away.
std::pair<double, double> polyNoteSides(WavetableSynthDevice & synth, uint8_t note)
{
    synth.processMidiNoteOn(note, 100);
    const int frameCount = 4096;
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), static_cast<uint32_t>(frameCount), 44100 };
    synth.processAudio(context);
    synth.processMidiNoteOff(note);
    std::vector<double> tail(static_cast<size_t>(frameCount) * 4, 0.0);
    AudioContext tailContext { std::span(tail.data(), tail.size()), static_cast<uint32_t>(frameCount) * 2, 44100 };
    synth.processAudio(tailContext);

    double left = 0.0;
    double right = 0.0;
    for (size_t i = 0; i < buffer.size(); i += 2) {
        left += buffer[i] * buffer[i];
        right += buffer[i + 1] * buffer[i + 1];
    }
    return { std::sqrt(left), std::sqrt(right) };
}

std::unique_ptr<WavetableSynthDevice> polySpreadSynth(float spread)
{
    auto synth = std::make_unique<WavetableSynthDevice>("Test Synth");
    setupBasicSynth(*synth);
    synth->setAmpRelease(0.0f);
    synth->setVoiceMode(WavetableSynthDevice::VoiceMode::Poly);
    synth->setPan(0.5f);
    synth->setPanSpread(spread);
    return synth;
}

} // namespace

void WavetableSynthTest::test_panSpread_poly_shouldAlternateSides()
{
    // Poly hands notes out round-robin, so two staccato notes land on the first two slots' sides
    auto synth = polySpreadSynth(1.0f);
    const auto [firstLeft, firstRight] = polyNoteSides(*synth, 60);
    const auto [secondLeft, secondRight] = polyNoteSides(*synth, 62);
    QVERIFY2(firstLeft > 4.0 * firstRight, qPrintable(QString { "%1 vs %2" }.arg(firstLeft).arg(firstRight)));
    QVERIFY2(secondRight > 4.0 * secondLeft, qPrintable(QString { "%1 vs %2" }.arg(secondRight).arg(secondLeft)));
}

void WavetableSynthTest::test_panSpread_polyZero_shouldBeMono()
{
    auto synth = polySpreadSynth(0.0f);
    for (auto && note : { 60, 62 }) {
        const auto [left, right] = polyNoteSides(*synth, static_cast<uint8_t>(note));
        QVERIFY(left > 0.0);
        QVERIFY2(std::abs(left - right) < 1.0e-9 * left, qPrintable(QString { "%1 vs %2" }.arg(left).arg(right)));
    }
}

void WavetableSynthTest::test_lfo2Target_volume_shouldModulateAmplitude()
{
    WavetableSynthDevice synthNoMod { "Test Synth" };
    setupBasicSynth(synthNoMod);
    synthNoMod.setLfo2Int(0.5f);
    synthNoMod.setLfo2Target(WavetableSynthDevice::LfoTarget::Volume);
    const auto bufNoMod = renderBuffer(synthNoMod);

    WavetableSynthDevice synthWithMod { "Test Synth" };
    setupBasicSynth(synthWithMod);
    synthWithMod.setLfo2Int(1.0f);
    synthWithMod.setLfo2Target(WavetableSynthDevice::LfoTarget::Volume);
    const auto bufWithMod = renderBuffer(synthWithMod);

    bool differs = false;
    for (size_t i = 0; i < bufNoMod.size(); i++) {
        if (std::abs(bufNoMod[i] - bufWithMod[i]) > 1e-4) {
            differs = true;
            break;
        }
    }
    QVERIFY(differs);
}

void WavetableSynthTest::test_lfo2Target_resonance_shouldModulateResonance()
{
    WavetableSynthDevice synthNoMod { "Test Synth" };
    setupBasicSynth(synthNoMod);
    synthNoMod.setLfo2Int(0.5f);
    synthNoMod.setLfo2Target(WavetableSynthDevice::LfoTarget::Resonance);
    const auto bufNoMod = renderBuffer(synthNoMod);

    WavetableSynthDevice synthWithMod { "Test Synth" };
    setupBasicSynth(synthWithMod);
    synthWithMod.setLfo2Int(1.0f);
    synthWithMod.setLfo2Target(WavetableSynthDevice::LfoTarget::Resonance);
    const auto bufWithMod = renderBuffer(synthWithMod);

    bool differs = false;
    for (size_t i = 0; i < bufNoMod.size(); i++) {
        if (std::abs(bufNoMod[i] - bufWithMod[i]) > 1e-4) {
            differs = true;
            break;
        }
    }
    QVERIFY(differs);
}

void WavetableSynthTest::test_lfo2Target_pan_shouldModulatePanning()
{
    WavetableSynthDevice synth { "Test Synth" };
    setupBasicSynth(synth);
    synth.setLfo2Int(1.0f);
    synth.setLfo2Target(WavetableSynthDevice::LfoTarget::Pan);
    synth.setPan(0.5f);
    synth.setPanSpread(0.0f);
    synth.setVoiceMode(WavetableSynthDevice::VoiceMode::Unison);

    const auto buf = renderBuffer(synth);

    double sumDiff = 0.0;
    for (size_t i = 0; i < buf.size(); i += 2)
        sumDiff += std::abs(buf[i] - buf[i + 1]);

    QVERIFY2(sumDiff > 0.001, "LFO2 Pan did not create any stereo difference");
}

namespace {

//! Peak of one note held for a while in the given voice mode, with everything else left at defaults.
double notePeak(WavetableSynthDevice::VoiceMode voiceMode, std::optional<float> voiceDepth = std::nullopt)
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.setVoiceMode(voiceMode);
    if (voiceDepth) {
        synth.setVoiceDepth(voiceDepth.value());
    }
    synth.processMidiNoteOn(60, 100);

    constexpr uint32_t frameCount = 512;
    double buffer[frameCount * 2] {};
    AudioContext context { std::span(buffer, frameCount * 2), frameCount, static_cast<uint32_t>(Constants::defaultSampleRate()) };

    double peak = 0.0;
    // Long enough for the detuned voices to drift through a good part of their beat cycle, so the
    // peak seen is a fair one rather than whatever the attack transient happened to be.
    for (int block = 0; block < 20; block++) {
        std::fill(std::begin(buffer), std::end(buffer), 0.0);
        synth.processAudio(context);
        for (auto && sample : buffer) {
            peak = std::max(peak, std::abs(sample));
        }
    }
    return peak;
}

//! Detune of every voice after one note on, in semitones relative to the note's own pitch.
std::vector<double> voiceDetunes(WavetableSynthDevice & synth, uint8_t note)
{
    synth.processMidiNoteOn(note, 100);
    const double base = 440.0 * std::pow(2.0, (static_cast<int>(note) - 69) / 12.0);

    std::vector<double> detunes;
    for (size_t i = 0; i < WavetableSynthDevice::MaxVoices; i++) {
        detunes.push_back(12.0 * std::log2(synth.voiceGlideFrequency(i) / base));
    }
    return detunes;
}

size_t triggeredVoiceCount(const WavetableSynthDevice & synth)
{
    size_t count = 0;
    for (size_t i = 0; i < WavetableSynthDevice::MaxVoices; i++) {
        if (synth.voiceGlideFrequency(i) > 0.0) {
            count++;
        }
    }
    return count;
}

//! Fails the calling test unless @p mode lands within 6 dB of poly on the same note.
void verifyMatchesPolyLevel(WavetableSynthDevice::VoiceMode mode, const char * name)
{
    const auto polyPeak = notePeak(WavetableSynthDevice::VoiceMode::Poly);
    QVERIFY(polyPeak > 0.0);

    const auto differenceDb = Utils::Dsp::linearToDb(static_cast<float>(notePeak(mode) / polyPeak));
    QVERIFY2(differenceDb < 6.0f, qPrintable(QString { "%1 is %2 dB above poly" }.arg(name).arg(differenceDb)));
    QVERIFY2(differenceDb > -6.0f, qPrintable(QString { "%1 is %2 dB below poly" }.arg(name).arg(differenceDb)));
}

} // namespace

void WavetableSynthTest::test_voiceMode_unison_shouldMatchPolyLevel()
{
    const auto polyPeak = notePeak(WavetableSynthDevice::VoiceMode::Poly);
    const auto unisonPeak = notePeak(WavetableSynthDevice::VoiceMode::Unison);

    QVERIFY(polyPeak > 0.0);

    // Unison spends every voice on this one note, so without equal-power compensation it would land
    // up to MaxVoices (~18 dB) above poly and overload whatever follows. The voices are detuned, so
    // some margin is expected where they align; what must not come back is the raw voice count.
    const auto differenceDb = Utils::Dsp::linearToDb(static_cast<float>(unisonPeak / polyPeak));
    QVERIFY2(differenceDb < 6.0f, qPrintable(QString { "Unison is %1 dB above poly" }.arg(differenceDb)));
    QVERIFY2(differenceDb > -6.0f, qPrintable(QString { "Unison is %1 dB below poly" }.arg(differenceDb)));
}

void WavetableSynthTest::test_voiceMode_dual_shouldMatchPolyLevel()
{
    verifyMatchesPolyLevel(WavetableSynthDevice::VoiceMode::Dual, "Dual");
}

void WavetableSynthTest::test_voiceMode_supersaw_shouldMatchPolyLevel()
{
    verifyMatchesPolyLevel(WavetableSynthDevice::VoiceMode::Supersaw, "Supersaw");
}

void WavetableSynthTest::test_voiceMode_drift_shouldMatchPolyLevel()
{
    verifyMatchesPolyLevel(WavetableSynthDevice::VoiceMode::Drift, "Drift");
}

void WavetableSynthTest::test_voiceMode_mono_shouldMatchPolyLevel()
{
    verifyMatchesPolyLevel(WavetableSynthDevice::VoiceMode::Mono, "Mono");
}

void WavetableSynthTest::test_voiceMode_supersaw_shouldSpaceDetuneUnevenly()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.setVoiceMode(WavetableSynthDevice::VoiceMode::Supersaw);
    synth.setVoiceDepth(1.0f);

    auto detunes = voiceDetunes(synth, 60);
    // The pool is one voice longer than the supersaw stack, so the untriggered tail reads as -inf
    detunes.resize(WavetableSynthDevice::SupersawVoices);
    std::ranges::sort(detunes);

    // Evenly spaced detune is what makes plain unison comb: every adjacent pair beats at the same
    // rate and every wider pair at an exact multiple. Supersaw's whole point is that no two gaps
    // match, so the beating never lines up.
    std::vector<double> gaps;
    for (size_t i = 1; i < detunes.size(); i++) {
        gaps.push_back(detunes.at(i) - detunes.at(i - 1));
    }
    for (size_t i = 1; i < gaps.size(); i++) {
        QVERIFY2(std::abs(gaps.at(i) - gaps.at(i - 1)) > 1.0e-6,
                 qPrintable(QString { "Gaps %1 and %2 are equal at %3" }.arg(i - 1).arg(i).arg(gaps.at(i))));
    }

    // And one voice sits exactly at pitch, which is the core the rest hangs off.
    QVERIFY(std::ranges::any_of(detunes, [](double detune) { return std::abs(detune) < 1.0e-9; }));
}

void WavetableSynthTest::test_voiceMode_supersaw_zeroDepth_shouldCollapseToOneVoice()
{
    // Closed all the way up, the side saws are near silent and only the centre one is left, so a
    // closed supersaw is a single clean voice rather than seven in unison.
    const auto polyPeak = notePeak(WavetableSynthDevice::VoiceMode::Poly, 0.0f);
    const auto supersawPeak = notePeak(WavetableSynthDevice::VoiceMode::Supersaw, 0.0f);
    QVERIFY(polyPeak > 0.0);

    const auto closedDb = Utils::Dsp::linearToDb(static_cast<float>(supersawPeak / polyPeak));
    QVERIFY2(std::abs(closedDb) < 3.0f, qPrintable(QString { "Closed supersaw is %1 dB off poly" }.arg(closedDb)));

    // And it is the depth knob that opens the stack up, not the mode: wide open, the seven saws
    // beat against each other and peak well above the one voice a closed stack collapses to.
    const auto openDb = Utils::Dsp::linearToDb(static_cast<float>(notePeak(WavetableSynthDevice::VoiceMode::Supersaw, 1.0f) / polyPeak));
    QVERIFY2(openDb > closedDb + 3.0f, qPrintable(QString { "Open supersaw is only %1 dB off poly" }.arg(openDb)));
}

void WavetableSynthTest::test_voiceMode_drift_shouldNotDetuneStatically()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.setVoiceMode(WavetableSynthDevice::VoiceMode::Drift);
    synth.setVoiceDepth(1.0f);

    // Drift has no fixed intervals at all; the movement over time is the entire detune.
    for (auto && detune : voiceDetunes(synth, 60)) {
        QVERIFY2(std::abs(detune) < 1.0e-9, qPrintable(QString::number(detune)));
    }
}

void WavetableSynthTest::test_voiceMode_dual_shouldDetuneVoicePairs()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.setVoiceMode(WavetableSynthDevice::VoiceMode::Dual);
    synth.setVoiceDepth(1.0f);

    // One note takes a pair, detuned symmetrically about the pitch, and leaves the rest free
    const auto detunes = voiceDetunes(synth, 60);
    QCOMPARE(triggeredVoiceCount(synth), 2u);
    QVERIFY(detunes.at(0) < 0.0);
    QVERIFY(detunes.at(1) > 0.0);
    QVERIFY(std::abs(detunes.at(0) + detunes.at(1)) < 1.0e-9);

    // And it opens to the full width of a detuned stack, not a fraction of it, so the depth knob
    // means the same spread here as it does in unison and supersaw.
    QVERIFY(std::abs(detunes.at(0) + Utils::Dsp::voiceSpreadMaxSemitones) < 1.0e-9);
    QVERIFY(std::abs(detunes.at(1) - Utils::Dsp::voiceSpreadMaxSemitones) < 1.0e-9);
}

void WavetableSynthTest::test_voiceMode_mono_overlappingNotes_shouldUseOneVoice()
{
    WavetableSynthDevice synth { "Test Synth" };
    synth.setVoiceMode(WavetableSynthDevice::VoiceMode::Mono);

    // A chord's worth of note-ons with nothing released in between: poly would spend four voices,
    // mono must keep them all on one.
    synth.processMidiNoteOn(60, 100);
    synth.processMidiNoteOn(64, 100);
    synth.processMidiNoteOn(67, 100);
    synth.processMidiNoteOn(72, 100);

    QCOMPARE(triggeredVoiceCount(synth), 1u);
}

void WavetableSynthTest::test_voiceMode_serialization_shouldPreserveEveryMode()
{
    using VoiceMode = WavetableSynthDevice::VoiceMode;

    // The mode is persisted as a raw ordinal, so every one of them has to survive a round trip
    for (auto && mode : { VoiceMode::Poly, VoiceMode::Unison, VoiceMode::Dual, VoiceMode::Supersaw, VoiceMode::Drift, VoiceMode::Mono }) {
        WavetableSynthDevice synth1 { "Test Synth 1" };
        synth1.setVoiceMode(mode);

        QString xml;
        NahdXmlWriter writer { xml };
        synth1.serializeToXml(writer);

        WavetableSynthDevice synth2 { "Test Synth 2" };
        NahdXmlReader reader { xml };
        if (reader.readNextStartElement()) {
            synth2.deserializeFromXml(reader);
        }

        QCOMPARE(synth2.voiceMode(), mode);
    }
}

void WavetableSynthTest::test_lfoIntensity_shouldApplyTheDepthItReadsOut()
{
    // The Intensity knob reads out through a cubic taper, so the engine has to modulate by the
    // amount shown rather than by the raw knob position. Aimed at Volume, the depth can be read
    // straight back off the audio: the envelope runs between 1 + depth and 1 - depth.
    const auto measuredDepth = [](float knobPosition) {
        WavetableSynthDevice synth { "Test Synth" };
        setupBasicSynth(synth);
        synth.setLpfCutoff(1.0f);
        synth.setLpfResonance(0.0f);
        synth.setLfoWaveform(Lfo::Waveform::Sine);
        synth.setLfoRate(0.9f);
        synth.setLfoTarget(WavetableSynthDevice::LfoTarget::Volume);
        synth.setLfoInt(0.5f + knobPosition * 0.5f);
        const auto buffer = renderBuffer(synth);

        // The carrier is far faster than the LFO, so the loudest sample in a short window tracks
        // the envelope.
        constexpr size_t Window = 256;
        double loudest = 0.0;
        double quietest = 1.0;
        for (size_t start = 0; start + Window * 2 <= buffer.size(); start += Window * 2) {
            double windowPeak = 0.0;
            for (size_t i = start; i < start + Window * 2; i += 2) {
                windowPeak = std::max(windowPeak, std::abs(buffer[i]));
            }
            loudest = std::max(loudest, windowPeak);
            quietest = std::min(quietest, windowPeak);
        }

        return (loudest + quietest) > 0.0 ? (loudest - quietest) / (loudest + quietest) : 0.0;
    };

    for (const double knobPosition : { 0.3, 0.6, 0.8, 1.0 }) {
        const auto expected = knobPosition * knobPosition * knobPosition;
        const auto actual = measuredDepth(static_cast<float>(knobPosition));
        QVERIFY2(std::abs(actual - expected) < 0.05,
                 qPrintable(QString { "Knob at %1 reads out %2 but modulates by %3" }.arg(knobPosition).arg(expected).arg(actual)));
    }
}

void WavetableSynthTest::test_midiCc_shouldNotChangeAuthoredValue()
{
    WavetableSynthDevice device { "Test" };
    device.setLpfCutoff(0.25f);

    device.processMidiCc(74, 127, 0); // Cutoff

    QVERIFY(std::abs(device.lpfCutoff() - 1.0f) < 0.01f);
    const auto parameter = device.parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString());
    QVERIFY(parameter.has_value());
    QCOMPARE(parameter->get().authoredValue(), 0.25f);
}

void WavetableSynthTest::test_resetAllControllers_shouldRestoreAuthoredValue()
{
    // This device had no Reset All Controllers branch at all, so nothing it was automated with
    // ever came back.
    WavetableSynthDevice device { "Test" };
    device.setLpfCutoff(0.25f);
    device.processMidiCc(74, 127, 0);

    device.processMidiCc(121, 127, 0);

    QVERIFY(std::abs(device.lpfCutoff() - 0.25f) < 0.01f);
}

void WavetableSynthTest::test_ampCurve_shouldSteepenTheAudibleDecay()
{
    // Straight through the whole chain: the knob has to reach the voices, not just the parameter.
    // Halfway through a decay to silence a straight line is still at half level, 6 dB down, which is
    // what makes a pluck sound like a fade. The curve puts it some 20 dB further down.
    const auto halfwayPeak = [](float curve) {
        WavetableSynthDevice synth { "Test Synth" };
        setupBasicSynth(synth);
        synth.setLpfCutoff(1.0f);
        synth.setLpfResonance(0.0f);
        synth.setAmpSustain(0.0f);
        // 4096 frames at 44.1 kHz is 93 ms, so a 190 ms decay is a little past its halfway point by
        // the end of the buffer the shared helper renders.
        synth.setAmpDecay(0.43f);
        synth.setAmpCurve(curve);

        const auto buffer = renderBuffer(synth);
        double peak = 0.0;
        for (size_t i = buffer.size() / 2; i < buffer.size(); i += 2) {
            peak = std::max(peak, std::abs(buffer[i]));
        }
        return peak;
    };

    const double linear = halfwayPeak(0.0f);
    const double curved = halfwayPeak(1.0f);

    QVERIFY(linear > 0.0);
    QVERIFY2(curved * 5.0 < linear, qPrintable(QString { "curved %1 vs linear %2" }.arg(curved).arg(linear)));
}

void WavetableSynthTest::test_curve_serialization_shouldPreserveState()
{
    WavetableSynthDevice synth1 { "Test Synth 1" };
    QCOMPARE(synth1.ampCurve(), 0.0f); // Straight lines, as before the knob existed
    QCOMPARE(synth1.modCurve(), 0.0f);
    synth1.setAmpCurve(0.7f);
    synth1.setModCurve(0.4f);

    QString xml;
    NahdXmlWriter writer { xml };
    synth1.serializeToXml(writer);

    WavetableSynthDevice synth2 { "Test Synth 2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }

    QCOMPARE(synth2.ampCurve(), 0.7f);
    QCOMPARE(synth2.modCurve(), 0.4f);
}

namespace {

//! The level of one note at @p velocity, as the RMS of its first block.
double noteLevel(float sensitivity, uint8_t velocity)
{
    WavetableSynthDevice synth { "Test Synth" };
    setupBasicSynth(synth);
    synth.setAmpVelocitySensitivity(sensitivity);
    synth.processMidiNoteOn(60, velocity);
    std::vector<double> buffer(4096 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 4096, 44100 };
    synth.processAudio(context);
    double sum = 0.0;
    for (const double sample : buffer) {
        sum += sample * sample;
    }
    return std::sqrt(sum / static_cast<double>(buffer.size()));
}

} // namespace

void WavetableSynthTest::test_ampVelocitySensitivity_default_shouldBeFull()
{
    // Velocity was applied in full before the knob existed, so that is where it starts
    QCOMPARE(WavetableSynthDevice { "Test Synth" }.ampVelocitySensitivity(), 1.0f);
}

void WavetableSynthTest::test_ampVelocitySensitivity_shouldScaleHowMuchVelocityMatters()
{
    // Full: the level is the velocity, as it always was. None: every note as loud as the hardest.
    const double hard = noteLevel(1.0f, 127);
    QVERIFY(hard > 0.0);
    QVERIFY2(std::abs(noteLevel(1.0f, 32) / hard - 32.0 / 127.0) < 0.01, qPrintable(QString::number(noteLevel(1.0f, 32) / hard)));
    QVERIFY2(std::abs(noteLevel(0.0f, 32) / hard - 1.0) < 0.01, qPrintable(QString::number(noteLevel(0.0f, 32) / hard)));
    // Half way between the two
    const double expected = 0.5 + 0.5 * 32.0 / 127.0;
    QVERIFY2(std::abs(noteLevel(0.5f, 32) / hard - expected) < 0.01, qPrintable(QString::number(noteLevel(0.5f, 32) / hard)));
}

void WavetableSynthTest::test_ampVelocitySensitivity_serialization_shouldPreserveState()
{
    WavetableSynthDevice synth1 { "Test Synth 1" };
    synth1.setAmpVelocitySensitivity(0.35f);

    QString xml;
    NahdXmlWriter writer { xml };
    synth1.serializeToXml(writer);

    WavetableSynthDevice synth2 { "Test Synth 2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }
    QVERIFY(std::abs(synth2.ampVelocitySensitivity() - 0.35f) < 0.001f);
}

void WavetableSynthTest::test_ampVelocitySensitivity_missingFromProject_shouldPlayAsBefore()
{
    // A project saved before the knob existed has no such parameter, and has to load at full
    // sensitivity, which is how it was played when it was saved
    WavetableSynthDevice synth1 { "Test Synth 1" };
    synth1.setAmpVelocitySensitivity(0.2f);
    QString xml;
    NahdXmlWriter writer { xml };
    synth1.serializeToXml(writer);
    const auto key = Constants::NahdXml::xmlKeyAmpVelocitySensitivity();
    const auto start = xml.indexOf("name=\"" + key + "\"");
    QVERIFY(start > 0);
    const auto elementStart = xml.lastIndexOf('<', start);
    const auto elementEnd = xml.indexOf('>', start);
    xml.remove(elementStart, elementEnd - elementStart + 1);
    QVERIFY(!xml.contains(key));

    WavetableSynthDevice synth2 { "Test Synth 2" };
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        synth2.deserializeFromXml(reader);
    }
    QCOMPARE(synth2.ampVelocitySensitivity(), 1.0f);
}

void WavetableSynthTest::test_repeatedNote_afterVoiceRetired_shouldSweepTheSameWay()
{
    // A voice is retired on its amp envelope alone, so its mod envelope stops being advanced
    // wherever it had got to. Re-triggering without resetting it makes a recycled voice start its
    // filter sweep part way up, which is audible as some notes sounding brighter than the rest.
    //
    // The patch is the shape that exposes it. The amp envelope ends the moment the key is released,
    // so the voice retires at once, while the mod envelope is both slow to rise and slow to fall:
    // it is still high at that moment, and an attack that begins from a level it should have left
    // behind is both shorter and starts higher than the one a fresh voice gets.
    constexpr uint32_t sampleRate = 44100;
    constexpr uint32_t block = 512;
    PatchableWavetableSynth synth { "Test" };

    const auto set = [&synth](const QString & key, float value) {
        const auto parameter = synth.parameter(key.toStdString());
        QVERIFY2(parameter.has_value(), qPrintable("No such parameter: " + key));
        parameter->get().setValue(value);
    };
    set(Constants::NahdXml::xmlKeyOsc1Pos(), 1.0f); // a harmonically rich frame: the filter has something to remove
    set(Constants::NahdXml::xmlKeyAmpAttack(), 0.0f);
    set(Constants::NahdXml::xmlKeyAmpSustain(), 1.0f);
    set(Constants::NahdXml::xmlKeyAmpRelease(), 0.0f); // retires the voice the moment the key lifts
    set(Constants::NahdXml::xmlKeyModAttack(), 0.675f); // ~0.5 s, long enough to still be rising
    set(Constants::NahdXml::xmlKeyModDecay(), 1.0f); // also the mod release: holds its level
    set(Constants::NahdXml::xmlKeyModIntensity(), 1.0f); // fully positive: the envelope opens the filter
    set(Constants::NahdXml::xmlKeyLpfCutoff(), 0.15f); // starts dark, so the sweep has somewhere to go
    synth.applyPatch();

    const auto playNote = [&] {
        std::vector<double> captured;
        synth.processMidiNoteOn(48, 100);
        for (int i = 0; i < 30; i++) {
            std::vector<double> buffer(block * 2, 0.0);
            AudioContext context { std::span<double> { buffer.data(), buffer.size() }, block, sampleRate };
            context.oversampleFactor = 1;
            synth.processAudio(context);
            captured.insert(captured.end(), buffer.begin(), buffer.end());
        }
        synth.processMidiNoteOff(48);
        for (int i = 0; i < 10; i++) {
            std::vector<double> buffer(block * 2, 0.0);
            AudioContext context { std::span<double> { buffer.data(), buffer.size() }, block, sampleRate };
            context.oversampleFactor = 1;
            synth.processAudio(context);
        }
        return captured;
    };

    // Idle voices are handed out round-robin, so every voice gets a turn before the first one comes
    // back. That last note is the one carrying the previous note's leftovers.
    std::vector<std::vector<double>> notes;
    for (int i = 0; i < WavetableSynthDevice::MaxVoices + 1; i++) {
        notes.push_back(playNote());
    }
    const auto & onAFreshVoice = notes.front();
    const auto & onARecycledVoice = notes.back();
    QCOMPARE(onAFreshVoice.size(), onARecycledVoice.size());

    // Oscillator phase is randomised per note, so samples cannot be compared directly. The ratio
    // between the energy of the first difference and the energy of the signal does track the
    // filter: differencing tilts the spectrum up, so the brighter the note the larger the ratio,
    // whatever its phase or level.
    const auto brightness = [](const std::vector<double> & audio) {
        constexpr size_t window = 2048;
        std::vector<double> ratios;
        for (size_t i = 0; i + window * 2 <= audio.size(); i += window * 2) {
            double signalEnergy = 0.0;
            double differenceEnergy = 0.0;
            for (size_t k = 2; k < window * 2; k += 2) {
                const double sample = audio[i + k];
                const double difference = sample - audio[i + k - 2];
                signalEnergy += sample * sample;
                differenceEnergy += difference * difference;
            }
            ratios.push_back(signalEnergy > 0.0 ? std::sqrt(differenceEnergy / signalEnergy) : 0.0);
        }
        return ratios;
    };

    const auto freshSweep = brightness(onAFreshVoice);
    const auto recycledSweep = brightness(onARecycledVoice);
    QCOMPARE(freshSweep.size(), recycledSweep.size());

    // The first window is the trigger transient. The filter is at its darkest there, so the ratio
    // is formed from almost no high-frequency energy and the randomised phase alone moves it; the
    // sweep is measured by everything after it.
    constexpr size_t firstComparableWindow = 1;
    QVERIFY(freshSweep.size() > firstComparableWindow);

    double reference = 0.0;
    for (auto ratio : freshSweep) {
        reference = std::max(reference, ratio);
    }
    QVERIFY2(reference > 0.0, "the patch produced no audio to compare");

    double worst = 0.0;
    for (size_t i = firstComparableWindow; i < freshSweep.size(); i++) {
        worst = std::max(worst, std::abs(freshSweep[i] - recycledSweep[i]) / reference);
    }
    // A stale mod envelope puts this above 1.0; a voice that starts its sweep from nothing stays
    // far below 0.1.
    QVERIFY2(worst < 0.25, qPrintable(QString { "the recycled voice swept differently: %1 of a fresh voice's brightness" }.arg(worst)));
}

namespace {

//! A patch of @p mode that lets every voice fall silent between notes, so each note starts its
//! voices from nothing: the case Phase Randomness is about.
std::unique_ptr<WavetableSynthDevice> phaseTestSynth(WavetableSynthDevice::VoiceMode mode, float phaseRandomness)
{
    auto synth = std::make_unique<WavetableSynthDevice>("Phase");
    synth->setVoiceMode(mode);
    synth->setVoiceDepth(0.5f);
    synth->setAmpSustain(1.0f);
    synth->setAmpRelease(0.0f);
    synth->setPhaseRandomness(phaseRandomness);
    return synth;
}

//! The first 50 ms of a note, left channel, after which the note is released and left to go silent.
std::vector<double> attackOf(WavetableSynthDevice & synth, uint8_t note)
{
    const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
    const auto frames = static_cast<uint32_t>(rate / 20);
    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), frames, rate };
    synth.processMidiNoteOn(note, 100);
    synth.processAudio(context);
    synth.processMidiNoteOff(note);
    std::vector<double> silence(2048 * 2, 0.0);
    AudioContext silenceContext { std::span(silence.data(), silence.size()), 2048, rate };
    for (int block = 0; block < 20; block++) {
        std::fill(silence.begin(), silence.end(), 0.0);
        synth.processAudio(silenceContext);
    }
    std::vector<double> left;
    for (size_t frame = 0; frame < buffer.size(); frame += 2) {
        left.push_back(buffer[frame]);
    }
    return left;
}

double attackDb(WavetableSynthDevice & synth, uint8_t note)
{
    const auto attack = attackOf(synth, note);
    const double power = std::accumulate(attack.begin(), attack.end(), 0.0, [](double sum, double sample) { return sum + sample * sample; }) / static_cast<double>(attack.size());
    return 10.0 * std::log10(power);
}

double largestDifference(const std::vector<double> & a, const std::vector<double> & b)
{
    double largest = 0.0;
    for (size_t i = 0; i < std::min(a.size(), b.size()); i++) {
        largest = std::max(largest, std::abs(a.at(i) - b.at(i)));
    }
    return largest;
}

} // namespace

void WavetableSynthTest::test_phaseRandomness_default_shouldBeFullyRandom()
{
    // Fully random, which is how every voice always started
    QCOMPARE(WavetableSynthDevice { "Phase" }.phaseRandomness(), 1.0f);
}

void WavetableSynthTest::test_phaseRandomness_shouldRoundTrip()
{
    WavetableSynthDevice out { "Phase" };
    out.setPhaseRandomness(0.3f);
    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "Phase" };
    in.deserializeFromXml(reader);

    QVERIFY(std::abs(in.phaseRandomness() - 0.3f) < 0.001f);
}

void WavetableSynthTest::test_phaseRandomness_projectWithoutIt_shouldLoadFullyRandom()
{
    WavetableSynthDevice out { "Phase" };
    out.setPhaseRandomness(0.0f);
    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    // As a project saved before the control existed has it
    xml.remove(QRegularExpression { R"(<Parameter name="phaseRandomness"[^>]*/>)" });
    QVERIFY(!xml.contains("phaseRandomness"));
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "Phase" };
    in.deserializeFromXml(reader);

    QCOMPARE(in.phaseRandomness(), 1.0f);
}

void WavetableSynthTest::test_phaseRandomness_zero_shouldStartEveryNoteTheSame()
{
    for (const auto mode : { WavetableSynthDevice::VoiceMode::Unison, WavetableSynthDevice::VoiceMode::Supersaw }) {
        auto synth = phaseTestSynth(mode, 0.0f);
        // A supersaw voice's damping filter keeps the last of the note before, some 90 dB down, so
        // a fresh device's first note is not quite the one after it. The phases are what is tested.
        attackOf(*synth, 64);
        const auto first = attackOf(*synth, 64);
        const auto second = attackOf(*synth, 64);
        const auto third = attackOf(*synth, 64);

        // Every voice from the same phase, so the same note is the same note, sample for sample
        QCOMPARE(largestDifference(first, second), 0.0);
        QCOMPARE(largestDifference(first, third), 0.0);
    }
}

void WavetableSynthTest::test_phaseRandomness_zeroDual_shouldStartEveryPairTheSame()
{
    // Successive notes go round the pairs, and each pair has to start from the same two phases
    auto synth = phaseTestSynth(WavetableSynthDevice::VoiceMode::Dual, 0.0f);
    const auto first = attackOf(*synth, 64);
    for (int i = 0; i < 4; i++) {
        QCOMPARE(largestDifference(first, attackOf(*synth, 64)), 0.0);
    }
}

void WavetableSynthTest::test_phaseRandomness_full_shouldVaryFromNoteToNote()
{
    // What the control exists to take away: a fresh random stack per note, and so a different level
    auto synth = phaseTestSynth(WavetableSynthDevice::VoiceMode::Unison, 1.0f);
    std::vector<double> levels;
    for (int i = 0; i < 12; i++) {
        levels.push_back(attackDb(*synth, 64));
    }
    const auto [low, high] = std::ranges::minmax(levels);
    QVERIFY2(high - low > 2.0, qPrintable(QString::number(high - low)));
}

void WavetableSynthTest::test_phaseRandomness_zero_shouldStartAsLoudAsTheRandomAverage()
{
    // The fixed spread is meant to start where a randomly started note does on average, so turning
    // the control down evens the notes out without changing the mix. Seven phases cannot be spread
    // as evenly as eight, so the supersaw gets more room than the unison.
    for (const auto mode : { WavetableSynthDevice::VoiceMode::Unison, WavetableSynthDevice::VoiceMode::Supersaw }) {
        const double tolerance = mode == WavetableSynthDevice::VoiceMode::Unison ? 1.0 : 2.5;
        for (const uint8_t note : { 36, 52, 64, 76, 84 }) {
            auto random = phaseTestSynth(mode, 1.0f);
            double randomPower = 0.0;
            constexpr int trials = 40;
            for (int i = 0; i < trials; i++) {
                randomPower += std::pow(10.0, attackDb(*random, note) / 10.0);
            }
            const double randomDb = 10.0 * std::log10(randomPower / trials);

            auto spread = phaseTestSynth(mode, 0.0f);
            const double spreadDb = attackDb(*spread, note);

            QVERIFY2(std::abs(spreadDb - randomDb) < tolerance, qPrintable(QString { "mode %1, note %2: spread %3 dB, random %4 dB" }.arg(static_cast<int>(mode)).arg(note).arg(spreadDb).arg(randomDb)));
        }
    }
}

void WavetableSynthTest::test_phaseRandomness_partial_shouldRenderTheSameEveryTime()
{
    // Random only by the device's own seeded generator, so a render is reproducible at any setting
    auto a = phaseTestSynth(WavetableSynthDevice::VoiceMode::Unison, 0.4f);
    auto b = phaseTestSynth(WavetableSynthDevice::VoiceMode::Unison, 0.4f);
    for (int i = 0; i < 4; i++) {
        QCOMPARE(largestDifference(attackOf(*a, 64), attackOf(*b, 64)), 0.0);
    }
}

namespace {

//! Clear direction changes of the level, in 20 ms windows over 0.3 s of a held note with LFO 1 at
//! 8 Hz on Volume: several at full speed, and next to none once the divider slows it to a crawl.
//! Windows that long average the waveform out, and the threshold ignores what beating is left.
int tremoloTurns(WavetableSynthDevice & synth, int divider)
{
    synth.setAmpAttack(0.0f);
    synth.setAmpSustain(1.0f);
    synth.setLfoTarget(WavetableSynthDevice::LfoTarget::Volume);
    synth.setLfoMode(Lfo::Mode::Normal);
    synth.setLfoRate(static_cast<float>(ParameterMapper::unmapLfoFrequency(8.0, 0.05, 20.0)));
    synth.setLfoInt(1.0f);
    synth.setLfoRateDivider(divider);
    const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
    const auto frames = static_cast<uint32_t>(rate * 4 / 10);
    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), frames, rate };
    synth.processMidiNoteOn(64, 100);
    synth.processAudio(context);

    const size_t window = rate / 50;
    std::vector<double> levels;
    for (size_t start = rate / 10; start + window <= frames; start += window) {
        double power = 0.0;
        for (size_t i = start; i < start + window; i++) {
            power += buffer[i * 2] * buffer[i * 2];
        }
        levels.push_back(power / static_cast<double>(window));
    }
    int turns = 0;
    int direction = 0;
    for (size_t i = 1; i < levels.size(); i++) {
        const double change = levels[i] - levels[i - 1];
        if (std::abs(change) < 0.2 * std::max(levels[i], levels[i - 1])) {
            continue;
        }
        const int next = change > 0 ? 1 : -1;
        if (direction != 0 && next != direction) {
            turns++;
        }
        direction = next;
    }
    return turns;
}

} // namespace

void WavetableSynthTest::test_lfoRateDivider_default_shouldBeOne()
{
    WavetableSynthDevice synth { "Divider" };
    QCOMPARE(synth.lfoRateDivider(), 1);
    QCOMPARE(synth.lfo2RateDivider(), 1);
}

void WavetableSynthTest::test_lfoRateDivider_shouldRoundTrip()
{
    WavetableSynthDevice out { "Divider" };
    out.setLfoRateDivider(8);
    out.setLfo2RateDivider(64);
    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "Divider" };
    in.deserializeFromXml(reader);
    QCOMPARE(in.lfoRateDivider(), 8);
    QCOMPARE(in.lfo2RateDivider(), 64);
}

void WavetableSynthTest::test_lfoRateDivider_projectWithoutIt_shouldLoadOne()
{
    WavetableSynthDevice out { "Divider" };
    out.setLfoRateDivider(8);
    out.setLfo2RateDivider(8);
    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    // As a project saved before the control existed has it
    xml.remove(QRegularExpression { R"(<Parameter name="lfo2?RateDivider"[^>]*/>)" });
    QVERIFY(!xml.contains("RateDivider"));
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "Divider" };
    in.deserializeFromXml(reader);
    QCOMPARE(in.lfoRateDivider(), 1);
    QCOMPARE(in.lfo2RateDivider(), 1);
}

void WavetableSynthTest::test_lfoRateDivider_shouldSlowTheVoicesLfo()
{
    // Reaches the LFO of every voice, not just the parameter
    WavetableSynthDevice fast { "Fast" };
    WavetableSynthDevice slow { "Slow" };
    const int fastTurns = tremoloTurns(fast, 1);
    const int slowTurns = tremoloTurns(slow, Lfo::MaxRateDivider);
    QVERIFY2(fastTurns >= 3, qPrintable(QString::number(fastTurns)));
    QVERIFY2(slowTurns <= 1, qPrintable(QString::number(slowTurns)));
}

namespace {

//! Peak and RMS, in dB, of a second of middle C and the release after it.
std::pair<double, double> presetLevelDb(int presetIndex)
{
    WavetableSynthDevice synth { "Preset" };
    synth.loadPreset(presetIndex);
    const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
    const uint32_t frames = 1024;
    double peak = 0.0;
    double power = 0.0;
    size_t count = 0;
    synth.processMidiNoteOn(60, 100);
    for (uint32_t block = 0; block < rate * 2 / frames; block++) {
        if (block == rate / frames) {
            synth.processMidiNoteOff(60);
        }
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, rate };
        synth.processAudio(context);
        for (const double sample : buffer) {
            peak = std::max(peak, std::abs(sample));
            power += sample * sample;
            count++;
        }
    }
    return { 20.0 * std::log10(std::max(peak, 1.0e-12)), 10.0 * std::log10(std::max(power / static_cast<double>(count), 1.0e-24)) };
}

} // namespace

void WavetableSynthTest::test_presets_first_shouldBeInit()
{
    const auto & presets = WavetableSynthPresets::presets();
    QVERIFY(presets.size() > 1);
    QCOMPARE(presets.front().name, std::string { "Init" });
    QVERIFY(presets.front().parameters.empty());
}

void WavetableSynthTest::test_presets_everyValue_shouldNameAParameterInItsRange()
{
    // A misspelt key would be dropped without a word, and a value out of range clamped to an end
    WavetableSynthDevice synth { "Preset" };
    std::set<std::string> names;
    for (auto && preset : WavetableSynthPresets::presets()) {
        QVERIFY2(names.insert(preset.name).second, preset.name.c_str());
        for (auto && [key, value] : preset.parameters) {
            const auto parameter = synth.parameter(key);
            QVERIFY2(parameter.has_value(), qPrintable(QString::fromStdString(preset.name + ": " + key)));
            if (parameter->get().type() == Parameter::Type::Continuous) {
                QVERIFY2(value >= 0.0f && value <= 1.0f, qPrintable(QString::fromStdString(preset.name + ": " + key)));
            } else {
                QVERIFY2(value >= static_cast<float>(parameter->get().xmlMin()) && value <= static_cast<float>(parameter->get().xmlMax()), qPrintable(QString::fromStdString(preset.name + ": " + key)));
            }
        }
    }
}

void WavetableSynthTest::test_loadPreset_shouldResetWhatItDoesNotName()
{
    // A preset is the whole panel: nothing of the patch before it survives
    WavetableSynthDevice synth { "Preset" };
    synth.setNoiseLevel(0.7f);
    synth.setLpfResonance(0.9f);
    const auto & presets = WavetableSynthPresets::presets();
    const auto morphPad = std::ranges::find_if(presets, [](auto && preset) { return preset.name == "Morph Pad"; });
    QVERIFY(morphPad != presets.end());
    synth.loadPreset(static_cast<int>(morphPad - presets.begin()));
    QCOMPARE(synth.noiseLevel(), 0.0f);
    QCOMPARE(synth.lpfResonance(), 0.0f);
    QCOMPARE(synth.voiceMode(), WavetableSynthDevice::VoiceMode::Unison);
    QCOMPARE(synth.lfo2RateDivider(), 4);
}

void WavetableSynthTest::test_presets_everyOne_shouldPlayWithoutClipping()
{
    // Checked by render rather than by ear: every patch sounds, stays below full scale, and sits
    // within a reasonable distance of the init patch rather than leaping out of a mix
    const auto [initPeak, initRms] = presetLevelDb(0);
    const auto & presets = WavetableSynthPresets::presets();
    for (int i = 0; i < static_cast<int>(presets.size()); i++) {
        const auto [peak, rms] = presetLevelDb(i);
        const auto label = QString { "%1: peak %2 dB, rms %3 dB, init rms %4 dB" }.arg(QString::fromStdString(presets.at(static_cast<size_t>(i)).name)).arg(peak).arg(rms).arg(initRms);
        QVERIFY2(peak < -1.0, qPrintable(label));
        QVERIFY2(std::abs(rms - initRms) < 12.0, qPrintable(label));
    }
}

namespace {

//! Renders a held tremolo note that starts after @p silentFrames of silence, rendered or, with
//! @p idle, skipped the way the engine skips a silent device.
std::vector<double> tremoloNoteAfterSilence(bool freeRun, uint32_t silentFrames, bool idle = false)
{
    WavetableSynthDevice synth { "Free Run" };
    synth.setAmpAttack(0.0f);
    synth.setAmpSustain(1.0f);
    synth.setLfoTarget(WavetableSynthDevice::LfoTarget::Volume);
    synth.setLfoRate(static_cast<float>(ParameterMapper::unmapLfoFrequency(4.0, 0.05, 20.0)));
    synth.setLfoInt(1.0f);
    synth.setLfoFreeRun(freeRun);
    const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
    if (silentFrames > 0) {
        std::vector<double> silence(static_cast<size_t>(silentFrames) * 2, 0.0);
        AudioContext silentContext { std::span(silence.data(), silence.size()), silentFrames, rate };
        if (idle) {
            synth.advanceIdle(silentContext);
        } else {
            synth.processAudio(silentContext);
        }
    }
    synth.processMidiNoteOn(64, 100);
    const auto frames = rate / 2;
    std::vector<double> buffer(static_cast<size_t>(frames) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), frames, rate };
    synth.processAudio(context);
    return buffer;
}

//! The phase LED of a saw LFO 1 just after a note that follows @p silentFrames of silence.
float sawLedAfterNote(bool freeRun, uint32_t silentFrames)
{
    WavetableSynthDevice synth { "LED" };
    synth.setLfoWaveform(Lfo::Waveform::Saw);
    synth.setLfoRate(static_cast<float>(ParameterMapper::unmapLfoFrequency(4.0, 0.05, 20.0)));
    synth.setLfoFreeRun(freeRun);
    const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
    std::vector<double> silence(static_cast<size_t>(silentFrames) * 2, 0.0);
    AudioContext silentContext { std::span(silence.data(), silence.size()), silentFrames, rate };
    synth.processAudio(silentContext);
    synth.processMidiNoteOn(64, 100);
    std::vector<double> buffer(2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 1, rate };
    synth.processAudio(context);
    return synth.lfoLed(0);
}

//! The LED over two blocks of silence after a note has died away, rendered as the engine renders a
//! silent device with events scheduled, or skipped as it skips one without
std::pair<float, float> sawLedsOnceSilent(bool freeRun, bool rendered)
{
    WavetableSynthDevice synth { "LED" };
    synth.setLfoWaveform(Lfo::Waveform::Saw);
    synth.setLfoRate(static_cast<float>(ParameterMapper::unmapLfoFrequency(4.0, 0.05, 20.0)));
    synth.setLfoFreeRun(freeRun);
    const auto rate = static_cast<uint32_t>(Constants::defaultSampleRate());
    std::vector<double> buffer(3000 * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 3000, rate };
    synth.processMidiNoteOn(64, 100);
    synth.processAudio(context);
    synth.processMidiNoteOff(64);
    for (int block = 0; block < 1000 && synth.hasActiveAudio(); block++) {
        synth.processAudio(context);
    }
    const auto silentBlock = [&] {
        if (rendered) {
            synth.processAudio(context);
        } else {
            synth.advanceIdle(context);
        }
        return synth.lfoLed(0);
    };
    const float first = silentBlock();
    return { first, silentBlock() };
}

} // namespace

void WavetableSynthTest::test_lfoFreeRun_default_shouldBeOff()
{
    const WavetableSynthDevice synth { "Free Run" };
    QVERIFY(!synth.lfoFreeRun());
    QVERIFY(!synth.lfo2FreeRun());
}

void WavetableSynthTest::test_lfoFreeRun_shouldRoundTrip()
{
    WavetableSynthDevice out { "Free Run" };
    out.setLfo2FreeRun(true);
    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "Free Run" };
    in.deserializeFromXml(reader);
    QVERIFY(!in.lfoFreeRun());
    QVERIFY(in.lfo2FreeRun());
}

void WavetableSynthTest::test_lfoFreeRun_projectWithoutIt_shouldLoadOff()
{
    WavetableSynthDevice out { "Free Run" };
    out.setLfoFreeRun(true);
    out.setLfo2FreeRun(true);
    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    // As a project saved before the switch existed has it
    xml.remove(QRegularExpression { R"(<Parameter name="lfo2?FreeRun"[^>]*/>)" });
    QVERIFY(!xml.contains("FreeRun"));
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "Free Run" };
    in.deserializeFromXml(reader);
    QVERIFY(!in.lfoFreeRun());
    QVERIFY(!in.lfo2FreeRun());
}

void WavetableSynthTest::test_lfoFreeRun_off_shouldStartEveryNoteFromTheTop()
{
    QCOMPARE(largestDifference(tremoloNoteAfterSilence(false, 0), tremoloNoteAfterSilence(false, 3000)), 0.0);
}

void WavetableSynthTest::test_lfoFreeRun_on_shouldKeepRunningThroughTheSilence()
{
    // A quarter of a 4 Hz cycle: the note comes in on another part of the tremolo
    const double difference = largestDifference(tremoloNoteAfterSilence(true, 0), tremoloNoteAfterSilence(true, 3000));
    QVERIFY2(difference > 0.01, qPrintable(QString::number(difference)));
}

void WavetableSynthTest::test_lfoFreeRun_idle_shouldKeepTimeAsRenderingDoes()
{
    const double difference = largestDifference(tremoloNoteAfterSilence(true, 3000, true), tremoloNoteAfterSilence(true, 3000, false));
    QVERIFY2(difference < 1.0e-6, qPrintable(QString::number(difference)));
}

void WavetableSynthTest::test_lfoLed_noteOn_shouldRestartTheShape()
{
    const float led = sawLedAfterNote(false, 3000);
    QVERIFY2(led < -0.99f, qPrintable(QString::number(led)));
}

void WavetableSynthTest::test_lfoLed_freeRun_shouldNotRestartOnTheNote()
{
    // A quarter of the way round the saw
    const float led = sawLedAfterNote(true, 3000);
    QVERIFY2(std::abs(led - -0.5f) < 0.01f, qPrintable(QString::number(led)));
}

void WavetableSynthTest::test_lfoLed_idle_shouldGoDark()
{
    QCOMPARE(sawLedsOnceSilent(false, false), std::make_pair(-1.0f, -1.0f));
}

void WavetableSynthTest::test_lfoLed_renderedSilence_shouldGoDark()
{
    QCOMPARE(sawLedsOnceSilent(false, true), std::make_pair(-1.0f, -1.0f));
}

void WavetableSynthTest::test_lfoLed_idleFreeRun_shouldKeepShowingTheLfo()
{
    // A quarter of a cycle apart
    const auto [first, second] = sawLedsOnceSilent(true, false);
    QVERIFY2(std::abs(std::abs(second - first) - 0.5f) < 0.01f || std::abs(std::abs(second - first) - 1.5f) < 0.01f, qPrintable(QString { "%1 -> %2" }.arg(first).arg(second)));
}

void WavetableSynthTest::test_polyMode_repeatedHeldNote_shouldNotStackVoices()
{
    // A note played again while it sounds takes its own voice back. Stacking a voice per hit made a
    // repeated note louder with every hit, and the first note-off released all of them at once.
    const auto peakAfterHits = [](int hits) {
        WavetableSynthDevice synth { "Stack" };
        double peak = 0.0;
        for (int hit = 0; hit < hits; hit++) {
            synth.processMidiNoteOn(60, 100);
            for (int block = 0; block < 8; block++) {
                std::vector<double> buffer(256 * 2, 0.0);
                AudioContext context { std::span(buffer.data(), buffer.size()), 256, 48000 };
                synth.processAudio(context);
                for (auto && sample : buffer) {
                    peak = std::max(peak, std::abs(sample));
                }
            }
        }
        return peak;
    };
    const double single = peakAfterHits(1);
    QVERIFY(single > 0.0);
    QVERIFY(peakAfterHits(8) < single * 2.0);
}

void WavetableSynthTest::test_oscillator_mipCacheAndSilentAdvance_shouldMatchDirectLookup()
{
    const auto tableA = Wavetable::createClassicSet();
    const auto tableB = Wavetable::createSpectralSet();

    WavetableOscillator osc;
    osc.setSampleRate(48000.0);
    osc.setSampleRate(48000.0);
    osc.setWavetable(tableA);
    osc.setFrequency(220.0);
    osc.setFrequency(220.0);
    osc.snapPosition();
    osc.setPosition(0.35);
    osc.sync(0.125);

    double refSampleRate = 48000.0;
    double refFreq = 220.0;
    double refPhase = std::fmod(0.125, 1.0);
    double refPos = 0.35;
    double refTargetPos = 0.35;
    double refPosCoeff = 1.0 - std::exp(-1.0 / (WavetableOscillator::PositionSmoothingSeconds * refSampleRate));
    Wavetable::WavetableCS refTable = tableA;

    const auto checkSamples = [&](int count, bool silent) {
        for (int i = 0; i < count; i++) {
            refPos += (refTargetPos - refPos) * refPosCoeff;
            if (silent) {
                osc.advanceSilent();
            } else {
                const double actual = osc.nextSample();
                const double expected = static_cast<double>(refTable->getSample(refPhase, refPos, refFreq, refSampleRate));
                QCOMPARE(actual, expected);
            }
            refPhase += refFreq / refSampleRate;
            if (refPhase >= 1.0) {
                refPhase -= 1.0;
            }
        }
    };

    checkSamples(64, false);

    // Switch sample rate to 4x oversampled rate + modulate frequency & target position
    osc.setSampleRate(192000.0);
    osc.setSampleRate(192000.0);
    refSampleRate = 192000.0;
    refPosCoeff = 1.0 - std::exp(-1.0 / (WavetableOscillator::PositionSmoothingSeconds * refSampleRate));

    osc.setFrequency(880.0);
    refFreq = 880.0;
    osc.setPosition(0.8);
    refTargetPos = 0.8;
    checkSamples(64, false);

    // Advance silently while morph smoothing continues, then switch wavetable and resume nextSample()
    osc.setPosition(0.15);
    refTargetPos = 0.15;
    checkSamples(128, true);

    osc.setWavetable(tableB);
    refTable = tableB;
    osc.setFrequency(1760.0);
    refFreq = 1760.0;
    checkSamples(128, false);
}

void WavetableSynthTest::test_oscillatorPreview_shouldFillThePointsWithinRange()
{
    const WavetableSynthDevice synth { "Test" };

    const auto preview = synth.oscillatorPreview(0, 200);

    QCOMPARE(preview.size(), size_t { 200 });
    QVERIFY(std::ranges::all_of(preview, [](float value) { return value >= -1.0f && value <= 1.0f; }));
    // A waveform, not a flat line
    const auto [low, high] = std::ranges::minmax(preview);
    QVERIFY(high - low > 0.5f);
}

void WavetableSynthTest::test_oscillatorPreview_position_shouldReshapeThePicture()
{
    WavetableSynthDevice synth { "Test" };
    synth.setOsc1Pos(0.0f);
    const auto start = synth.oscillatorPreview(0, 200);

    synth.setOsc1Pos(1.0f);
    const auto end = synth.oscillatorPreview(0, 200);

    QCOMPARE(end.size(), start.size());
    double difference = 0.0;
    for (size_t i = 0; i < start.size(); i++) {
        difference = std::max(difference, static_cast<double>(std::abs(end.at(i) - start.at(i))));
    }
    QVERIFY2(difference > 0.1, qPrintable(QString::number(difference)));
}

void WavetableSynthTest::test_oscillatorPreview_oscillator2_shouldFollowItsOwnPosition()
{
    WavetableSynthDevice synth { "Test" };
    synth.setOsc1Pos(0.3f);
    synth.setOsc2Pos(0.8f);
    QVERIFY(synth.oscillatorPreview(0, 200) != synth.oscillatorPreview(1, 200));

    synth.setOsc2Pos(0.3f);
    QCOMPARE(synth.oscillatorPreview(1, 200), synth.oscillatorPreview(0, 200));
}

void WavetableSynthTest::test_oscillatorPreview_oscillator3_shouldFollowItsOwnPosition()
{
    WavetableSynthDevice synth { "Test" };
    synth.setOsc1Pos(0.3f);
    synth.setOsc3Pos(0.8f);
    QVERIFY(synth.oscillatorPreview(0, 200) != synth.oscillatorPreview(2, 200));

    synth.setOsc3Pos(0.3f);
    QCOMPARE(synth.oscillatorPreview(2, 200), synth.oscillatorPreview(0, 200));
}

void WavetableSynthTest::test_oscillatorPreview_outOfRange_shouldBeEmpty()
{
    const WavetableSynthDevice synth { "Test" };

    QVERIFY(synth.oscillatorPreview(3, 200).empty());
    QVERIFY(synth.oscillatorPreview(0, 1).empty());
}

void WavetableSynthTest::test_osc3_parameterSettingAndReset_shouldUpdateAndRestoreDefaults()
{
    WavetableSynthDevice synth { "Osc3" };
    synth.setOsc3Pos(0.25f);
    synth.setOsc3Octave(-2);
    synth.setOsc3Pitch(0.75f);
    synth.setOsc3Level(0.6f);

    QCOMPARE(synth.osc3Pos(), 0.25f);
    QCOMPARE(synth.osc3Octave(), -2);
    QCOMPARE(synth.osc3Pitch(), 0.75f);
    QCOMPARE(synth.osc3Level(), 0.6f);

    synth.reset();
    QCOMPARE(synth.osc3Pos(), 1.0f);
    QCOMPARE(synth.osc3Octave(), 0);
    QCOMPARE(synth.osc3Pitch(), 0.5f);
    QCOMPARE(synth.osc3Level(), 0.0f);
}

void WavetableSynthTest::test_osc3_serialization_shouldRoundTrip()
{
    WavetableSynthDevice out { "Osc3" };
    out.setOsc3Pos(0.35f);
    out.setOsc3Octave(1);
    out.setOsc3Pitch(0.65f);
    out.setOsc3Level(0.8f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "Osc3" };
    in.deserializeFromXml(reader);

    QCOMPARE(in.osc3Pos(), 0.35f);
    QCOMPARE(in.osc3Octave(), 1);
    QCOMPARE(in.osc3Pitch(), 0.65f);
    QCOMPARE(in.osc3Level(), 0.8f);
}

void WavetableSynthTest::test_osc3_projectWithoutIt_shouldLoadSilent()
{
    WavetableSynthDevice out { "Osc3" };
    out.setOsc3Pos(0.2f);
    out.setOsc3Octave(-1);
    out.setOsc3Pitch(0.8f);
    out.setOsc3Level(0.75f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    // Strip osc3* keys to simulate a project saved before Oscillator 3 existed.
    xml.remove(QRegularExpression { R"(<Parameter name="osc3[^"]*"[^>]*/>)" });
    QVERIFY(!xml.contains("osc3"));

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice loaded { "Osc3" };
    loaded.deserializeFromXml(reader);

    QCOMPARE(loaded.osc3Pos(), 1.0f);
    QCOMPARE(loaded.osc3Octave(), 0);
    QCOMPARE(loaded.osc3Pitch(), 0.5f);
    QCOMPARE(loaded.osc3Level(), 0.0f);

    WavetableSynthDevice reference { "Ref" };
    const auto render = [](WavetableSynthDevice & device) {
        device.processMidiNoteOn(60, 100);
        const uint32_t frames = 512;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        device.processAudio(context);
        return buffer;
    };
    QCOMPARE(render(loaded), render(reference));
}

void WavetableSynthTest::test_osc3_audio_shouldSoundWhenLevelIsRaised()
{
    const auto renderOsc3 = [](float level, int octave, float pitch, float pos) {
        WavetableSynthDevice synth { "Osc3" };
        synth.setOsc1Level(0.0f);
        synth.setOsc2Level(0.0f);
        synth.setOsc3Level(level);
        synth.setOsc3Octave(octave);
        synth.setOsc3Pitch(pitch);
        synth.setOsc3Pos(pos);
        synth.setAmpAttack(0.0f);
        synth.processMidiNoteOn(60, 100);

        const uint32_t frames = 1024;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        synth.processAudio(context);
        return buffer;
    };

    const auto maxAbs = [](const std::vector<double> & buffer) {
        double peak = 0.0;
        for (const double sample : buffer) {
            peak = std::max(peak, std::abs(sample));
        }
        return peak;
    };

    const auto silent = renderOsc3(0.0f, 0, 0.5f, 1.0f);
    QCOMPARE(maxAbs(silent), 0.0);

    const auto base = renderOsc3(0.8f, 0, 0.5f, 0.0f);
    QVERIFY(maxAbs(base) > 0.05);

    const auto octaveUp = renderOsc3(0.8f, 1, 0.5f, 0.0f);
    QVERIFY(largestDifference(base, octaveUp) > 0.05);

    const auto detuned = renderOsc3(0.8f, 0, 0.7f, 0.0f);
    QVERIFY(largestDifference(base, detuned) > 0.05);

    const auto morphed = renderOsc3(0.8f, 0, 0.5f, 1.0f);
    QVERIFY(largestDifference(base, morphed) > 0.05);
}

void WavetableSynthTest::test_osc3_modTargets_shouldModulatePitchAndPos()
{
    const auto renderModTarget = [](WavetableSynthDevice::ModTarget target, float intensity) {
        WavetableSynthDevice synth { "Osc3Mod" };
        synth.setOsc1Level(0.0f);
        synth.setOsc2Level(0.0f);
        synth.setOsc3Level(0.8f);
        synth.setOsc3Pos(0.2f);
        synth.setAmpAttack(0.0f);
        synth.setModTarget(target);
        synth.setModAttack(0.0f);
        synth.setModDecay(0.2f);
        synth.setModSustain(1.0f);
        synth.setModInt(intensity);
        synth.processMidiNoteOn(60, 100);

        const uint32_t frames = 1024;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        synth.processAudio(context);
        return buffer;
    };

    const auto dryPitch = renderModTarget(WavetableSynthDevice::ModTarget::Pitch3, 0.5f);
    const auto modPitch = renderModTarget(WavetableSynthDevice::ModTarget::Pitch3, 0.9f);
    QVERIFY(largestDifference(dryPitch, modPitch) > 0.05);

    const auto dryPos = renderModTarget(WavetableSynthDevice::ModTarget::Osc3Pos, 0.5f);
    const auto modPos = renderModTarget(WavetableSynthDevice::ModTarget::Osc3Pos, 0.9f);
    QVERIFY(largestDifference(dryPos, modPos) > 0.05);
}

void WavetableSynthTest::test_osc3_lfoTargets_shouldModulateOsc3PosAndPitch()
{
    const auto renderLfo = [](bool useLfo2, WavetableSynthDevice::LfoTarget target, float intensity) {
        WavetableSynthDevice synth { "Osc3Lfo" };
        synth.setOsc1Level(0.0f);
        synth.setOsc2Level(0.0f);
        synth.setOsc3Level(0.8f);
        synth.setOsc3Pos(0.5f);
        synth.setAmpAttack(0.0f);
        if (useLfo2) {
            synth.setLfo2Waveform(Lfo::Waveform::Square);
            synth.setLfo2Rate(0.8f);
            synth.setLfo2Target(target);
            synth.setLfo2Int(intensity);
        } else {
            synth.setLfoWaveform(Lfo::Waveform::Square);
            synth.setLfoRate(0.8f);
            synth.setLfoTarget(target);
            synth.setLfoInt(intensity);
        }
        synth.processMidiNoteOn(60, 100);

        const uint32_t frames = 2048;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        synth.processAudio(context);
        return buffer;
    };

    QVERIFY(largestDifference(renderLfo(false, WavetableSynthDevice::LfoTarget::Osc3Pos, 0.5f),
                              renderLfo(false, WavetableSynthDevice::LfoTarget::Osc3Pos, 0.9f))
            > 0.05);
    QVERIFY(largestDifference(renderLfo(true, WavetableSynthDevice::LfoTarget::Osc3Pos, 0.5f),
                              renderLfo(true, WavetableSynthDevice::LfoTarget::Osc3Pos, 0.9f))
            > 0.05);
    QVERIFY(largestDifference(renderLfo(false, WavetableSynthDevice::LfoTarget::Pitch, 0.5f),
                              renderLfo(false, WavetableSynthDevice::LfoTarget::Pitch, 0.9f))
            > 0.05);
    QVERIFY(largestDifference(renderLfo(true, WavetableSynthDevice::LfoTarget::Pitch, 0.5f),
                              renderLfo(true, WavetableSynthDevice::LfoTarget::Pitch, 0.9f))
            > 0.05);
}

void WavetableSynthTest::test_oscSyncRing_defaultAndReset_shouldBeOff()
{
    WavetableSynthDevice synth { "SyncRing" };
    QVERIFY(!synth.osc2Sync());
    QVERIFY(!synth.osc2Ring());
    QVERIFY(!synth.osc3Sync());
    QVERIFY(!synth.osc3Ring());

    synth.setOsc2Sync(true);
    synth.setOsc2Ring(true);
    synth.setOsc3Sync(true);
    synth.setOsc3Ring(true);
    QVERIFY(synth.osc2Sync());
    QVERIFY(synth.osc2Ring());
    QVERIFY(synth.osc3Sync());
    QVERIFY(synth.osc3Ring());

    synth.reset();
    QVERIFY(!synth.osc2Sync());
    QVERIFY(!synth.osc2Ring());
    QVERIFY(!synth.osc3Sync());
    QVERIFY(!synth.osc3Ring());
}

void WavetableSynthTest::test_oscSyncRing_serialization_shouldRoundTrip()
{
    WavetableSynthDevice out { "SyncRing" };
    out.setOsc2Sync(true);
    out.setOsc2Ring(true);
    out.setOsc3Sync(true);
    out.setOsc3Ring(true);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice in { "SyncRing" };
    in.deserializeFromXml(reader);

    QVERIFY(in.osc2Sync());
    QVERIFY(in.osc2Ring());
    QVERIFY(in.osc3Sync());
    QVERIFY(in.osc3Ring());
}

void WavetableSynthTest::test_oscSyncRing_projectWithoutThem_shouldLoadOff()
{
    WavetableSynthDevice out { "SyncRing" };
    out.setOsc2Sync(true);
    out.setOsc2Ring(true);
    out.setOsc3Sync(true);
    out.setOsc3Ring(true);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        out.serializeToXml(writer);
    }
    xml.remove(QRegularExpression { "<Parameter name=\"osc[23](Sync|Ring)\"[^>]*/>" });
    QVERIFY(!xml.contains("osc2Sync"));
    QVERIFY(!xml.contains("osc2Ring"));
    QVERIFY(!xml.contains("osc3Sync"));
    QVERIFY(!xml.contains("osc3Ring"));

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }
    WavetableSynthDevice loaded { "SyncRing" };
    loaded.deserializeFromXml(reader);

    QVERIFY(!loaded.osc2Sync());
    QVERIFY(!loaded.osc2Ring());
    QVERIFY(!loaded.osc3Sync());
    QVERIFY(!loaded.osc3Ring());
}

void WavetableSynthTest::test_osc2Sync_audio_shouldSyncToOsc1EvenWhenOsc1Muted()
{
    const auto renderOsc2 = [](bool sync) {
        WavetableSynthDevice synth { "Sync2" };
        synth.setOsc1Level(0.0f);
        synth.setOsc2Level(0.8f);
        synth.setOsc2Pos(0.66f);
        synth.setOsc2Pitch(0.8f);
        synth.setOsc2Sync(sync);
        synth.setAmpAttack(0.0f);
        synth.setPhaseRandomness(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.processMidiNoteOn(60, 100);

        const uint32_t frames = 2048;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        synth.processAudio(context);
        return buffer;
    };

    const auto freeRun = renderOsc2(false);
    const auto synced = renderOsc2(true);
    QVERIFY(largestDifference(freeRun, synced) > 0.05);

    // Chained sync: Osc 3 synced to Osc 2 while Osc 1 and Osc 2 are both muted.
    const auto renderOsc3 = [](bool sync3) {
        WavetableSynthDevice synth { "Sync3" };
        synth.setOsc1Level(0.0f);
        synth.setOsc2Level(0.0f);
        synth.setOsc3Level(0.8f);
        synth.setOsc3Pos(0.66f);
        synth.setOsc3Pitch(0.85f);
        synth.setOsc2Pitch(0.65f);
        synth.setOsc2Sync(true);
        synth.setOsc3Sync(sync3);
        synth.setAmpAttack(0.0f);
        synth.setPhaseRandomness(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.processMidiNoteOn(60, 100);

        const uint32_t frames = 2048;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        synth.processAudio(context);
        return buffer;
    };

    QVERIFY(largestDifference(renderOsc3(false), renderOsc3(true)) > 0.05);
}

void WavetableSynthTest::test_osc2Ring_audio_shouldMultiplyOsc2ByRawOsc1()
{
    const auto render = [](float osc1Level, float osc2Level, bool ring2) {
        WavetableSynthDevice synth { "Ring2" };
        synth.setOsc1Pos(0.0f);
        synth.setOsc2Pos(0.0f);
        synth.setOsc1Level(osc1Level);
        synth.setOsc2Level(osc2Level);
        synth.setOsc2Octave(1);
        synth.setOsc2Ring(ring2);
        synth.setAmpAttack(0.0f);
        synth.setPhaseRandomness(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.processMidiNoteOn(60, 100);

        const uint32_t frames = 2048;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        synth.processAudio(context);
        return buffer;
    };

    const auto plainOsc2 = render(0.0f, 0.8f, false);
    const auto ringedMutedOsc1 = render(0.0f, 0.8f, true);
    double peak = 0.0;
    for (const double sample : ringedMutedOsc1) {
        peak = std::max(peak, std::abs(sample));
    }
    QVERIFY(peak > 0.05);
    QVERIFY(largestDifference(plainOsc2, ringedMutedOsc1) > 0.05);

    // Raising Osc 1's Level adds plain Osc 1 to the mix without changing the ring product itself.
    const auto onlyOsc1 = render(0.5f, 0.0f, false);
    const auto bothWithRing = render(0.5f, 0.8f, true);
    std::vector<double> isolatedRing(bothWithRing.size());
    for (size_t i = 0; i < bothWithRing.size(); i++) {
        isolatedRing.at(i) = bothWithRing.at(i) - onlyOsc1.at(i);
    }
    QVERIFY(largestDifference(isolatedRing, ringedMutedOsc1) < 1.0e-5);

    // Osc 3 Ring with Osc 2 muted also multiplies by raw Osc 2.
    const auto renderOsc3Ring = [](bool ring3) {
        WavetableSynthDevice synth { "Ring3" };
        synth.setOsc1Level(0.0f);
        synth.setOsc2Level(0.0f);
        synth.setOsc2Pos(0.0f);
        synth.setOsc3Pos(0.0f);
        synth.setOsc3Octave(1);
        synth.setOsc3Level(0.8f);
        synth.setOsc3Ring(ring3);
        synth.setAmpAttack(0.0f);
        synth.setPhaseRandomness(0.0f);
        synth.setLpfCutoff(1.0f);
        synth.processMidiNoteOn(60, 100);

        const uint32_t frames = 2048;
        std::vector<double> buffer(frames * 2, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), frames, 48000 };
        synth.processAudio(context);
        return buffer;
    };
    QVERIFY(largestDifference(renderOsc3Ring(false), renderOsc3Ring(true)) > 0.05);
}

void WavetableSynthTest::test_oscillatorPreview_sync_shouldRepeatAtTheMasterCycle()
{
    const auto halvesDifference = [](const std::vector<float> & preview) {
        const size_t half = preview.size() / 2;
        double largest = 0.0;
        for (size_t i = 2; i + 2 < half; i++) {
            largest = std::max(largest, static_cast<double>(std::abs(preview.at(i) - preview.at(i + half))));
        }
        return largest;
    };

    const auto previewOsc2 = [](bool sync) {
        WavetableSynthDevice synth { "PreviewSync" };
        synth.setOsc2Pos(0.66f);
        synth.setOsc2Pitch(0.8f);
        synth.setOsc2Sync(sync);
        return synth.oscillatorPreview(1, 401);
    };
    const auto synced2 = previewOsc2(true);
    const auto free2 = previewOsc2(false);
    // 401 points span 400 intervals, so index + 200 lands on the exact half-window (one Osc 1 cycle).
    QVERIFY2(halvesDifference(synced2) < 0.05, qPrintable(QString::number(halvesDifference(synced2))));
    double largest = 0.0;
    for (size_t i = 0; i < synced2.size(); i++) {
        largest = std::max(largest, static_cast<double>(std::abs(synced2.at(i) - free2.at(i))));
    }
    QVERIFY2(largest > 0.5, qPrintable(QString::number(largest)));

    // Chained sync on Osc 3 repeats at Osc 1's cycle when Osc 2 is synced to Osc 1.
    WavetableSynthDevice synth3 { "PreviewSync3" };
    synth3.setOsc2Pitch(0.65f);
    synth3.setOsc3Pos(0.66f);
    synth3.setOsc3Pitch(0.85f);
    synth3.setOsc2Sync(true);
    synth3.setOsc3Sync(true);
    const auto synced3 = synth3.oscillatorPreview(2, 401);
    QVERIFY2(halvesDifference(synced3) < 0.05, qPrintable(QString::number(halvesDifference(synced3))));
}

void WavetableSynthTest::test_oscillatorPreview_ring_shouldBeTheProductOfTheOscillators()
{
    const auto makeSynth = [](bool ring, float osc1Level = 1.0f) {
        auto synth = std::make_unique<WavetableSynthDevice>("PreviewRing");
        synth->setOsc1Pos(0.0f);
        synth->setOsc2Pos(0.0f);
        synth->setOsc1Level(osc1Level);
        synth->setOsc2Octave(1);
        synth->setOsc2Sync(true);
        synth->setOsc2Ring(ring);
        return synth;
    };

    const auto osc1 = makeSynth(false)->oscillatorPreview(0, 400);
    const auto osc2 = makeSynth(false)->oscillatorPreview(1, 400);
    const auto ringed = makeSynth(true)->oscillatorPreview(1, 400);

    double largest = 0.0;
    for (size_t i = 0; i < ringed.size(); i++) {
        largest = std::max(largest, static_cast<double>(std::abs(ringed.at(i) - osc1.at(i) * osc2.at(i))));
    }
    QVERIFY2(largest < 0.02, qPrintable(QString::number(largest)));

    // Muting Osc 1 must not silence Osc 2's ring preview.
    QCOMPARE(makeSynth(true, 0.0f)->oscillatorPreview(1, 400), ringed);

    // Osc 3 Ring with Osc 2 produces Osc 3 * Osc 2 even when Osc 2 is muted.
    const auto makeSynth3 = [](bool ring3) {
        auto synth = std::make_unique<WavetableSynthDevice>("PreviewRing3");
        synth->setOsc2Pos(0.0f);
        synth->setOsc3Pos(0.0f);
        synth->setOsc2Level(0.0f);
        synth->setOsc3Octave(1);
        synth->setOsc3Sync(true);
        synth->setOsc3Ring(ring3);
        return synth;
    };
    const auto p2 = makeSynth3(false)->oscillatorPreview(1, 400);
    const auto p3 = makeSynth3(false)->oscillatorPreview(2, 400);
    const auto ringed3 = makeSynth3(true)->oscillatorPreview(2, 400);
    double largest3 = 0.0;
    for (size_t i = 0; i < ringed3.size(); i++) {
        largest3 = std::max(largest3, static_cast<double>(std::abs(ringed3.at(i) - p2.at(i) * p3.at(i))));
    }
    QVERIFY2(largest3 < 0.02, qPrintable(QString::number(largest3)));
}

void WavetableSynthTest::test_envLink_shouldInitializeMirrorRenderAndSerialize()
{
    namespace C = Constants::NahdXml;

    WavetableSynthDevice synth { "Wavetable" };
    synth.setSampleRate(48000);
    QCOMPARE(synth.envLink(), false);

    synth.setAmpAttack(0.18f);
    synth.setAmpDecay(0.45f);
    synth.setAmpSustain(0.55f);
    synth.setAmpRelease(0.30f);
    synth.setAmpCurve(0.72f);
    synth.setModAttack(0.85f);
    synth.setModDecay(0.12f);
    synth.setModSustain(0.05f);
    synth.setModCurve(0.10f);
    synth.setModTarget(WavetableSynthDevice::ModTarget::Cutoff);
    synth.setModInt(0.85f);

    synth.setEnvLink(true);
    QCOMPARE(synth.envLink(), true);
    QVERIFY(std::abs(synth.modAttack() - 0.18f) < 0.001f);
    QVERIFY(std::abs(synth.modDecay() - 0.45f) < 0.001f);
    QVERIFY(std::abs(synth.modSustain() - 0.55f) < 0.001f);
    QVERIFY(std::abs(synth.modCurve() - 0.72f) < 0.001f);

    synth.setAmpDecay(0.33f);
    QVERIFY(std::abs(synth.modDecay() - 0.33f) < 0.001f);

    WavetableSynthDevice ref { "Ref" };
    ref.setSampleRate(48000);
    ref.setAmpAttack(0.18f);
    ref.setAmpDecay(0.33f);
    ref.setAmpSustain(0.55f);
    ref.setAmpRelease(0.30f);
    ref.setAmpCurve(0.72f);
    ref.setModAttack(0.18f);
    ref.setModDecay(0.33f);
    ref.setModSustain(0.55f);
    ref.setModCurve(0.72f);
    ref.setModTarget(WavetableSynthDevice::ModTarget::Cutoff);
    ref.setModInt(0.85f);

    std::vector<double> linkedBuf(1024 * 2, 0.0);
    std::vector<double> refBuf(1024 * 2, 0.0);
    AudioContext linkedCtx { .buffer = linkedBuf, .frameCount = 1024, .sampleRate = 48000 };
    AudioContext refCtx { .buffer = refBuf, .frameCount = 1024, .sampleRate = 48000 };
    synth.processMidiNoteOn(60, 110);
    ref.processMidiNoteOn(60, 110);
    synth.processAudio(linkedCtx);
    ref.processAudio(refCtx);
    for (size_t i = 0; i < linkedBuf.size(); i++) {
        QVERIFY(std::abs(linkedBuf[i] - refBuf[i]) < 1.0e-9);
    }

    QString xml;
    {
        NahdXmlWriter writer { xml };
        synth.serializeToXml(writer);
    }
    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != C::xmlKeyDevice()) {
    }
    WavetableSynthDevice restored { "Restored" };
    restored.deserializeFromXml(reader);
    QCOMPARE(restored.envLink(), true);

    QString legacyXml { xml };
    legacyXml.remove(QRegularExpression { R"(\s*<Parameter\s+name="envLink"[^>]*/>\s*\n?)" });
    NahdXmlReader legacyReader { legacyXml };
    while (legacyReader.readNextStartElement() && legacyReader.name() != C::xmlKeyDevice()) {
    }
    WavetableSynthDevice legacy { "Legacy" };
    legacy.deserializeFromXml(legacyReader);
    QCOMPARE(legacy.envLink(), false);

    synth.setEnvLink(false);
    QVERIFY(std::abs(synth.modDecay() - 0.33f) < 0.001f);
    synth.setAmpDecay(0.88f);
    QVERIFY(std::abs(synth.modDecay() - 0.33f) < 0.001f);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(wavetable_synth_test, noteahead::WavetableSynthTest)
