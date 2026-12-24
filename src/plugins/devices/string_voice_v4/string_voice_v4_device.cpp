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

#include "string_voice_v4_device.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/song_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../infra/xml/nahd_xml_writer.hpp"
#include "string_voice_v4_keys.hpp"
#include "string_voice_v4_presets.hpp"

#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <string>
#include <utility>

namespace noteahead {

namespace {

constexpr double StringsSectionGain { 0.8 };
constexpr double StringsFundamentalLift { -0.95 * 2.0 / std::numbers::pi };
constexpr double StringsHpfHz { 300.0 };
constexpr double StringsToneCentreHz { 4800.0 };
constexpr double StringsToneMinHz { 700.0 };
constexpr double StringsToneMaxHz { 16000.0 };
constexpr double PanSmoothTimeSeconds { 0.06 };
constexpr double ParamSmoothTimeSeconds { 0.005 };
constexpr double VoicePanSpreadScale { 0.5 };
constexpr double VoicePulseMix { 0.25 };
constexpr double VoiceSawMix { 0.75 };
constexpr double VoicePulseWidth { 0.35 };

double toCutoffPosition(double hz)
{
    return std::clamp(std::log2(hz / 20.0) / std::log2(20000.0 / 20.0), 0.0, 1.0);
}

double fastSmallExp2(double x)
{
    if (std::abs(x) > 0.15) {
        return std::exp2(x);
    }
    const double u = x * std::numbers::ln2;
    return 1.0 + u * (1.0 + u * (0.5 + u * ((1.0 / 6.0) + u * ((1.0 / 24.0) + u * ((1.0 / 120.0) + u * (1.0 / 720.0))))));
}

double fastSineCycles(double t)
{
    if (t > 0.25) {
        if (t <= 0.75) {
            t = 0.5 - t;
        } else {
            t -= 1.0;
        }
    }
    const double x = (2.0 * std::numbers::pi) * t;
    const double x2 = x * x;
    return x * (1.0 + x2 * ((-1.0 / 6.0) + x2 * ((1.0 / 120.0) + x2 * ((-1.0 / 5040.0) + x2 * ((1.0 / 362880.0) + x2 * ((-1.0 / 39916800.0) + x2 * ((1.0 / 6227020800.0) + x2 * (-1.0 / 1307674368000.0))))))));
}

std::pair<double, double> constantPowerPanGains(double panPosition, double panSpread)
{
    const double spread { std::clamp(panSpread, 0.0, 1.0) };
    if (spread <= 0.0) {
        return { 0.5, 0.5 };
    }
    const double pos { std::clamp(panPosition, -1.0, 1.0) };
    const double pan { 0.5 + 0.5 * pos * spread };
    const double angle { pan * (std::numbers::pi * 0.5) };
    constexpr double CenterScale { std::numbers::sqrt2 * 0.5 };
    return { std::cos(angle) * CenterScale, std::sin(angle) * CenterScale };
}

} // namespace

void StringVoiceV4Device::Voice::reset()
{
    stringEg.reset();
    voiceEg.reset();

    note = 0;
    velocity = 1.0f;
    active = false;
    gated = false;
    sustained = false;
    panPosition = 0.0;
    targetPanPosition = 0.0;
    snapPan = true;
}

StringVoiceV4Device::StringVoiceV4Device(std::string name)
  : m_name { std::move(name) }
{
    addParameter(Parameter { Constants::NahdXml::xmlKeyStringsBalance().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceBalance().toStdString(), 1.0f, 0, 10000, 10000, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyStringsUpper().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyStringsLower().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyStringsTone().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVelocitySensitivity().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyStringsAttack().toStdString(), 0.2f, 0, 10000, 2000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyStringsRelease().toStdString(), 0.4f, 0, 10000, 4000, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceMale8().toStdString(), 0.8f, 0, 10000, 8000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceMale4().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceUpperMale8().toStdString(), 0.8f, 0, 10000, 8000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceFemale4().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceAttack().toStdString(), 0.25f, 0, 10000, 2500, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceRelease().toStdString(), 0.45f, 0, 10000, 4500, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyVibratoRate().toStdString(), 0.596f, 0, 10000, 5960, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVibratoDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVibratoDelay().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyEnsembleEnabled().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });

    addParameter(Parameter { Constants::NahdXml::xmlKeyVocoderEnabled().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVocoderSidechain().toStdString(), -1.0f, -1, static_cast<int>(Constants::deviceRackSize()) - 1, -1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeySibilance().toStdString(), 0.25f, 0, 10000, 2500, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyPitchBendRange().toStdString(), 2.0f, 0, 24, 2, 1, Parameter::Type::Discrete });

    addParameter(Parameter { Constants::NahdXml::xmlKeyLpfCutoff().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyPanSpread().toStdString(), 0.0f, 0, 10000, 0, 100 });

    m_lpfL.setMode(CascadedSvf::Mode::LowPass);
    m_lpfR.setMode(CascadedSvf::Mode::LowPass);
    m_hpfL.setMode(CascadedSvf::Mode::HighPass);
    m_hpfR.setMode(CascadedSvf::Mode::HighPass);

    for (auto * f : { &m_stringsLpfL, &m_stringsLpfR }) {
        f->setMode(CascadedSvf::Mode::LowPass);
        f->setOrder(2);
    }

    for (auto & v : m_voices) {
        v.stringEg.setSustainLevel(1.0);
        v.voiceEg.setSustainLevel(1.0);
        v.stringEg.setDecayTime(0.0);
        v.voiceEg.setDecayTime(0.0);
        v.stringEg.setCurve(EnvelopeCurve);
        v.voiceEg.setCurve(EnvelopeCurve);
    }

    m_stringsEnsemble.setEnabled(true);

    syncParameters();
    snapSmoothedParameters();

    DeviceParameterDisplay::filters(*this);
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVoiceBalance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Human Voice"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyStringsBalance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Strings"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVibratoRate(), QT_TRANSLATE_NOOP("ParameterDisplay", "Vibrato Rate"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVibratoDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Vibrato Depth"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVibratoDelay(), QT_TRANSLATE_NOOP("ParameterDisplay", "Vibrato Delay"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyPanSpread(), QT_TRANSLATE_NOOP("ParameterDisplay", "Pan Spread"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyStringsAttack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Strings Attack"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyStringsRelease(), QT_TRANSLATE_NOOP("ParameterDisplay", "Strings Release"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVoiceMale8(), QT_TRANSLATE_NOOP("ParameterDisplay", "Male 8'"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVoiceMale4(), QT_TRANSLATE_NOOP("ParameterDisplay", "Male 4'"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVoiceUpperMale8(), QT_TRANSLATE_NOOP("ParameterDisplay", "Upper Male 8'"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVoiceFemale4(), QT_TRANSLATE_NOOP("ParameterDisplay", "Female 4'"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVoiceAttack(), QT_TRANSLATE_NOOP("ParameterDisplay", "Voice Attack"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVoiceRelease(), QT_TRANSLATE_NOOP("ParameterDisplay", "Voice Release"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyStringsTone(), QT_TRANSLATE_NOOP("ParameterDisplay", "Strings Tone"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeyVelocitySensitivity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Velocity Sensitivity"));
    DeviceParameterDisplay::percent(*this, Constants::NahdXml::xmlKeySibilance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Vocoder Sibilance"));
}

StringVoiceV4Device::~StringVoiceV4Device() = default;

std::string StringVoiceV4Device::name() const
{
    return m_name;
}

std::string StringVoiceV4Device::category() const
{
    return Constants::NahdXml::xmlValueSynths().toStdString();
}

std::string StringVoiceV4Device::typeName() const
{
    return Constants::stringVoiceV4DeviceName().toStdString();
}

std::string StringVoiceV4Device::typeIdString()
{
    return "e7b4c2d1-9f3a-4b8e-a6c5-1d2e3f4a5b6c";
}

std::string StringVoiceV4Device::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> StringVoiceV4Device::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::SustainPedal), "Sustain" }
    };
}

int StringVoiceV4Device::findVoiceForNote(uint8_t note) const
{
    for (int i { 0 }; i < MaxVoices; i++) {
        if (m_voices[static_cast<size_t>(i)].active && m_voices[static_cast<size_t>(i)].note == note) {
            return i;
        }
    }
    return -1;
}

int StringVoiceV4Device::allocateVoice()
{
    for (int offset { 0 }; offset < MaxVoices; offset++) {
        const size_t idx { (m_nextVoice + static_cast<size_t>(offset)) % MaxVoices };
        if (!m_voices[idx].active) {
            m_nextVoice = (idx + 1) % MaxVoices;
            return static_cast<int>(idx);
        }
    }

    int bestReleasing { -1 };
    double lowestLevel { std::numeric_limits<double>::max() };
    for (int i { 0 }; i < MaxVoices; i++) {
        const auto & v { m_voices[static_cast<size_t>(i)] };
        if (!v.gated && !v.sustained) {
            const double level { v.stringEg.value() + v.voiceEg.value() };
            if (level < lowestLevel) {
                lowestLevel = level;
                bestReleasing = i;
            }
        }
    }
    if (bestReleasing >= 0) {
        m_nextVoice = (static_cast<size_t>(bestReleasing) + 1) % MaxVoices;
        return bestReleasing;
    }

    int oldest { 0 };
    uint64_t oldestTriggerId { m_voices[0].triggerId };
    for (int i { 1 }; i < MaxVoices; i++) {
        if (m_voices[static_cast<size_t>(i)].triggerId < oldestTriggerId) {
            oldestTriggerId = m_voices[static_cast<size_t>(i)].triggerId;
            oldest = i;
        }
    }
    m_nextVoice = (static_cast<size_t>(oldest) + 1) % MaxVoices;
    return oldest;
}

void StringVoiceV4Device::updateChordPanTargets()
{
    std::array<size_t, MaxVoices> gatedIndices {};
    size_t k { 0 };
    for (size_t i { 0 }; i < MaxVoices; i++) {
        if (m_voices[i].active && m_voices[i].gated) {
            gatedIndices[k++] = i;
        }
    }
    if (k == 0) {
        return;
    }

    std::sort(gatedIndices.begin(), gatedIndices.begin() + static_cast<std::ptrdiff_t>(k), [this](size_t a, size_t b) {
        if (m_voices[a].note != m_voices[b].note) {
            return m_voices[a].note < m_voices[b].note;
        }
        return m_voices[a].triggerId < m_voices[b].triggerId;
    });

    for (size_t r { 0 }; r < k; r++) {
        double pos { 0.0 };
        if (k == 1) {
            pos = 0.0;
        } else if (k == 2) {
            pos = (r == 0) ? -0.6 : 0.6;
        } else if (k % 2 == 1) {
            if (r > 0) {
                const size_t pair { (r + 1) / 2 };
                const double side { (r % 2 == 1) ? -1.0 : 1.0 };
                pos = side * static_cast<double>(pair) / static_cast<double>((k - 1) / 2);
            }
        } else {
            const size_t pair { r / 2 };
            const double side { (r % 2 == 0) ? -1.0 : 1.0 };
            pos = side * static_cast<double>(2 * pair + 1) / static_cast<double>(k - 1);
        }

        auto & v { m_voices[gatedIndices[r]] };
        v.targetPanPosition = pos;
        if (v.snapPan) {
            v.panPosition = pos;
            v.snapPan = false;
        }
    }
}

void StringVoiceV4Device::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    const bool allSilent = std::ranges::none_of(m_voices, [](const auto & voice) { return voice.active; });
    if (allSilent) {
        m_vibratoPhase = 0.0;
        m_vibratoAgeFrames = 0;
    }

    int idx { findVoiceForNote(note) };
    if (idx < 0) {
        idx = allocateVoice();
    }

    auto & v { m_voices[static_cast<size_t>(idx)] };
    if (!v.active) {
        v.reset();
        v.snapPan = true;
    } else {
        // Re-triggering an active voice keeps current envelope levels so re-striking never pops.
        v.snapPan = false;
    }
    v.triggerId = m_nextTriggerId++;

    const double sampleRateVal { static_cast<double>(sampleRate()) };
    v.stringEg.setSampleRate(sampleRateVal);
    v.voiceEg.setSampleRate(sampleRateVal);

    v.stringEg.setAttackTime(ParameterMapper::mapExponential(m_stringsAttack, 0.001, 5.0));
    v.stringEg.setReleaseTime(ParameterMapper::mapExponential(m_stringsRelease, 0.005, 10.0));
    v.voiceEg.setAttackTime(ParameterMapper::mapExponential(m_voiceAttack, 0.001, 5.0));
    v.voiceEg.setReleaseTime(ParameterMapper::mapExponential(m_voiceRelease, 0.005, 10.0));

    v.stringEg.trigger();
    v.voiceEg.trigger();

    v.note = note;
    v.velocity = static_cast<float>(velocity) / 127.0f;
    v.active = true;
    v.gated = true;
    v.sustained = false;
    updateChordPanTargets();
}

void StringVoiceV4Device::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    bool released { false };
    for (auto & v : m_voices) {
        if (v.active && v.note == note && !v.sustained) {
            if (m_sustainPedal) {
                v.sustained = true;
            } else {
                releaseVoice(v);
                released = true;
            }
        }
    }
    if (released) {
        updateChordPanTargets();
    }
}

void StringVoiceV4Device::releaseVoice(Voice & voice)
{
    voice.gated = false;
    voice.stringEg.setReleaseTime(ParameterMapper::mapExponential(m_stringsRelease, 0.005, 10.0));
    voice.voiceEg.setReleaseTime(ParameterMapper::mapExponential(m_voiceRelease, 0.005, 10.0));
    voice.stringEg.release();
    voice.voiceEg.release();
}

void StringVoiceV4Device::liftSustainPedal()
{
    bool released { false };
    for (auto & v : m_voices) {
        if (v.active && v.sustained) {
            v.sustained = false;
            releaseVoice(v);
            released = true;
        }
    }
    m_sustainPedal = false;
    if (released) {
        updateChordPanTargets();
    }
}

void StringVoiceV4Device::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
            liftSustainPedal();
        } else if (controller == static_cast<uint8_t>(Controller::SustainPedal)) {
            if (value >= 64) {
                m_sustainPedal = true;
            } else {
                liftSustainPedal();
            }
        } else {
            const float val { static_cast<float>(value) / 127.0f };
            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(val, false);
            }
        }
    }

    if (changed) {
        emit parametersChanged();
    }
}

void StringVoiceV4Device::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_pitchBend = value;
}

