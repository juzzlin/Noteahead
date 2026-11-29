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

#include "space_fx_device.hpp"

#include "../../../common/constants.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "space_fx_presets.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <type_traits>

namespace noteahead {

using namespace Constants;

namespace {

constexpr double TwoPi { 2.0 * std::numbers::pi };
constexpr double CentreNote { 60.0 };
constexpr double TuningReferenceNote { 69.0 };
constexpr double TuningReferenceHz { 440.0 };

constexpr double MinCutoffHz { 20.0 };
constexpr double MaxCutoffHz { 20000.0 };
constexpr double MaxFrequencyRatio { 0.45 };
constexpr double MaxResonance { 0.96 };
constexpr double MaxResonance24 { 0.985 };
constexpr double MinSaturation { 0.05 };
constexpr double MaxSaturation { 16.0 };
constexpr double MinLadderDrive { 0.7 };
constexpr double MaxLadderDrive { 4.0 };
constexpr double Bp24MakeupGain { 1.4 };
constexpr double LevelModSmoothSeconds { 0.003 };
constexpr double PitchRangeSemitones { 24.0 };
constexpr double PitchModulationSemitones { 48.0 };
constexpr double MinToneHz { 8.0 };
constexpr double MinLfoHz { 0.05 };
constexpr double MaxLfoHz { 50.0 };
constexpr double MinAttackSeconds { 0.001 };
constexpr double MaxAttackSeconds { 15.0 };
constexpr double MinDecaySeconds { 0.005 };
constexpr double MaxDecaySeconds { 25.0 };
constexpr double MinSweepSeconds { 0.01 };
constexpr double MaxSweepSeconds { 60.0 };

constexpr double EngineOutputScale { 0.42 };
constexpr double AirOutputScale { 0.32 };
constexpr double MaxDelaySeconds { 2.5 };
constexpr double DelayLpCornerHz { 6500.0 };
constexpr double DelayHpCornerHz { 140.0 };
constexpr size_t DelaySettledFrames { 256 };
constexpr double QuietFloor { 1.0e-6 };
constexpr double DenormalFloor { 1.0e-15 };

constexpr int DefaultSyncLength { 6 }; // 4/1 bars
constexpr float DefaultSweepACurve { 0.75f };
constexpr float DefaultSweepACutoffDepth { 0.9f };
constexpr int DefaultDelayDivision { 3 }; // 1/8D

constexpr uint32_t NoiseSeedLBase { 0x50A1 };
constexpr uint32_t NoiseSeedRBase { 0x50A2 };

// Harmonic engine interval presets in semitones (interpolated across detune 0..1)
constexpr std::array<std::array<double, 5>, 6> HarmonicChords { {
  { 0.0, 0.04, -0.04, 0.09, -0.09 }, // Tight unison cluster
  { 0.0, 0.07, 12.0, -12.0, 12.05 }, // Octave swarm
  { 0.0, 7.0, 12.0, 19.0, -12.0 }, // Cosmic fifths
  { 0.0, 2.0, 7.0, 12.0, 14.0 }, // Uplifting Sus2 shimmer
  { 0.0, 3.0, 7.0, 10.0, 14.0 }, // Trance minor 9th
  { 0.0, 5.4, 11.7, 19.2, 27.6 }, // Inharmonic crystalline bell
} };

// 12 dense inharmonic metallic partials for MetalCrash reverse & cymbal risers
constexpr std::array<double, 12> CrashFreqsHz {
    3652.9, 3801.4, 4342.9, 4358.4, 4632.2, 4783.3,
    5407.7, 6373.3, 7346.7, 9611.5, 10098.4, 10730.5
};
constexpr std::array<double, 12> CrashAmps {
    0.58, 0.84, 0.99, 0.90, 0.55, 0.66,
    1.00, 0.91, 0.56, 0.87, 0.59, 0.54
};
constexpr std::array<double, 12> CrashPanOffset {
    -0.35, 0.35, -0.55, 0.55, -0.25, 0.25,
    -0.45, 0.45, -0.60, 0.60, -0.30, 0.30
};

double bipolar(float value)
{
    return (static_cast<double>(value) - 0.5) * 2.0;
}

double fade(double depth, double value01)
{
    return depth >= 0.0 ? 1.0 - depth * (1.0 - value01) : 1.0 + depth * value01;
}

template<typename T>
size_t indexOf(double position, const std::vector<T> & list)
{
    const auto last = static_cast<double>(list.size() - 1);
    return static_cast<size_t>(std::lround(std::clamp(position, 0.0, 1.0) * last));
}

double flushDenormal(double value)
{
    return std::abs(value) < DenormalFloor ? 0.0 : value;
}

template<typename Container, typename Member>
void readParameter(const Container & container, const std::string & key, Member & member)
{
    if (const auto p = container.parameter(key); p) {
        if constexpr (std::is_same_v<Member, float>) {
            member = p->get().value();
        } else if constexpr (std::is_same_v<Member, bool>) {
            member = p->get().value() > 0.5f;
        } else {
            member = static_cast<Member>(std::lround(p->get().value()));
        }
    }
}

} // namespace

const std::vector<double> & SpaceFxDevice::syncLengthBeats()
{
    static const std::vector<double> beats { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0 };
    return beats;
}

const std::vector<double> & SpaceFxDevice::lfoSyncBars()
{
    static const std::vector<double> bars { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 0.0625, 0.03125 };
    return bars;
}

const std::vector<double> & SpaceFxDevice::delayDivisionBeats()
{
    static const std::vector<double> beats { 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0 };
    return beats;
}

SpaceFxDevice::Voice::Voice(uint32_t noiseSeed, uint32_t sideNoiseSeed)
  : noiseL { noiseSeed }
  , noiseR { sideNoiseSeed }
{
    reset();
}

void SpaceFxDevice::Voice::reset()
{
    for (auto & osc : clusterOscs) {
        osc.reset();
    }
    fmCarrierL.reset();
    fmCarrierR.reset();
    fmModL.reset();
    fmModR.reset();
    ringCarrierL.reset();
    ringCarrierR.reset();
    ringModL.reset();
    ringModR.reset();
    harmonicPhasesL.fill(0.0);
    harmonicPhasesR.fill(0.0);
    for (size_t i = 0; i < CrashPartialCount; i++) {
        // Seed deterministic stereo initial phases so partials shimmer smoothly from strike
        const double basePhase = static_cast<double>(i) * 0.173;
        crashPhasesL[i] = basePhase - std::floor(basePhase);
        const double rightPhase = basePhase + 0.37;
        crashPhasesR[i] = rightPhase - std::floor(rightPhase);
    }
    crashWobblePhase = 0.0;
    crashHpStateL = 0.0;
    crashHpPrevL = 0.0;
    crashHpStateR = 0.0;
    crashHpPrevR = 0.0;

    noiseL.reset();
    noiseR.reset();
    filterL.reset();
    filterR.reset();
    filter2L.reset();
    filter2R.reset();
    ladderL.reset();
    ladderR.reset();
    formantFilter.reset();
    amp.reset();
    for (auto & sweep : sweeps) {
        sweep = {};
    }
    lfo.reset();
    lfoGlideFrom = 0.0;
    lfoGlideTo.reset();
    levelModSmoothed = 1.0;
    levelModInitialized = false;
    note = 60;
    ageOrder = 0;
    velocityGain = 1.0;
    active = false;
    releaseAtSweepEnd = false;
}

SpaceFxDevice::SpaceFxDevice(std::string name)
  : m_name { std::move(name) }
{
    for (uint32_t i = 0; i < VoiceCount; i++) {
        m_voices.emplace_back(NoiseSeedLBase + i * 2, NoiseSeedRBase + i * 2 + 1);
    }
    m_lpfL.setMode(CascadedSvf::Mode::LowPass);
    m_lpfR.setMode(CascadedSvf::Mode::LowPass);
    m_hpfL.setMode(CascadedSvf::Mode::HighPass);
    m_hpfR.setMode(CascadedSvf::Mode::HighPass);

    const auto continuous = [this](const QString & key, float value) {
        addParameter(Parameter { key.toStdString(), value, 0, 10000, static_cast<int>(std::lround(value * 10000.0f)), 100 });
    };

    // Source
    addParameter(Parameter { NahdXml::xmlKeyEngine().toStdString(), 0.0f, 0, EngineCount - 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { NahdXml::xmlKeyWaveform().toStdString(), static_cast<float>(m_waveform), 0, 3, static_cast<int>(m_waveform), 1, Parameter::Type::Discrete });
    continuous(NahdXml::xmlKeyPitch(), m_pitch);
    continuous(NahdXml::xmlKeyDetune(), m_detune);
    continuous(NahdXml::xmlKeyModDepth(), m_modDepth);
    continuous(NahdXml::xmlKeyBlend(), m_airBlend);
    continuous(NahdXml::xmlKeyColor(), m_airColour);

    // Filter
    addParameter(Parameter { NahdXml::xmlKeyFilterType().toStdString(), 0.0f, 0, FilterTypeCount - 1, 0, 1, Parameter::Type::Discrete });
    continuous(NahdXml::xmlKeyCutoff(), m_cutoff);
    continuous(NahdXml::xmlKeyResonance(), m_resonance);
    continuous(NahdXml::xmlKeyStereoOffset(), m_stereoOffset);
    continuous(NahdXml::xmlKeyDrive(), m_drive);

    // Global & Amp
    continuous(NahdXml::xmlKeyLpfCutoff(), m_lpfCutoff);
    continuous(NahdXml::xmlKeyHpfCutoff(), m_hpfCutoff);
    addParameter(Parameter { NahdXml::xmlKeyKeyTrack().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    addParameter(Parameter { NahdXml::xmlKeyPlayToEnd().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    continuous(NahdXml::xmlKeyAmpAttack(), m_ampAttack);
    continuous(NahdXml::xmlKeyAmpDecay(), m_ampDecay);
    continuous(NahdXml::xmlKeyAmpSustain(), m_ampSustain);
    continuous(NahdXml::xmlKeyAmpRelease(), m_ampRelease);
    continuous(NahdXml::xmlKeyVelocitySensitivity(), m_velocitySensitivity);

    // Space Mod FX
    addParameter(Parameter { modFxKey(NahdXml::xmlKeyMode()), static_cast<float>(m_modFxMode), 0, SpaceModulator::ModeCount - 1, static_cast<int>(m_modFxMode), 1, Parameter::Type::Discrete });
    continuous(QString::fromStdString(modFxKey(NahdXml::xmlKeyRate())), m_modFxRate);
    continuous(QString::fromStdString(modFxKey(NahdXml::xmlKeyDepth())), m_modFxDepth);
    continuous(QString::fromStdString(modFxKey(NahdXml::xmlKeyFeedback())), m_modFxFeedback);
    continuous(QString::fromStdString(modFxKey(NahdXml::xmlKeyMix())), m_modFxMix);

    // Ping-Pong Delay
    const auto delayCount = static_cast<int>(delayDivisionBeats().size());
    addParameter(Parameter { NahdXml::xmlKeyDelaySyncDivision().toStdString(), static_cast<float>(DefaultDelayDivision), 0, delayCount - 1, DefaultDelayDivision, 1, Parameter::Type::Discrete });
    continuous(NahdXml::xmlKeyDelayFeedback(), m_delayFeedback);
    continuous(NahdXml::xmlKeyDelayMix(), m_delayMix);

    // Shimmer Reverb Core
    continuous(QString::fromStdString(reverbKey(NahdXml::xmlKeySize())), m_reverbSize);
    continuous(QString::fromStdString(reverbKey(NahdXml::xmlKeyDecay())), m_reverbDecay);
    continuous(QString::fromStdString(reverbKey(NahdXml::xmlKeyDamping())), m_reverbDamping);
    continuous(QString::fromStdString(reverbKey(NahdXml::xmlKeyShimmer())), m_reverbShimmer);
    continuous(QString::fromStdString(reverbKey(NahdXml::xmlKeyMix())), m_reverbMix);

    for (size_t sweep = 0; sweep < SweepCount; sweep++) {
        addSweepParameters(sweep);
    }
    addLfoParameters();

    SpaceFxDevice::syncParameters();

    DeviceParameterDisplay::filters(*this);
    DeviceParameterDisplay::bipolar(*this, NahdXml::xmlKeyPitch(), QT_TRANSLATE_NOOP("ParameterDisplay", "Pitch"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyDetune(), QT_TRANSLATE_NOOP("ParameterDisplay", "Detune / Ratio"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyModDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod Depth"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyBlend(), QT_TRANSLATE_NOOP("ParameterDisplay", "Air Blend"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyColor(), QT_TRANSLATE_NOOP("ParameterDisplay", "Air Colour"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyCutoff(), QT_TRANSLATE_NOOP("ParameterDisplay", "Cutoff"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyResonance(), QT_TRANSLATE_NOOP("ParameterDisplay", "Resonance"));
    DeviceParameterDisplay::bipolar(*this, NahdXml::xmlKeyStereoOffset(), QT_TRANSLATE_NOOP("ParameterDisplay", "Stereo Offset"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyDrive(), QT_TRANSLATE_NOOP("ParameterDisplay", "Drive"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(modFxKey(NahdXml::xmlKeyRate())), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod FX Rate"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(modFxKey(NahdXml::xmlKeyDepth())), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod FX Depth"));
    DeviceParameterDisplay::bipolar(*this, QString::fromStdString(modFxKey(NahdXml::xmlKeyFeedback())), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod FX Feedback"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(modFxKey(NahdXml::xmlKeyMix())), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod FX Mix"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyDelayFeedback(), QT_TRANSLATE_NOOP("ParameterDisplay", "Delay Feedback"));
    DeviceParameterDisplay::percent(*this, NahdXml::xmlKeyDelayMix(), QT_TRANSLATE_NOOP("ParameterDisplay", "Delay Mix"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(reverbKey(NahdXml::xmlKeySize())), QT_TRANSLATE_NOOP("ParameterDisplay", "Space Size"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(reverbKey(NahdXml::xmlKeyDecay())), QT_TRANSLATE_NOOP("ParameterDisplay", "Space Decay"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(reverbKey(NahdXml::xmlKeyDamping())), QT_TRANSLATE_NOOP("ParameterDisplay", "Space Damping"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(reverbKey(NahdXml::xmlKeyShimmer())), QT_TRANSLATE_NOOP("ParameterDisplay", "Shimmer"));
    DeviceParameterDisplay::percent(*this, QString::fromStdString(reverbKey(NahdXml::xmlKeyMix())), QT_TRANSLATE_NOOP("ParameterDisplay", "Space Mix"));
}

SpaceFxDevice::~SpaceFxDevice() = default;

void SpaceFxDevice::addRouteParameters(const std::string & targetKeyBase, const std::string & depthKeyBase, Destination defaultTarget, float defaultDepth)
{
    for (size_t destination = 0; destination < DestinationCount; destination++) {
        const auto suffix = std::to_string(destination + 1);
        const auto target = destination == 0 ? defaultTarget : Destination::None;
        const float depth = destination == 0 ? defaultDepth : 0.5f;
        addParameter(Parameter { targetKeyBase + suffix, static_cast<float>(target), 0, DestinationTypeCount - 1, static_cast<int>(target), 1, Parameter::Type::Discrete });
        addParameter(Parameter { depthKeyBase + suffix, depth, 0, 10000, static_cast<int>(std::lround(depth * 10000.0f)), 100 });
    }
}

void SpaceFxDevice::addSweepParameters(size_t sweep)
{
    const auto continuous = [this](const std::string & key, float value) {
        addParameter(Parameter { key, value, 0, 10000, static_cast<int>(std::lround(value * 10000.0f)), 100 });
    };
    const auto discrete = [this](const std::string & key, int value, int min, int max, Parameter::Type type) {
        addParameter(Parameter { key, static_cast<float>(value), min, max, value, 1, type });
    };

    const bool isSweepA = sweep == 0;
    continuous(sweepKey(sweep, NahdXml::xmlKeyStart()), 0.0f);
    continuous(sweepKey(sweep, NahdXml::xmlKeyEnd()), 1.0f);
    continuous(sweepKey(sweep, NahdXml::xmlKeyCurve()), isSweepA ? DefaultSweepACurve : 0.5f);
    continuous(sweepKey(sweep, NahdXml::xmlKeyLength()), 0.5f);
    discrete(sweepKey(sweep, NahdXml::xmlKeyMode()), static_cast<int>(SweepEnvelope::Mode::Hold), 0, 2, Parameter::Type::Discrete);
    discrete(sweepKey(sweep, NahdXml::xmlKeySync()), 1, 0, 1, Parameter::Type::Boolean);
    discrete(sweepKey(sweep, NahdXml::xmlKeySyncLength()), DefaultSyncLength, 0, static_cast<int>(syncLengthBeats().size()) - 1, Parameter::Type::Discrete);
    addRouteParameters(sweepKey(sweep, NahdXml::xmlKeyTarget()), sweepKey(sweep, NahdXml::xmlKeyDepth()), isSweepA ? Destination::Cutoff : Destination::None, isSweepA ? DefaultSweepACutoffDepth : 0.5f);
}

void SpaceFxDevice::addLfoParameters()
{
    addParameter(Parameter { lfoKey(NahdXml::xmlKeyWaveform()), static_cast<float>(Lfo::Waveform::Sine), 0, SmoothRandomWaveform, static_cast<int>(Lfo::Waveform::Sine), 1, Parameter::Type::Discrete });
    addParameter(Parameter { lfoKey(NahdXml::xmlKeySync()), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { lfoKey(NahdXml::xmlKeyRate()), 0.45f, 0, 10000, 4500, 100 });
    addRouteParameters(lfoKey(NahdXml::xmlKeyTarget()), lfoKey(NahdXml::xmlKeyDepth()), Destination::None, 0.5f);
}

std::string SpaceFxDevice::modFxKey(const QString & key)
{
    return "modFx_" + key.toStdString();
}

std::string SpaceFxDevice::reverbKey(const QString & key)
{
    return "reverb_" + key.toStdString();
}

std::string SpaceFxDevice::sweepKey(size_t sweep, const QString & key)
{
    return "sweep" + std::to_string(sweep + 1) + "_" + key.toStdString();
}

std::string SpaceFxDevice::sweepDestinationKey(size_t sweep, const QString & key, size_t destination)
{
    return sweepKey(sweep, key) + std::to_string(destination + 1);
}

std::string SpaceFxDevice::lfoKey(const QString & key)
{
    return "lfo_" + key.toStdString();
}

std::string SpaceFxDevice::lfoDestinationKey(const QString & key, size_t destination)
{
    return lfoKey(key) + std::to_string(destination + 1);
}

std::string SpaceFxDevice::name() const
{
    return m_name;
}

std::string SpaceFxDevice::category() const
{
    return NahdXml::xmlValueSynths().toStdString();
}

std::string SpaceFxDevice::typeName() const
{
    return spaceFxDeviceName().toStdString();
}

std::string SpaceFxDevice::typeIdString()
{
    return "00106637-caef-4640-915d-76411404c2fd";
}

std::string SpaceFxDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> SpaceFxDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::GeneralPurpose1MSB), "Mod Depth" },
        { static_cast<uint8_t>(Controller::SoundController2), "Resonance" },
        { static_cast<uint8_t>(Controller::SoundController5), "Cutoff" },
        { static_cast<uint8_t>(Controller::GeneralPurpose5), "LPF" },
        { static_cast<uint8_t>(Controller::GeneralPurpose6), "HPF" },
        { static_cast<uint8_t>(Controller::Effects1Depth), "Space Mix" },
        { static_cast<uint8_t>(Controller::Effects2Depth), "Shimmer" },
        { static_cast<uint8_t>(Controller::Effects4Depth), "Delay Mix" },
        { static_cast<uint8_t>(Controller::Effects5Depth), "Mod FX Mix" }
    };
}

void SpaceFxDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    auto & voice = m_voices.at(allocateVoice());
    voice.reset();
    const double sr = sampleRate() > 0 ? static_cast<double>(sampleRate()) : Constants::defaultSampleRate();
    voice.filterL.setSampleRate(sr);
    voice.filterR.setSampleRate(sr);
    voice.filter2L.setSampleRate(sr);
    voice.filter2R.setSampleRate(sr);
    voice.ladderL.setSampleRate(sr);
    voice.ladderR.setSampleRate(sr);
    voice.ladderL.setSlope(OtaLadderFilter::Slope::Slope24dB);
    voice.ladderR.setSlope(OtaLadderFilter::Slope::Slope24dB);
    voice.formantFilter.setSampleRate(sr);
    voice.noiseL.setSampleRate(sr);
    voice.noiseR.setSampleRate(sr);
    voice.amp.setSampleRate(sr);
    configureAmp(voice.amp);

    for (auto & osc : voice.clusterOscs) {
        osc.setSampleRate(sr);
        osc.setWaveform(m_waveform);
    }
    voice.fmCarrierL.setSampleRate(sr);
    voice.fmCarrierR.setSampleRate(sr);
    voice.fmModL.setSampleRate(sr);
    voice.fmModR.setSampleRate(sr);
    voice.fmCarrierL.setLevel(1.0);
    voice.fmCarrierR.setLevel(1.0);
    voice.fmModL.setLevel(1.0);
    voice.fmModR.setLevel(1.0);
    voice.fmCarrierL.trigger();
    voice.fmCarrierR.trigger();
    voice.fmModL.trigger();
    voice.fmModR.trigger();

    voice.ringCarrierL.setSampleRate(sr);
    voice.ringCarrierR.setSampleRate(sr);
    voice.ringModL.setSampleRate(sr);
    voice.ringModR.setSampleRate(sr);

    for (size_t sweep = 0; sweep < SweepCount; sweep++) {
        voice.sweeps.at(sweep).setSampleRate(sr);
        configureSweep(voice.sweeps.at(sweep), m_sweeps.at(sweep));
        voice.sweeps.at(sweep).trigger();
    }
    voice.lfo.setSampleRate(sr);
    voice.lfo.trigger();
    voice.amp.trigger();

    const double velocity01 = static_cast<double>(velocity) / 127.0;
    voice.velocityGain = 1.0 - static_cast<double>(m_velocitySensitivity) * (1.0 - velocity01);
    voice.note = note;
    voice.ageOrder = ++m_voiceAgeCounter;
    voice.active = true;
    voice.releaseAtSweepEnd = m_playToEnd && m_sweeps.front().mode == SweepEnvelope::Mode::Hold;
}

void SpaceFxDevice::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        if (voice.active && voice.note == note && !voice.releaseAtSweepEnd) {
            releaseVoice(voice);
        }
    }
}

void SpaceFxDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed = false;
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        const auto applyKeyed = [&](const std::string & key) {
            if (const auto p = parameter(key); p) {
                p->get().setAutomationValue(static_cast<float>(value) / 127.0f);
                syncParameters();
                changed = true;
            }
        };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
            changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
        } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
            changed |= updatePanParameter(static_cast<float>(value) / 127.0f, false);
        } else if (controller == static_cast<uint8_t>(Controller::SoundController5)) {
            applyKeyed(NahdXml::xmlKeyCutoff().toStdString());
        } else if (controller == static_cast<uint8_t>(Controller::SoundController2)) {
            applyKeyed(NahdXml::xmlKeyResonance().toStdString());
        } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose1MSB)) {
            applyKeyed(NahdXml::xmlKeyModDepth().toStdString());
        } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose5)) {
            applyKeyed(NahdXml::xmlKeyLpfCutoff().toStdString());
        } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose6)) {
            applyKeyed(NahdXml::xmlKeyHpfCutoff().toStdString());
        } else if (controller == static_cast<uint8_t>(Controller::Effects1Depth)) {
            applyKeyed(reverbKey(NahdXml::xmlKeyMix()));
        } else if (controller == static_cast<uint8_t>(Controller::Effects2Depth)) {
            applyKeyed(reverbKey(NahdXml::xmlKeyShimmer()));
        } else if (controller == static_cast<uint8_t>(Controller::Effects4Depth)) {
            applyKeyed(NahdXml::xmlKeyDelayMix().toStdString());
        } else if (controller == static_cast<uint8_t>(Controller::Effects5Depth)) {
            applyKeyed(modFxKey(NahdXml::xmlKeyMix()));
        }
    }
    if (changed) {
        emit parametersChanged();
    }
}

void SpaceFxDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        if (voice.active) {
            releaseVoice(voice);
        }
    }
}

void SpaceFxDevice::processMidiProgramChange(uint8_t program, uint8_t)
{
    applyPreset(program, false);
}

void SpaceFxDevice::loadPreset(int index)
{
    applyPreset(index, true);
}

void SpaceFxDevice::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = SpaceFxPresets::presets();
        if (index < 0 || index >= static_cast<int>(presets.size())) {
            return;
        }

        if (authored) {
            reset();
        } else {
            for (auto && [name, p] : parameters()) {
                p.setAutomationValue(p.defaultValue());
            }
        }

        for (auto && [name, value] : presets.at(static_cast<size_t>(index)).parameters) {
            if (const auto p = parameter(name); p) {
                if (authored) {
                    p->get().setValue(value);
                } else {
                    p->get().setAutomationValue(value);
                }
            }
        }

        syncParameters();
    }

    if (authored) {
        emit dataChanged();
    } else {
        emit parametersChanged();
    }
}

void SpaceFxDevice::releaseVoice(Voice & voice)
{
    voice.amp.release();
    voice.releaseAtSweepEnd = false;
}

size_t SpaceFxDevice::allocateVoice()
{
    for (size_t i = 0; i < m_voices.size(); i++) {
        if (!m_voices.at(i).active) {
            return i;
        }
    }
    const size_t stolen = m_nextVoiceToSteal;
    m_nextVoiceToSteal = (m_nextVoiceToSteal + 1) % m_voices.size();
    return stolen;
}

