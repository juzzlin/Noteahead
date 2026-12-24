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

#include "sampler_device.hpp"

#include <QtGlobal>

#include <sndfile.h>

#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/constants/song_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/utils.hpp"
#include "../../../common/xml/project_reader.hpp"
#include "../../../common/xml/project_writer.hpp"
#include "../../../infra/audio/backend/audio_file_reader.hpp"
#include "../../../infra/audio/backend/sndfile_reader.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "sampler_keys.hpp"

#include "../../../contrib/SimpleLogger/src/simple_logger.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <iomanip>
#include <stdexcept>
#include <string_view>

#include <QDir>
#include <QFileInfo>
#include <QVariant>

namespace noteahead {

static const auto TAG = "SamplerDevice";

namespace {

//! Seconds each envelope segment takes at the given knob position.
//!
//! Attack starts at nothing, so a pad that never touches it triggers at full level on its first frame
//! the way it always has. The other two bottom out at the de-click fade the pads used to apply on
//! note-off, which is the shortest release worth having.
constexpr double MinEnvelopeSeconds { 0.005 };
constexpr double MaxEnvelopeSeconds { 10.0 };

//! How long a choked voice takes to fall silent. Long enough not to click, short enough that the pad
//! taking over is not audibly sharing the bar with the one it cut.
constexpr double ChokeFadeSeconds { 0.005 };

//! Range of the coarse tuning knob, in whole semitones either way.
constexpr int TuneSemitoneRange { 24 };
//! Range of the fine tuning knob, in cents either way.
constexpr double DetuneCentRange { 100.0 };

} // namespace

SamplerDevice::Sample::Sample()
{
    addParameter(Parameter { Constants::NahdXml::xmlKeyPan().toStdString(), 0.5f, -10000, 10000, 0, 100 });
    addParameter(Device::faderParameter());
    volume = Constants::faderUnityPosition();
    addParameter(Parameter { Constants::NahdXml::xmlKeyCutoff().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyStartOffset().toStdString(), 0.0f, 0, 60000, 0, 1 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyEndOffset().toStdString(), 0.0f, 0, 60000, 0, 1 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyTune().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDetune().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    // Renamed when the curve was made continuous down to zero; a pad saved under the old names keeps
    // its time, converted from the old curve onto the new one. See envelopePositionFromLegacy().
    addParameter(Parameter { Constants::NahdXml::xmlKeyAttackTime().toStdString(), 0.0f, 0, 10000, 0, 100, Parameter::Type::Continuous, { Constants::NahdXml::xmlKeyAttack().toStdString() }, &SamplerDevice::envelopePositionFromLegacy });
    addParameter(Parameter { Constants::NahdXml::xmlKeyHoldTime().toStdString(), 0.0f, 0, 10000, 0, 100, Parameter::Type::Continuous, { Constants::NahdXml::xmlKeyHold().toStdString() }, &SamplerDevice::envelopePositionFromLegacy });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDecay().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeySustain().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyReleaseTime().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyAmpCurve().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyReverse().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyNormalize().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLoop().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyMono().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLoopStart().toStdString(), 0.0f, 0, 60000, 0, 1 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyChokeGroup().toStdString(), 0.0f, 0, maxChokeGroup, 0, 1, Parameter::Type::Discrete });

    sends.resize(Constants::effectRackSize(), 0.0f);

    // The readouts the pad dialog shows, so that a parameter automation on a pad speaks in the same
    // units as its knobs
    using Display = ParameterDisplay;
    namespace C = Constants::NahdXml;
    const auto describe = [this](const QString & key, Display display) {
        setParameterDisplay(key.toStdString(), std::move(display));
    };
    describe(C::xmlKeyPan(), { .mapping = Display::Mapping::Pan, .unit = "%", .min = -100.0, .max = 100.0, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Pan") });
    describe(C::xmlKeyFader(), { .mapping = Display::Mapping::Fader, .unit = "dB", .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Fader") });
    // LowPassFilter and HighPassFilter, whose travel starts at 0 Hz
    describe(C::xmlKeyCutoff(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = 0.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LPF Cutoff") });
    describe(C::xmlKeyHpfCutoff(), { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = 0.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "HPF Cutoff") });
    describe(C::xmlKeyTune(), { .mapping = Display::Mapping::Bipolar, .unit = "st", .min = -TuneSemitoneRange, .max = TuneSemitoneRange, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Tune") });
    describe(C::xmlKeyDetune(), { .mapping = Display::Mapping::Bipolar, .unit = "ct", .min = -DetuneCentRange, .max = DetuneCentRange, .rest = Display::Rest::Centre, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Fine Tune") });
    describe(C::xmlKeyAttackTime(), { .mapping = Display::Mapping::ExponentialFromZero, .unit = "s", .min = MinEnvelopeSeconds, .max = MaxEnvelopeSeconds, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Attack") });
    describe(C::xmlKeyHoldTime(), { .mapping = Display::Mapping::ExponentialFromZero, .unit = "s", .min = MinEnvelopeSeconds, .max = MaxEnvelopeSeconds, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Hold") });
    describe(C::xmlKeyDecay(), { .mapping = Display::Mapping::Exponential, .unit = "s", .min = MinEnvelopeSeconds, .max = MaxEnvelopeSeconds, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Decay") });
    describe(C::xmlKeySustain(), { .unit = "%", .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Sustain") });
    describe(C::xmlKeyReleaseTime(), { .mapping = Display::Mapping::Exponential, .unit = "s", .min = MinEnvelopeSeconds, .max = MaxEnvelopeSeconds, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Release") });
}

double SamplerDevice::attackSeconds(float attack)
{
    // Zero is an instant start, and the curve rises from there without a step: the old one jumped
    // from nothing to its 5 ms minimum on the first nudge of the knob, which the readout hid by
    // calling the bottom 5 ms too.
    return ParameterMapper::mapExponentialFromZero(static_cast<double>(attack), MinEnvelopeSeconds, MaxEnvelopeSeconds);
}

double SamplerDevice::holdSeconds(float hold)
{
    // Zero is no hold at all, and the curve rises from there the same way the attack's does.
    return ParameterMapper::mapExponentialFromZero(static_cast<double>(hold), MinEnvelopeSeconds, MaxEnvelopeSeconds);
}

float SamplerDevice::envelopePositionFromLegacy(float legacyPosition)
{
    // The old curve: nothing at the bottom, then exponential over 5 ms .. 10 s. Through seconds and
    // back onto the new curve, so the pad keeps the time it was saved with.
    if (legacyPosition <= 0.0f) {
        return 0.0f;
    }
    const double seconds = ParameterMapper::mapExponential(static_cast<double>(legacyPosition), MinEnvelopeSeconds, MaxEnvelopeSeconds);
    return static_cast<float>(ParameterMapper::unmapExponentialFromZero(seconds, MinEnvelopeSeconds, MaxEnvelopeSeconds));
}

double SamplerDevice::decaySeconds(float decay)
{
    return ParameterMapper::mapExponential(static_cast<double>(decay), MinEnvelopeSeconds, MaxEnvelopeSeconds);
}

double SamplerDevice::releaseSeconds(float release)
{
    return ParameterMapper::mapExponential(static_cast<double>(release), MinEnvelopeSeconds, MaxEnvelopeSeconds);
}

int SamplerDevice::tuneSemitones(float tune)
{
    return static_cast<int>(std::lround((static_cast<double>(tune) - 0.5) * 2.0 * TuneSemitoneRange));
}

double SamplerDevice::detuneCents(float detune)
{
    return (static_cast<double>(detune) - 0.5) * 2.0 * DetuneCentRange;
}

double SamplerDevice::tuneRatio(const Sample & sample)
{
    const double semitones = static_cast<double>(tuneSemitones(sample.tune)) + detuneCents(sample.detune) / 100.0;
    return std::pow(2.0, semitones / 12.0);
}

std::optional<SamplerDevice::PlayRange> SamplerDevice::playRange(const Sample & sample)
{
    if (!sample.data || sample.channels <= 0 || sample.sampleRate <= 0) {
        return std::nullopt;
    }

    const size_t totalFrames = sample.data->size() / static_cast<size_t>(sample.channels);
    if (totalFrames < 2) {
        return std::nullopt;
    }

    const double lastFrame = static_cast<double>(totalFrames - 1);
    const double rate = static_cast<double>(sample.sampleRate);

    // Both offsets are trims counted in from their own end of the waveform, so either one at zero
    // takes nothing off. A reversed pad is heard back to front, which means the start offset cuts into
    // the tail of the file and the end offset into its head: the two simply swap ends.
    const double startTrim = std::clamp(sample.startOffset * rate, 0.0, lastFrame);
    const double endTrim = std::clamp(sample.endOffset * rate, 0.0, lastFrame);
    double first = sample.reverse ? endTrim : startTrim;
    double last = lastFrame - (sample.reverse ? startTrim : endTrim);

    // A loop wraps on whole frames. The offsets are kept as normalised floats, which lands them up to
    // a fraction of a frame either side of where they were dialled in -- enough for the seam check to
    // miss and let the loop read the frame past its own end on every wrap.
    if (sample.loop) {
        first = std::floor(first);
        last = std::floor(last);
    }

    // A range that ends where it starts, or before it, has nothing to play.
    if (last <= first) {
        return std::nullopt;
    }

    // The loop point is counted in from the end the pad starts playing from, which is the far end of
    // the range when it plays reversed. Keeping at least a frame of loop leaves a pad whose loop point
    // sits on the very end of its range something to repeat instead of falling silent on the first wrap.
    double loopFirst = first;
    double loopLast = last;
    if (sample.loop && sample.loopStart > 0.0) {
        const double loopTrim = std::floor(std::clamp(sample.loopStart * rate, 0.0, last - first - 1.0));
        if (sample.reverse) {
            loopLast = last - loopTrim;
        } else {
            loopFirst = first + loopTrim;
        }
    }

    return PlayRange { first, last, loopFirst, loopLast };
}

void SamplerDevice::updateVoiceEnvelope(Voice & voice)
{
    if (!voice.sample) {
        return;
    }
    voice.ampEg.setAttackTime(attackSeconds(voice.sample->attack));
    voice.ampEg.setHoldTime(holdSeconds(voice.sample->hold));
    voice.ampEg.setDecayTime(decaySeconds(voice.sample->decay));
    voice.ampEg.setSustainLevel(static_cast<double>(voice.sample->sustain));
    voice.ampEg.setReleaseTime(releaseSeconds(voice.sample->release));
    voice.ampEg.setCurve(static_cast<double>(voice.sample->curve));
}

void SamplerDevice::wrapPosition(Voice & voice, const PlayRange & range)
{
    // The loop is half-open. The frame at the far end is where the loop comes back round to, not
    // material the loop plays, so the length is the plain distance between the two ends and a position
    // that reaches the end has already wrapped.
    //
    // The wrap is triggered by the range and lands inside the loop, which is what lets a pad whose loop
    // point sits inside its range play the head once and then repeat only the tail.
    //
    // fmod rather than a subtraction: a pad tuned two octaves up steps four frames at a time, and a
    // short loop can be jumped clean over.
    const double length = range.loopLast - range.loopFirst;
    if (length <= 0.0) {
        return;
    }
    // Which end the voice can run off is decided by the direction it plays in, not by where it
    // happens to be. A reversed voice starts on the far end of its range, and testing that end would
    // read it as having already run past it and wrap it away before it has played a single frame.
    if (voice.sample->reverse) {
        if (voice.position < range.first) {
            voice.position = range.loopLast - std::fmod(range.loopLast - voice.position, length);
        }
    } else if (voice.position >= range.last) {
        voice.position = range.loopFirst + std::fmod(voice.position - range.loopFirst, length);
    }
}

void SamplerDevice::chokeVoicesOf(const Sample & trigger)
{
    if (trigger.chokeGroup <= 0) {
        return;
    }
    for (auto && voice : m_voices) {
        if (voice.active && voice.sample && voice.sample != &trigger && voice.sample->chokeGroup == trigger.chokeGroup) {
            voice.choking = true;
        }
    }
}

SamplerDevice::SamplerDevice(std::string name, AudioFileReaderU audioFileReader)
  : m_name { std::move(name) }
  , m_audioFileReader { audioFileReader ? std::move(audioFileReader) : std::make_unique<SndFileReader>() }
{
    // 12 dB/oct, which is what the sampler's filters have always been. A project that never touches
    // these carries the values it has always had and sounds as it always did. One pair for the
    // device rather than one per pad: the pads are one instrument and are filtered as one.
    //
    // One slope was shared by both filters when this was added. That name is kept as a legacy name
    // on the low pass, which is the filter it was really being used for.
    addParameter(Parameter { Constants::NahdXml::xmlKeyLpfSlope().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete, { Constants::NahdXml::xmlKeyFilterSlope().toStdString() } });
    addParameter(Parameter { Constants::NahdXml::xmlKeyHpfSlope().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyChannelMode().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyChromaticMode().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    // On by default: a project that carries its samples survives being moved, mailed or opened
    // through a symlinked path, and none of those are things the person saving it thinks about.
    // Projects saved with it off keep it off -- the setting is written into every project file.
    addParameter(Parameter { Constants::NahdXml::xmlKeyEmbedWaveData().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });

    m_voices.resize(m_maxVoices);
    for (auto && sample : m_samples) {
        sample = nullptr;
    }

    SamplerDevice::syncParameters();
}

SamplerDevice::~SamplerDevice() = default;

SamplerDevice::Voice::Voice()
{
    lpf = std::make_shared<LowPassFilter>();
    hpf = std::make_shared<HighPassFilter>();
    lpfStage2 = std::make_shared<LowPassFilter>();
    hpfStage2 = std::make_shared<HighPassFilter>();
    volumeEffect = std::make_shared<Volume>();
    panningEffect = std::make_shared<Panning>();
    effects = { lpf, lpfStage2, hpf, hpfStage2, volumeEffect, panningEffect };
}

void SamplerDevice::updateVoiceEffects(Voice & voice)
{
    const float sPan = (voice.sample->pan * 2.0f) - 1.0f;
    const float mPan = (voice.pan * 2.0f) - 1.0f;
    const float combinedPan = (std::clamp(sPan + mPan, -1.0f, 1.0f) + 1.0f) / 2.0f;
    voice.panningEffect->setPan(combinedPan);

    // The normalise gain multiplies with the fader rather than replacing it: normalising brings
    // every pad to a common reference, and the fader is still where the balance is set.
    const float combinedVolume = static_cast<float>(ParameterMapper::mapFader(voice.sample->volume)) * voice.velocity * voice.sample->normalizeGain;
    voice.volumeEffect->setVolume(combinedVolume);

    const auto [lpfCutoff, hpfCutoff] = filterCutoffs(*voice.sample, voice.cutoff, voice.hpfCutoff);
    voice.lpf->setCutoff(lpfCutoff);
    voice.hpf->setCutoff(hpfCutoff);
    // Parked at the end of its range a filter passes the signal through, so this is what turns a
    // second stage off rather than taking it out of the chain.
    voice.lpfStage2->setCutoff(static_cast<int>(m_lpfSlope) == 1 ? lpfCutoff : 1.0f);
    voice.hpfStage2->setCutoff(static_cast<int>(m_hpfSlope) == 1 ? hpfCutoff : 0.0f);
}

std::pair<float, float> SamplerDevice::filterCutoffs(const Sample & sample, float globalCutoff, float globalHpfCutoff)
{
    return { std::clamp(sample.cutoff + (globalCutoff - 1.0f), 0.0f, 1.0f), std::clamp(sample.hpfCutoff + globalHpfCutoff, 0.0f, 1.0f) };
}

std::string SamplerDevice::name() const
{
    return m_name;
}

std::string SamplerDevice::category() const
{
    return Constants::NahdXml::xmlValueSamplers().toStdString();
}

std::string SamplerDevice::typeName() const
{
    return Constants::samplerDeviceName().toStdString();
}

std::string SamplerDevice::typeIdString()
{
    return "9dda4ff6-471b-11f1-9324-c701bfaf8258";
}

std::string SamplerDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> SamplerDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    std::vector<MidiCcController> list {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::SoundController5), "LPF" },
        { static_cast<uint8_t>(Controller::GeneralPurpose6), "HPF" }
    };

    // Pads are named by index rather than by note, because the index is what stays put when chromatic
    // mode remaps the notes. The note rides along separately for the presentation layer to name.
    for (int pad { 0 }; pad < padCount; pad++) {
        const int note = noteForPad(pad);
        // Chromatic mode runs the topmost pads past the end of the keyboard: those address nothing
        const std::optional<uint8_t> groupNote = note < static_cast<int>(maxSamples)
          ? std::optional<uint8_t> { static_cast<uint8_t>(note) }
          : std::nullopt;
        const auto padController = [pad, groupNote](int number, const std::string & parameterName, int maxValue = 127) {
            return MidiCcController { static_cast<uint8_t>(number), std::format("Pad {} {}", pad + 1, parameterName), 0, maxValue, groupNote };
        };
        list.push_back(padController(padPanCcStart + pad, "Pan"));
        // The pad fader reaches past unity just like the device-wide one, so it needs the same range.
        list.push_back(padController(padVolumeCcStart + pad, "Volume", Constants::faderMaxMidiCcValue()));
        list.push_back(padController(padCutoffCcStart + pad, "LPF"));
        list.push_back(padController(padHpfCutoffCcStart + pad, "HPF"));
    }

    list.push_back({ static_cast<uint8_t>(Controller::ModulationWheelMSB), "Mod Wheel" });
    return list;
}

std::array<int, static_cast<size_t>(SamplerDevice::padCount)> SamplerDevice::defaultChromaticPadNotes()
{
    std::array<int, static_cast<size_t>(padCount)> notes {};
    for (size_t pad = 0; pad < notes.size(); pad++) {
        notes.at(pad) = static_cast<int>(pad) * 12; // One pad per octave, rooted on its C.
    }
    return notes;
}

int SamplerDevice::noteForPad(int padIndex) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (padIndex < 0 || padIndex >= padCount) {
        return 0;
    }
    if (m_chromaticMode) {
        return m_chromaticPadNotes.at(static_cast<size_t>(padIndex));
    }
    return padStartNote + padIndex;
}

bool SamplerDevice::setPadNote(int padIndex, int note)
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (!m_chromaticMode || padIndex < 0 || padIndex >= padCount) {
            return false;
        }
        if (note < 0 || note >= static_cast<int>(maxSamples)) {
            return false;
        }
        const auto from = m_chromaticPadNotes.at(static_cast<size_t>(padIndex));
        if (from == note) {
            return false;
        }
        // Another pad already sits there. Moving onto it would either overwrite its audio or leave
        // two pads on one note with one of them unreachable, so the move is refused instead.
        for (size_t other = 0; other < m_chromaticPadNotes.size(); other++) {
            if (other != static_cast<size_t>(padIndex) && m_chromaticPadNotes.at(other) == note) {
                return false;
            }
        }

        // The audio travels with the pad: a sample lives at the note it sounds, which is what makes
        // the covering search below able to pitch from it.
        if (from >= 0 && from < static_cast<int>(maxSamples)) {
            auto & source = m_samples.at(static_cast<size_t>(from));
            if (source) {
                stopVoicesUsing(source.get());
                m_samples.at(static_cast<size_t>(note)) = std::move(source);
            }
        }
        m_chromaticPadNotes.at(static_cast<size_t>(padIndex)) = note;
    }

    emit dataChanged();
    return true;
}

std::optional<SamplerDevice::PadCcTarget> SamplerDevice::padCcTarget(uint8_t controller, uint8_t value) const
{
    const auto inBlock = [controller](uint8_t start) {
        return controller >= start && controller < start + padCount;
    };

    const float mapped = static_cast<float>(value) / 127.0f;

    if (inBlock(padPanCcStart)) {
        return PadCcTarget { controller - padPanCcStart, Constants::NahdXml::xmlKeyPan().toStdString(), mapped };
    }
    if (inBlock(padVolumeCcStart)) {
        return PadCcTarget { controller - padVolumeCcStart, Constants::NahdXml::xmlKeyFader().toStdString(), faderPositionFromMidiCc(value) };
    }
    if (inBlock(padCutoffCcStart)) {
        return PadCcTarget { controller - padCutoffCcStart, Constants::NahdXml::xmlKeyCutoff().toStdString(), mapped };
    }
    if (inBlock(padHpfCutoffCcStart)) {
        return PadCcTarget { controller - padHpfCutoffCcStart, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), mapped };
    }

    return std::nullopt;
}

std::string SamplerDevice::padAutomationKey(uint8_t note, const std::string & key)
{
    return Constants::NahdXml::xmlKeyPadParameterPrefix().toStdString() + std::to_string(note) + "/" + key;
}

std::optional<std::pair<uint8_t, std::string>> SamplerDevice::parsePadAutomationKey(const std::string & key)
{
    const auto prefix = Constants::NahdXml::xmlKeyPadParameterPrefix().toStdString();
    const auto slash = key.find('/');
    if (!key.starts_with(prefix) || slash == std::string::npos || slash == prefix.size()) {
        return {};
    }
    int note = 0;
    const auto digits = std::string_view { key }.substr(prefix.size(), slash - prefix.size());
    if (const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), note); error != std::errc {} || end != digits.data() + digits.size() || note < 0 || note >= static_cast<int>(maxSamples)) {
        return {};
    }
    return std::pair { static_cast<uint8_t>(note), key.substr(slash + 1) };
}

Device::AutomatableParameterList SamplerDevice::automatableParameters() const
{
    auto list = Device::automatableParameters();
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (size_t note = 0; note < maxSamples; note++) {
        const auto & sample = m_samples.at(note);
        if (!sample) {
            continue;
        }
        const auto name = QFileInfo { QString::fromStdString(sample->filePath) }.fileName().toStdString();
        for (auto && [key, parameter] : sample->parameters()) {
            if (parameter.type() == Parameter::Type::Continuous && parameter.display()) {
                list.push_back({ padAutomationKey(static_cast<uint8_t>(note), key), parameter, static_cast<uint8_t>(note), name });
            }
        }
    }
    return list;
}

bool SamplerDevice::applyParameterAutomation(const std::string & key, ParameterAutomation::Mode mode, double value)
{
    const auto pad = parsePadAutomationKey(key);
    if (!pad) {
        return Device::applyParameterAutomation(key, mode, value);
    }
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        const auto & sample = m_samples.at(pad->first);
        if (!sample) {
            return false;
        }
        const auto parameter = sample->parameter(pad->second);
        if (!parameter || parameter->get().type() != Parameter::Type::Continuous) {
            return false;
        }
        if (const auto effective = ParameterAutomation::effectiveValue(mode, value, parameter->get()); mode == ParameterAutomation::Mode::Relative) {
            parameter->get().setRelativeAutomationValue(effective);
        } else {
            parameter->get().setAutomationValue(effective);
        }
        syncSampleFields(*sample);
        // What the voices already sounding take from the pad as it plays; an envelope time is read
        // when a note starts, so the next one picks it up
        for (auto && voice : m_voices) {
            if (voice.active && voice.sample == sample.get()) {
                updateVoiceEffects(voice);
            }
        }
    }
    // Not signalled, as in Device::applyParameterAutomation()
    return true;
}

void SamplerDevice::applyModulationWheelToPads(uint8_t value)
{
    const auto source = modulationWheelSource();
    for (auto && sample : m_samples) {
        if (!sample) {
            continue;
        }
        if (const auto cutoff = sample->parameter(Constants::NahdXml::xmlKeyCutoff().toStdString()); cutoff) {
            if (value == 0) {
                cutoff->get().clearModulation(source);
            } else {
                cutoff->get().setModulatedValue(source, modulationWheelValue(cutoff->get().unmodulatedValue(), value));
            }
            syncSampleFields(*sample);
        }
    }
    for (auto && voice : m_voices) {
        if (voice.active) {
            updateVoiceEffects(voice);
        }
    }
}

bool SamplerDevice::applyParameterModulation(const std::string & key, ModulationSourceId sourceId, ParameterModulation::Mode mode, double source, double depth)
{
    const auto pad = parsePadAutomationKey(key);
    if (!pad) {
        return Device::applyParameterModulation(key, sourceId, mode, source, depth);
    }
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    const auto & sample = m_samples.at(pad->first);
    if (!sample) {
        return false;
    }
    const auto parameter = sample->parameter(pad->second);
    if (!parameter || parameter->get().type() != Parameter::Type::Continuous) {
        return false;
    }
    if (!parameter->get().setModulatedValue(sourceId, ParameterModulation::modulatedValue(mode, source, depth, parameter->get()))) {
        return false;
    }
    syncSampleFields(*sample);
    for (auto && voice : m_voices) {
        if (voice.active && voice.sample == sample.get()) {
            updateVoiceEffects(voice);
        }
    }
    return true;
}

void SamplerDevice::clearParameterModulation(const std::string & key, ModulationSourceId sourceId)
{
    const auto pad = parsePadAutomationKey(key);
    if (!pad) {
        Device::clearParameterModulation(key, sourceId);
        return;
    }
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (const auto & sample = m_samples.at(pad->first); sample) {
        if (const auto parameter = sample->parameter(pad->second); parameter && parameter->get().isModulated()) {
            parameter->get().clearModulation(sourceId);
            syncSampleFields(*sample);
            for (auto && voice : m_voices) {
                if (voice.active && voice.sample == sample.get()) {
                    updateVoiceEffects(voice);
                }
            }
        }
    }
}

bool SamplerDevice::updatePadParameter(int note, const std::string & parameterName, float value)
{
    if (note < 0 || note >= static_cast<int>(maxSamples) || !m_samples.at(static_cast<size_t>(note))) {
        return false;
    }

    auto & sample = *m_samples.at(static_cast<size_t>(note));

    if (parameterName == Constants::NahdXml::xmlKeyPan().toStdString()) {
        sample.pan = value;
    } else if (parameterName == Constants::NahdXml::xmlKeyFader().toStdString()) {
        sample.volume = value;
    } else if (parameterName == Constants::NahdXml::xmlKeyCutoff().toStdString()) {
        sample.cutoff = value;
    } else if (parameterName == Constants::NahdXml::xmlKeyHpfCutoff().toStdString()) {
        sample.hpfCutoff = value;
    } else {
        return false;
    }

    // MIDI CC only: the pad dialog writes its parameters straight, so this never authors a value.
    if (auto p = sample.parameter(parameterName); p) {
        p->get().setAutomationValue(value);
    }

    // Only the pad's own value changed. updateVoiceEffects() combines it with the device-wide pan and
    // cutoff held in the voice, which have to be left as they are or the pad value lands twice.
    for (auto && voice : m_voices) {
        if (voice.active && voice.sample == &sample) {
            updateVoiceEffects(voice);
        }
    }

    return true;
}

bool SamplerDevice::supportsOctave() const
{
    return false;
}

std::optional<std::string> SamplerDevice::noteSoundName(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note < maxSamples) {
        if (const auto & sample = m_samples.at(note); sample && !sample->filePath.empty()) {
            return QFileInfo { QString::fromStdString(sample->filePath) }.completeBaseName().toStdString();
        }
    }
    return {};
}

void SamplerDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };

    if (note >= maxSamples) {
        return;
    }

    // In chromatic mode the note is pitched from the covering octave-root sample; otherwise each note plays
    // its own dedicated sample (drum style).
    Sample * sample = nullptr;
    double pitchRatio = 1.0;
    if (m_chromaticMode) {
        uint8_t rootNote = 0;
        sample = const_cast<Sample *>(coveringSample(note, rootNote));
        if (sample) {
            pitchRatio = std::pow(2.0, (static_cast<double>(note) - static_cast<double>(rootNote)) / 12.0);
        }
    } else if (m_samples.at(note)) {
        sample = m_samples.at(note).get();
    }

    if (!sample) {
        return;
    }

    // A note is monophonic, so retriggering it takes the sounding voice off it. Dropping that voice
    // where it stands is a step from wherever its waveform was to nothing, which clicks on anything
    // that has not already decayed away -- a bass line repeating a note every couple of lines does
    // it on every note. It rides the choke fade out instead, and the new voice takes a slot of its
    // own; the pool is deep enough that the few milliseconds of overlap cost nothing.
    for (auto && voice : m_voices) {
        if (voice.active && voice.note == note) {
            voice.choking = true;
        }
    }

    // A pad trimmed down to nothing, or too short to interpolate across, has nothing to trigger.
    const auto range = playRange(*sample);
    if (!range) {
        return;
    }

    chokeVoicesOf(*sample);

    // A free slot if there is one, and otherwise the voice furthest through a choke fade. The
    // fallback is what keeps a fast fill intact: the retrigger above has just put this note's own
    // voice into a fade, so on a full pool there is always a candidate here, and taking it back is
    // exactly what the old hard cut did -- only now as the last resort rather than the first move.
    // Without it a hit on a busy pool is dropped and takes the note it was replacing with it.
    Voice * target = nullptr;
    for (auto && candidate : m_voices) {
        if (!candidate.active) {
            target = &candidate;
            break;
        }
        if (candidate.choking && (!target || candidate.chokeGain < target->chokeGain)) {
            target = &candidate;
        }
    }
    if (!target) {
        return;
    }

    auto & voice = *target;
    voice.note = note;
    voice.sample = sample;
    voice.pitchRatio = pitchRatio;
    // Reverse plays the same range, from the far end of it.
    voice.position = sample->reverse ? range->last : range->first;
    voice.velocity = static_cast<float>(velocity) / 127.0f;
    voice.pan = panInternal();
    voice.cutoff = m_globalCutoff;
    voice.hpfCutoff = m_globalHpfCutoff;
    for (auto && effect : voice.effects) {
        effect->reset();
    }

    updateVoiceEffects(voice);

    voice.ampEg.setSampleRate(static_cast<double>(sampleRate()));
    voice.ampEg.reset();
    updateVoiceEnvelope(voice);
    voice.ampEg.trigger();

    voice.choking = false;
    voice.chokeGain = 1.0f;
    voice.active = true;
}

void SamplerDevice::processDeviceMidiNoteOff(uint8_t note)
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        if (voice.active && voice.note == note) {
            voice.ampEg.release();
        }
    }
}

void SamplerDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t channel)
{
    using namespace MidiCcMapping;

    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };

        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
            applyModulationWheelToPads(0);
        } else if (controller == static_cast<uint8_t>(Controller::ModulationWheelMSB)) {
            // The filter is the pads' own, out of Device's reach, so the wheel is applied here
            applyModulationWheelToPads(value);
        } else if (const auto target = padCcTarget(controller, value); target) {
            // The per-pad CC blocks are disjoint from every controller the modes below read, so they
            // address a pad the same way whether or not channel mode is on.
            changed |= updatePadParameter(noteForPad(target->padIndex), target->parameterName, target->value);
        } else if (m_channelMode) {
            // channel is 0-indexed (0-15). Unlike the per-pad CCs above this keeps the drum layout even
            // in chromatic mode, which is how the mode has always addressed its pads.
            const int note = padStartNote + channel;
            const float val = static_cast<float>(value) / 127.0f;
            if (controller == static_cast<uint8_t>(Controller::PanMSB)) { // Panning
                changed |= updatePadParameter(note, Constants::NahdXml::xmlKeyPan().toStdString(), val);
            } else if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) { // Volume
                changed |= updatePadParameter(note, Constants::NahdXml::xmlKeyFader().toStdString(), faderPositionFromMidiCc(value));
            } else if (controller == static_cast<uint8_t>(Controller::SoundController5)) { // Cutoff (LPF)
                changed |= updatePadParameter(note, Constants::NahdXml::xmlKeyCutoff().toStdString(), val);
            } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose6)) { // General Purpose 6 (HPF)
                changed |= updatePadParameter(note, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), val);
            }
        } else {
            if (controller == static_cast<uint8_t>(Controller::PanMSB)) { // Panning
                changed |= updatePanParameter(static_cast<float>(value) / 127.0f, false);
                // Update all active voices' pan
                for (auto && voice : m_voices) {
                    if (voice.active) {
                        voice.pan = panInternal();
                        updateVoiceEffects(voice);
                    }
                }
            } else if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) { // Volume
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
                // Update all active voices' volume
                for (auto && voice : m_voices) {
                    if (voice.active) {
                        updateVoiceEffects(voice);
                    }
                }
            } else if (controller == static_cast<uint8_t>(Controller::SoundController5)) { // Cutoff (LPF)
                m_globalCutoff = static_cast<float>(value) / 127.0f;
                // Update all active voices' cutoff
                for (auto && voice : m_voices) {
                    if (voice.active) {
                        voice.cutoff = m_globalCutoff;
                        updateVoiceEffects(voice);
                    }
                }
            } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose6)) { // General Purpose 6 (HPF)
                m_globalHpfCutoff = static_cast<float>(value) / 127.0f;
                // Update all active voices' hpfCutoff
                for (auto && voice : m_voices) {
                    if (voice.active) {
                        voice.hpfCutoff = m_globalHpfCutoff;
                        updateVoiceEffects(voice);
                    }
                }
            }
        }
    }

    if (changed) {
        emit parametersChanged();
    }
}