void StringVoiceV4Device::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    bool released { false };
    for (auto & v : m_voices) {
        if (v.active) {
            v.sustained = false;
            releaseVoice(v);
            released = true;
        }
    }
    if (released) {
        updateChordPanTargets();
    }
}

void StringVoiceV4Device::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (context.frameCount == 0) {
        return;
    }

    const double sRate { static_cast<double>(context.sampleRate) };
    const double invSampleRate { 1.0 / sRate };

    if (sRate != m_lastAudioSampleRate) {
        m_divider.setSampleRate(sRate);
        m_stringsHpfL.calculate(StringsHpfHz, sRate);
        m_stringsHpfR.calculate(StringsHpfHz, sRate);
        m_stringsLpfL.setSampleRate(sRate);
        m_stringsLpfR.setSampleRate(sRate);
        m_formantFiltersL.setSampleRate(sRate);
        m_formantFiltersR.setSampleRate(sRate);
        m_stringsEnsemble.setSampleRate(sRate);
        m_voiceEnsemble.setSampleRate(sRate);
        m_vocoder.setSampleRate(sRate);
        m_lpfL.setSampleRate(sRate);
        m_lpfR.setSampleRate(sRate);
        m_hpfL.setSampleRate(sRate);
        m_hpfR.setSampleRate(sRate);
        for (auto & v : m_voices) {
            v.stringEg.setSampleRate(sRate);
            v.voiceEg.setSampleRate(sRate);
        }
        m_lastAudioSampleRate = sRate;
    }

    if (!m_smoothedInitialized) {
        snapSmoothedParameters();
        m_smoothedInitialized = true;
    }

    m_panner.setPan(static_cast<double>(panInternal()));

    const auto scIdx { vocoderSidechainIndex() };
    const bool hasSidechain { m_vocoderEnabled && scIdx && *scIdx < context.deviceOutputBuffers.size() };
    const auto sidechainBuffer { hasSidechain ? context.deviceOutputBuffers[*scIdx] : std::span<const double> {} };

    const double paramSmoothCoeff { 1.0 - std::exp(-1.0 / (ParamSmoothTimeSeconds * sRate)) };
    const double panSmoothCoeff { 1.0 - std::exp(-1.0 / (PanSmoothTimeSeconds * sRate)) };
    const double vibRateHz { static_cast<double>(m_vibratoRate) * 9.9 + 0.1 };
    const double vibInc { vibRateHz * invSampleRate };
    const bool hasVibrato { m_vibratoDepth > 0.0f };
    const double maxVibDepth { static_cast<double>(m_vibratoDepth) * 0.06 };
    const double delaySamples { static_cast<double>(m_vibratoDelay) * 3.0 * sRate };
    const double pbOffset { (static_cast<double>(m_pitchBend) - 8192.0) / 8192.0 * static_cast<double>(m_pitchBendRange) };
    const double pbRatio { std::exp2(pbOffset / 12.0) };
    const double deviceGain { linearGainInternal() * 0.25 };
    const double panSpread { static_cast<double>(m_panSpread) };

    struct ActiveVoiceInfo
    {
        size_t index { 0 };
        bool upper { false };
        bool renderStrings { false };
        bool renderVoice8 { false };
        bool renderVoice4 { false };
        double maleLevel { 0.0 };
        double voice4Level { 0.0 };
        double voiceGain { 0.0 };
        double panL { 0.5 };
        double panR { 0.5 };
        double voicePanL { 0.5 };
        double voicePanR { 0.5 };
        bool needsPanSmooth { false };
    };

    std::array<ActiveVoiceInfo, MaxVoices> activeInfos {};
    size_t activeCount { 0 };
    for (size_t idx { 0 }; idx < MaxVoices; idx++) {
        const auto & v { m_voices[idx] };
        if (!v.active) {
            continue;
        }
        ActiveVoiceInfo info;
        info.index = idx;
        info.upper = v.note >= SplitNote;
        const bool stringsOn { info.upper ? m_stringsUpper : m_stringsLower };
        info.maleLevel = static_cast<double>(info.upper ? m_voiceUpperMale8 : m_voiceMale8);
        info.voice4Level = static_cast<double>(info.upper ? m_voiceFemale4 : m_voiceMale4);
        info.renderStrings = stringsOn;
        info.renderVoice8 = info.maleLevel > 0.0;
        info.renderVoice4 = info.voice4Level > 0.0;
        const double velocityLevel { 1.0 - m_velocitySensitivity + m_velocitySensitivity * static_cast<double>(v.velocity) };
        info.voiceGain = velocityLevel * deviceGain;
        std::tie(info.panL, info.panR) = constantPowerPanGains(v.panPosition, panSpread);
        std::tie(info.voicePanL, info.voicePanR) = constantPowerPanGains(v.panPosition * VoicePanSpreadScale, panSpread);
        info.needsPanSmooth = std::abs(v.targetPanPosition - v.panPosition) > 1.0e-6;
        activeInfos[activeCount++] = info;
    }

    const uint32_t maxTailSamples { std::max(m_voiceEnsemble.tailSamples(), m_stringsEnsemble.tailSamples()) };
    if (activeCount > 0) {
        m_tailSamplesRemaining = maxTailSamples;
    }

    const double targetStringsBal { static_cast<double>(m_stringsBalance) };
    const double targetVoiceBal { static_cast<double>(m_voiceBalance) };
    const double targetTone { static_cast<double>(m_stringsTone) };
    const double targetLpf { static_cast<double>(m_lpfCutoff) };
    const double targetHpf { static_cast<double>(m_hpfCutoff) };
    const double targetSib { static_cast<double>(m_vocoderSibilance) };

    for (uint32_t i { 0 }; i < context.frameCount; i++) {
        m_smoothStringsBalance += (targetStringsBal - m_smoothStringsBalance) * paramSmoothCoeff;
        m_smoothVoiceBalance += (targetVoiceBal - m_smoothVoiceBalance) * paramSmoothCoeff;
        m_smoothStringsTone += (targetTone - m_smoothStringsTone) * paramSmoothCoeff;
        m_smoothLpfCutoff += (targetLpf - m_smoothLpfCutoff) * paramSmoothCoeff;
        m_smoothHpfCutoff += (targetHpf - m_smoothHpfCutoff) * paramSmoothCoeff;
        m_smoothVocoderSibilance += (targetSib - m_smoothVocoderSibilance) * paramSmoothCoeff;

        double vibRatio { 1.0 };
        if (activeCount > 0) {
            m_vibratoPhase += vibInc;
            if (m_vibratoPhase >= 1.0) {
                m_vibratoPhase -= 1.0;
            }
            if (hasVibrato) {
                double currentVibratoDepth { maxVibDepth };
                if (delaySamples > 0.0 && static_cast<double>(m_vibratoAgeFrames) < delaySamples) {
                    currentVibratoDepth *= static_cast<double>(m_vibratoAgeFrames) / delaySamples;
                }
                vibRatio = fastSmallExp2(fastSineCycles(m_vibratoPhase) * currentVibratoDepth);
            }
            if (m_vibratoAgeFrames < std::numeric_limits<uint32_t>::max()) {
                m_vibratoAgeFrames++;
            }
        }

        m_divider.tick(vibRatio * pbRatio);

        double strSumL { 0.0 };
        double strSumR { 0.0 };
        double maleSumL { 0.0 };
        double maleSumR { 0.0 };
        double femSumL { 0.0 };
        double femSumR { 0.0 };
        double carrierL { 0.0 };
        double carrierR { 0.0 };
        bool anyStillActive { false };

        for (size_t a { 0 }; a < activeCount; a++) {
            auto & info { activeInfos[a] };
            auto & v { m_voices[info.index] };
            if (!v.active) {
                continue;
            }

            if (info.needsPanSmooth) {
                v.panPosition += (v.targetPanPosition - v.panPosition) * panSmoothCoeff;
                std::tie(info.panL, info.panR) = constantPowerPanGains(v.panPosition, panSpread);
                std::tie(info.voicePanL, info.voicePanR) = constantPowerPanGains(v.panPosition * VoicePanSpreadScale, panSpread);
            }

            const double strEnv { v.stringEg.nextSample() };
            const double vocEnv { v.voiceEg.nextSample() };
            if (v.stringEg.isSilent() && v.voiceEg.isSilent()) {
                v.active = false;
                v.gated = false;
                continue;
            }
            anyStillActive = true;

            double strSample { 0.0 };
            if (info.renderStrings && m_smoothStringsBalance > 0.0) {
                double phase { 0.0 };
                const double saw { m_divider.sawWithPhase(v.note, 0, phase) };
                strSample = (saw + fastSineCycles(phase) * StringsFundamentalLift) * StringsSectionGain * strEnv * info.voiceGain * m_smoothStringsBalance;
                strSumL += strSample * info.panL;
                strSumR += strSample * info.panR;
            }

            if (m_smoothVoiceBalance > 0.0 && (info.renderVoice8 || info.renderVoice4)) {
                const double vocSample8 { info.renderVoice8
                                            ? (VoiceSawMix * m_divider.saw(v.note, 0) + VoicePulseMix * m_divider.pulse(v.note, 0, VoicePulseWidth))
                                            : 0.0 };
                const double vocSample4 { info.renderVoice4
                                            ? (VoiceSawMix * m_divider.saw(v.note, 1) + VoicePulseMix * m_divider.pulse(v.note, 1, VoicePulseWidth))
                                            : 0.0 };
                const double envGain { vocEnv * info.voiceGain * m_smoothVoiceBalance };
                const double maleSample { (vocSample8 * info.maleLevel + (info.upper ? 0.0 : vocSample4 * info.voice4Level)) * envGain };
                maleSumL += maleSample * info.voicePanL;
                maleSumR += maleSample * info.voicePanR;

                if (info.upper && info.renderVoice4) {
                    const double femaleSample { vocSample4 * info.voice4Level * envGain };
                    femSumL += femaleSample * info.voicePanL;
                    femSumR += femaleSample * info.voicePanR;
                }

                if (hasSidechain) {
                    const double rawVoice { (vocSample8 * info.maleLevel + vocSample4 * info.voice4Level) * envGain };
                    carrierL += rawVoice * info.voicePanL;
                    carrierR += rawVoice * info.voicePanR;
                }
            }

            if (hasSidechain) {
                carrierL += strSample * info.panL;
                carrierR += strSample * info.panR;
            }
        }

        if (anyStillActive) {
            m_tailSamplesRemaining = maxTailSamples;
        } else if (m_tailSamplesRemaining > 0) {
            m_tailSamplesRemaining--;
        }

        const double toneHz { m_smoothStringsTone <= 0.5
                                ? StringsToneMinHz * std::pow(StringsToneCentreHz / StringsToneMinHz, m_smoothStringsTone * 2.0)
                                : StringsToneCentreHz * std::pow(StringsToneMaxHz / StringsToneCentreHz, (m_smoothStringsTone - 0.5) * 2.0) };
        const double tonePos { toCutoffPosition(toneHz) };
        m_stringsLpfL.setCutoff(tonePos);
        m_stringsLpfR.setCutoff(tonePos);

        m_stringsHpfL.process(strSumL);
        m_stringsHpfR.process(strSumR);
        double stringsOutL { m_stringsLpfL.process(m_stringsHpfL.highPass()) };
        double stringsOutR { m_stringsLpfR.process(m_stringsHpfR.highPass()) };
        m_stringsEnsemble.process(stringsOutL, stringsOutR);

        double maleOutL { 0.0 };
        double maleOutR { 0.0 };
        double femaleOutL { 0.0 };
        double femaleOutR { 0.0 };
        m_formantFiltersL.process(maleSumL, femSumL, maleOutL, femaleOutL);
        m_formantFiltersR.process(maleSumR, femSumR, maleOutR, femaleOutR);

        double sampleL { 0.0 };
        double sampleR { 0.0 };

        if (hasSidechain) {
            m_vocoder.setSibilance(m_smoothVocoderSibilance);
            const double modL { sidechainBuffer[i * 2] };
            const double modR { sidechainBuffer[i * 2 + 1] };
            double vocL { 0.0 };
            double vocR { 0.0 };
            m_vocoder.process(carrierL, carrierR, modL, modR, vocL, vocR);
            m_voiceEnsemble.process(vocL, vocR);
            sampleL = vocL;
            sampleR = vocR;
        } else {
            double voiceOutL { maleOutL + femaleOutL };
            double voiceOutR { maleOutR + femaleOutR };
            m_voiceEnsemble.process(voiceOutL, voiceOutR);
            sampleL = stringsOutL + voiceOutL;
            sampleR = stringsOutR + voiceOutR;
        }

        m_lpfL.setCutoff(m_smoothLpfCutoff);
        m_lpfR.setCutoff(m_smoothLpfCutoff);
        m_hpfL.setCutoff(m_smoothHpfCutoff);
        m_hpfR.setCutoff(m_smoothHpfCutoff);

        sampleL = m_hpfL.process(m_lpfL.process(sampleL));
        sampleR = m_hpfR.process(m_lpfR.process(sampleR));

        sampleL = std::tanh(sampleL);
        sampleR = std::tanh(sampleR);

        m_panner.process(sampleL, sampleR);

        context.buffer[i * 2] += sampleL;
        context.buffer[i * 2 + 1] += sampleR;
    }
}