void SpaceFxDevice::configureSweep(SweepEnvelope & envelope, const SweepSettings & settings) const
{
    envelope.setStartValue(static_cast<double>(settings.start));
    envelope.setEndValue(static_cast<double>(settings.end));
    envelope.setCurve(bipolar(settings.curve));
    envelope.setMode(settings.mode);
    if (settings.sync) {
        envelope.setLengthBeats(syncLengthBeats().at(static_cast<size_t>(settings.syncLength)));
    } else {
        envelope.setLengthSeconds(ParameterMapper::mapExponential(static_cast<double>(settings.length), MinSweepSeconds, MaxSweepSeconds));
    }
}

void SpaceFxDevice::configureAmp(AdsrEnvelope & amp) const
{
    amp.setAttackTime(ParameterMapper::mapExponential(static_cast<double>(m_ampAttack), MinAttackSeconds, MaxAttackSeconds));
    amp.setDecayTime(ParameterMapper::mapExponential(static_cast<double>(m_ampDecay), MinDecaySeconds, MaxDecaySeconds));
    amp.setSustainLevel(static_cast<double>(m_ampSustain));
    amp.setReleaseTime(ParameterMapper::mapExponential(static_cast<double>(m_ampRelease), MinDecaySeconds, MaxDecaySeconds));
}

void SpaceFxDevice::applyRoute(const Route & route, double value, double value01, bool isLfo, Modulation & modulation)
{
    for (size_t destination = 0; destination < DestinationCount; destination++) {
        const double depth = bipolar(route.depths.at(destination));
        const double offset = depth * value;
        switch (route.targets.at(destination)) {
        case Destination::None:
            break;
        case Destination::Cutoff:
            modulation.cutoff += offset;
            break;
        case Destination::Resonance:
            modulation.resonance += offset;
            break;
        case Destination::Pitch:
            modulation.pitch += offset;
            break;
        case Destination::DetuneRatio:
            modulation.detuneRatio += offset;
            break;
        case Destination::ModDepth:
            modulation.modDepth += offset;
            break;
        case Destination::AirBlend:
            modulation.airBlend += offset;
            break;
        case Destination::StereoOffset:
            modulation.stereoOffset += offset;
            break;
        case Destination::Level:
            modulation.level *= fade(depth, value01);
            break;
        case Destination::Pan:
            modulation.pan += offset * 0.5;
            break;
        case Destination::LfoRate:
            if (!isLfo) {
                modulation.lfoRate += offset;
            }
            break;
        case Destination::LfoDepth:
            if (!isLfo) {
                modulation.lfoDepth *= fade(depth, value01);
            }
            break;
        case Destination::ModFxRate:
            modulation.modFxRate += offset;
            break;
        case Destination::ModFxDepth:
            modulation.modFxDepth += offset;
            break;
        case Destination::Shimmer:
            modulation.shimmer += offset;
            break;
        }
    }
}

double SpaceFxDevice::lfoFrequency(double rate, double bpm) const
{
    if (m_lfo.sync) {
        const double bars = lfoSyncBars().at(indexOf(rate, lfoSyncBars()));
        return bpm / 60.0 * 0.25 / bars;
    }
    return ParameterMapper::mapExponential(rate, MinLfoHz, MaxLfoHz);
}

double SpaceFxDevice::nextLfoValue(Voice & voice) const
{
    const double phase = voice.lfo.phase();
    const double value = voice.lfo.nextSample();
    if (m_lfo.waveform != SmoothRandomWaveform) {
        return value;
    }

    if (!voice.lfoGlideTo) {
        voice.lfoGlideFrom = value;
        voice.lfoGlideTo = value;
    } else if (value != *voice.lfoGlideTo) {
        voice.lfoGlideFrom = *voice.lfoGlideTo;
        voice.lfoGlideTo = value;
    }
    const double glide = (1.0 - std::cos(std::numbers::pi * phase)) * 0.5;
    return voice.lfoGlideFrom + (*voice.lfoGlideTo - voice.lfoGlideFrom) * glide;
}