void SamplerDevice::processMidiAllNotesOff()
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        for (auto && voice : m_voices) {
            voice.active = false;
        }

        clearAutomationInternal();
    }

    // Transport traffic, not an edit: this runs on every stop, so routing it through dataChanged()
    // marked the project modified just for playing it.
    emit parametersChanged();
}

void SamplerDevice::processAudio(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    const uint32_t bufferSize = context.frameCount * 2;

    // Reuse the member scratch buffer instead of allocating on every audio callback.
    if (m_mixBuffer.size() < bufferSize) {
        m_mixBuffer.resize(bufferSize);
    }
    std::fill(m_mixBuffer.begin(), m_mixBuffer.begin() + bufferSize, 0.0);
    std::vector<double> & buffer = m_mixBuffer;

    // Per-pad sub-mix buffers for samples carrying a non-empty insert rack. Voices are grouped by their
    // Sample so a single stateful rack instance processes the summed signal of that pad (correct also in
    // chromatic mode, where several notes share one covering sample). m_padBuffers is a reusable pool;
    // only the first padCount entries are used this callback, so no allocation happens after warmup.
    size_t padCount = 0;
    const auto padBufferFor = [&](Sample * sample) -> std::vector<double> & {
        for (size_t k = 0; k < padCount; k++) {
            if (m_padBuffers[k].first == sample) {
                return m_padBuffers[k].second;
            }
        }
        if (padCount >= m_padBuffers.size()) {
            m_padBuffers.emplace_back(nullptr, std::vector<double>(bufferSize, 0.0));
        }
        auto & slot = m_padBuffers[padCount++];
        slot.first = sample;
        if (slot.second.size() < bufferSize) {
            slot.second.resize(bufferSize);
        }
        std::fill(slot.second.begin(), slot.second.begin() + bufferSize, 0.0);
        return slot.second;
    };

    const double gain = static_cast<double>(linearGainInternal());

    for (auto && voice : m_voices) {
        if (!voice.active || !voice.sample || !voice.sample->data) {
            continue;
        }

        // Read afresh every callback rather than latched at note-on, so trimming or tuning a pad in the
        // dialog is audible on the note that is already sounding.
        const auto range = playRange(*voice.sample);
        if (!range) {
            voice.active = false;
            continue;
        }

        for (auto && effect : voice.effects) {
            effect->ensureSampleRate(context.sampleRate);
        }

        voice.ampEg.setSampleRate(context.sampleRate);
        updateVoiceEnvelope(voice);

        // Rack pads accumulate dry (unity gain) into their own buffer; device gain is applied when the
        // processed pad buffer is folded into the main output. Rack-less pads take the direct fast path.
        //
        // A pad that sends somewhere needs the same sub-mix even with an empty rack: its send is a tap
        // on the pad alone, and there is nothing to tap once it has been summed with everything else.
        const bool hasRack = voice.sample->effectRack && voice.sample->effectRack->hasEffects();
        const bool needsSubMix = hasRack || hasAnySend(*voice.sample);
        std::vector<double> & target = needsSubMix ? padBufferFor(voice.sample) : buffer;
        const double voiceGain = needsSubMix ? 1.0 : gain;

        const auto & sampleData { *voice.sample->data };
        const int channels = voice.sample->channels;
        const size_t lastFrame = sampleData.size() / static_cast<size_t>(channels) - 1;
        const double rateScale = static_cast<double>(voice.sample->sampleRate) / static_cast<double>(context.sampleRate);
        const double pitchScale = rateScale * voice.pitchRatio * tuneRatio(*voice.sample)
          * (voice.sample->reverse ? -1.0 : 1.0);
        const bool loops = voice.sample->loop;
        // A one-channel file is already mono, so only a stereo pad has anything to fold. Hoisted out
        // of the frame loop because it cannot change while the voice renders.
        const bool foldToMono = voice.sample->mono && channels == 2;
        const float chokeStep = static_cast<float>(1.0 / (ChokeFadeSeconds * context.sampleRate));

        for (uint32_t i = 0; i < context.frameCount; i++) {
            // Wrapped before the frame is read rather than after it is stepped, so that a loop pulled
            // shorter while it is sounding takes the voice with it instead of running it off the end.
            if (loops) {
                wrapPosition(voice, *range);
            }

            const double currentPos = voice.position;

            if (currentPos < range->first || currentPos > range->last) {
                voice.active = false;
                break;
            }

            const size_t index = static_cast<size_t>(currentPos);
            const float fract = static_cast<float>(currentPos - index);
            // A loop interpolates its last frame towards the frame it wraps round to, not towards the
            // one that follows it in the file: reading across the seam is what makes a loop buzz at its
            // own rate. Without a loop the final frame has no successor and interpolates towards itself.
            const size_t next = (loops && static_cast<double>(index + 1) >= range->last)
              ? static_cast<size_t>(range->loopFirst)
              : std::min(index + 1, lastFrame);

            double left = 0.0;
            double right = 0.0;

            if (channels == 1) {
                const double s0 = static_cast<double>(sampleData.at(index));
                const double s1 = static_cast<double>(sampleData.at(next));
                left = right = s0 + (s1 - s0) * fract;
            } else if (channels == 2) {
                const double l0 = static_cast<double>(sampleData.at(index * 2));
                const double l1 = static_cast<double>(sampleData.at(next * 2));
                const double r0 = static_cast<double>(sampleData.at(index * 2 + 1));
                const double r1 = static_cast<double>(sampleData.at(next * 2 + 1));
                left = l0 + (l1 - l0) * fract;
                right = r0 + (r1 - r0) * fract;
            }

            // Before the effects, because the pad's pan is one of them: folding here is what lets a
            // stereo pad be placed at a point in the image instead of keeping the width it was
            // recorded with. Averaged rather than summed, so correlated material does not gain 6 dB.
            if (foldToMono) {
                left = right = (left + right) * 0.5;
            }

            for (auto && effect : voice.effects) {
                effect->process(left, right);
            }

            const double envelope = voice.ampEg.nextSample();
            left *= envelope;
            right *= envelope;

            if (voice.choking) {
                left *= static_cast<double>(voice.chokeGain);
                right *= static_cast<double>(voice.chokeGain);
                voice.chokeGain -= chokeStep;
            }

            target[i * 2] += left * voiceGain;
            target[i * 2 + 1] += right * voiceGain;

            // A percussive envelope parks at a zero sustain rather than going idle, so a voice held by a
            // pattern that never releases it would otherwise render silence at full cost forever. A
            // looping voice never runs off its range, so this and the choke are all that can end it.
            if (voice.ampEg.isSilent() || (voice.choking && voice.chokeGain <= 0.0f)) {
                voice.active = false;
                voice.choking = false;
                break;
            }

            voice.position += pitchScale;
        }
    }

    // Ensure every pad carrying an insert rack runs its block even when silent so sidechains,
    // spectrum taps, dynamics release envelopes, and tails keep advancing.
    for (auto && sample : m_samples) {
        if (sample && sample->effectRack && sample->effectRack->hasEffects()) {
            padBufferFor(sample.get());
        }
    }

    // Apply each pad's insert rack to its sub-mix and fold it into the main buffer with device gain.
    for (size_t k = 0; k < padCount; k++) {
        auto & [sample, padBuffer] = m_padBuffers[k];
        if (sample->effectRack && sample->effectRack->hasEffects()) {
            auto & rack = *sample->effectRack;
            rack.setBpm(static_cast<float>(context.bpm));
            AudioContext padContext { std::span<double>(padBuffer.data(), bufferSize), context.frameCount, context.sampleRate, context.bpm, context.deviceOutputBuffers, context.oversampleFactor, context.offline, context.startFrame };
            rack.processInPlace(padContext);
        }

        // The pad's own tap into the global send buses, taken here so it carries the pad's insert
        // effects but not the device's fader, gain or master pan. Independent of the device's own
        // send: a pad can be in the reverb with the device sending nothing at all.
        addSendContribution(context, *sample, padBuffer, bufferSize);

        for (uint32_t i = 0; i < bufferSize; i++) {
            buffer[i] += padBuffer[i] * gain;
        }
    }

    for (uint32_t i = 0; i < context.frameCount; i++) {
        context.buffer[i * 2] += buffer[i * 2];
        context.buffer[i * 2 + 1] += buffer[i * 2 + 1];
    }
}