bool StringVoiceV4Device::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_tailSamplesRemaining > 0 || std::ranges::any_of(m_voices, [](const auto & voice) { return voice.active; });
}

std::vector<size_t> StringVoiceV4Device::sidechainDependencies() const
{
    auto deps { Device::sidechainDependencies() };
    if (m_vocoderEnabled) {
        if (const auto idx { vocoderSidechainIndex() }) {
            deps.push_back(*idx);
        }
    }
    return deps;
}

void StringVoiceV4Device::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
    snapSmoothedParameters();
}

void StringVoiceV4Device::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_sustainPedal = false;
    m_pitchBend = 8192;
    m_vibratoPhase = 0.0;
    m_vibratoAgeFrames = 0;
    m_tailSamplesRemaining = 0;
    m_smoothedInitialized = false;
    m_divider.reset();
    m_vocoder.reset();
    m_nextTriggerId = 1;
    m_nextVoice = 0;
    for (auto & v : m_voices) {
        v.reset();
    }
    m_formantFiltersL.reset();
    m_formantFiltersR.reset();
    m_stringsEnsemble.reset();
    m_voiceEnsemble.reset();
    m_lpfL.reset();
    m_lpfR.reset();
    m_hpfL.reset();
    m_hpfR.reset();
    m_stringsHpfL.reset();
    m_stringsHpfR.reset();
    m_stringsLpfL.reset();
    m_stringsLpfR.reset();
    m_lastAudioSampleRate = -1.0;
}