void SpaceFxDevice::renderVoiceSource(Voice & voice, double baseHz, double detune01, double modDepth01, double sampleRate, double & outL, double & outR)
{
    const double maxHz = sampleRate * MaxFrequencyRatio;
    outL = 0.0;
    outR = 0.0;

    switch (m_engine) {
    case Engine::Cluster: {
        // Center oscillator + symmetrically detuned L/R stereo pair + subtle sub-octave saturation via modDepth
        const double spreadSemitones = detune01 * 0.65;
        const double fMid = std::clamp(baseHz, MinToneHz, maxHz);
        const double fLow = std::clamp(baseHz * std::exp2(-spreadSemitones / 12.0), MinToneHz, maxHz);
        const double fHigh = std::clamp(baseHz * std::exp2(spreadSemitones / 12.0), MinToneHz, maxHz);

        voice.clusterOscs[0].setFrequency(fMid);
        voice.clusterOscs[1].setFrequency(fLow);
        voice.clusterOscs[2].setFrequency(fHigh);

        const double s0 = voice.clusterOscs[0].nextSample();
        const double s1 = voice.clusterOscs[1].nextSample();
        const double s2 = voice.clusterOscs[2].nextSample();

        double l = 0.45 * s0 + 0.55 * s1;
        double r = 0.45 * s0 + 0.55 * s2;
        if (modDepth01 > 1.0e-3) {
            const double driveGain = 1.0 + modDepth01 * 3.0;
            l = (1.0 - 0.35 * modDepth01) * l + 0.35 * modDepth01 * std::tanh(l * driveGain);
            r = (1.0 - 0.35 * modDepth01) * r + 0.35 * modDepth01 * std::tanh(r * driveGain);
        }
        outL = l;
        outR = r;
        break;
    }

    case Engine::FmSpace: {
        // 2-op stereo phase modulation; detune sweeps harmonic/inharmonic ratios 0.5..8.0
        const double ratio = 0.5 + detune01 * 7.5;
        const double fCarrier = std::clamp(baseHz, MinToneHz, maxHz);
        const double fMod = std::clamp(fCarrier * ratio, MinToneHz, maxHz);
        const double fModR = std::clamp(fMod * 1.004, MinToneHz, maxHz);
        const double indexCycles = modDepth01 * FmOperator::MaxIndexCycles * 0.75;

        voice.fmCarrierL.setFrequency(fCarrier);
        voice.fmCarrierR.setFrequency(std::clamp(fCarrier * 1.002, MinToneHz, maxHz));
        voice.fmModL.setFrequency(fMod);
        voice.fmModR.setFrequency(fModR);
        voice.fmModL.setFeedback(modDepth01 * 0.12);
        voice.fmModR.setFeedback(modDepth01 * 0.12);

        const double mL = voice.fmModL.nextSample() * indexCycles;
        const double mR = voice.fmModR.nextSample() * indexCycles;
        outL = voice.fmCarrierL.nextSample(mL);
        outR = voice.fmCarrierR.nextSample(mR);
        break;
    }

    case Engine::RingWarp: {
        // Dual cross-tuned oscillators blended into stereo ring modulation
        const double ratio = 0.25 + detune01 * 3.75;
        const double fC = std::clamp(baseHz, MinToneHz, maxHz);
        const double fM = std::clamp(baseHz * ratio, MinToneHz, maxHz);
        const auto carWave = m_waveform;
        const auto modWave = m_waveform == PolyBlepOscillator::Waveform::Sine ? PolyBlepOscillator::Waveform::Triangle : PolyBlepOscillator::Waveform::Sine;

        voice.ringCarrierL.setWaveform(carWave);
        voice.ringCarrierR.setWaveform(carWave);
        voice.ringModL.setWaveform(modWave);
        voice.ringModR.setWaveform(modWave);

        voice.ringCarrierL.setFrequency(fC);
        voice.ringCarrierR.setFrequency(std::clamp(fC * 1.003, MinToneHz, maxHz));
        voice.ringModL.setFrequency(fM);
        voice.ringModR.setFrequency(std::clamp(fM * 0.996, MinToneHz, maxHz));

        const double cL = voice.ringCarrierL.nextSample();
        const double cR = voice.ringCarrierR.nextSample();
        const double mL = voice.ringModL.nextSample();
        const double mR = voice.ringModR.nextSample();

        outL = cL * ((1.0 - modDepth01) + modDepth01 * mL * 1.35);
        outR = cR * ((1.0 - modDepth01) + modDepth01 * mR * 1.35);
        break;
    }

    case Engine::Harmonic: {
        // 5 stereo chord/bell partials morphing continuously across HarmonicChords
        const double pos = detune01 * static_cast<double>(HarmonicChords.size() - 1);
        const size_t c0 = std::min(static_cast<size_t>(std::floor(pos)), HarmonicChords.size() - 2);
        const size_t c1 = c0 + 1;
        const double frac = pos - static_cast<double>(c0);

        double sumL = 0.0;
        double sumR = 0.0;
        double weightSum = 0.0;
        for (size_t p = 0; p < HarmonicPartialCount; p++) {
            const double st = HarmonicChords[c0][p] + (HarmonicChords[c1][p] - HarmonicChords[c0][p]) * frac;
            const double stereoDetune = (p % 2 == 0 ? 1.0 : -1.0) * (0.002 + 0.004 * detune01);
            const double freqL = std::clamp(baseHz * std::exp2(st / 12.0) * (1.0 + stereoDetune), MinToneHz, maxHz);
            const double freqR = std::clamp(baseHz * std::exp2(st / 12.0) * (1.0 - stereoDetune), MinToneHz, maxHz);

            voice.harmonicPhasesL[p] += freqL / sampleRate;
            voice.harmonicPhasesL[p] -= std::floor(voice.harmonicPhasesL[p]);
            voice.harmonicPhasesR[p] += freqR / sampleRate;
            voice.harmonicPhasesR[p] -= std::floor(voice.harmonicPhasesR[p]);

            // modDepth enriches partials with gentle 2nd harmonic shimmer
            const double sL = std::sin(TwoPi * voice.harmonicPhasesL[p]);
            const double sR = std::sin(TwoPi * voice.harmonicPhasesR[p]);
            const double brightL = sL + modDepth01 * 0.45 * std::sin(2.0 * TwoPi * voice.harmonicPhasesL[p]);
            const double brightR = sR + modDepth01 * 0.45 * std::sin(2.0 * TwoPi * voice.harmonicPhasesR[p]);
            const double amp = 1.0 / (1.0 + 0.28 * static_cast<double>(p) * (1.15 - modDepth01 * 0.7));
            sumL += brightL * amp;
            sumR += brightR * amp;
            weightSum += amp;
        }
        const double inv = weightSum > 0.0 ? 1.25 / weightSum : 1.0;
        outL = sumL * inv;
        outR = sumR * inv;
        break;
    }

    case Engine::MetalCrash: {
        // Stereo beating cymbal bank inspired by CrashEngine (scaled gently by pitch relative to middle C)
        const double pitchRatio = std::clamp(baseHz / 261.625565, 0.25, 2.5);
        voice.crashWobblePhase += 4.3 / sampleRate;
        voice.crashWobblePhase -= std::floor(voice.crashWobblePhase);
        const double wobble = 1.0 + detune01 * 0.008 * std::sin(TwoPi * voice.crashWobblePhase);

        double metalL = 0.0;
        double metalR = 0.0;
        for (size_t p = 0; p < CrashPartialCount; p++) {
            const double f = std::min(CrashFreqsHz[p] * pitchRatio * wobble, maxHz);
            const double stepL = f / sampleRate;
            const double stepR = std::min(f * (1.0 + 0.0018 * (0.3 + detune01)), maxHz) / sampleRate;
            voice.crashPhasesL[p] += stepL;
            voice.crashPhasesL[p] -= std::floor(voice.crashPhasesL[p]);
            voice.crashPhasesR[p] += stepR;
            voice.crashPhasesR[p] -= std::floor(voice.crashPhasesR[p]);

            const double sinL = std::sin(TwoPi * voice.crashPhasesL[p]);
            const double sinR = std::sin(TwoPi * voice.crashPhasesR[p]);
            const double sqL = voice.crashPhasesL[p] < 0.5 ? 0.65 : -0.65;
            const double sqR = voice.crashPhasesR[p] < 0.5 ? 0.65 : -0.65;
            const double partialL = (1.0 - modDepth01 * 0.6) * sinL + (modDepth01 * 0.6) * sqL;
            const double partialR = (1.0 - modDepth01 * 0.6) * sinR + (modDepth01 * 0.6) * sqR;

            const double pan = std::clamp(0.5 + CrashPanOffset[p] * (0.4 + 0.6 * detune01), 0.1, 0.9);
            const double gL = CrashAmps[p] * std::cos(pan * std::numbers::pi * 0.5);
            const double gR = CrashAmps[p] * std::sin(pan * std::numbers::pi * 0.5);
            metalL += partialL * gL;
            metalR += partialR * gR;
        }
        // High-pass shimmer wash clears low-end clutter in long reverse builds
        const double hpCoeff = std::exp(-TwoPi * 1100.0 / sampleRate);
        voice.crashHpStateL = flushDenormal(hpCoeff * (voice.crashHpStateL + metalL - voice.crashHpPrevL));
        voice.crashHpPrevL = metalL;
        voice.crashHpStateR = flushDenormal(hpCoeff * (voice.crashHpStateR + metalR - voice.crashHpPrevR));
        voice.crashHpPrevR = metalR;
        outL = voice.crashHpStateL * 0.34;
        outR = voice.crashHpStateR * 0.34;
        break;
    }
    }

    outL *= EngineOutputScale;
    outR *= EngineOutputScale;
}