bool SamplerDevice::hasAnySend(const Sample & sample)
{
    return std::ranges::any_of(sample.sends, [](float level) { return level > 0.0f; });
}

void SamplerDevice::addSendContribution(AudioContext & context, const Sample & sample, const std::vector<double> & padBuffer, uint32_t bufferSize) const
{
    if (context.sendBuses.empty()) {
        return;
    }

    // Post-fader sends follow the fader the engine is about to apply, exactly as a device's own send
    // does. Pre-fader ones are taken as they stand here, which is already before it.
    const double tapGain = sendTap() == SendTap::PostFader ? static_cast<double>(faderGain()) : 1.0;

    for (size_t busIndex = 0; busIndex < context.sendBuses.size() && busIndex < sample.sends.size(); busIndex++) {
        const double level = static_cast<double>(sample.sends.at(busIndex)) * tapGain;
        if (level <= 0.0) {
            continue;
        }
        const auto bus = context.sendBuses[busIndex];
        if (context.sendBusOffset >= bus.size()) {
            continue;
        }
        const auto count = std::min(static_cast<size_t>(bufferSize), bus.size() - context.sendBusOffset);
        for (size_t i = 0; i < count; i++) {
            bus[context.sendBusOffset + i] += padBuffer[i] * level;
        }
    }
}