void StringVoiceV4Device::snapSmoothedParameters()
{
    m_smoothStringsBalance = static_cast<double>(m_stringsBalance);
    m_smoothVoiceBalance = static_cast<double>(m_voiceBalance);
    m_smoothStringsTone = static_cast<double>(m_stringsTone);
    m_smoothLpfCutoff = static_cast<double>(m_lpfCutoff);
    m_smoothHpfCutoff = static_cast<double>(m_hpfCutoff);
    m_smoothVocoderSibilance = static_cast<double>(m_vocoderSibilance);
}

void StringVoiceV4Device::loadPreset(int index)
{
    const auto & presets = StringVoiceV4Presets::presets();
    if (index >= 0 && index < static_cast<int>(presets.size())) {
        applyPreset(presets.at(static_cast<size_t>(index)).parameters);
    }
}

void StringVoiceV4Device::applyPreset(const std::map<std::string, float> & values)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        reset();
        for (auto && [name, value] : values) {
            if (const auto p = parameter(name); p) {
                p->get().setValue(value);
            }
        }
        syncParameters();
        snapSmoothedParameters();
    }
    emit dataChanged();
}

void StringVoiceV4Device::serializeToXml(ProjectWriter & writer) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
    insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    writer.writeEndElement();
}

void StringVoiceV4Device::deserializeFromXml(ProjectReader & reader)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        deserializeAttributesFromXml(reader);

        while (!reader.atEnd() && !reader.hasError()) {
            const auto token { reader.readNext() };
            if (token == ProjectReader::TokenType::EndElement && reader.name() == Constants::NahdXml::xmlKeyDevice()) {
                break;
            }
            if (token == ProjectReader::TokenType::StartElement) {
                if (reader.name() == Constants::NahdXml::xmlKeyParameters()) {
                    deserializeParametersFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyMidiMappings()) {
                    deserializeMidiMappingsFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects()) {
                    insertEffectRack().deserializeEffectsFromXml(reader);
                } else if (reader.name() == Constants::NahdXml::xmlKeyParameter()) {
                    deserializeParameter(reader);
                } else {
                    reader.skipCurrentElement();
                }
            }
        }

        syncParameters();
        snapSmoothedParameters();
    }
    emit dataChanged();
}