void SpaceFxDevice::renderVoice(Voice & voice, double sampleRate, double bpm, double & left, double & right, double & modFxRateMod, double & modFxDepthMod, double & shimmerMod)
{
    Modulation modulation;
    for (size_t sweep = 0; sweep < SweepCount; sweep++) {
        const double value = voice.sweeps.at(sweep).nextSample();
        applyRoute(m_sweeps.at(sweep).route, value, value, false, modulation);
    }

    voice.lfo.setFrequency(lfoFrequency(static_cast<double>(m_lfo.rate) + modulation.lfoRate, bpm));
    const double lfoValue = nextLfoValue(voice) * std::max(0.0, modulation.lfoDepth);
    applyRoute(m_lfo.route, lfoValue, (lfoValue + 1.0) * 0.5, true, modulation);

    // Base frequency (Key Track follows note + transpose; off locks pitch to middle C)
    const double semitones = bipolar(m_pitch) * PitchRangeSemitones + modulation.pitch * PitchModulationSemitones;
    const double baseNote = m_keyTrack ? static_cast<double>(voice.note) : CentreNote;
    const double baseHz = std::max(MinToneHz, TuningReferenceHz * std::exp2((baseNote - TuningReferenceNote + semitones) / 12.0));

    const double detune01 = std::clamp(static_cast<double>(m_detune) + modulation.detuneRatio, 0.0, 1.0);
    const double modDepth01 = std::clamp(static_cast<double>(m_modDepth) + modulation.modDepth, 0.0, 1.0);

    double engL = 0.0;
    double engR = 0.0;
    renderVoiceSource(voice, baseHz, detune01, modDepth01, sampleRate, engL, engR);

    // Stereo coloured Air Noise blend
    voice.noiseL.setColour(static_cast<double>(m_airColour));
    voice.noiseR.setColour(static_cast<double>(m_airColour));
    const double airL = voice.noiseL.nextSample() * AirOutputScale;
    const double airR = voice.noiseR.nextSample() * AirOutputScale;
    const double blend = std::clamp(static_cast<double>(m_airBlend) + modulation.airBlend, 0.0, 1.0);

    const double srcL = engL * (1.0 - blend) + airL * blend;
    const double srcR = engR * (1.0 - blend) + airR * blend;

    // Filter section
    const double stereoSpreadBipolar = std::clamp(bipolar(m_stereoOffset) + modulation.stereoOffset * 2.0, -1.0, 1.0);
    const double resonance = std::clamp(static_cast<double>(m_resonance) + modulation.resonance, 0.0, 1.0);

    double filteredL = srcL;
    double filteredR = srcR;
    if (m_filterType == FilterType::Formant) {
        const double vowel = std::clamp(static_cast<double>(m_cutoff) + modulation.cutoff, 0.0, 1.0);
        voice.formantFilter.setVowel(vowel);
        voice.formantFilter.setResonance(resonance);
        voice.formantFilter.setStereoOffset(stereoSpreadBipolar);
        voice.formantFilter.processSample(filteredL, filteredR);
    } else {
        const double keyTrackOctaves = m_keyTrack ? (static_cast<double>(voice.note) - CentreNote) / 12.0 * 0.25 : 0.0;
        const double cutoffHz = ParameterMapper::mapExponential(static_cast<double>(m_cutoff) + modulation.cutoff, MinCutoffHz, MaxCutoffHz) * std::exp2(keyTrackOctaves);
        const double offsetOctaves = stereoSpreadBipolar * 1.25;
        const double cutoffHzL = std::clamp(cutoffHz * std::exp2(-offsetOctaves), MinCutoffHz, sampleRate * MaxFrequencyRatio);
        const double cutoffHzR = std::clamp(cutoffHz * std::exp2(offsetOctaves), MinCutoffHz, sampleRate * MaxFrequencyRatio);

        if (m_filterType == FilterType::LowPass24) {
            const double ladderDrive { ParameterMapper::mapExponential(static_cast<double>(m_drive), MinLadderDrive, MaxLadderDrive) };
            const double ladderOutScale { 1.0 / (1.0 + 0.35 * (ladderDrive - 1.0)) };
            const auto processLadder = [resonance, ladderDrive, ladderOutScale](OtaLadderFilter & ladder, double hz, double input) {
                ladder.setCutoff(hz);
                ladder.setResonance(resonance);
                return ladder.process(input * ladderDrive) * ladderOutScale;
            };
            filteredL = processLadder(voice.ladderL, cutoffHzL, srcL);
            filteredR = processLadder(voice.ladderR, cutoffHzR, srcR);
        } else if (m_filterType == FilterType::BandPass24) {
            const double svfRes24 { resonance * MaxResonance24 };
            // SaturatingSvf uses k = 2.0 - 1.95 * svfRes; single BP stage peak is 1 / k.
            // Scaling stage 1 by k (unity peak) and stage 2 by Bp24MakeupGain * sqrt(k) yields
            // a tight, musical 4-pole resonant peak (~Bp24MakeupGain / sqrt(k)) without overloading stage 2.
            const double k24 { 2.0 - 1.95 * svfRes24 };
            const double stage1Scale { k24 };
            const double stage2Scale { Bp24MakeupGain * std::sqrt(k24) };
            const auto processBp24 = [svfRes24, stage1Scale, stage2Scale](SaturatingSvf & svf1, SaturatingSvf & svf2, double hz, double input) {
                svf1.setCutoff(hz);
                svf1.setResonance(svfRes24);
                svf1.process(input);
                const double mid { svf1.bandPass() * stage1Scale };
                svf2.setCutoff(hz);
                svf2.setResonance(svfRes24);
                svf2.process(mid);
                return svf2.bandPass() * stage2Scale;
            };
            filteredL = processBp24(voice.filterL, voice.filter2L, cutoffHzL, srcL);
            filteredR = processBp24(voice.filterR, voice.filter2R, cutoffHzR, srcR);
        } else {
            const double svfRes = resonance * MaxResonance;

            const auto processSvf = [this, svfRes](SaturatingSvf & svf, double hz, double input) {
                svf.setCutoff(hz);
                svf.setResonance(svfRes);
                const double lowPass = svf.process(input);
                switch (m_filterType) {
                case FilterType::LowPass:
                    return lowPass;
                case FilterType::BandPass:
                    return svf.bandPass();
                case FilterType::HighPass:
                    return svf.highPass();
                case FilterType::Notch:
                    return lowPass + svf.highPass();
                case FilterType::Formant:
                case FilterType::LowPass24:
                case FilterType::BandPass24:
                    return lowPass;
                }
                return lowPass;
            };
            filteredL = processSvf(voice.filterL, cutoffHzL, srcL);
            filteredR = processSvf(voice.filterR, cutoffHzR, srcR);
        }
    }

    // Amp + Sweep A Play-to-End handling
    if (voice.releaseAtSweepEnd && !voice.sweeps.front().isRunning()) {
        releaseVoice(voice);
    }
    const double amp = voice.amp.nextSample();
    if (voice.amp.isSilent() || !voice.amp.isActive()) {
        voice.active = false;
    }
    const double targetLevelMod { std::max(0.0, modulation.level) };
    if (!voice.levelModInitialized) {
        voice.levelModSmoothed = targetLevelMod;
        voice.levelModInitialized = true;
    } else {
        const double levelSmoothCoeff { 1.0 - std::exp(-1.0 / (LevelModSmoothSeconds * sampleRate)) };
        voice.levelModSmoothed += (targetLevelMod - voice.levelModSmoothed) * levelSmoothCoeff;
    }
    const double gain { amp * voice.velocityGain * voice.levelModSmoothed };

    left = filteredL * gain;
    right = filteredR * gain;
    m_voicePanner.setPan(std::clamp(0.5 + modulation.pan, 0.0, 1.0));
    m_voicePanner.process(left, right);

    modFxRateMod = modulation.modFxRate;
    modFxDepthMod = modulation.modFxDepth;
    shimmerMod = modulation.shimmer;
}

void SpaceFxDevice::allocateDelayLines(double sampleRate)
{
    if (sampleRate <= 0.0) {
        return;
    }
    if (std::abs(sampleRate - m_delayAllocatedSampleRate) < 1.0 && m_delayL.capacity() > 0) {
        return;
    }
    m_delayAllocatedSampleRate = sampleRate;
    const size_t cap = static_cast<size_t>(std::ceil(MaxDelaySeconds * sampleRate)) + 16;
    m_delayL.setMaxDelay(cap);
    m_delayR.setMaxDelay(cap);
    m_delayL.reset();
    m_delayR.reset();
}

void SpaceFxDevice::processPingPongDelay(double & left, double & right, double bpm, double sampleRate)
{
    if (sampleRate <= 0.0 || m_delayL.capacity() < 8) {
        return;
    }

    const double dryL = left;
    const double dryR = right;
    const double dryMag = std::max(std::abs(dryL), std::abs(dryR));

    if (m_delayMix <= 1.0e-4 && m_delayQuietFrames >= DelaySettledFrames) {
        return;
    }

    const auto & beatsList = delayDivisionBeats();
    const double beats = beatsList.at(static_cast<size_t>(std::clamp(m_delayDivision, 0, static_cast<int>(beatsList.size()) - 1)));
    const double safeBpm = std::clamp(bpm, 30.0, 300.0);
    const double maxDelay = static_cast<double>(m_delayL.capacity()) - 4.0;
    const double targetSamples = std::clamp(beats * (60.0 / safeBpm) * sampleRate, 8.0, maxDelay);

    const double smoothCoeff = 1.0 - std::exp(-1.0 / (0.02 * sampleRate));
    m_delaySamplesSmoothed += (targetSamples - m_delaySamplesSmoothed) * smoothCoeff;
    const double dL = std::clamp(m_delaySamplesSmoothed, 2.0, maxDelay);
    // Subtle stereo spread on initial ping-pong tap + alternating feedback keep wide L/R bounce
    const double dR = std::clamp(m_delaySamplesSmoothed * 0.5, 2.0, maxDelay);

    m_delayL.setFractionalDelay(dL);
    m_delayR.setFractionalDelay(dR);
    const double tapL = m_delayL.read();
    const double tapR = m_delayR.read();

    const double lpCoeff = 1.0 - std::exp(-TwoPi * std::min(DelayLpCornerHz, sampleRate * 0.45) / sampleRate);
    const double hpCoeff = std::exp(-TwoPi * DelayHpCornerHz / sampleRate);

    const auto conditionFeedback = [lpCoeff, hpCoeff](double tap, double & lpState, double & hpState, double & hpPrev) {
        lpState = flushDenormal(lpState + lpCoeff * (tap - lpState));
        hpState = flushDenormal(hpCoeff * (hpState + lpState - hpPrev));
        hpPrev = lpState;
        return 1.5 * std::tanh(hpState / 1.5);
    };

    const double fb = std::clamp(static_cast<double>(m_delayFeedback), 0.0, 0.94);
    const double condL = conditionFeedback(tapL, m_delayLpStateL, m_delayHpStateL, m_delayHpPrevInL);
    const double condR = conditionFeedback(tapR, m_delayLpStateR, m_delayHpStateR, m_delayHpPrevInR);

    // Ping-pong cross-injection: mono sum kicks left, crosses R <-> L on echoes
    const double monoIn = 0.5 * (dryL + dryR);
    m_delayL.write(flushDenormal(monoIn + condR * fb));
    m_delayR.write(flushDenormal(condL * fb));

    const double tapPeak = std::max(std::abs(tapL), std::abs(tapR));
    if (dryMag < QuietFloor && tapPeak < QuietFloor) {
        if (m_delayQuietFrames < DelaySettledFrames) {
            m_delayQuietFrames++;
        }
    } else {
        m_delayQuietFrames = 0;
    }

    const double mix = static_cast<double>(m_delayMix);
    left = dryL + tapL * mix * 0.8;
    right = dryR + tapR * mix * 0.8;
}

void SpaceFxDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    const double sampleRate = static_cast<double>(context.sampleRate);
    const double saturation = ParameterMapper::mapExponential(static_cast<double>(m_drive), MinSaturation, MaxSaturation);

    allocateDelayLines(sampleRate);
    m_modulator.setSampleRate(sampleRate);
    m_modulator.setMode(m_modFxMode);
    m_shimmerReverb.setSampleRate(sampleRate);
    m_shimmerReverb.setSize(static_cast<double>(m_reverbSize));
    m_shimmerReverb.setDecay(static_cast<double>(m_reverbDecay));
    m_shimmerReverb.setDamping(static_cast<double>(m_reverbDamping));
    m_shimmerReverb.setMix(static_cast<double>(m_reverbMix));
    m_shimmerReverb.setPreDelayMs(18.0);
    m_shimmerReverb.setModDepth(0.35);
    m_shimmerReverb.setModRateHz(0.35);
    m_shimmerReverb.setWidth(1.3);

    for (auto && voice : m_voices) {
        for (auto * filter : { &voice.filterL, &voice.filterR, &voice.filter2L, &voice.filter2R }) {
            filter->setSampleRate(sampleRate);
            filter->setSaturation(saturation);
        }
        for (auto * ladder : { &voice.ladderL, &voice.ladderR }) {
            ladder->setSampleRate(sampleRate);
            ladder->setSlope(OtaLadderFilter::Slope::Slope24dB);
        }
        voice.formantFilter.setSampleRate(sampleRate);
        voice.noiseL.setSampleRate(sampleRate);
        voice.noiseR.setSampleRate(sampleRate);
        voice.amp.setSampleRate(sampleRate);
        configureAmp(voice.amp);
        for (auto & osc : voice.clusterOscs) {
            osc.setSampleRate(sampleRate);
            osc.setWaveform(m_waveform);
        }
        voice.fmCarrierL.setSampleRate(sampleRate);
        voice.fmCarrierR.setSampleRate(sampleRate);
        voice.fmModL.setSampleRate(sampleRate);
        voice.fmModR.setSampleRate(sampleRate);
        voice.ringCarrierL.setSampleRate(sampleRate);
        voice.ringCarrierR.setSampleRate(sampleRate);
        voice.ringModL.setSampleRate(sampleRate);
        voice.ringModR.setSampleRate(sampleRate);
        voice.lfo.setSampleRate(sampleRate);
        voice.lfo.setWaveform(m_lfo.waveform == SmoothRandomWaveform ? Lfo::Waveform::Random : static_cast<Lfo::Waveform>(m_lfo.waveform));
        for (size_t sweep = 0; sweep < SweepCount; sweep++) {
            auto & envelope = voice.sweeps.at(sweep);
            envelope.setSampleRate(sampleRate);
            envelope.setBpm(context.bpm);
            configureSweep(envelope, m_sweeps.at(sweep));
        }
    }

    m_panner.setPan(static_cast<double>(panInternal()));
    const double gain = linearGainInternal();
    for (auto * filter : { &m_lpfL, &m_lpfR }) {
        filter->setSampleRate(sampleRate);
        filter->setCutoff(static_cast<double>(m_lpfCutoff));
    }
    for (auto * filter : { &m_hpfL, &m_hpfR }) {
        filter->setSampleRate(sampleRate);
        filter->setCutoff(static_cast<double>(m_hpfCutoff));
    }

    const double busModSmooth = 1.0 - std::exp(-1.0 / (0.015 * sampleRate));

    for (uint32_t i = 0; i < context.frameCount; i++) {
        double outL = 0.0;
        double outR = 0.0;
        uint64_t newestAge = 0;
        double targetModRateMod = 0.0;
        double targetModDepthMod = 0.0;
        double targetShimmerMod = 0.0;

        for (auto && voice : m_voices) {
            if (!voice.active) {
                continue;
            }
            double voiceL = 0.0;
            double voiceR = 0.0;
            double vModRate = 0.0;
            double vModDepth = 0.0;
            double vShimmer = 0.0;
            renderVoice(voice, sampleRate, context.bpm, voiceL, voiceR, vModRate, vModDepth, vShimmer);
            outL += voiceL;
            outR += voiceR;
            if (voice.ageOrder >= newestAge) {
                newestAge = voice.ageOrder;
                targetModRateMod = vModRate;
                targetModDepthMod = vModDepth;
                targetShimmerMod = vShimmer;
            }
        }

        m_busModRateSmoothed += (targetModRateMod - m_busModRateSmoothed) * busModSmooth;
        m_busModDepthSmoothed += (targetModDepthMod - m_busModDepthSmoothed) * busModSmooth;
        m_busShimmerSmoothed += (targetShimmerMod - m_busShimmerSmoothed) * busModSmooth;

        m_modulator.setRate(std::clamp(static_cast<double>(m_modFxRate) + m_busModRateSmoothed, 0.0, 1.0));
        m_modulator.setDepth(std::clamp(static_cast<double>(m_modFxDepth) + m_busModDepthSmoothed, 0.0, 1.0));
        m_modulator.setFeedback(bipolar(m_modFxFeedback));
        m_modulator.setMix(static_cast<double>(m_modFxMix));
        m_modulator.processSample(outL, outR);

        processPingPongDelay(outL, outR, context.bpm, sampleRate);

        m_shimmerReverb.setShimmer(std::clamp(static_cast<double>(m_reverbShimmer) + m_busShimmerSmoothed, 0.0, 1.0));
        m_shimmerReverb.processSample(outL, outR);

        outL = m_hpfL.process(m_lpfL.process(outL));
        outR = m_hpfR.process(m_lpfR.process(outR));
        m_panner.process(outL, outR);
        context.buffer[i * 2] += outL * gain;
        context.buffer[i * 2 + 1] += outR * gain;
    }
}

bool SpaceFxDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    const bool anyVoice = std::ranges::any_of(m_voices, [](const auto & voice) { return voice.active; });
    return anyVoice || !m_modulator.isSettled() || m_delayQuietFrames < DelaySettledFrames || !m_shimmerReverb.isSettled();
}

void SpaceFxDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void SpaceFxDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        voice.reset();
    }
    m_modulator.reset();
    m_delayL.reset();
    m_delayR.reset();
    m_delaySamplesSmoothed = 1.0;
    m_delayLpStateL = 0.0;
    m_delayLpStateR = 0.0;
    m_delayHpStateL = 0.0;
    m_delayHpPrevInL = 0.0;
    m_delayHpStateR = 0.0;
    m_delayHpPrevInR = 0.0;
    m_delayQuietFrames = DelaySettledFrames;
    m_shimmerReverb.reset();
    m_busModRateSmoothed = 0.0;
    m_busModDepthSmoothed = 0.0;
    m_busShimmerSmoothed = 0.0;
    for (auto * filter : { &m_lpfL, &m_lpfR, &m_hpfL, &m_hpfR }) {
        filter->reset();
    }
    m_nextVoiceToSteal = 0;
    m_voiceAgeCounter = 0;
}

void SpaceFxDevice::serializeToXml(ProjectWriter & writer) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    writer.writeStartElement(NahdXml::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(NahdXml::xmlKeyInsertEffects());
    insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(NahdXml::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    writer.writeEndElement();
}

void SpaceFxDevice::deserializeFromXml(ProjectReader & reader)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        deserializeAttributesFromXml(reader);

        while (!reader.atEnd() && !reader.hasError()) {
            const auto token = reader.readNext();
            if (token == ProjectReader::TokenType::EndElement && reader.name() == NahdXml::xmlKeyDevice()) {
                break;
            }
            if (token == ProjectReader::TokenType::StartElement) {
                if (reader.name() == NahdXml::xmlKeyParameters()) {
                    deserializeParametersFromXml(reader);
                } else if (reader.name() == NahdXml::xmlKeyMidiMappings()) {
                    deserializeMidiMappingsFromXml(reader);
                } else if (reader.name() == NahdXml::xmlKeyInsertEffects()) {
                    insertEffectRack().deserializeEffectsFromXml(reader);
                } else if (reader.name() == NahdXml::xmlKeyParameter()) {
                    deserializeParameter(reader);
                } else {
                    reader.skipCurrentElement();
                }
            }
        }

        syncParameters();
    }
    emit dataChanged();
}

void SpaceFxDevice::syncRoute(const std::string & targetKeyBase, const std::string & depthKeyBase, Route & route)
{
    for (size_t destination = 0; destination < DestinationCount; destination++) {
        const auto suffix = std::to_string(destination + 1);
        readParameter(*this, targetKeyBase + suffix, route.targets.at(destination));
        readParameter(*this, depthKeyBase + suffix, route.depths.at(destination));
    }
}