bool SamplerDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (const auto & voice : m_voices) {
        if (voice.active && voice.sample && voice.sample->data) {
            return true;
        }
    }
    return false;
}

bool SamplerDevice::insertEffectsSettled() const
{
    if (!Device::insertEffectsSettled()) {
        return false;
    }
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (const auto & sample : m_samples) {
        if (sample && sample->effectRack && sample->effectRack->hasEffects() && !sample->effectRack->isSettled()) {
            return false;
        }
    }
    return true;
}

void SamplerDevice::sidechainDependencies(std::vector<size_t> & out) const
{
    Device::sidechainDependencies(out);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (const auto & sample : m_samples) {
        if (sample && sample->effectRack && sample->effectRack->hasEffects()) {
            sample->effectRack->appendSidechainDependencies(out);
        }
    }
}

void SamplerDevice::reset()
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        Device::reset();
        stopVoicesUsing(nullptr);
        for (auto && sample : m_samples) {
            sample = nullptr;
        }
        m_globalCutoff = 1.0f;
        m_globalHpfCutoff = 0.0f;
        m_authoredGlobalCutoff = 1.0f;
        m_authoredGlobalHpfCutoff = 0.0f;
        resetAudio();
        syncParameters();
    }

    emit dataChanged();
}

void SamplerDevice::stopVoicesUsing(const Sample * sample)
{
    for (auto && voice : m_voices) {
        if (voice.sample && (!sample || voice.sample == sample)) {
            voice.active = false;
            voice.choking = false;
            voice.sample = nullptr;
        }
    }
}

void SamplerDevice::resetDeviceAudio()
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        for (auto && voice : m_voices) {
            voice.active = false;
        }
        // A voice is reset at its note-on, but a pad's insert effects carry their tails across renders.
        for (auto && sample : m_samples) {
            if (sample && sample->effectRack) {
                sample->effectRack->reset();
            }
        }
    }
}

void SamplerDevice::primeAudio(AudioContext & context)
{
    Device::primeAudio(context);
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && sample : m_samples) {
        if (sample && sample->effectRack && sample->effectRack->hasEffects()) {
            std::fill(context.buffer.begin(), context.buffer.end(), 0.0);
            sample->effectRack->setBpm(static_cast<float>(context.bpm));
            AudioContext sampleContext { context.buffer, context.frameCount, context.sampleRate, context.bpm, context.deviceOutputBuffers, context.oversampleFactor, context.offline, context.startFrame };
            sampleContext.priming = context.priming;
            sample->effectRack->processInPlace(sampleContext);
        }
    }
}

void SamplerDevice::loadSample(uint8_t note, const std::string & filePath)
{
    if (note >= maxSamples) {
        return;
    }

    const auto absolutePath = [this, &filePath]() {
        const auto path = QString::fromStdString(filePath);
        const auto resolvedPath = m_pathResolver ? m_pathResolver(path) : path;
        return (QFileInfo { resolvedPath }.isRelative() && !m_projectPath.empty())
          ? QFileInfo { QDir { QString::fromStdString(m_projectPath) }, resolvedPath }.absoluteFilePath()
          : resolvedPath;
    }();

    // We always reload the sample to support cases where the file on disk has changed (e.g. after recording)
    AudioFileReader::Info info {};
    juzzlin::L(TAG).info() << "Loading sample " << std::quoted(absolutePath.toStdString());
    if (!m_audioFileReader->open(absolutePath.toStdString(), AudioFileReader::Mode::Read, info)) {
        std::stringstream ss;
        ss << "Loading sample failed: " << std::quoted(absolutePath.toStdString());
        throw std::runtime_error { ss.str() };
    }

    const auto data = std::make_shared<std::vector<float>>();
    data->resize(static_cast<size_t>(info.frames * info.channels));
    m_audioFileReader->readFloat(std::span<float> { *data });
    m_audioFileReader->close();

    auto sample = std::make_unique<Sample>();
    if (QString::fromStdString(filePath).startsWith(Constants::NahdXml::embeddedDataPathPrefix())) {
        // Resolves only through the directory the project's data was extracted into, which goes
        // when the application does.
        sample->filePath = filePath;
        sample->ephemeral = true;
    } else {
        sample->filePath = absolutePath.toStdString();
    }
    sample->channels = info.channels;
    sample->sampleRate = info.samplerate;
    sample->data = std::move(data);

    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        // A pad that already holds something keeps everything but the audio: its insert rack, and
        // the settings it was dialled in with. Putting a different file on a pad is a substitution,
        // not a fresh start -- re-recording onto it, and Change File, both mean "this pad, that
        // sound". Loading onto an empty pad has nothing to carry and starts from the defaults.
        if (auto & existing = m_samples.at(note); existing) {
            static_cast<ParameterContainer &>(*sample) = static_cast<const ParameterContainer &>(*existing);
            syncSampleFields(*sample);
            sample->effectRack = std::move(existing->effectRack);
        }

        // The two offsets are the settings that are about the file rather than the pad, so a shorter
        // replacement has to pull them back inside the sample instead of pointing past its end.
        if (const auto duration = sampleDurationOf(*sample); duration > 0.0) {
            const auto clampOffset = [&sample, duration](const QString & key, double offset) {
                if (offset > duration) {
                    if (auto p = sample->parameter(key.toStdString()); p) {
                        p->get().setValue(static_cast<float>(duration / 60.0));
                    }
                }
            };
            clampOffset(Constants::NahdXml::xmlKeyStartOffset(), sample->startOffset);
            clampOffset(Constants::NahdXml::xmlKeyEndOffset(), sample->endOffset);
            clampOffset(Constants::NahdXml::xmlKeyLoopStart(), sample->loopStart);
            syncSampleFields(*sample);
        }

        stopVoicesUsing(m_samples.at(note).get());
        m_samples.at(note) = std::move(sample);
    }

    emit dataChanged();
}