float StringVoiceV4Device::stringsBalance() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyStringsBalance(), m_stringsBalance);
}

void StringVoiceV4Device::setStringsBalance(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyStringsBalance().toStdString(), val);
}

float StringVoiceV4Device::voiceBalance() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceBalance(), m_voiceBalance);
}

void StringVoiceV4Device::setVoiceBalance(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceBalance().toStdString(), val);
}

bool StringVoiceV4Device::stringsUpper() const
{
    return m_stringsUpper;
}

void StringVoiceV4Device::setStringsUpper(bool val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyStringsUpper().toStdString(), val ? 1.0f : 0.0f);
}

bool StringVoiceV4Device::stringsLower() const
{
    return m_stringsLower;
}

void StringVoiceV4Device::setStringsLower(bool val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyStringsLower().toStdString(), val ? 1.0f : 0.0f);
}

float StringVoiceV4Device::stringsTone() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyStringsTone(), m_stringsTone);
}

void StringVoiceV4Device::setStringsTone(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyStringsTone().toStdString(), val);
}

float StringVoiceV4Device::velocitySensitivity() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVelocitySensitivity(), m_velocitySensitivity);
}

void StringVoiceV4Device::setVelocitySensitivity(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVelocitySensitivity().toStdString(), val);
}

float StringVoiceV4Device::stringsAttack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyStringsAttack(), m_stringsAttack);
}