void SpaceFxDevice::syncParameters()
{
    Device::syncParameters();

    readParameter(*this, NahdXml::xmlKeyEngine().toStdString(), m_engine);
    readParameter(*this, NahdXml::xmlKeyWaveform().toStdString(), m_waveform);
    readParameter(*this, NahdXml::xmlKeyPitch().toStdString(), m_pitch);
    readParameter(*this, NahdXml::xmlKeyDetune().toStdString(), m_detune);
    readParameter(*this, NahdXml::xmlKeyModDepth().toStdString(), m_modDepth);
    readParameter(*this, NahdXml::xmlKeyBlend().toStdString(), m_airBlend);
    readParameter(*this, NahdXml::xmlKeyColor().toStdString(), m_airColour);

    readParameter(*this, NahdXml::xmlKeyFilterType().toStdString(), m_filterType);
    readParameter(*this, NahdXml::xmlKeyCutoff().toStdString(), m_cutoff);
    readParameter(*this, NahdXml::xmlKeyResonance().toStdString(), m_resonance);
    readParameter(*this, NahdXml::xmlKeyStereoOffset().toStdString(), m_stereoOffset);
    readParameter(*this, NahdXml::xmlKeyDrive().toStdString(), m_drive);

    readParameter(*this, NahdXml::xmlKeyLpfCutoff().toStdString(), m_lpfCutoff);
    readParameter(*this, NahdXml::xmlKeyHpfCutoff().toStdString(), m_hpfCutoff);
    readParameter(*this, NahdXml::xmlKeyKeyTrack().toStdString(), m_keyTrack);
    readParameter(*this, NahdXml::xmlKeyPlayToEnd().toStdString(), m_playToEnd);

    readParameter(*this, NahdXml::xmlKeyAmpAttack().toStdString(), m_ampAttack);
    readParameter(*this, NahdXml::xmlKeyAmpDecay().toStdString(), m_ampDecay);
    readParameter(*this, NahdXml::xmlKeyAmpSustain().toStdString(), m_ampSustain);
    readParameter(*this, NahdXml::xmlKeyAmpRelease().toStdString(), m_ampRelease);
    readParameter(*this, NahdXml::xmlKeyVelocitySensitivity().toStdString(), m_velocitySensitivity);

    readParameter(*this, modFxKey(NahdXml::xmlKeyMode()), m_modFxMode);
    readParameter(*this, modFxKey(NahdXml::xmlKeyRate()), m_modFxRate);
    readParameter(*this, modFxKey(NahdXml::xmlKeyDepth()), m_modFxDepth);
    readParameter(*this, modFxKey(NahdXml::xmlKeyFeedback()), m_modFxFeedback);
    readParameter(*this, modFxKey(NahdXml::xmlKeyMix()), m_modFxMix);

    readParameter(*this, NahdXml::xmlKeyDelaySyncDivision().toStdString(), m_delayDivision);
    readParameter(*this, NahdXml::xmlKeyDelayFeedback().toStdString(), m_delayFeedback);
    readParameter(*this, NahdXml::xmlKeyDelayMix().toStdString(), m_delayMix);

    readParameter(*this, reverbKey(NahdXml::xmlKeySize()), m_reverbSize);
    readParameter(*this, reverbKey(NahdXml::xmlKeyDecay()), m_reverbDecay);
    readParameter(*this, reverbKey(NahdXml::xmlKeyDamping()), m_reverbDamping);
    readParameter(*this, reverbKey(NahdXml::xmlKeyShimmer()), m_reverbShimmer);
    readParameter(*this, reverbKey(NahdXml::xmlKeyMix()), m_reverbMix);

    for (size_t sweep = 0; sweep < SweepCount; sweep++) {
        auto & settings = m_sweeps.at(sweep);
        readParameter(*this, sweepKey(sweep, NahdXml::xmlKeyStart()), settings.start);
        readParameter(*this, sweepKey(sweep, NahdXml::xmlKeyEnd()), settings.end);
        readParameter(*this, sweepKey(sweep, NahdXml::xmlKeyCurve()), settings.curve);
        readParameter(*this, sweepKey(sweep, NahdXml::xmlKeyLength()), settings.length);
        readParameter(*this, sweepKey(sweep, NahdXml::xmlKeyMode()), settings.mode);
        readParameter(*this, sweepKey(sweep, NahdXml::xmlKeySync()), settings.sync);
        readParameter(*this, sweepKey(sweep, NahdXml::xmlKeySyncLength()), settings.syncLength);
        syncRoute(sweepKey(sweep, NahdXml::xmlKeyTarget()), sweepKey(sweep, NahdXml::xmlKeyDepth()), settings.route);
    }

    readParameter(*this, lfoKey(NahdXml::xmlKeyWaveform()), m_lfo.waveform);
    readParameter(*this, lfoKey(NahdXml::xmlKeySync()), m_lfo.sync);
    readParameter(*this, lfoKey(NahdXml::xmlKeyRate()), m_lfo.rate);
    syncRoute(lfoKey(NahdXml::xmlKeyTarget()), lfoKey(NahdXml::xmlKeyDepth()), m_lfo.route);
}

float SpaceFxDevice::keyedParameterValue(const std::string & key) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (const auto p = parameter(key); p) {
        const auto & parameter = p->get();
        return parameter.isDiscrete() || parameter.isBoolean() ? parameter.value() : shownParameterValue(QString::fromStdString(key), parameter.value());
    }
    return 0.0f;
}

void SpaceFxDevice::setKeyedParameterValue(const std::string & key, float value)
{
    if (const auto p = parameter(key); p) {
        if (p->get().isDiscrete() || p->get().isBoolean()) {
            setDiscreteParameterValue(key, static_cast<int>(std::lround(value)));
        } else {
            setContinuousParameterValue(key, value);
        }
    }
}

SpaceFxDevice::Engine SpaceFxDevice::engine() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_engine;
}

void SpaceFxDevice::setEngine(Engine engine)
{
    setDiscreteParameterValue(NahdXml::xmlKeyEngine().toStdString(), static_cast<int>(engine));
}

PolyBlepOscillator::Waveform SpaceFxDevice::waveform() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_waveform;
}

void SpaceFxDevice::setWaveform(PolyBlepOscillator::Waveform waveform)
{
    setDiscreteParameterValue(NahdXml::xmlKeyWaveform().toStdString(), static_cast<int>(waveform));
}

float SpaceFxDevice::pitch() const
{
    return shownParameterValue(NahdXml::xmlKeyPitch(), m_pitch);
}

void SpaceFxDevice::setPitch(float pitch)
{
    setContinuousParameterValue(NahdXml::xmlKeyPitch().toStdString(), pitch);
}

float SpaceFxDevice::detune() const
{
    return shownParameterValue(NahdXml::xmlKeyDetune(), m_detune);
}

void SpaceFxDevice::setDetune(float detune)
{
    setContinuousParameterValue(NahdXml::xmlKeyDetune().toStdString(), detune);
}

float SpaceFxDevice::modDepth() const
{
    return shownParameterValue(NahdXml::xmlKeyModDepth(), m_modDepth);
}

void SpaceFxDevice::setModDepth(float modDepth)
{
    setContinuousParameterValue(NahdXml::xmlKeyModDepth().toStdString(), modDepth);
}

float SpaceFxDevice::airBlend() const
{
    return shownParameterValue(NahdXml::xmlKeyBlend(), m_airBlend);
}

void SpaceFxDevice::setAirBlend(float blend)
{
    setContinuousParameterValue(NahdXml::xmlKeyBlend().toStdString(), blend);
}

float SpaceFxDevice::airColour() const
{
    return shownParameterValue(NahdXml::xmlKeyColor(), m_airColour);
}

void SpaceFxDevice::setAirColour(float colour)
{
    setContinuousParameterValue(NahdXml::xmlKeyColor().toStdString(), colour);
}

SpaceFxDevice::FilterType SpaceFxDevice::filterType() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_filterType;
}

void SpaceFxDevice::setFilterType(FilterType type)
{
    setDiscreteParameterValue(NahdXml::xmlKeyFilterType().toStdString(), static_cast<int>(type));
}

float SpaceFxDevice::cutoff() const
{
    return shownParameterValue(NahdXml::xmlKeyCutoff(), m_cutoff);
}

void SpaceFxDevice::setCutoff(float cutoff)
{
    setContinuousParameterValue(NahdXml::xmlKeyCutoff().toStdString(), cutoff);
}

float SpaceFxDevice::resonance() const
{
    return shownParameterValue(NahdXml::xmlKeyResonance(), m_resonance);
}

void SpaceFxDevice::setResonance(float resonance)
{
    setContinuousParameterValue(NahdXml::xmlKeyResonance().toStdString(), resonance);
}

float SpaceFxDevice::stereoOffset() const
{
    return shownParameterValue(NahdXml::xmlKeyStereoOffset(), m_stereoOffset);
}

void SpaceFxDevice::setStereoOffset(float offset)
{
    setContinuousParameterValue(NahdXml::xmlKeyStereoOffset().toStdString(), offset);
}

float SpaceFxDevice::drive() const
{
    return shownParameterValue(NahdXml::xmlKeyDrive(), m_drive);
}

void SpaceFxDevice::setDrive(float drive)
{
    setContinuousParameterValue(NahdXml::xmlKeyDrive().toStdString(), drive);
}

float SpaceFxDevice::lpfCutoff() const
{
    return shownParameterValue(NahdXml::xmlKeyLpfCutoff(), m_lpfCutoff);
}

void SpaceFxDevice::setLpfCutoff(float cutoff)
{
    setContinuousParameterValue(NahdXml::xmlKeyLpfCutoff().toStdString(), cutoff);
}

float SpaceFxDevice::hpfCutoff() const
{
    return shownParameterValue(NahdXml::xmlKeyHpfCutoff(), m_hpfCutoff);
}

void SpaceFxDevice::setHpfCutoff(float cutoff)
{
    setContinuousParameterValue(NahdXml::xmlKeyHpfCutoff().toStdString(), cutoff);
}