std::unique_ptr<SamplerDevice::Sample> SamplerDevice::cloneSample(const Sample & source) const
{
    // The sample data is immutable, so the clone shares the buffer instead of re-reading the file.
    auto clone = std::make_unique<Sample>(source);
    // The implicit copy shares the source's insert rack, which would leave the two samples running
    // through one stateful chain. Give the clone a rack of its own.
    if (source.effectRack) {
        clone->effectRack = std::make_shared<EffectRack>();
        clone->effectRack->copyFrom(*source.effectRack);
    }
    return clone;
}

void SamplerDevice::copySample(uint8_t sourceNote, uint8_t targetNote)
{
    if (sourceNote >= maxSamples || targetNote >= maxSamples || sourceNote == targetNote) {
        return;
    }

    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        const auto & source = m_samples.at(sourceNote);
        if (!source) {
            return;
        }

        auto copy = cloneSample(*source);

        stopVoicesUsing(m_samples.at(targetNote).get());
        m_samples.at(targetNote) = std::move(copy);
        juzzlin::L(TAG).info() << "Copied the sample of note " << static_cast<int>(sourceNote) << " to note " << static_cast<int>(targetNote);
    }

    emit dataChanged();
}

void SamplerDevice::clearSample(uint8_t note)
{
    if (note >= maxSamples) {
        return;
    }
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        stopVoicesUsing(m_samples.at(note).get());
        m_samples.at(note) = nullptr;
    }
    emit dataChanged();
}

const SamplerDevice::Sample * SamplerDevice::sample(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples) {
        return nullptr;
    }
    return m_samples.at(note).get();
}

std::string SamplerDevice::absoluteFilePath(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return "";
    }

    const auto filePath = QString::fromStdString(m_samples.at(note)->filePath);
    const auto resolvedPath = m_pathResolver ? m_pathResolver(filePath) : filePath;

    return (QFileInfo { resolvedPath }.isRelative() && !m_projectPath.empty())
      ? QFileInfo { QDir { QString::fromStdString(m_projectPath) }, resolvedPath }.absoluteFilePath().toStdString()
      : resolvedPath.toStdString();
}

float SamplerDevice::samplePan(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 0.5f;
    }
    return shownSampleValue(*m_samples.at(note), Constants::NahdXml::xmlKeyPan(), m_samples.at(note)->pan);
}

void SamplerDevice::setSamplePan(uint8_t note, float pan)
{
    if (note >= maxSamples) {
        return;
    }
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (m_samples.at(note)) {
            if (auto p = m_samples.at(note)->parameter(Constants::NahdXml::xmlKeyPan().toStdString()); p) {
                p->get().setValue(pan);
                m_samples.at(note)->pan = p->get().value();
            }
            // By sample, not by note: in chromatic mode the pad's voices play other notes than its root.
            for (auto && voice : m_voices) {
                if (voice.active && voice.sample == m_samples.at(note).get()) {
                    updateVoiceEffects(voice);
                }
            }
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float SamplerDevice::sampleVolume(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 1.0f;
    }
    return shownSampleValue(*m_samples.at(note), Constants::NahdXml::xmlKeyFader(), m_samples.at(note)->volume);
}

void SamplerDevice::setSampleVolume(uint8_t note, float volume)
{
    if (note >= maxSamples) {
        return;
    }
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (m_samples.at(note)) {
            if (auto p = m_samples.at(note)->parameter(Constants::NahdXml::xmlKeyFader().toStdString()); p) {
                p->get().setValue(volume);
                m_samples.at(note)->volume = p->get().value();
            }
            // By sample, not by note: in chromatic mode the pad's voices play other notes than its root.
            for (auto && voice : m_voices) {
                if (voice.active && voice.sample == m_samples.at(note).get()) {
                    updateVoiceEffects(voice);
                }
            }
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float SamplerDevice::sampleCutoff(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 1.0f;
    }
    return shownSampleValue(*m_samples.at(note), Constants::NahdXml::xmlKeyCutoff(), m_samples.at(note)->cutoff);
}

void SamplerDevice::setSampleCutoff(uint8_t note, float cutoff)
{
    if (note >= maxSamples) {
        return;
    }
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (m_samples.at(note)) {
            if (auto p = m_samples.at(note)->parameter(Constants::NahdXml::xmlKeyCutoff().toStdString()); p) {
                p->get().setValue(cutoff);
                m_samples.at(note)->cutoff = p->get().value();
            }
            // By sample, not by note: in chromatic mode the pad's voices play other notes than its root.
            for (auto && voice : m_voices) {
                if (voice.active && voice.sample == m_samples.at(note).get()) {
                    updateVoiceEffects(voice);
                }
            }
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float SamplerDevice::sampleHpfCutoff(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 0.0f;
    }
    return shownSampleValue(*m_samples.at(note), Constants::NahdXml::xmlKeyHpfCutoff(), m_samples.at(note)->hpfCutoff);
}

void SamplerDevice::setSampleHpfCutoff(uint8_t note, float cutoff)
{
    if (note >= maxSamples) {
        return;
    }
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (m_samples.at(note)) {
            if (auto p = m_samples.at(note)->parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p) {
                p->get().setValue(cutoff);
                m_samples.at(note)->hpfCutoff = p->get().value();
            }
            // By sample, not by note: in chromatic mode the pad's voices play other notes than its root.
            for (auto && voice : m_voices) {
                if (voice.active && voice.sample == m_samples.at(note).get()) {
                    updateVoiceEffects(voice);
                }
            }
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

double SamplerDevice::sampleStartOffset(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 0.0;
    }
    return m_samples.at(note)->startOffset;
}

void SamplerDevice::setSampleStartOffset(uint8_t note, double offset)
{
    setOffsetParameter(note, Constants::NahdXml::xmlKeyStartOffset().toStdString(), offset);
}

void SamplerDevice::setOffsetParameter(uint8_t note, const std::string & parameterName, double offset)
{
    if (note >= maxSamples) {
        return;
    }
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        auto & slot = m_samples.at(note);
        if (!slot) {
            return;
        }
        // Neither trim can reach past the end of the sample it is trimming. The pair can still meet in
        // the middle, which playRange() reads as a pad with nothing left to play.
        const double duration { sampleDurationOf(*slot) };
        const double clampedOffset { std::clamp(offset, 0.0, duration) };
        if (auto p = slot->parameter(parameterName); p) {
            p->get().setValue(static_cast<float>(std::clamp(clampedOffset / 60.0, 0.0, 1.0)));
        }
        if (parameterName == Constants::NahdXml::xmlKeyStartOffset().toStdString()) {
            slot->startOffset = clampedOffset;
        } else if (parameterName == Constants::NahdXml::xmlKeyEndOffset().toStdString()) {
            slot->endOffset = clampedOffset;
        } else if (parameterName == Constants::NahdXml::xmlKeyLoopStart().toStdString()) {
            slot->loopStart = clampedOffset;
        }
        syncSampleFields(*slot);
    }
    emit parametersChanged();
}

double SamplerDevice::sampleDurationOf(const Sample & sample)
{
    if (!sample.data || sample.channels <= 0 || sample.sampleRate <= 0) {
        return 0.0;
    }
    return static_cast<double>(sample.data->size() / static_cast<size_t>(sample.channels)) / static_cast<double>(sample.sampleRate);
}

double SamplerDevice::sampleAudibleLength(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 0.0;
    }
    const auto & sample = *m_samples.at(note);
    const auto range = playRange(sample);
    if (!range || sample.sampleRate <= 0) {
        return 0.0;
    }

    // What the trims leave, read at the rate the tuning asks for.
    const double frames = std::abs(range->last - range->first);
    const double ratio = tuneRatio(sample);
    const double played = ratio > 0.0 ? frames / static_cast<double>(sample.sampleRate) / ratio : 0.0;

    // A pad that loops is not bounded by its material at all: what ends it is the envelope.
    const double envelope = attackSeconds(sample.attack) + holdSeconds(sample.hold)
      + decaySeconds(sample.decay) + releaseSeconds(sample.release);
    if (sample.loop) {
        return envelope;
    }

    // Whichever runs out first. A sustain holds the level up for as long as the material lasts, so
    // an envelope that never closes leaves the material to decide.
    return sample.sustain > 0.0f ? played : std::min(played, envelope);
}

double SamplerDevice::sampleEndOffset(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 0.0;
    }
    return m_samples.at(note)->endOffset;
}

void SamplerDevice::setSampleEndOffset(uint8_t note, double offset)
{
    setOffsetParameter(note, Constants::NahdXml::xmlKeyEndOffset().toStdString(), offset);
}

double SamplerDevice::sampleLoopStart(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 0.0;
    }
    return m_samples.at(note)->loopStart;
}

void SamplerDevice::setSampleLoopStart(uint8_t note, double offset)
{
    setOffsetParameter(note, Constants::NahdXml::xmlKeyLoopStart().toStdString(), offset);
}

float SamplerDevice::sampleTune(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeyTune().toStdString(), 0.5f);
}

void SamplerDevice::setSampleTune(uint8_t note, float tune)
{
    // Coarse tuning moves in whole semitones, so snap the position to one: the knob then reads out the
    // semitone it will actually play rather than the place the pointer happened to land.
    const float snapped = 0.5f + static_cast<float>(tuneSemitones(tune)) / (2.0f * TuneSemitoneRange);
    setPadValue(note, Constants::NahdXml::xmlKeyTune().toStdString(), snapped);
}

float SamplerDevice::sampleDetune(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeyDetune().toStdString(), 0.5f);
}

void SamplerDevice::setSampleDetune(uint8_t note, float detune)
{
    setPadValue(note, Constants::NahdXml::xmlKeyDetune().toStdString(), detune);
}

float SamplerDevice::sampleAttack(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeyAttackTime().toStdString(), 0.0f);
}

void SamplerDevice::setSampleAttack(uint8_t note, float attack)
{
    setPadValue(note, Constants::NahdXml::xmlKeyAttackTime().toStdString(), attack);
}

float SamplerDevice::sampleHold(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeyHoldTime().toStdString(), 0.0f);
}

void SamplerDevice::setSampleHold(uint8_t note, float hold)
{
    setPadValue(note, Constants::NahdXml::xmlKeyHoldTime().toStdString(), hold);
}

float SamplerDevice::sampleDecay(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeyDecay().toStdString(), 0.0f);
}

void SamplerDevice::setSampleDecay(uint8_t note, float decay)
{
    setPadValue(note, Constants::NahdXml::xmlKeyDecay().toStdString(), decay);
}

float SamplerDevice::sampleSustain(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeySustain().toStdString(), 1.0f);
}

void SamplerDevice::setSampleSustain(uint8_t note, float sustain)
{
    setPadValue(note, Constants::NahdXml::xmlKeySustain().toStdString(), sustain);
}

float SamplerDevice::sampleRelease(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeyReleaseTime().toStdString(), 0.0f);
}

void SamplerDevice::setSampleRelease(uint8_t note, float release)
{
    setPadValue(note, Constants::NahdXml::xmlKeyReleaseTime().toStdString(), release);
}

float SamplerDevice::sampleCurve(uint8_t note) const
{
    return padValue(note, Constants::NahdXml::xmlKeyAmpCurve().toStdString(), 0.0f);
}

void SamplerDevice::setSampleCurve(uint8_t note, float curve)
{
    setPadValue(note, Constants::NahdXml::xmlKeyAmpCurve().toStdString(), curve);
}

bool SamplerDevice::sampleReverse(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return false;
    }
    return m_samples.at(note)->reverse;
}

bool SamplerDevice::sampleNormalize(uint8_t note) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return note < maxSamples && m_samples.at(note) ? m_samples.at(note)->normalize : false;
}

float SamplerDevice::sampleNormalizeGain(uint8_t note) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return note < maxSamples && m_samples.at(note) ? m_samples.at(note)->normalizeGain : 1.0f;
}