void StringVoiceV4Device::setStringsAttack(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyStringsAttack().toStdString(), val);
}

float StringVoiceV4Device::stringsRelease() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyStringsRelease(), m_stringsRelease);
}

void StringVoiceV4Device::setStringsRelease(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyStringsRelease().toStdString(), val);
}

float StringVoiceV4Device::voiceMale8() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceMale8(), m_voiceMale8);
}

void StringVoiceV4Device::setVoiceMale8(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceMale8().toStdString(), val);
}

float StringVoiceV4Device::voiceMale4() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceMale4(), m_voiceMale4);
}

void StringVoiceV4Device::setVoiceMale4(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceMale4().toStdString(), val);
}

float StringVoiceV4Device::voiceUpperMale8() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceUpperMale8(), m_voiceUpperMale8);
}

void StringVoiceV4Device::setVoiceUpperMale8(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceUpperMale8().toStdString(), val);
}

float StringVoiceV4Device::voiceFemale4() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceFemale4(), m_voiceFemale4);
}

void StringVoiceV4Device::setVoiceFemale4(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceFemale4().toStdString(), val);
}

float StringVoiceV4Device::voiceAttack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceAttack(), m_voiceAttack);
}

void StringVoiceV4Device::setVoiceAttack(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceAttack().toStdString(), val);
}