bool SpaceFxDevice::keyTrack() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_keyTrack;
}

void SpaceFxDevice::setKeyTrack(bool keyTrack)
{
    setDiscreteParameterValue(NahdXml::xmlKeyKeyTrack().toStdString(), keyTrack ? 1 : 0);
}

bool SpaceFxDevice::playToEnd() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_playToEnd;
}

void SpaceFxDevice::setPlayToEnd(bool playToEnd)
{
    setDiscreteParameterValue(NahdXml::xmlKeyPlayToEnd().toStdString(), playToEnd ? 1 : 0);
}

float SpaceFxDevice::ampAttack() const
{
    return shownParameterValue(NahdXml::xmlKeyAmpAttack(), m_ampAttack);
}

void SpaceFxDevice::setAmpAttack(float attack)
{
    setContinuousParameterValue(NahdXml::xmlKeyAmpAttack().toStdString(), attack);
}

float SpaceFxDevice::ampDecay() const
{
    return shownParameterValue(NahdXml::xmlKeyAmpDecay(), m_ampDecay);
}

void SpaceFxDevice::setAmpDecay(float decay)
{
    setContinuousParameterValue(NahdXml::xmlKeyAmpDecay().toStdString(), decay);
}

float SpaceFxDevice::ampSustain() const
{
    return shownParameterValue(NahdXml::xmlKeyAmpSustain(), m_ampSustain);
}

void SpaceFxDevice::setAmpSustain(float sustain)
{
    setContinuousParameterValue(NahdXml::xmlKeyAmpSustain().toStdString(), sustain);
}

float SpaceFxDevice::ampRelease() const
{
    return shownParameterValue(NahdXml::xmlKeyAmpRelease(), m_ampRelease);
}

void SpaceFxDevice::setAmpRelease(float release)
{
    setContinuousParameterValue(NahdXml::xmlKeyAmpRelease().toStdString(), release);
}

float SpaceFxDevice::velocitySensitivity() const
{
    return shownParameterValue(NahdXml::xmlKeyVelocitySensitivity(), m_velocitySensitivity);
}

void SpaceFxDevice::setVelocitySensitivity(float sensitivity)
{
    setContinuousParameterValue(NahdXml::xmlKeyVelocitySensitivity().toStdString(), sensitivity);
}

SpaceModulator::Mode SpaceFxDevice::modFxMode() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_modFxMode;
}

void SpaceFxDevice::setModFxMode(SpaceModulator::Mode mode)
{
    setDiscreteParameterValue(modFxKey(NahdXml::xmlKeyMode()), static_cast<int>(mode));
}

float SpaceFxDevice::modFxRate() const
{
    return shownParameterValue(QString::fromStdString(modFxKey(NahdXml::xmlKeyRate())), m_modFxRate);
}

void SpaceFxDevice::setModFxRate(float rate)
{
    setContinuousParameterValue(modFxKey(NahdXml::xmlKeyRate()), rate);
}

float SpaceFxDevice::modFxDepth() const
{
    return shownParameterValue(QString::fromStdString(modFxKey(NahdXml::xmlKeyDepth())), m_modFxDepth);
}

void SpaceFxDevice::setModFxDepth(float depth)
{
    setContinuousParameterValue(modFxKey(NahdXml::xmlKeyDepth()), depth);
}

float SpaceFxDevice::modFxFeedback() const
{
    return shownParameterValue(QString::fromStdString(modFxKey(NahdXml::xmlKeyFeedback())), m_modFxFeedback);
}

void SpaceFxDevice::setModFxFeedback(float feedback)
{
    setContinuousParameterValue(modFxKey(NahdXml::xmlKeyFeedback()), feedback);
}

float SpaceFxDevice::modFxMix() const
{
    return shownParameterValue(QString::fromStdString(modFxKey(NahdXml::xmlKeyMix())), m_modFxMix);
}

void SpaceFxDevice::setModFxMix(float mix)
{
    setContinuousParameterValue(modFxKey(NahdXml::xmlKeyMix()), mix);
}

int SpaceFxDevice::delayDivision() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_delayDivision;
}

void SpaceFxDevice::setDelayDivision(int division)
{
    setDiscreteParameterValue(NahdXml::xmlKeyDelaySyncDivision().toStdString(), division);
}

float SpaceFxDevice::delayFeedback() const
{
    return shownParameterValue(NahdXml::xmlKeyDelayFeedback(), m_delayFeedback);
}

void SpaceFxDevice::setDelayFeedback(float feedback)
{
    setContinuousParameterValue(NahdXml::xmlKeyDelayFeedback().toStdString(), feedback);
}

float SpaceFxDevice::delayMix() const
{
    return shownParameterValue(NahdXml::xmlKeyDelayMix(), m_delayMix);
}

void SpaceFxDevice::setDelayMix(float mix)
{
    setContinuousParameterValue(NahdXml::xmlKeyDelayMix().toStdString(), mix);
}

float SpaceFxDevice::reverbSize() const
{
    return shownParameterValue(QString::fromStdString(reverbKey(NahdXml::xmlKeySize())), m_reverbSize);
}

void SpaceFxDevice::setReverbSize(float size)
{
    setContinuousParameterValue(reverbKey(NahdXml::xmlKeySize()), size);
}

float SpaceFxDevice::reverbDecay() const
{
    return shownParameterValue(QString::fromStdString(reverbKey(NahdXml::xmlKeyDecay())), m_reverbDecay);
}

void SpaceFxDevice::setReverbDecay(float decay)
{
    setContinuousParameterValue(reverbKey(NahdXml::xmlKeyDecay()), decay);
}

float SpaceFxDevice::reverbDamping() const
{
    return shownParameterValue(QString::fromStdString(reverbKey(NahdXml::xmlKeyDamping())), m_reverbDamping);
}

void SpaceFxDevice::setReverbDamping(float damping)
{
    setContinuousParameterValue(reverbKey(NahdXml::xmlKeyDamping()), damping);
}

float SpaceFxDevice::reverbShimmer() const
{
    return shownParameterValue(QString::fromStdString(reverbKey(NahdXml::xmlKeyShimmer())), m_reverbShimmer);
}

void SpaceFxDevice::setReverbShimmer(float shimmer)
{
    setContinuousParameterValue(reverbKey(NahdXml::xmlKeyShimmer()), shimmer);
}

float SpaceFxDevice::reverbMix() const
{
    return shownParameterValue(QString::fromStdString(reverbKey(NahdXml::xmlKeyMix())), m_reverbMix);
}

void SpaceFxDevice::setReverbMix(float mix)
{
    setContinuousParameterValue(reverbKey(NahdXml::xmlKeyMix()), mix);
}

float SpaceFxDevice::sweepParameterValue(size_t sweep, const QString & key) const
{
    return keyedParameterValue(sweepKey(sweep, key));
}

void SpaceFxDevice::setSweepParameterValue(size_t sweep, const QString & key, float value)
{
    setKeyedParameterValue(sweepKey(sweep, key), value);
}

SpaceFxDevice::Destination SpaceFxDevice::sweepTarget(size_t sweep, size_t destination) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_sweeps.at(sweep).route.targets.at(destination);
}

void SpaceFxDevice::setSweepTarget(size_t sweep, size_t destination, Destination target)
{
    setDiscreteParameterValue(sweepDestinationKey(sweep, NahdXml::xmlKeyTarget(), destination), static_cast<int>(target));
}

float SpaceFxDevice::sweepDepth(size_t sweep, size_t destination) const
{
    return keyedParameterValue(sweepDestinationKey(sweep, NahdXml::xmlKeyDepth(), destination));
}

void SpaceFxDevice::setSweepDepth(size_t sweep, size_t destination, float depth)
{
    setContinuousParameterValue(sweepDestinationKey(sweep, NahdXml::xmlKeyDepth(), destination), depth);
}

float SpaceFxDevice::lfoParameterValue(const QString & key) const
{
    return keyedParameterValue(lfoKey(key));
}

void SpaceFxDevice::setLfoParameterValue(const QString & key, float value)
{
    setKeyedParameterValue(lfoKey(key), value);
}

SpaceFxDevice::Destination SpaceFxDevice::lfoTarget(size_t destination) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_lfo.route.targets.at(destination);
}

void SpaceFxDevice::setLfoTarget(size_t destination, Destination target)
{
    setDiscreteParameterValue(lfoDestinationKey(NahdXml::xmlKeyTarget(), destination), static_cast<int>(target));
}

float SpaceFxDevice::lfoDepth(size_t destination) const
{
    return keyedParameterValue(lfoDestinationKey(NahdXml::xmlKeyDepth(), destination));
}

void SpaceFxDevice::setLfoDepth(size_t destination, float depth)
{
    setContinuousParameterValue(lfoDestinationKey(NahdXml::xmlKeyDepth(), destination), depth);
}

std::vector<std::string> SpaceFxDevice::modulationPriority() const
{
    return {
        NahdXml::xmlKeyCutoff().toStdString(),
        NahdXml::xmlKeyResonance().toStdString(),
        NahdXml::xmlKeyPitch().toStdString(),
        NahdXml::xmlKeyDetune().toStdString(),
        NahdXml::xmlKeyModDepth().toStdString(),
        NahdXml::xmlKeyBlend().toStdString(),
        NahdXml::xmlKeyColor().toStdString(),
        NahdXml::xmlKeyStereoOffset().toStdString(),
        NahdXml::xmlKeyDrive().toStdString(),
        modFxKey(NahdXml::xmlKeyMix()),
        modFxKey(NahdXml::xmlKeyRate()),
        NahdXml::xmlKeyDelayMix().toStdString(),
        reverbKey(NahdXml::xmlKeyShimmer()),
        reverbKey(NahdXml::xmlKeyMix()),
        NahdXml::xmlKeyLpfCutoff().toStdString(),
        NahdXml::xmlKeyHpfCutoff().toStdString()
    };
}

std::vector<std::string> SpaceFxDevice::modulationWheelTargets() const
{
    return { NahdXml::xmlKeyCutoff().toStdString() };
}

} // namespace noteahead