std::vector<double> SamplerDevice::sampleFilteredPeaks(uint8_t note, size_t pointCount) const
{
    std::shared_ptr<const std::vector<float>> data;
    int channels = 0;
    int sampleRate = 0;
    bool reverse = false;
    std::pair<float, float> cutoffs;
    bool steepLpf = false;
    bool steepHpf = false;
    {
        // Only what the picture is made of is read under the lock; the filtering runs outside it, so
        // a long file does not hold up the audio thread.
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (note >= maxSamples || !m_samples.at(note) || !m_samples.at(note)->data) {
            return {};
        }
        const auto & sample = *m_samples.at(note);
        data = sample.data;
        channels = sample.channels;
        sampleRate = sample.sampleRate;
        reverse = sample.reverse;
        cutoffs = filterCutoffs(sample, m_globalCutoff, m_globalHpfCutoff);
        steepLpf = static_cast<int>(m_lpfSlope) == 1;
        steepHpf = static_cast<int>(m_hpfSlope) == 1;
    }
    if (channels < 1 || sampleRate <= 0 || pointCount == 0) {
        return {};
    }
    const size_t frames = data->size() / static_cast<size_t>(channels);
    if (frames == 0) {
        return {};
    }

    // Shared out the way WaveformGenerator shares out a file, so turning a filter on changes the
    // heights of the bars and not where they stand.
    const size_t framesPerPoint = std::max<size_t>(1, frames / pointCount);
    const size_t points = std::min(pointCount, (frames + framesPerPoint - 1) / framesPerPoint);
    std::vector<double> peaks(points, 0.0);

    // The voice's chain, the second stages parked where they pass the signal through unless the
    // slope asks for them
    const auto [lpfCutoff, hpfCutoff] = cutoffs;
    LowPassFilter lpf;
    LowPassFilter lpfStage2;
    HighPassFilter hpf;
    HighPassFilter hpfStage2;
    lpf.setCutoff(lpfCutoff);
    lpfStage2.setCutoff(steepLpf ? lpfCutoff : 1.0f);
    hpf.setCutoff(hpfCutoff);
    hpfStage2.setCutoff(steepHpf ? hpfCutoff : 0.0f);
    const std::array<Effect *, 4> chain { &lpf, &lpfStage2, &hpf, &hpfStage2 };
    for (auto && filter : chain) {
        filter->setSampleRate(static_cast<uint32_t>(sampleRate));
        filter->reset();
    }

    constexpr size_t blockFrames = 4096;
    std::vector<double> block(blockFrames * 2);
    for (size_t done = 0; done < frames; done += blockFrames) {
        const size_t count = std::min(blockFrames, frames - done);
        // The frame of the file that the n-th frame played is: a reversed pad runs its filters
        // from the end of the file, as it sounds.
        const auto fileFrame = [&](size_t n) { return reverse ? frames - 1 - (done + n) : done + n; };
        for (size_t n = 0; n < count; n++) {
            const size_t frame = fileFrame(n);
            const double left = static_cast<double>(data->at(frame * static_cast<size_t>(channels)));
            block.at(n * 2) = left;
            block.at(n * 2 + 1) = channels > 1 ? static_cast<double>(data->at(frame * static_cast<size_t>(channels) + 1)) : left;
        }
        AudioContext context { std::span<double>(block.data(), count * 2), static_cast<uint32_t>(count), static_cast<uint32_t>(sampleRate) };
        for (auto && filter : chain) {
            filter->process(context);
        }
        for (size_t n = 0; n < count; n++) {
            if (const size_t point = fileFrame(n) / framesPerPoint; point < points) {
                peaks.at(point) = std::max({ peaks.at(point), std::abs(block.at(n * 2)), std::abs(block.at(n * 2 + 1)) });
            }
        }
    }
    return peaks;
}

void SamplerDevice::setSampleNormalize(uint8_t note, bool normalize)
{
    setPadValue(note, Constants::NahdXml::xmlKeyNormalize().toStdString(), normalize ? 1.0f : 0.0f);
}

bool SamplerDevice::autoTrimSample(uint8_t note)
{
    //! Forty-eight decibels under the pad's own loudest frame. Relative rather than absolute
    //! because an absolute floor trims a quiet recording down to nothing and leaves a loud one with
    //! its noise still in.
    constexpr float SilenceUnderPeak { 0.004f }; // -48 dB
    //! Kept in front of the first sound. Landing exactly on it shaves the leading edge off a
    //! transient, which is heard as the attack losing its point.
    constexpr double LeadInSeconds { 0.005 };

    double startTrim = 0.0;
    double endTrim = 0.0;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (note >= maxSamples) {
            return false;
        }
        const auto & sample = m_samples.at(note);
        if (!sample || !sample->data || sample->channels <= 0 || sample->sampleRate <= 0) {
            return false;
        }

        const auto & data = *sample->data;
        const auto channels = static_cast<size_t>(sample->channels);
        const auto frames = data.size() / channels;
        if (frames < 2) {
            return false;
        }

        float peak = 0.0f;
        for (const auto value : data) {
            peak = std::max(peak, std::abs(value));
        }
        if (peak < 1.0e-6f) {
            return false;
        }
        const float floor = peak * SilenceUnderPeak;

        const auto loudAt = [&](size_t frame) {
            for (size_t channel = 0; channel < channels; channel++) {
                if (std::abs(data.at(frame * channels + channel)) > floor) {
                    return true;
                }
            }
            return false;
        };

        size_t first = 0;
        while (first < frames && !loudAt(first)) {
            first++;
        }
        if (first >= frames) {
            return false;
        }
        size_t last = frames - 1;
        while (last > first && !loudAt(last)) {
            last--;
        }

        const auto rate = static_cast<double>(sample->sampleRate);
        startTrim = std::max(0.0, static_cast<double>(first) / rate - LeadInSeconds);
        endTrim = std::max(0.0, static_cast<double>(frames - 1 - last) / rate);
        if (startTrim < 1.0e-6 && endTrim < 1.0e-6) {
            return false;
        }
    }

    // Outside the lock: these emit, and dataChanged() from under it is the deadlock the drum synth
    // found the hard way.
    setSampleStartOffset(note, startTrim);
    setSampleEndOffset(note, endTrim);
    return true;
}

bool SamplerDevice::cropSampleToTrim(uint8_t note, const QString & targetDirectory)
{
    std::string source;
    std::vector<float> cropped;
    int channels = 0;
    int sampleRate = 0;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (note >= maxSamples) {
            return false;
        }
        const auto & sample = m_samples.at(note);
        if (!sample || !sample->data) {
            return false;
        }
        const auto range = playRange(*sample);
        if (!range) {
            return false;
        }
        channels = sample->channels;
        sampleRate = sample->sampleRate;
        source = absoluteFilePath(note);

        // The range is in play order, so a reversed pad's first frame is its last: the file keeps
        // the order it was recorded in and the pad keeps playing it backwards.
        const auto from = static_cast<size_t>(std::max(0.0, std::min(range->first, range->last)));
        const auto to = static_cast<size_t>(std::max(range->first, range->last));
        const auto & data = *sample->data;
        const auto frameCount = data.size() / static_cast<size_t>(channels);
        if (from >= frameCount || to <= from) {
            return false;
        }
        cropped.assign(data.begin() + static_cast<long>(from * static_cast<size_t>(channels)),
                       data.begin() + static_cast<long>(std::min(to + 1, frameCount) * static_cast<size_t>(channels)));
    }

    const QFileInfo sourceInfo { QString::fromStdString(source) };
    const auto directory = targetDirectory.isEmpty() ? sourceInfo.absolutePath() : targetDirectory;
    if (!QDir {}.mkpath(directory)) {
        juzzlin::L(TAG).error() << "Cannot create " << std::quoted(directory.toStdString());
        return false;
    }

    // Never over the file it came from: that is very often something in the user's own library.
    auto target = QDir { directory }.absoluteFilePath(sourceInfo.completeBaseName() + "_cropped.wav");
    for (int attempt = 2; QFile::exists(target) && attempt < 100; attempt++) {
        target = QDir { directory }.absoluteFilePath(QString { "%1_cropped%2.wav" }.arg(sourceInfo.completeBaseName()).arg(attempt));
    }

    AudioFileReader::Info info {};
    info.channels = channels;
    info.samplerate = sampleRate;
    info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_24;
    if (!m_audioFileReader->open(target.toStdString(), AudioFileReader::Mode::Write, info)) {
        juzzlin::L(TAG).error() << "Cannot write " << std::quoted(target.toStdString());
        return false;
    }
    m_audioFileReader->writeFloat(std::span<const float> { cropped });
    m_audioFileReader->close();

    juzzlin::L(TAG).info() << "Cropped pad " << static_cast<int>(note) << " to " << std::quoted(target.toStdString());
    loadSample(note, target.toStdString());
    // The trims are in the file now, so the pad starts again with none.
    setSampleStartOffset(note, 0.0);
    setSampleEndOffset(note, 0.0);
    return true;
}

void SamplerDevice::setSampleReverse(uint8_t note, bool reverse)
{
    setPadValue(note, Constants::NahdXml::xmlKeyReverse().toStdString(), reverse ? 1.0f : 0.0f);
}

bool SamplerDevice::sampleLoop(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return false;
    }
    return m_samples.at(note)->loop;
}

void SamplerDevice::setSampleLoop(uint8_t note, bool loop)
{
    setPadValue(note, Constants::NahdXml::xmlKeyLoop().toStdString(), loop ? 1.0f : 0.0f);
}

bool SamplerDevice::sampleMono(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return false;
    }
    return m_samples.at(note)->mono;
}

void SamplerDevice::setSampleMono(uint8_t note, bool mono)
{
    setPadValue(note, Constants::NahdXml::xmlKeyMono().toStdString(), mono ? 1.0f : 0.0f);
}

int SamplerDevice::sampleChokeGroup(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return 0;
    }
    return m_samples.at(note)->chokeGroup;
}

void SamplerDevice::setSampleChokeGroup(uint8_t note, int group)
{
    setPadValue(note, Constants::NahdXml::xmlKeyChokeGroup().toStdString(), static_cast<float>(std::clamp(group, 0, maxChokeGroup)));
}

double SamplerDevice::sampleDuration(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note) || !m_samples.at(note)->data) {
        return 0.0;
    }
    const auto & s = m_samples.at(note);
    return static_cast<double>(s->data->size() / static_cast<size_t>(s->channels)) / static_cast<double>(s->sampleRate);
}

EffectRack & SamplerDevice::sampleEffectRack(uint8_t note)
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    auto & slot = m_samples.at(note);
    if (!slot) {
        slot = std::make_unique<Sample>();
    }
    if (!slot->effectRack) {
        slot->effectRack = std::make_shared<EffectRack>();
    }
    return *slot->effectRack;
}

Device::EffectRackOpt SamplerDevice::partEffectRack(size_t partIndex)
{
    if (partIndex >= static_cast<size_t>(maxSamples)) {
        return std::nullopt;
    }
    return std::ref(sampleEffectRack(static_cast<uint8_t>(partIndex)));
}

Device::EffectRackList SamplerDevice::effectRacks()
{
    auto racks = Device::effectRacks();
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && sample : m_samples) {
        if (sample && sample->effectRack) {
            racks.push_back(*sample->effectRack);
        }
    }
    return racks;
}

bool SamplerDevice::channelMode() const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_channelMode;
}

void SamplerDevice::setChannelMode(bool enabled)
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (auto p = parameter(Constants::NahdXml::xmlKeyChannelMode().toStdString()); p) {
            p->get().setValue(enabled ? 1.0f : 0.0f);
            m_channelMode = p->get().value() > 0.5f;
        }
    }
    emit dataChanged();
}

bool SamplerDevice::chromaticMode() const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_chromaticMode;
}

void SamplerDevice::setChromaticMode(bool enabled)
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (auto p = parameter(Constants::NahdXml::xmlKeyChromaticMode().toStdString()); p) {
            p->get().setValue(enabled ? 1.0f : 0.0f);
            m_chromaticMode = p->get().value() > 0.5f;
        }
    }
    emit dataChanged();
}