float StringVoiceV4Device::voiceRelease() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceRelease(), m_voiceRelease);
}

void StringVoiceV4Device::setVoiceRelease(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceRelease().toStdString(), val);
}

float StringVoiceV4Device::vibratoRate() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVibratoRate(), m_vibratoRate);
}

void StringVoiceV4Device::setVibratoRate(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVibratoRate().toStdString(), val);
}

float StringVoiceV4Device::vibratoDepth() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVibratoDepth(), m_vibratoDepth);
}

void StringVoiceV4Device::setVibratoDepth(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVibratoDepth().toStdString(), val);
}

float StringVoiceV4Device::vibratoDelay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVibratoDelay(), m_vibratoDelay);
}

void StringVoiceV4Device::setVibratoDelay(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVibratoDelay().toStdString(), val);
}

float StringVoiceV4Device::panSpread() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyPanSpread(), m_panSpread);
}

void StringVoiceV4Device::setPanSpread(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyPanSpread().toStdString(), val);
}

int StringVoiceV4Device::pitchBendRange() const
{
    return m_pitchBendRange;
}

void StringVoiceV4Device::setPitchBendRange(int range)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyPitchBendRange().toStdString(), std::clamp(range, 0, 24));
}

bool StringVoiceV4Device::ensembleEnabled() const
{
    return m_ensembleEnabled;
}

void StringVoiceV4Device::setEnsembleEnabled(bool val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyEnsembleEnabled().toStdString(), val ? 1.0f : 0.0f);
}

bool StringVoiceV4Device::vocoderEnabled() const
{
    return m_vocoderEnabled;
}

void StringVoiceV4Device::setVocoderEnabled(bool val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVocoderEnabled().toStdString(), val ? 1.0f : 0.0f);
}

int StringVoiceV4Device::vocoderSidechain() const
{
    return m_vocoderSidechain;
}

void StringVoiceV4Device::setVocoderSidechain(int val)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVocoderSidechain().toStdString(), val);
}

float StringVoiceV4Device::vocoderSibilance() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeySibilance(), m_vocoderSibilance);
}

void StringVoiceV4Device::setVocoderSibilance(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeySibilance().toStdString(), val);
}

std::optional<size_t> StringVoiceV4Device::vocoderSidechainIndex() const
{
    static const std::string key = Constants::NahdXml::xmlKeyVocoderSidechain().toStdString();
    if (const auto p = parameter(key); p) {
        const int val { p->get().xmlValue() };
        if (val >= 0) {
            return static_cast<size_t>(val);
        }
    }
    return std::nullopt;
}

float StringVoiceV4Device::lpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLpfCutoff(), m_lpfCutoff);
}