const SamplerDevice::Sample * SamplerDevice::coveringSample(uint8_t note, uint8_t & rootNote) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };

    // A pad's note is the bottom of its range: the greatest note at or below this one that has a
    // sample is the pad that owns it, and the pad is pitched up from there until the next pad takes
    // over. Every note is searched rather than every twelfth, because pads are placed wherever the
    // instrument was sampled -- a bass is a fourth between strings, not an octave.
    const Sample * covering = nullptr;
    rootNote = 0;

    for (int root = note; root >= 0; root--) {
        if (m_samples.at(static_cast<size_t>(root))) {
            covering = m_samples.at(static_cast<size_t>(root)).get();
            rootNote = static_cast<uint8_t>(root);
            return covering;
        }
    }

    // Nothing at or below: the lowest pad extends down, so it covers this note too.
    for (int root = note + 1; root < static_cast<int>(maxSamples); root++) {
        if (m_samples.at(static_cast<size_t>(root))) {
            covering = m_samples.at(static_cast<size_t>(root)).get();
            rootNote = static_cast<uint8_t>(root);
            return covering;
        }
    }

    return nullptr;
}

double SamplerDevice::chromaticPitchRatio(uint8_t note) const
{
    uint8_t rootNote = 0;
    if (!coveringSample(note, rootNote)) {
        return 1.0;
    }
    return std::pow(2.0, (static_cast<double>(note) - static_cast<double>(rootNote)) / 12.0);
}

bool SamplerDevice::embedWaveData() const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_embedWaveData;
}

void SamplerDevice::setEmbedWaveData(bool enabled)
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (auto p = parameter(Constants::NahdXml::xmlKeyEmbedWaveData().toStdString()); p) {
            p->get().setValue(enabled ? 1.0f : 0.0f);
            m_embedWaveData = p->get().value() > 0.5f;
        }
    }
    emit dataChanged();
}

QString SamplerDevice::embeddedDataPath(const QString & filePath)
{
    return Constants::NahdXml::embeddedDataPathPrefix() + QFileInfo { filePath }.completeBaseName() + Constants::NahdXml::embeddedDataFileSuffix();
}

std::map<QString, QString> SamplerDevice::getFilesToEmbed() const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    std::map<QString, QString> files;
    if (!m_embedWaveData) {
        return files;
    }

    for (uint8_t note = 0; note < maxSamples; note++) {
        if (m_samples.at(note)) {
            const auto realPath = QString::fromStdString(absoluteFilePath(note));
            files[embeddedDataPath(realPath)] = realPath;
        }
    }
    return files;
}

void SamplerDevice::markSampleEphemeral(uint8_t note)
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note < maxSamples && m_samples.at(note)) {
        m_samples.at(note)->ephemeral = true;
    }
}

int SamplerDevice::materializeEphemeralSamples(const QString & targetDirectory)
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    int written = 0;
    for (uint8_t note = 0; note < maxSamples; note++) {
        auto & sample = m_samples.at(note);
        if (!sample || !sample->ephemeral) {
            continue;
        }
        const auto source = QString::fromStdString(absoluteFilePath(note));
        if (source.isEmpty() || !QFile::exists(source)) {
            juzzlin::L(TAG).error() << "Cannot write out ephemeral sample, nothing behind " << std::quoted(sample->filePath);
            continue;
        }
        if (!QDir {}.mkpath(targetDirectory)) {
            juzzlin::L(TAG).error() << "Cannot create " << std::quoted(targetDirectory.toStdString());
            return written;
        }
        const auto target = QDir { targetDirectory }.absoluteFilePath(QFileInfo { source }.fileName());
        // An existing file of the same name is left alone: two projects in one directory sharing a
        // sample name is far likelier than one of them wanting to overwrite the other's audio.
        if (!QFile::exists(target) && !QFile::copy(source, target)) {
            juzzlin::L(TAG).error() << "Failed to write " << std::quoted(target.toStdString());
            continue;
        }
        juzzlin::L(TAG).info() << "Wrote out ephemeral sample as " << std::quoted(target.toStdString());
        sample->filePath = target.toStdString();
        sample->ephemeral = false;
        written++;
    }
    return written;
}

const SamplerDevice::Sample * SamplerDevice::padSample(uint8_t note) const
{
    return note < maxSamples ? m_samples.at(note).get() : nullptr;
}

double SamplerDevice::playbackPosition(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    const auto sample = padSample(note);
    if (!sample) {
        return 0.0;
    }
    for (auto const & voice : m_voices) {
        if (voice.active && voice.sample == sample && voice.sample->data) {
            const size_t totalFrames = voice.sample->data->size() / static_cast<size_t>(voice.sample->channels);
            if (totalFrames > 0) {
                return voice.position / static_cast<double>(totalFrames);
            }
        }
    }
    return 0.0;
}

bool SamplerDevice::isFinished(uint8_t note) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    const auto sample = padSample(note);
    if (!sample) {
        return true;
    }
    for (auto const & voice : m_voices) {
        if (voice.active && voice.sample == sample) {
            return false;
        }
    }
    return true;
}

void SamplerDevice::serializeToXml(ProjectWriter & writer) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    serializeAttributesToXml(writer);
    serializeMidiMappingsToXml(writer);

    writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
    insertEffectRack().serializeEffectsToXml(writer);
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());
    serializeParametersToXml(writer);
    writer.writeEndElement();

    // Only the pads that have been moved. A project whose pads are still an octave apart writes no
    // <Pads> at all and reads back exactly as it did before pads could be placed.
    if (const auto defaults = defaultChromaticPadNotes(); m_chromaticPadNotes != defaults) {
        writer.writeStartElement(Constants::NahdXml::xmlKeyPads());
        for (size_t pad = 0; pad < m_chromaticPadNotes.size(); pad++) {
            if (m_chromaticPadNotes.at(pad) != defaults.at(pad)) {
                writer.writeStartElement(Constants::NahdXml::xmlKeyPad());
                writer.writeAttribute(Constants::NahdXml::xmlKeyIndex(), QString::number(pad));
                writer.writeAttribute(Constants::NahdXml::xmlKeyNote(), QString::number(m_chromaticPadNotes.at(pad)));
                writer.writeEndElement();
            }
        }
        writer.writeEndElement();
    }

    writer.writeStartElement(Constants::NahdXml::xmlKeySamples());
    for (uint8_t note = 0; note < maxSamples; note++) {
        if (const auto & s = m_samples.at(note)) {
            // Skip phantom shells created solely to host an insert rack for an empty pad.
            if (s->filePath.empty() && !s->data) {
                continue;
            }
            writer.writeStartElement(Constants::NahdXml::xmlKeySample());
            writer.writeAttribute(Constants::NahdXml::xmlKeyNote(), QString::number(note));

            const auto path = [this, &s]() {
                const auto p = QString::fromStdString(s->filePath);
                if (m_embedWaveData) {
                    return embeddedDataPath(p);
                }
                if (!m_projectPath.empty() && QFileInfo { p }.isAbsolute()) {
                    return QDir { QString::fromStdString(m_projectPath) }.relativeFilePath(p);
                }
                return p;
            }();

            writer.writeAttribute(Constants::NahdXml::xmlKeySamplePath(), path);

            s->serializeParametersToXml(writer);

            if (s->effectRack && s->effectRack->hasEffects()) {
                writer.writeStartElement(Constants::NahdXml::xmlKeyInsertEffects());
                s->effectRack->serializeEffectsToXml(writer);
                writer.writeEndElement();
            }

            writer.writeEndElement();
        }
    }
    writer.writeEndElement(); // Samples
    writer.writeEndElement(); // Device
}

void SamplerDevice::deserializeFromXml(ProjectReader & reader)
{
    deserializeAttributesFromXml(reader);

    m_missingSamplePaths.clear();

    // Everything the incoming XML may simply not mention has to go before it is read, not while it is
    // being read: a file that says nothing about a pad means the pad is not there, and leaving what
    // the device happened to hold before made importing settings a merge rather than a load. The
    // device on the receiving end is often not a fresh one -- importing a Sampler onto a slot that
    // already holds one reuses the instance.
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        for (auto && sample : m_samples) {
            if (sample) {
                stopVoicesUsing(sample.get());
                sample = nullptr;
            }
        }
        m_chromaticPadNotes = defaultChromaticPadNotes();
    }

    while (reader.readNextStartElement()) {
        const auto name = reader.name();
        if (name == Constants::NahdXml::xmlKeyParameters()) {
            deserializeParametersFromXml(reader);
        } else if (name == Constants::NahdXml::xmlKeyMidiMappings()) {
            deserializeMidiMappingsFromXml(reader);
        } else if (name == Constants::NahdXml::xmlKeyInsertEffects()) {
            insertEffectRack().deserializeEffectsFromXml(reader);
        } else if (name == Constants::NahdXml::xmlKeyParameter()) {
            deserializeParameter(reader);
        } else if (name == Constants::NahdXml::xmlKeyPads()) {
            // Only the pads that were moved are written, and the rest were reset to the octave layout
            // above -- which is also what a project saved before pads could be placed gets, since it
            // carries no <Pads> at all.
            while (reader.readNextStartElement()) {
                if (reader.name() == Constants::NahdXml::xmlKeyPad()) {
                    const auto index = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyIndex(), false);
                    const auto groupNote = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyNote(), false);
                    if (index.has_value() && groupNote.has_value() && index.value() < static_cast<size_t>(padCount)) {
                        m_chromaticPadNotes.at(index.value()) = static_cast<int>(groupNote.value());
                    }
                }
                reader.skipCurrentElement();
            }
        } else if (name == Constants::NahdXml::xmlKeySamples()) {
            while (reader.readNextStartElement()) {
                if (reader.name() == Constants::NahdXml::xmlKeySample()) {
                    const auto note = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyNote());
                    const auto path = reader.attribute(Constants::NahdXml::xmlKeySamplePath()).toString();
                    // Absent for every pad that plays its own note, which is every pad of a project
                    // saved before this existed.
                    if (note.has_value()) {
                        // A pad whose file cannot be read costs that pad and nothing more. Letting
                        // this throw aborted the whole project load and left an empty song in its
                        // place, so a single moved sample lost everything else with it.
                        try {
                            loadSample(static_cast<uint8_t>(note.value()), path.toStdString());
                        } catch (const std::exception & e) {
                            juzzlin::L(TAG).error() << e.what();
                            m_missingSamplePaths.push_back(path.toStdString());
                            // The pad is kept as a shell holding the path it wanted and the
                            // settings that follow, so that saving the project does not quietly
                            // drop a pad whose file merely happens to be missing today.
                            std::lock_guard<std::recursive_mutex> lock { mutex() };
                            auto shell = std::make_unique<Sample>();
                            shell->filePath = path.toStdString();
                            m_samples.at(note.value()) = std::move(shell);
                        }
                        std::lock_guard<std::recursive_mutex> lock { mutex() };
                        if (const auto s = m_samples.at(note.value()).get(); s) {
                            // Manual dispatch so the nested per-pad InsertEffects rack is read rather than
                            // swallowed by ParameterContainer::deserializeParametersFromXml.
                            while (reader.readNextStartElement()) {
                                if (reader.name() == Constants::NahdXml::xmlKeyParameter()) {
                                    s->deserializeParameter(reader);
                                } else if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects()) {
                                    if (!s->effectRack) {
                                        s->effectRack = std::make_shared<EffectRack>();
                                    }
                                    s->effectRack->deserializeEffectsFromXml(reader);
                                } else {
                                    reader.skipCurrentElement();
                                }
                            }
                            // Sync internal fields from parameters
                            syncSampleFields(*s);
                        }
                    }
                    if (reader.isStartElement() && reader.name() == Constants::NahdXml::xmlKeySample()) {
                        reader.skipCurrentElement();
                    }
                } else {
                    reader.skipCurrentElement();
                }
            }
        } else {
            reader.skipCurrentElement();
        }
    }

    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        // Sync global fields
        syncParameters();
    }

    emit dataChanged();
}

void SamplerDevice::saveState()
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::saveState();
    for (size_t i = 0; i < maxSamples; i++) {
        m_savedSamples.at(i) = m_samples.at(i) ? cloneSample(*m_samples.at(i)) : nullptr;
    }
}

void SamplerDevice::restoreState()
{
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        // Cancelling the dialog throws away every sample it has been editing, so nothing may still
        // be playing through one of them.
        stopVoicesUsing(nullptr);
        for (size_t i = 0; i < maxSamples; i++) {
            m_samples.at(i) = std::move(m_savedSamples.at(i));
            m_savedSamples.at(i) = nullptr;
        }
    }
    // Emits dataChanged() of its own, which is what tells the open dialog to re-read everything
    Device::restoreState();
}