void StringVoiceV4Device::setLpfCutoff(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLpfCutoff().toStdString(), val);
}

float StringVoiceV4Device::hpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyHpfCutoff(), m_hpfCutoff);
}

void StringVoiceV4Device::setHpfCutoff(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), val);
}

void StringVoiceV4Device::syncParameters()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    Device::syncParameters();

    auto readFloat = [this](const QString & key, float & var) {
        if (const auto p = parameter(key.toStdString()); p) {
            var = p->get().value();
        }
    };
    auto readBool = [this](const QString & key, bool & var) {
        if (const auto p = parameter(key.toStdString()); p) {
            var = p->get().xmlValue() != 0;
        }
    };
    auto readInt = [this](const QString & key, int & var) {
        if (const auto p = parameter(key.toStdString()); p) {
            var = p->get().xmlValue();
        }
    };

    readFloat(Constants::NahdXml::xmlKeyStringsBalance(), m_stringsBalance);
    readFloat(Constants::NahdXml::xmlKeyVoiceBalance(), m_voiceBalance);
    readBool(Constants::NahdXml::xmlKeyStringsUpper(), m_stringsUpper);
    readBool(Constants::NahdXml::xmlKeyStringsLower(), m_stringsLower);
    readFloat(Constants::NahdXml::xmlKeyStringsTone(), m_stringsTone);
    readFloat(Constants::NahdXml::xmlKeyVelocitySensitivity(), m_velocitySensitivity);
    readFloat(Constants::NahdXml::xmlKeyStringsAttack(), m_stringsAttack);
    readFloat(Constants::NahdXml::xmlKeyStringsRelease(), m_stringsRelease);
    readFloat(Constants::NahdXml::xmlKeyVoiceMale8(), m_voiceMale8);
    readFloat(Constants::NahdXml::xmlKeyVoiceMale4(), m_voiceMale4);
    readFloat(Constants::NahdXml::xmlKeyVoiceUpperMale8(), m_voiceUpperMale8);
    readFloat(Constants::NahdXml::xmlKeyVoiceFemale4(), m_voiceFemale4);
    readFloat(Constants::NahdXml::xmlKeyVoiceAttack(), m_voiceAttack);
    readFloat(Constants::NahdXml::xmlKeyVoiceRelease(), m_voiceRelease);
    readFloat(Constants::NahdXml::xmlKeyVibratoRate(), m_vibratoRate);
    readFloat(Constants::NahdXml::xmlKeyVibratoDepth(), m_vibratoDepth);
    readFloat(Constants::NahdXml::xmlKeyVibratoDelay(), m_vibratoDelay);
    readBool(Constants::NahdXml::xmlKeyEnsembleEnabled(), m_ensembleEnabled);
    readBool(Constants::NahdXml::xmlKeyVocoderEnabled(), m_vocoderEnabled);
    readInt(Constants::NahdXml::xmlKeyVocoderSidechain(), m_vocoderSidechain);
    readFloat(Constants::NahdXml::xmlKeySibilance(), m_vocoderSibilance);
    readInt(Constants::NahdXml::xmlKeyPitchBendRange(), m_pitchBendRange);
    m_pitchBendRange = std::clamp(m_pitchBendRange, 0, 24);
    readFloat(Constants::NahdXml::xmlKeyLpfCutoff(), m_lpfCutoff);
    readFloat(Constants::NahdXml::xmlKeyHpfCutoff(), m_hpfCutoff);
    readFloat(Constants::NahdXml::xmlKeyPanSpread(), m_panSpread);

    m_voiceEnsemble.setEnabled(m_ensembleEnabled);

    const double strAtk { ParameterMapper::mapExponential(m_stringsAttack, 0.001, 5.0) };
    const double strRel { ParameterMapper::mapExponential(m_stringsRelease, 0.005, 10.0) };
    const double vocAtk { ParameterMapper::mapExponential(m_voiceAttack, 0.001, 5.0) };
    const double vocRel { ParameterMapper::mapExponential(m_voiceRelease, 0.005, 10.0) };
    for (auto & v : m_voices) {
        if (v.active) {
            v.stringEg.setAttackTime(strAtk);
            v.stringEg.setReleaseTime(strRel);
            v.voiceEg.setAttackTime(vocAtk);
            v.voiceEg.setReleaseTime(vocRel);
        }
    }
}

std::vector<std::string> StringVoiceV4Device::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyLpfCutoff().toStdString(),
        NahdXml::xmlKeyVoiceBalance().toStdString(),
        NahdXml::xmlKeyVibratoDepth().toStdString(),
        NahdXml::xmlKeyVibratoRate().toStdString(),
        NahdXml::xmlKeyStringsTone().toStdString(),
        NahdXml::xmlKeyStringsBalance().toStdString(),
        NahdXml::xmlKeyStringsAttack().toStdString(),
        NahdXml::xmlKeyStringsRelease().toStdString(),
        NahdXml::xmlKeyHpfCutoff().toStdString(),
        NahdXml::xmlKeyPanSpread().toStdString(),
        NahdXml::xmlKeySibilance().toStdString()
    };
}

std::vector<std::string> StringVoiceV4Device::modulationWheelTargets() const
{
    return { Constants::NahdXml::xmlKeyVibratoDepth().toStdString() };
}

} // namespace noteahead