float SamplerDevice::padValue(uint8_t note, const std::string & parameterName, float fallback) const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (note >= maxSamples || !m_samples.at(note)) {
        return fallback;
    }
    // What the pad's knob shows, which a relative automation leaves alone: only the getters read this
    if (auto p = m_samples.at(note)->parameter(parameterName); p) {
        return p->get().shownValue();
    }
    return fallback;
}

void SamplerDevice::setPadValue(uint8_t note, const std::string & parameterName, float value)
{
    if (note >= maxSamples) {
        return;
    }
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        auto & slot = m_samples.at(note);
        if (!slot) {
            return;
        }
        if (auto p = slot->parameter(parameterName); p) {
            p->get().setValue(value);
        }
        // Tuning, trimming, reversing and the envelope are all read off the pad by the voices on every
        // callback, so syncing the pad's own fields is the whole of the update.
        syncSampleFields(*slot);
    }
    emit dataChanged();
}

//! What a normalised pad peaks at: -6 dBFS.
//!
//! The pad is nowhere near the last thing in the chain. Its own filters and effects, the resampling
//! that tuning does, the fader, the pan law and everything the track runs through all come after
//! this, and several of them can hand back a sample larger than the one they were given. Six
//! decibels is room to work in rather than a safety margin: normalising is for putting pads on a
//! common footing, and a pad that arrives already at the ceiling leaves nowhere to go but down.
constexpr float NormalizeTargetPeak { 0.5012f }; // -6 dBFS

void SamplerDevice::ensurePeakBlocks(Sample & sample)
{
    if (!sample.data || sample.channels <= 0) {
        sample.peakBlocks.clear();
        return;
    }
    const auto channels { static_cast<size_t>(sample.channels) };
    const auto totalFrames { sample.data->size() / channels };
    const auto numBlocks { (totalFrames + Sample::PeakBlockSize - 1) / Sample::PeakBlockSize };
    if (sample.peakBlocks.size() == numBlocks) {
        return;
    }
    sample.peakBlocks.resize(numBlocks);
    const auto * rawData { sample.data->data() };
    for (size_t b { 0 }; b < numBlocks; ++b) {
        const size_t frameStart { b * Sample::PeakBlockSize };
        const size_t frameEnd { std::min(totalFrames, frameStart + Sample::PeakBlockSize) };
        float blockMax { 0.0f };
        const size_t sampleStart { frameStart * channels };
        const size_t sampleEnd { frameEnd * channels };
        for (size_t i { sampleStart }; i < sampleEnd; ++i) {
            blockMax = std::max(blockMax, std::abs(rawData[i]));
        }
        sample.peakBlocks[b] = blockMax;
    }
}

//! Measures what it takes to bring the trimmed range to the target level.
//!
//! Uses a precomputed block-peak cache to avoid full multi-million frame scans on every marker drag.
void SamplerDevice::updateNormalizeGain(Sample & sample)
{
    if (!sample.normalize) {
        sample.normalizeGain = 1.0f;
        sample.normalizeGainStart = -1.0;
        sample.normalizeGainEnd = -1.0;
        return;
    }
    if (sample.normalizeGainStart == sample.startOffset && sample.normalizeGainEnd == sample.endOffset) {
        return;
    }

    sample.normalizeGainStart = sample.startOffset;
    sample.normalizeGainEnd = sample.endOffset;
    sample.normalizeGain = 1.0f;

    const auto range { playRange(sample) };
    if (!range || !sample.data || sample.channels <= 0) {
        return;
    }

    ensurePeakBlocks(sample);

    const auto & data { *sample.data };
    const auto * rawData { data.data() };
    const auto channels { static_cast<size_t>(sample.channels) };
    const auto totalFrames { data.size() / channels };
    const auto from { static_cast<size_t>(std::clamp(range->first, 0.0, static_cast<double>(totalFrames))) };
    const auto to { std::min(totalFrames, static_cast<size_t>(range->last) + 1) };
    if (to <= from) {
        return;
    }

    float peak { 0.0f };
    const size_t firstBlock { from / Sample::PeakBlockSize };
    const size_t lastBlock { (to - 1) / Sample::PeakBlockSize };

    if (firstBlock == lastBlock || sample.peakBlocks.empty()) {
        const size_t sampleStart { from * channels };
        const size_t sampleEnd { to * channels };
        for (size_t i { sampleStart }; i < sampleEnd; ++i) {
            peak = std::max(peak, std::abs(rawData[i]));
        }
    } else {
        const size_t headEnd { (firstBlock + 1) * Sample::PeakBlockSize * channels };
        for (size_t i { from * channels }; i < headEnd; ++i) {
            peak = std::max(peak, std::abs(rawData[i]));
        }
        for (size_t b { firstBlock + 1 }; b < lastBlock; ++b) {
            peak = std::max(peak, sample.peakBlocks[b]);
        }
        const size_t tailStart { lastBlock * Sample::PeakBlockSize * channels };
        const size_t tailEnd { to * channels };
        for (size_t i { tailStart }; i < tailEnd; ++i) {
            peak = std::max(peak, std::abs(rawData[i]));
        }
    }

    // A silent pad is left alone rather than handed an infinite gain.
    if (peak > 1.0e-6f) {
        sample.normalizeGain = NormalizeTargetPeak / peak;
    }
}

float SamplerDevice::shownSampleValue(const Sample & sample, const QString & key, float live)
{
    // As Device::shownParameterValue(), for a pad's own parameters
    if (const auto p = sample.parameter(key.toStdString()); p && (p->get().isRelativelyAutomated() || p->get().isModulated())) {
        return p->get().shownValue();
    }
    return live;
}

void SamplerDevice::syncSampleFields(Sample & sample)
{
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyNormalize().toStdString()); p)
        sample.normalize = p->get().value() > 0.5f;
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyPan().toStdString()); p)
        sample.pan = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyFader().toStdString()); p)
        sample.volume = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyCutoff().toStdString()); p)
        sample.cutoff = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p)
        sample.hpfCutoff = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyStartOffset().toStdString()); p) {
        if (sample.startOffset <= 60.0 || p->get().value() < 1.0f) {
            sample.startOffset = static_cast<double>(p->get().value()) * 60.0;
        }
    }
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyEndOffset().toStdString()); p) {
        if (sample.endOffset <= 60.0 || p->get().value() < 1.0f) {
            sample.endOffset = static_cast<double>(p->get().value()) * 60.0;
        }
    }
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyTune().toStdString()); p)
        sample.tune = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyDetune().toStdString()); p)
        sample.detune = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyAttackTime().toStdString()); p)
        sample.attack = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyHoldTime().toStdString()); p)
        sample.hold = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyDecay().toStdString()); p)
        sample.decay = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeySustain().toStdString()); p)
        sample.sustain = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyReleaseTime().toStdString()); p)
        sample.release = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyAmpCurve().toStdString()); p)
        sample.curve = p->get().value();
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyReverse().toStdString()); p)
        sample.reverse = p->get().value() > 0.5f;
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyLoop().toStdString()); p)
        sample.loop = p->get().value() > 0.5f;
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyMono().toStdString()); p)
        sample.mono = p->get().value() > 0.5f;
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyLoopStart().toStdString()); p) {
        if (sample.loopStart <= 60.0 || p->get().value() < 1.0f) {
            sample.loopStart = static_cast<double>(p->get().value()) * 60.0;
        }
    }
    if (auto p = sample.parameter(Constants::NahdXml::xmlKeyChokeGroup().toStdString()); p)
        sample.chokeGroup = static_cast<int>(std::lround(p->get().value()));

    // Last, because it is measured over the trimmed range and the offsets have only just been read.
    updateNormalizeGain(sample);
}

size_t SamplerDevice::sendSourceCount() const
{
    return maxSamples;
}

std::string SamplerDevice::sendSourceName(size_t sourceIndex) const
{
    if (sourceIndex >= maxSamples) {
        return {};
    }
    if (const auto name { noteSoundName(static_cast<uint8_t>(sourceIndex)) }; name.has_value() && !name->empty()) {
        return *name;
    }
    return "Pad " + std::to_string(sourceIndex + 1);
}

float SamplerDevice::sendSourceLevel(size_t sourceIndex, size_t busIndex) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    if (sourceIndex < m_samples.size()) {
        if (const auto & sample = m_samples.at(sourceIndex); sample && busIndex < sample->sends.size()) {
            return sample->sends.at(busIndex);
        }
    }
    return 0.0f;
}

void SamplerDevice::setSendSourceLevel(size_t sourceIndex, size_t busIndex, float level)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (sourceIndex >= m_samples.size()) {
            return;
        }
        auto & sample = m_samples.at(sourceIndex);
        if (!sample || busIndex >= sample->sends.size()) {
            return;
        }
        if (qFuzzyCompare(sample->sends.at(busIndex), level)) {
            return;
        }
        sample->sends.at(busIndex) = level;
    }
    emit dataChanged();
}

bool SamplerDevice::clearAutomationInternal()
{
    bool changed = Device::clearAutomationInternal();

    for (auto && sample : m_samples) {
        if (sample && sample->isAutomated()) {
            sample->clearAutomation();
            syncSampleFields(*sample);
            changed = true;
        }
    }

    // The global cutoffs ride MIDI CC without ever reaching a parameter, so they keep a pair of
    // their own. Nothing but CC writes them, which makes the defaults their authored values.
    if (std::abs(m_globalCutoff - m_authoredGlobalCutoff) > 0.0001f || std::abs(m_globalHpfCutoff - m_authoredGlobalHpfCutoff) > 0.0001f) {
        m_globalCutoff = m_authoredGlobalCutoff;
        m_globalHpfCutoff = m_authoredGlobalHpfCutoff;
        changed = true;
    }

    if (changed) {
        for (auto && voice : m_voices) {
            if (voice.active && voice.sample) {
                voice.pan = panInternal();
                voice.cutoff = m_globalCutoff;
                voice.hpfCutoff = m_globalHpfCutoff;
                updateVoiceEffects(voice);
            }
        }
    }

    return changed;
}

const std::vector<std::string> & SamplerDevice::missingSamplePaths() const
{
    return m_missingSamplePaths;
}

void SamplerDevice::setProjectPath(const std::string & projectPath)
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_projectPath = projectPath;
}

std::string SamplerDevice::projectPath() const
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    return m_projectPath;
}

void SamplerDevice::setPathResolver(PathResolver resolver)
{
    std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_pathResolver = std::move(resolver);
}

void SamplerDevice::setPan(float pan)
{
    Device::setPan(pan);
}

void SamplerDevice::setVolume(float volume)
{
    Device::setVolume(volume);
}

float SamplerDevice::gain() const
{
    return Device::gain();
}

void SamplerDevice::setGain(float gain)
{
    Device::setGain(gain);
}

int SamplerDevice::lpfSlope() const
{
    return static_cast<int>(m_lpfSlope);
}

void SamplerDevice::setLpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLpfSlope().toStdString(), slope);
}

int SamplerDevice::hpfSlope() const
{
    return static_cast<int>(m_hpfSlope);
}

void SamplerDevice::setHpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyHpfSlope().toStdString(), slope);
}

void SamplerDevice::syncParameters()
{
    Device::syncParameters();
    if (auto p = parameter(Constants::NahdXml::xmlKeyChannelMode().toStdString()); p) {
        m_channelMode = p->get().value() > 0.5f;
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyChromaticMode().toStdString()); p) {
        m_chromaticMode = p->get().value() > 0.5f;
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyEmbedWaveData().toStdString()); p) {
        m_embedWaveData = p->get().value() > 0.5f;
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyLpfSlope().toStdString()); p) {
        m_lpfSlope = p->get().value();
    }
    if (auto p = parameter(Constants::NahdXml::xmlKeyHpfSlope().toStdString()); p) {
        m_hpfSlope = p->get().value();
    }

    // Update active voices with new global parameters
    for (auto && voice : m_voices) {
        if (voice.active) {
            voice.pan = panInternal();
            voice.cutoff = m_globalCutoff;
            voice.hpfCutoff = m_globalHpfCutoff;
            updateVoiceEffects(voice);
        }
    }
}

} // namespace noteahead
