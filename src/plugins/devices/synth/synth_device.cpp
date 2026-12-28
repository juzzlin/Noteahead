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

#include "synth_device.hpp"
#include "../../../domain/devices/device_parameter_display.hpp"

#include <QtGlobal>

#include "../../../common/constants/audio_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/plugin_type_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "../../../common/utils.hpp"
#include "../../../infra/midi/midi_cc_mapping.hpp"
#include "synth_keys.hpp"
#include "synth_presets.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

//! The parameter keys of one source's filter section. The VCOs are numbered; the multi engine,
//! which follows them, has keys of its own.
struct SourceFilterKeys
{
    std::string lpfCutoff;
    std::string lpfResonance;
    std::string lpfSlope;
    std::string hpfCutoff;
    std::string hpfSlope;
};

SourceFilterKeys sourceFilterKeys(size_t sourceIndex)
{
    namespace C = Constants::NahdXml;
    if (sourceIndex < SynthDevice::VcoCount) {
        return { C::xmlKeyVcoLpfCutoff(sourceIndex).toStdString(), C::xmlKeyVcoLpfResonance(sourceIndex).toStdString(),
                 C::xmlKeyVcoLpfSlope(sourceIndex).toStdString(), C::xmlKeyVcoHpfCutoff(sourceIndex).toStdString(),
                 C::xmlKeyVcoHpfSlope(sourceIndex).toStdString() };
    }
    return { C::xmlKeyMultiLpfCutoff().toStdString(), C::xmlKeyMultiLpfResonance().toStdString(),
             C::xmlKeyMultiLpfSlope().toStdString(), C::xmlKeyMultiHpfCutoff().toStdString(),
             C::xmlKeyMultiHpfSlope().toStdString() };
}

} // namespace

void SynthDevice::Voice::reset()
{
    active = false;
    vco1.reset();
    vco2.reset();
    vco3.reset();
    vco4.reset();
    lpf.reset();
    hpf.reset();
    for (size_t i = 0; i < SourceFilterCount; i++) {
        sourceLpf[i].reset();
        sourceHpf[i].reset();
    }
    ampEg.reset();
    modEg.reset();
    lfo.reset();
    lfo2.reset();
    unisonDamp.reset();
    multi.reset();
    for (auto && stage : drivenLpf) {
        stage.reset();
    }
    glideFrequency = 0.0;
    lastDrivenCutoff = -1.0;
    lastDrivenSampleRate = 0;
    cancelPendingTrigger();
    active = false;
}

void SynthDevice::Voice::triggerSynced(const Trigger & trigger)
{
    // Nothing to fade out of the way: a pluck whose previous note has already decayed starts on the
    // sample it arrived on, and only a voice with something left to lose waits.
    if (active && !ampEg.isSilent()) {
        pendingTrigger = trigger;
        return;
    }

    applyTrigger(trigger, Phases { 0.0, 0.0, 0.0, 0.0 }, true);
}

void SynthDevice::Voice::triggerFree(const Trigger & trigger, double randomPhase)
{
    // VCO4 takes the largest gap the three thirds leave rather than the next third, which would be
    // 0.99 and is VCO1 again. Not half a turn either, tempting as the remaining gap looks: half a
    // turn is a whole one at twice the frequency, so an oscillator an octave above another lands in
    // anti-phase with it and the two lose their shared partial. A sixth costs nothing of the sort.
    const auto phases = active
      ? std::nullopt
      : std::optional<Phases> { Phases { randomPhase, std::fmod(randomPhase + 0.33, 1.0), std::fmod(randomPhase + 0.66, 1.0), std::fmod(randomPhase + 1.0 / 6.0, 1.0) } };

    // Envelopes restart on the same condition as the phases: a voice that is not already sounding
    // is starting a note from nothing and must start its envelopes from nothing too. A voice is
    // retired on its amp envelope alone, so its mod envelope stops being advanced wherever it had
    // got to -- and carrying that into the next note made every other note sweep from the wrong
    // place. Only a voice still sounding keeps its envelopes, which is what legato needs.
    applyTrigger(trigger, phases, !active);
}

void SynthDevice::Voice::applyTrigger(const Trigger & trigger, std::optional<Phases> phases, bool restartEnvelopes)
{
    note = trigger.note;
    triggerId = trigger.triggerId;
    frequency = trigger.frequency;
    pan = trigger.pan;
    velocity = trigger.velocity;

    // The zero case is the very first note the voice ever plays, which has nowhere to glide from.
    if (trigger.resetGlide || glideFrequency == 0.0) {
        glideFrequency = trigger.frequency;
    }

    lfo.reset();
    lfo2.reset();

    // The VPM's internal envelope starts with every note, and its operators from zero with a note
    // starting from silence, as the VCOs do.
    multi.trigger(phases.has_value());

    if (phases) {
        vco1.reset();
        vco2.reset();
        vco3.reset();
        vco4.reset();
        vco1.sync(phases->at(0));
        vco2.sync(phases->at(1));
        vco3.sync(phases->at(2));
        vco4.sync(phases->at(3));
    }

    // Restarting from zero is what gives a repeated note its own attack. Carrying on from where the
    // envelope stood leaves the second note of a pair with no transient at all.
    if (restartEnvelopes) {
        lpf.reset();
        hpf.reset();
        for (size_t i = 0; i < SourceFilterCount; i++) {
            sourceLpf[i].reset();
            sourceHpf[i].reset();
        }
        for (auto && stage : drivenLpf) {
            stage.reset();
        }
        unisonDamp.reset();
        ampEg.reset();
        modEg.reset();
    }

    active = true;
    pendingTrigger.reset();
    declickGain = 1.0;
    ampEg.trigger();
    modEg.trigger();
}

void SynthDevice::Voice::cancelPendingTrigger()
{
    pendingTrigger.reset();
    declickGain = 1.0;
}

void SynthDevice::Voice::release()
{
    ampEg.release();
    modEg.release();
}

SynthDevice::SynthDevice(std::string name)
  : m_name { std::move(name) }
{
    m_voices.resize(MaxVoices);

    // Initialize Parameters
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco1Waveform().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco1Octave().toStdString(), 0.0f, -2, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco1Pitch().toStdString(), 0.5f, -2400, 2400, 0 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco1Shape().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco1Roundness().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco1Sync().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    // Fully random by default, which is how every voice always started: a project saved before this
    // existed loads at 100% and renders sample for sample as it did.
    addParameter(Parameter { Constants::NahdXml::xmlKeyPhaseRandomness().toStdString(), 1.0f, 0, 10000, 10000, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyVco2Waveform().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco2Octave().toStdString(), 0.0f, -2, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco2Pitch().toStdString(), 0.5f, -2400, 2400, 0 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco2Shape().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco2Roundness().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco2Sync().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco2Ring().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addParameter(Parameter { Constants::NahdXml::xmlKeyVco3Waveform().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco3Octave().toStdString(), 0.0f, -2, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco3Pitch().toStdString(), 0.5f, -2400, 2400, 0 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco3Shape().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco3Roundness().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco3Sync().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addParameter(Parameter { Constants::NahdXml::xmlKeyVco4Waveform().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco4Octave().toStdString(), 0.0f, -2, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco4Pitch().toStdString(), 0.5f, -2400, 2400, 0 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco4Shape().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco4Roundness().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVco4Sync().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addParameter(Parameter { Constants::NahdXml::xmlKeyMultiMode().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete }); // Low default
    addParameter(Parameter { Constants::NahdXml::xmlKeyMultiShape().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyMultiLevel().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyMultiKeyTrack().toStdString(), 0.0f, 0, 10000, 0, 100 });
    // The VPM oscillator. Noise by default, so a project saved before it existed loads as it was.
    addParameter(Parameter { Constants::NahdXml::xmlKeyMultiEngine().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyMultiOctave().toStdString(), 1.0f, 0, 3, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVpmType().toStdString(), 0.0f, 0, static_cast<int>(MultiEngine::VpmTypeCount) - 1, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVpmRatioOffset().toStdString(), static_cast<float>(MultiEngine::VpmRatioOffsetUnity), 0,
                             static_cast<int>(MultiEngine::vpmRatioOffsets().size()) - 1, static_cast<int>(MultiEngine::VpmRatioOffsetUnity), 1, Parameter::Type::Discrete });
    for (auto && key : { Constants::NahdXml::xmlKeyVpmFeedback(), Constants::NahdXml::xmlKeyVpmNoiseDepth(), Constants::NahdXml::xmlKeyVpmShapeModInt(),
                         Constants::NahdXml::xmlKeyVpmModAttack(), Constants::NahdXml::xmlKeyVpmModDecay(), Constants::NahdXml::xmlKeyVpmModKeyTrack() }) {
        addParameter(Parameter { key.toStdString(), 0.5f, 0, 10000, 5000, 100 });
    }

    addParameter(Parameter { Constants::NahdXml::xmlKeyMixLevel1().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyMixLevel2().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyMixLevel3().toStdString(), 0.0f, 0, 10000, 0, 100 });
    // Silent by default, like the third: a patch that never reaches for it is the patch it was.
    addParameter(Parameter { Constants::NahdXml::xmlKeyMixLevel4().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyLpfCutoff().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLpfResonance().toStdString(), 0.0f, 0, 10000, 0, 100 });
    // 24 dB/oct, which is what these voices have always been. 12 is the other classic voice: a
    // gentler filter keeps the top of a sound where a four-pole sweep takes it away.
    //
    // One slope was shared by both filters when this was added. That name is kept as a legacy name
    // on the low pass, which is the filter it was really being used for.
    addParameter(Parameter { Constants::NahdXml::xmlKeyLpfSlope().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Discrete, { Constants::NahdXml::xmlKeyFilterSlope().toStdString() } });
    addParameter(Parameter { Constants::NahdXml::xmlKeyHpfSlope().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyKeyTrack().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyAmpAttack().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyAmpDecay().toStdString(), 0.34f, 0, 10000, 3400, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyAmpSustain().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyAmpRelease().toStdString(), 0.48f, 0, 10000, 4800, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyAmpVelocitySensitivity().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    // Zero is the straight-line envelope this synth has always had, so a project saved before the
    // knob existed loads with exactly the shape it was written with.
    addParameter(Parameter { Constants::NahdXml::xmlKeyAmpCurve().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyModAttack().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyModDecay().toStdString(), 0.34f, 0, 10000, 3400, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyModSustain().toStdString(), 0.0f, 0, 10000, 0, 100 }); // AD by default
    addParameter(Parameter { Constants::NahdXml::xmlKeyModIntensity().toStdString(), 0.5f, -10000, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyModTarget().toStdString(), 3.0f, 0, 20, 3, 1, Parameter::Type::Discrete }); // Cutoff default
    addParameter(Parameter { Constants::NahdXml::xmlKeyModCurve().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyEnvLink().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoWaveform().toStdString(), 1.0f, 0, 4, 1, 1, Parameter::Type::Discrete }); // Tri default
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoMode().toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete }); // Normal default
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoRate().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoIntensity().toStdString(), 0.5f, -10000, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoTarget().toStdString(), 0.0f, 0, 22, 0, 1, Parameter::Type::Discrete }); // Pitch default
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoDelay().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoFade().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2Waveform().toStdString(), 1.0f, 0, 4, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2Mode().toStdString(), 0.0f, 0, 2, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2Rate().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2Intensity().toStdString(), 0.5f, -10000, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2Target().toStdString(), 0.0f, 0, 22, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2Delay().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2Fade().toStdString(), 0.0f, 0, 10000, 0, 100 });
    // One: the rate as it always was
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoRateDivider().toStdString(), 1.0f, 1, Lfo::MaxRateDivider, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2RateDivider().toStdString(), 1.0f, 1, Lfo::MaxRateDivider, 1, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfoFreeRun().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyLfo2FreeRun().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });

    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceMode().toStdString(), 0.0f, 0, 5, 0, 1, Parameter::Type::Discrete });
    addParameter(Parameter { Constants::NahdXml::xmlKeyVoiceDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyPortamento().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyPanSpread().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyPitchBendRange().toStdString(), 2.0f, 0, 24, 2, 1, Parameter::Type::Discrete });

    addParameter(Parameter { Constants::NahdXml::xmlKeyOscillatorDrift().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyOscillatorInstability().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyFilterDrive().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyCrossModDepth().toStdString(), 0.0f, 0, 10000, 0, 100 });

    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayType().toStdString(), 0.0f, 0, 3, 0, 1, Parameter::Type::Discrete });

    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayTime().toStdString(), 0.05f, 0, 10000, 500 }); // 500 ms of ten seconds
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayFeedback().toStdString(), 0.3f, 0, 10000, 3000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayDepth().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayMix().toStdString(), 0.0f, 0, 10000, 0, 100 });
    // The chorus starts dry, so a project saved before it existed sounds as it did. The rest are
    // the rack Chorus's own defaults: about 0.3 Hz, a 15 ms delay swept 2 ms either way, full width.
    addParameter(Parameter { Constants::NahdXml::xmlKeyChorusRate().toStdString(), 0.25f, 0, 10000, 2500, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyChorusDepth().toStdString(), 0.5f, 0, 10000, 5000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyChorusDelay().toStdString(), 0.4f, 0, 10000, 4000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyChorusWidth().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyChorusMix().toStdString(), 0.0f, 0, 10000, 0, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelaySync().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelaySyncDivision().toStdString(), 0.25f, 0, 10000, 2500, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString(), 1.0f, 0, 10000, 10000, 100 });
    addParameter(Parameter { Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString(), 0.0f, 0, 10000, 0, 100 });

    // A filter section per oscillator and for the multi engine, ahead of the mix. Open at both ends
    // and flat by default: an absent parameter keeps the default, so every project saved before
    // these existed loads sounding exactly as it did.
    for (size_t i = 0; i < SourceFilterCount; i++) {
        const auto keys = sourceFilterKeys(i);
        addParameter(Parameter { keys.lpfCutoff, 1.0f, 0, 10000, 10000, 100 });
        addParameter(Parameter { keys.lpfResonance, 0.0f, 0, 10000, 0, 100 });
        addParameter(Parameter { keys.hpfCutoff, 0.0f, 0, 10000, 0, 100 });
        // Twelve decibels an octave by default, where the voice's own filter defaults to
        // twenty-four: this one shapes a source on its way into the mix rather than carving the
        // whole voice, and the gentler slope is what that asks for.
        addParameter(Parameter { keys.lpfSlope, 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
        addParameter(Parameter { keys.hpfSlope, 0.0f, 0, 1, 0, 1, Parameter::Type::Discrete });
    }

    for (auto && voice : m_voices) {
        voice.lpf.setMode(CascadedSvf::Mode::LowPass);
        voice.hpf.setMode(CascadedSvf::Mode::HighPass);
        for (size_t i = 0; i < SourceFilterCount; i++) {
            voice.sourceLpf[i].setMode(CascadedSvf::Mode::LowPass);
            voice.sourceHpf[i].setMode(CascadedSvf::Mode::HighPass);
        }
    }
    initializeVoiceDrift();

    // What a parameter automation may drive, and how it reads out. Only what is described here is
    // offered, which keeps the list to the controls worth riding rather than every one of the
    // voice's internals. The cutoffs follow the filters themselves, 20 Hz to 20 kHz in equal
    // octaves, which is where CascadedSvf puts them.
    using Display = ParameterDisplay;
    namespace C = Constants::NahdXml;
    const auto describe = [this](const QString & key, Display display) {
        setParameterDisplay(key.toStdString(), std::move(display));
    };
    describe(C::xmlKeyLpfCutoff(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LPF Cutoff") });
    describe(C::xmlKeyLpfResonance(), { .unit = "%", .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LPF Resonance") });
    describe(C::xmlKeyKeyTrack(), { .unit = "%", .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "LPF Key Track") });
    describe(C::xmlKeyHpfCutoff(), { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "HPF Cutoff") });
    describe(C::xmlKeyMultiLpfCutoff(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Multi LPF Cutoff") });
    describe(C::xmlKeyMultiLpfResonance(), { .unit = "%", .max = 100.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Multi LPF Resonance") });
    describe(C::xmlKeyMultiHpfCutoff(), { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Multi HPF Cutoff") });
    describe(C::xmlKeyDelayFeedbackLpf(), { .mapping = Display::Mapping::LogFrequency, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Delay LPF Cutoff") });
    describe(C::xmlKeyDelayFeedbackHpf(), { .mapping = Display::Mapping::LogFrequencyHighPass, .unit = "Hz", .min = 20.0, .max = 20000.0, .label = QT_TRANSLATE_NOOP("ParameterDisplay", "Delay HPF Cutoff") });
    DeviceParameterDisplay::lfos(*this);
    DeviceParameterDisplay::bipolar(*this, C::xmlKeyModIntensity(), QT_TRANSLATE_NOOP("ParameterDisplay", "Mod EG Intensity"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyVco1Shape(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 1 Shape"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyVco2Shape(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 2 Shape"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyVco3Shape(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 3 Shape"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyVco4Shape(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 4 Shape"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyMixLevel1(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 1 Level"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyMixLevel2(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 2 Level"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyMixLevel3(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 3 Level"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyMixLevel4(), QT_TRANSLATE_NOOP("ParameterDisplay", "VCO 4 Level"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyFilterDrive(), QT_TRANSLATE_NOOP("ParameterDisplay", "Filter Drive"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyCrossModDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Cross Mod"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyVoiceDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Voice Depth"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyPanSpread(), QT_TRANSLATE_NOOP("ParameterDisplay", "Pan Spread"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyDelayMix(), QT_TRANSLATE_NOOP("ParameterDisplay", "Delay Mix"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyChorusMix(), QT_TRANSLATE_NOOP("ParameterDisplay", "Chorus Mix"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyChorusRate(), QT_TRANSLATE_NOOP("ParameterDisplay", "Chorus Rate"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyChorusDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "Chorus Depth"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyDelayFeedback(), QT_TRANSLATE_NOOP("ParameterDisplay", "Delay Feedback"));
    DeviceParameterDisplay::percent(*this, C::xmlKeyMultiShape(), QT_TRANSLATE_NOOP("ParameterDisplay", "Multi Shape"));
    // The XD's -100..+100 % around each VPM type's own setting
    const auto vpmOffset = [&describe](const QString & key, const char * label) {
        describe(key, { .mapping = Display::Mapping::Bipolar, .unit = "%", .min = -100.0, .max = 100.0, .rest = Display::Rest::Centre, .label = label });
    };
    vpmOffset(C::xmlKeyVpmFeedback(), QT_TRANSLATE_NOOP("ParameterDisplay", "VPM Feedback"));
    vpmOffset(C::xmlKeyVpmNoiseDepth(), QT_TRANSLATE_NOOP("ParameterDisplay", "VPM Noise Depth"));
    vpmOffset(C::xmlKeyVpmShapeModInt(), QT_TRANSLATE_NOOP("ParameterDisplay", "VPM Shape Mod Int"));
    vpmOffset(C::xmlKeyVpmModAttack(), QT_TRANSLATE_NOOP("ParameterDisplay", "VPM Mod Attack"));
    vpmOffset(C::xmlKeyVpmModDecay(), QT_TRANSLATE_NOOP("ParameterDisplay", "VPM Mod Decay"));
    vpmOffset(C::xmlKeyVpmModKeyTrack(), QT_TRANSLATE_NOOP("ParameterDisplay", "VPM Mod Key Track"));

    SynthDevice::syncParameters();
}

namespace {

//! Cents each oscillator wanders either side of its pitch at full instability. Two oscillators can
//! therefore drift up to a fifth of a semitone apart, which beats audibly without sounding out of
//! tune -- and at the bottom of the knob it is a few cents, the tuning error of a VCO that has been
//! on for an hour.
constexpr double InstabilityMaxCents { 6.0 };
//! Level into the filter at the top of the Drive control, as a factor. The mix meets the filter at
//! a few tenths of full scale, so this is what decides whether the top of the knob is an overdriven
//! filter or a slightly rounded one. 16 is some 24 dB, which reaches well past the ceiling.
constexpr double MaxFilterDriveGain { 16.0 };
//! How much of the level the drive adds is taken back off the output at the top of the knob.
constexpr double DriveMakeup { 0.5 };

} // namespace

void SynthDevice::initializeVoiceDrift()
{
    // Prime-ratio drift rates so each voice drifts independently without coherent beating, and a
    // spread of starting phases so they do not all begin together. The phase free-runs from here,
    // so resetAudio() puts it back: a render that inherited the phase left by earlier playback
    // would detune its notes differently every time.
    static constexpr std::array<double, MaxVoices> driftRates = { 0.10, 0.17, 0.23, 0.29, 0.37, 0.43 };
    for (size_t i = 0; i < m_voices.size(); i++) {
        m_voices[i].driftRate = driftRates[i];
        m_voices[i].driftPhase = static_cast<double>(i) / MaxVoices;

        // A wander of its own for every oscillator of every voice -- twenty-four of them, too many
        // to pick by hand and far too many to let repeat. AnalogDrift draws them from irrationals.
        for (size_t j = 0; j < VcoCount; j++) {
            m_voices[i].oscDrifts[j].initialize(i * VcoCount + j);
        }
    }
}

SynthDevice::~SynthDevice() = default;

std::string SynthDevice::name() const
{
    return m_name;
}

std::string SynthDevice::category() const
{
    return Constants::NahdXml::xmlValueSynths().toStdString();
}

std::string SynthDevice::typeName() const
{
    return Constants::synthDeviceName().toStdString();
}

std::string SynthDevice::typeIdString()
{
    return "26f5a47e-4786-11f1-92b0-0b3f3bef9f74";
}

std::string SynthDevice::typeId() const
{
    return typeIdString();
}

std::vector<MidiCcController> SynthDevice::deviceMidiCcControllers() const
{
    using namespace MidiCcMapping;
    return {
        faderMidiCcController(),
        { static_cast<uint8_t>(Controller::PanMSB), "Pan" },
        { static_cast<uint8_t>(Controller::SoundController2), "Resonance" },
        { static_cast<uint8_t>(Controller::SoundController5), "LPF" },
        { static_cast<uint8_t>(Controller::GeneralPurpose6), "HPF" }
    };
}

void SynthDevice::processAudio(AudioContext & context)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };

    prepareForProcessing(context);
    renderGlobalLfos(context);

    const uint8_t oversampleFactor = clampOversampleFactor(context.oversampleFactor);
    m_oversampleFactor = oversampleFactor;
    const uint32_t oversampledRate = context.sampleRate * oversampleFactor;

    const double portamentoTime = ParameterMapper::mapExponential(m_portamento, 0.01, 2.0);
    const double portamentoCoeff = m_portamento > 0 ? 1.0 - std::pow(0.001, 1.0 / (portamentoTime * oversampledRate)) : 1.0;
    const double pbOffset = (static_cast<double>(m_pitchBend) - 8192.0) / 8192.0 * m_pitchBendRange;
    const double pbRatio = std::exp2(pbOffset / 12.0);

    for (size_t i = 0; i < m_voices.size(); i++) {
        auto & voice = m_voices.at(i);
        if (voice.active) {
            renderVoice(voice, context, oversampleFactor, oversampledRate, portamentoCoeff, pbRatio, i);
        }
    }

    applyGlobalEffects(context);
}

void SynthDevice::prepareForProcessing(AudioContext & context)
{
    setSampleRate(context.sampleRate);
    m_chorus.setSampleRate(static_cast<double>(context.sampleRate));
    m_delay.setSampleRate(static_cast<double>(context.sampleRate));

    const size_t requiredSize = static_cast<size_t>(context.frameCount) * clampOversampleFactor(context.oversampleFactor) * 2;
    if (m_oversampledBuffer.size() < requiredSize) {
        m_oversampledBuffer.resize(requiredSize);
    }
    std::fill(m_oversampledBuffer.begin(), m_oversampledBuffer.begin() + requiredSize, 0.0f);

    // Asked once here rather than per sample per voice: neither the controls nor the modulation
    // targets can move inside a block, so the answer would be the same every time.
    for (size_t i = 0; i < SourceFilterCount; i++) {
        m_sourceFilterEngagedThisBlock[i] = sourceFilterEngaged(i);
    }
    m_oscillatorSettingsThisBlock = oscillatorSettings();
    m_oscillatorsRunningThisBlock = SynthOscillatorStage::running(m_oscillatorSettingsThisBlock);
}

std::vector<float> SynthDevice::oscillatorPreview(size_t vco, size_t points) const
{
    if (vco >= SynthOscillatorStage::VcoCount || points < 2) {
        return {};
    }

    // Everything the picture depends on, read up front: the audio thread may move the controls
    auto settings = oscillatorSettings();
    settings.levels.at(vco) = 1.0;
    const auto running = SynthOscillatorStage::running(settings);
    const std::array waveforms { m_vco1Waveform, m_vco2Waveform, m_vco3Waveform, m_vco4Waveform };
    const std::array roundnesses { m_vco1Roundness, m_vco2Roundness, m_vco3Roundness, m_vco4Roundness };
    const std::array pitchRatios { m_vco1BasePitchRatio, m_vco2BasePitchRatio, m_vco3BasePitchRatio, m_vco4BasePitchRatio };

    // The note the picture is played at: low enough for the pulse's sag to show, and the rate high
    // enough that an edge is a few points rather than a smear across one
    constexpr double previewNote = 130.81; // C3
    const double sampleRate = Constants::defaultSampleRate() * 4.0;
    std::array<PolyBlepOscillator, SynthOscillatorStage::VcoCount> oscillators;
    SynthOscillatorStage::Values frequencies {};
    for (size_t i = 0; i < oscillators.size(); i++) {
        oscillators.at(i).setSampleRate(sampleRate);
        oscillators.at(i).setWaveform(waveforms.at(i));
        oscillators.at(i).setRoundness(roundnesses.at(i));
        oscillators.at(i).setSawShaping(SynthOscillatorStage::SawShaping);
        frequencies.at(i) = previewNote * pitchRatios.at(i);
    }

    // The VCO whose cycle the coupled wave repeats at: down the chain for as long as each link holds
    auto period = vco;
    while (period > 0) {
        const bool coupled = settings.syncs.at(period) && running.at(period - 1);
        const bool driven = period == 1 && (settings.vco2Ring || settings.crossModDepth >= 0.001);
        if (!coupled && !driven) {
            break;
        }
        period--;
    }

    const SynthOscillatorStage::Oscillators stage { oscillators.at(0), oscillators.at(1), oscillators.at(2), oscillators.at(3) };
    const auto step = [&] {
        return SynthOscillatorStage::process(stage, frequencies, running, settings, 0.0, sampleRate).at(vco);
    };

    // Long enough for the pulse's coupling to settle, then on to the start of a cycle
    const auto settleSamples = static_cast<size_t>(sampleRate * 0.05);
    for (size_t i = 0; i < settleSamples; i++) {
        step();
    }
    const auto cycleSamples = static_cast<size_t>(std::ceil(sampleRate / frequencies.at(period)));
    std::vector<double> window;
    for (size_t i = 0; i < cycleSamples + 1; i++) {
        const double before = oscillators.at(period).phase();
        const double value = step();
        if (oscillators.at(period).phase() < before) {
            window.push_back(value);
            break;
        }
    }
    const auto windowSamples = 2 * cycleSamples;
    while (window.size() < windowSamples) {
        window.push_back(step());
    }

    std::vector<float> preview(points);
    for (size_t i = 0; i < points; i++) {
        const double position = static_cast<double>(i) / static_cast<double>(points - 1) * static_cast<double>(window.size() - 1);
        const auto index = static_cast<size_t>(position);
        const double fraction = position - static_cast<double>(index);
        const double next = window.at(std::min(index + 1, window.size() - 1));
        preview.at(i) = static_cast<float>(std::clamp(window.at(index) + (next - window.at(index)) * fraction, -1.0, 1.0));
    }
    return preview;
}

std::vector<float> SynthDevice::multiPreview(size_t points) const
{
    if (m_multiEngine != MultiEngine::Engine::Vpm || points < 2) {
        return {};
    }

    // Played as the VCO previews are, at C3 at four times the rate
    constexpr double previewNote = 130.81;
    const double sampleRate = Constants::defaultSampleRate() * 4.0;
    MultiEngine engine;
    engine.setSampleRate(sampleRate);
    engine.setEngine(MultiEngine::Engine::Vpm);
    engine.setVpmType(m_vpmType);
    engine.setVpmRatioOffset(static_cast<size_t>(m_vpmRatioOffset));
    const auto offset = [](float value) { return static_cast<double>(value) * 2.0 - 1.0; };
    engine.setVpmOffsets({ offset(m_vpmFeedback), offset(m_vpmNoiseDepth), offset(m_vpmShapeModInt),
                           offset(m_vpmModAttack), offset(m_vpmModDecay), offset(m_vpmModKeyTrack) });
    engine.setShape(m_multiShape);
    engine.setFrequency(previewNote);
    engine.reset();
    engine.trigger(true);

    // The carrier starts at phase zero, so whole cycles from the start of the note line up with it
    const double cycleSamples = sampleRate / previewNote;
    const auto startSamples = static_cast<size_t>(std::ceil(0.02 * previewNote) * cycleSamples);
    const auto windowSamples = static_cast<size_t>(2.0 * cycleSamples);
    for (size_t i = 0; i < startSamples; i++) {
        engine.nextSample();
    }
    std::vector<double> window(windowSamples);
    for (auto && value : window) {
        value = engine.nextSample();
    }

    std::vector<float> preview(points);
    for (size_t i = 0; i < points; i++) {
        const double position = static_cast<double>(i) / static_cast<double>(points - 1) * static_cast<double>(window.size() - 1);
        const auto index = static_cast<size_t>(position);
        const double fraction = position - static_cast<double>(index);
        const double next = window.at(std::min(index + 1, window.size() - 1));
        preview.at(i) = static_cast<float>(std::clamp(window.at(index) + (next - window.at(index)) * fraction, -1.0, 1.0));
    }
    return preview;
}

SynthOscillatorStage::Settings SynthDevice::oscillatorSettings() const
{
    SynthOscillatorStage::Settings settings;
    settings.levels = { m_mixVco1, m_mixVco2, m_mixVco3, m_mixVco4 };
    settings.shapes = { m_vco1Shape, m_vco2Shape, m_vco3Shape, m_vco4Shape };
    settings.crossModDepth = m_crossModDepth;
    settings.syncs = { false, m_vco2Sync, m_vco3Sync, m_vco4Sync };
    settings.vco2Ring = m_vco2Ring;
    return settings;
}

bool SynthDevice::isStacked(VoiceMode mode)
{
    return mode == VoiceMode::Unison || mode == VoiceMode::Supersaw || mode == VoiceMode::Drift;
}

int SynthDevice::voicesPerNote() const
{
    if (isStacked(m_voiceMode)) {
        return MaxVoices;
    }
    return m_voiceMode == VoiceMode::Dual ? 2 : 1;
}

namespace {

using Utils::Dsp::driftModeMaxCents;
using Utils::Dsp::supersawCentreGain;
using Utils::Dsp::supersawOffsets;
using Utils::Dsp::supersawSideGain;
using Utils::Dsp::voiceSpreadMaxSemitones;

//! How long a voice takes to fade out before a synced note resets its phase and envelopes. Long
//! enough to take the click off the note it interrupts, short enough that the millisecond it costs
//! that note's start sits far below anything the ear reads as timing.
constexpr double declickSeconds { 0.001 };

//! Floor for the amp envelope attack time so knob = 0 stays snappy without a 1-sample click.
constexpr double MinAmpAttackSeconds { 0.001 };

//! Which source a per-source filter target belongs to, and which of its two filters it is.
struct SourceFilterTarget
{
    size_t sourceIndex {};
    bool lowPass {};
};

//! Both target enums share the same ten entries in the same order -- VCO order with the multi
//! engine last, low pass then high pass -- so the ordinal alone says where a target points, and the
//! Mod EG and the two LFOs share one lookup instead of ten branches each.
std::optional<SourceFilterTarget> sourceFilterTargetOf(int target, int firstTarget)
{
    const int offset = target - firstTarget;
    if (offset < 0 || offset >= static_cast<int>(SynthDevice::VcoCount + 1) * 2) {
        return std::nullopt;
    }
    return SourceFilterTarget { static_cast<size_t>(offset / 2), offset % 2 == 0 };
}

//! How far a control has to be off its neutral end before the filter it belongs to is worth running.
constexpr float filterEngagedEpsilon { 0.001f };

} // namespace

bool SynthDevice::vcoFilterEngaged(size_t vcoIndex) const
{
    return vcoIndex < VcoCount && sourceFilterEngaged(vcoIndex);
}

bool SynthDevice::multiFilterEngaged() const
{
    return sourceFilterEngaged(MultiFilterIndex);
}

bool SynthDevice::sourceFilterEngaged(size_t sourceIndex) const
{
    if (sourceIndex >= SourceFilterCount) {
        return false;
    }

    if (m_sourceLpfCutoff[sourceIndex] < 1.0f - filterEngagedEpsilon
        || m_sourceHpfCutoff[sourceIndex] > filterEngagedEpsilon
        || m_sourceLpfResonance[sourceIndex] > filterEngagedEpsilon) {
        return true;
    }

    // A filter parked wide open is still engaged while something is sweeping it: the controls say
    // where the sweep starts, not whether there is one.
    const auto pointsHere = [sourceIndex](int target, int firstTarget) {
        const auto hit = sourceFilterTargetOf(target, firstTarget);
        return hit && hit->sourceIndex == sourceIndex;
    };
    return pointsHere(static_cast<int>(m_modTarget), static_cast<int>(ModTarget::Vco1Lpf))
      || pointsHere(static_cast<int>(m_lfoTarget), static_cast<int>(LfoTarget::Vco1Lpf))
      || pointsHere(static_cast<int>(m_lfo2Target), static_cast<int>(LfoTarget::Vco1Lpf));
}

double SynthDevice::voiceDetuneSemitones(size_t index) const
{
    switch (m_voiceMode) {
    case VoiceMode::Unison: {
        // Index normalized to -1..1 across the stack, so the end voices land on the shared spread and
        // the rest divide it evenly.
        constexpr double half = (MaxVoices - 1) / 2.0;
        return (static_cast<double>(index) - half) / half * std::pow(m_voiceDepth, 1.5) * voiceSpreadMaxSemitones;
    }
    case VoiceMode::Supersaw:
        // Normalized so the outermost voice lands on the stated spread; what matters is the spacing.
        return supersawOffsets.at(index) / std::abs(supersawOffsets.front()) * voiceSpreadMaxSemitones * std::pow(m_voiceDepth, 1.5);
    case VoiceMode::Drift:
        // Nothing fixed: the wander applied per sample in generateVoiceSample is the whole detune.
        return 0.0;
    case VoiceMode::Dual: {
        // The pair sits at the two ends of the same spread a unison stack opens up, which is what
        // makes dual read as unison with two voices rather than as a poly patch with half the notes.
        const double detuneSign = (index % 2 == 0) ? -1.0 : 1.0;
        return detuneSign * std::pow(m_voiceDepth, 1.5) * voiceSpreadMaxSemitones;
    }
    case VoiceMode::Poly:
    case VoiceMode::Mono:
    default:
        return 0.0;
    }
}

float SynthDevice::voiceLevel(size_t index) const
{
    if (m_voiceMode != VoiceMode::Supersaw) {
        return 1.0f;
    }
    const auto depth = static_cast<double>(m_voiceDepth);
    return static_cast<float>(supersawOffsets.at(index) == 0.0 ? supersawCentreGain(depth) : supersawSideGain(depth));
}

float SynthDevice::voiceStackNormalization() const
{
    // Equal-power: detuned voices are mutually uncorrelated for most of their beat cycle, so their
    // power sums and the compensation is the RMS of the level weights. Weighting by the actual
    // levels rather than the raw voice count matters for Supersaw, where a closed-up stack is one
    // voice and a wide one is six; a flat 1/sqrt(N) would leave it 8 dB down when closed.
    double power = 0.0;
    for (int i = 0; i < voicesPerNote(); i++) {
        const double weight = static_cast<double>(voiceLevel(static_cast<size_t>(i)));
        power += weight * weight;
    }
    return power > 0.0 ? static_cast<float>(1.0 / std::sqrt(power)) : 1.0f;
}

float SynthDevice::voiceSpreadPan(size_t slot) const
{
    // Voice-alternating distribution inspired by Behringer DeepMind: consecutive slots swap sides and
    // step in towards the centre, so any prefix of the sequence is still balanced left to right.
    const float side = (slot % 2 == 0) ? -1.0f : 1.0f;
    const float depth = 1.0f - static_cast<float>(slot / 2) * (2.0f / static_cast<float>(MaxVoices));
    return 0.5f + (side * depth * m_panSpread * 0.5f);
}

double SynthDevice::voiceDampingHz(size_t index) const
{
    if (m_voiceMode != VoiceMode::Supersaw && m_voiceMode != VoiceMode::Drift) {
        return 0.0;
    }

    // How far this voice sits from the centre of the stack, 0..1. Supersaw has a real spread to
    // measure; Drift has none, so the voice index stands in for it.
    const double distance = m_voiceMode == VoiceMode::Supersaw
      ? std::abs(supersawOffsets.at(index)) / std::abs(supersawOffsets.front())
      : static_cast<double>(index) / (MaxVoices - 1);

    // Full brightness at the centre, progressively darker outwards, and only as far as the depth
    // knob opens the stack up. The roughness lives in the top octaves, so this is where taking the
    // edge off costs the least character.
    constexpr double brightestHz = 20000.0;
    constexpr double darkestHz = 4000.0;
    const double amount = distance * static_cast<double>(m_voiceDepth);
    return brightestHz + (darkestHz - brightestHz) * amount;
}

void SynthDevice::renderVoice(Voice & voice, AudioContext & context, uint8_t oversampleFactor, uint32_t oversampledRate, double portamentoCoeff, double pbRatio, size_t index)
{
    updateVoiceParameters(voice, oversampledRate, index);

    // The 1/MaxVoices base is the headroom for a full chord: every voice sounding at once reaches
    // full scale. The stack normalization then keeps one note at the same level whatever the voice
    // mode, so switching modes changes the character and not the gain.
    const float gain = (1.0f / static_cast<float>(MaxVoices)) * voiceStackNormalization() * linearGainInternal() * voice.velocity * voiceLevel(index);

    const double dampingHz = voiceDampingHz(index);
    const bool damped = dampingHz > 0.0 && dampingHz < OnePoleFilter::maxCorner(oversampledRate);
    if (damped) {
        voice.unisonDamp.calculate(dampingHz, oversampledRate);
    }

    const double declickStep = 1.0 / std::max(1.0, declickSeconds * oversampledRate);

    float cachedPan = -1.0f;
    float panL = 0.0f;
    float panR = 0.0f;
    for (uint32_t i = 0; i < context.frameCount; i++) {
        for (uint8_t os = 0; os < oversampleFactor; os++) {
            // Ahead of the sample, so the note that is waiting lands on a voice already at zero
            // rather than one with a sample of the interrupted note still to emit.
            if (voice.pendingTrigger) {
                voice.declickGain -= declickStep;
                if (voice.declickGain <= 0.0) {
                    voice.applyTrigger(*voice.pendingTrigger, Voice::Phases { 0.0, 0.0, 0.0, 0.0 }, true);
                }
            }

            voice.glideFrequency += (voice.frequency - voice.glideFrequency) * portamentoCoeff;

            const ModulationValues mods = calculateModulation(voice, i);
            float voiceSample = generateVoiceSample(voice, mods, oversampledRate, pbRatio);
            if (damped) {
                voice.unisonDamp.process(static_cast<double>(voiceSample));
                voiceSample = static_cast<float>(voice.unisonDamp.lowPass());
            }
            const float finalHighRateSample = voiceSample * gain * static_cast<float>(voice.declickGain);

            const float voicePan = std::clamp(panInternal() + voice.pan - 0.5f + static_cast<float>(mods.panMod) * 0.5f, 0.0f, 1.0f);
            // Worked out again only when the pan moves, which without pan modulation is never
            if (voicePan != cachedPan) {
                cachedPan = voicePan;
                const double panAngle = static_cast<double>(voicePan) * std::numbers::pi * 0.5;
                panL = static_cast<float>(std::cos(panAngle));
                panR = static_cast<float>(std::sin(panAngle));
            }

            m_oversampledBuffer[(i * oversampleFactor + os) * 2] += finalHighRateSample * panL;
            m_oversampledBuffer[(i * oversampleFactor + os) * 2 + 1] += finalHighRateSample * panR;
        }
    }

    // A voice with a note waiting on it is not free, however silent the interrupted note has gone.
    if (voice.ampEg.isSilent() && !voice.pendingTrigger) {
        voice.active = false;
    }
}

void SynthDevice::updateVoiceParameters(Voice & voice, uint32_t oversampledRate, size_t index)
{
    voice.vco1.setSampleRate(oversampledRate);
    voice.vco2.setSampleRate(oversampledRate);
    voice.vco3.setSampleRate(oversampledRate);
    voice.vco4.setSampleRate(oversampledRate);
    voice.multi.setSampleRate(oversampledRate);
    voice.multi.setOversampleFactor(m_oversampleFactor);
    voice.lpf.setSampleRate(oversampledRate);
    voice.hpf.setSampleRate(oversampledRate);
    for (auto & stage : voice.drivenLpf) {
        stage.setSampleRate(oversampledRate);
        // Keeps the squash per unit of time rather than per sample, so a render at 4x sounds like
        // playback at 1x. See SaturatingSvf::setSaturationPerStep().
        stage.setSaturationPerStep(1.0 / static_cast<double>(std::max<uint8_t>(1, m_oversampleFactor)));
    }
    for (size_t i = 0; i < SourceFilterCount; i++) {
        voice.sourceLpf[i].setSampleRate(oversampledRate);
        voice.sourceHpf[i].setSampleRate(oversampledRate);
    }
    voice.ampEg.setSampleRate(oversampledRate);
    voice.modEg.setSampleRate(oversampledRate);
    voice.lfo.setSampleRate(oversampledRate);
    voice.lfo2.setSampleRate(oversampledRate);

    voice.lpf.setResonance(m_lpfResonance);
    voice.vco1.setWaveform(m_vco1Waveform);
    voice.vco2.setWaveform(m_vco2Waveform);
    voice.vco3.setWaveform(m_vco3Waveform);
    voice.vco4.setWaveform(m_vco4Waveform);
    for (auto * vco : { &voice.vco1, &voice.vco2, &voice.vco3, &voice.vco4 }) {
        vco->setSawShaping(SynthOscillatorStage::SawShaping);
    }
    voice.vco1.setShape(m_vco1Shape);
    voice.vco1.setRoundness(m_vco1Roundness);
    voice.vco2.setShape(m_vco2Shape);
    voice.vco2.setRoundness(m_vco2Roundness);
    voice.vco3.setShape(m_vco3Shape);
    voice.vco3.setRoundness(m_vco3Roundness);
    voice.vco4.setShape(m_vco4Shape);
    voice.vco4.setRoundness(m_vco4Roundness);
    voice.multi.setType(m_multiType);
    voice.multi.setShape(m_multiShape);
    voice.multi.setKeyTrack(m_multiKeyTrack);
    voice.multi.setNote(voice.note);
    voice.multi.setEngine(m_multiEngine);
    voice.multi.setVpmType(m_vpmType);
    voice.multi.setVpmRatioOffset(static_cast<size_t>(m_vpmRatioOffset));
    const auto offset = [](float value) { return static_cast<double>(value) * 2.0 - 1.0; };
    voice.multi.setVpmOffsets({ offset(m_vpmFeedback), offset(m_vpmNoiseDepth), offset(m_vpmShapeModInt),
                                offset(m_vpmModAttack), offset(m_vpmModDecay), offset(m_vpmModKeyTrack) });

    // The detune has to follow the depth knob while a note sounds, not only at the note on.
    if (isStacked(m_voiceMode) || m_voiceMode == VoiceMode::Dual) {
        voice.frequency = midiNoteToFreq(voice.note) * m_voiceDetuneRatios.at(index);
    }

    // Mono always sounds the same voice, so its position comes from the slot the note was given
    // rather than the voice index, which would pin every note to the same side of the field. Dual
    // takes the outermost pair of slots for every pair of voices, so both halves of a note are hard
    // against the edges of the spread whichever pair the note was given.
    voice.pan = voiceSpreadPan(m_voiceMode == VoiceMode::Mono     ? m_monoPanSlot.value_or(0)
                                 : m_voiceMode == VoiceMode::Dual ? index % 2
                                                                  : index);
}

void SynthDevice::applyGlobalEffects(AudioContext & context)
{
    const uint8_t oversampleFactor = clampOversampleFactor(context.oversampleFactor);
    m_dcBlockerL.setSampleRate(context.sampleRate);
    m_dcBlockerR.setSampleRate(context.sampleRate);
    m_delayLfo.setSampleRate(context.sampleRate);
    m_delayLfo2.setSampleRate(context.sampleRate);
    const auto pointsAtDelay = [](LfoTarget target) {
        return target == LfoTarget::DelayLpf || target == LfoTarget::DelayHpf;
    };
    const bool delayModulated = pointsAtDelay(m_lfoTarget) || pointsAtDelay(m_lfo2Target);
    std::array<float, 4> highL {};
    std::array<float, 4> highR {};
    for (uint32_t i = 0; i < context.frameCount; i++) {
        for (uint8_t os = 0; os < oversampleFactor; os++) {
            highL[os] = m_oversampledBuffer[(i * oversampleFactor + os) * 2];
            highR[os] = m_oversampledBuffer[(i * oversampleFactor + os) * 2 + 1];
        }

        double l = m_dcBlockerL.process(static_cast<double>(m_downsamplerL.process(highL.data(), oversampleFactor)));
        double r = m_dcBlockerR.process(static_cast<double>(m_downsamplerR.process(highR.data(), oversampleFactor)));

        // Skipped while dry: the effect runs at a Mix of zero as well, and every Synth would pay
        // for a chorus nobody turned on.
        if (m_chorusMix >= 0.001f) {
            if (!m_chorusRunning) {
                m_chorus.reset();
                m_chorusRunning = true;
            }
            m_chorus.process(l, r);
        } else {
            m_chorusRunning = false;
        }

        if (delayModulated) {
            const double lfoValue = (m_lfoFreeRun ? m_globalLfoBlock[i] : m_delayLfo.nextSample()) * m_lfoInt;
            const double lfo2Value = (m_lfo2FreeRun ? m_globalLfo2Block[i] : m_delayLfo2.nextSample()) * m_lfo2Int;
            m_delay.setFeedbackLpfModulation(delayFilterModulation(LfoTarget::DelayLpf, lfoValue, lfo2Value));
            m_delay.setFeedbackHpfModulation(delayFilterModulation(LfoTarget::DelayHpf, lfoValue, lfo2Value));
        } else {
            m_delay.setFeedbackLpfModulation(0.0);
            m_delay.setFeedbackHpfModulation(0.0);
        }

        // Ahead of the delay, not after it: the feedback path would otherwise integrate the offset.
        m_delay.process(l, r);

        context.buffer[i * 2] += l;
        context.buffer[i * 2 + 1] += r;
    }
}

bool SynthDevice::hasActiveAudio() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return std::ranges::any_of(m_voices, [](const auto & voice) { return voice.active; });
}

void SynthDevice::advanceIdle(const AudioContext & context)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_globalLfo.setSampleRate(context.sampleRate);
    m_globalLfo2.setSampleRate(context.sampleRate);
    m_globalLfo.advance(context.frameCount);
    m_globalLfo2.advance(context.frameCount);
    publishLfoLeds();
}

void SynthDevice::renderGlobalLfos(const AudioContext & context)
{
    m_globalLfo.setSampleRate(context.sampleRate);
    m_globalLfo2.setSampleRate(context.sampleRate);
    if (m_globalLfoBlock.size() < context.frameCount) {
        m_globalLfoBlock.resize(context.frameCount);
        m_globalLfo2Block.resize(context.frameCount);
    }
    for (uint32_t i = 0; i < context.frameCount; i++) {
        m_globalLfoBlock[i] = m_globalLfo.nextSample();
        m_globalLfo2Block[i] = m_globalLfo2.nextSample();
    }
    publishLfoLeds();
}

void SynthDevice::publishLfoLeds()
{
    // Without Free Run every note has its own LFO, and with no note sounding there is none to show.
    // Checked on every block, rendered or not: the engine renders a silent device too, for one with
    // events scheduled or an effect tail still ringing.
    const bool sounding = hasActiveAudio();
    publishLfoLed(0, m_lfoFreeRun || sounding ? m_globalLfo.shapeValue() : LfoLedDark);
    publishLfoLed(1, m_lfo2FreeRun || sounding ? m_globalLfo2.shapeValue() : LfoLedDark);
}

void SynthDevice::processDeviceMidiNoteOn(uint8_t note, uint8_t velocity)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOn(note, velocity);
}

void SynthDevice::processDeviceMidiNoteOff(uint8_t note)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    handleNoteOff(note);
}

void SynthDevice::processDeviceMidiCc(uint8_t controller, uint8_t value, uint8_t)
{
    using namespace MidiCcMapping;

    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (controller == static_cast<uint8_t>(Controller::ResetAllControllers)) {
            changed |= clearAutomationInternal();
        } else {
            const float val = static_cast<float>(value) / 127.0f;
            if (controller == static_cast<uint8_t>(Controller::ChannelVolumeMSB)) {
                changed |= updateVolumeParameter(faderPositionFromMidiCc(value), false);
            } else if (controller == static_cast<uint8_t>(Controller::PanMSB)) {
                changed |= updatePanParameter(val, false);
            } else if (controller == static_cast<uint8_t>(Controller::SoundController2)) { // Resonance
                m_lpfResonance = val;
                if (const auto p = parameter(Constants::NahdXml::xmlKeyLpfResonance().toStdString()); p) {
                    p->get().setAutomationValue(val);
                    syncParameters();
                    changed = true;
                }
            } else if (controller == static_cast<uint8_t>(Controller::SoundController5)) { // Cutoff
                m_lpfCutoff = val;
                if (const auto p = parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString()); p) {
                    p->get().setAutomationValue(val);
                    syncParameters();
                    changed = true;
                }
            } else if (controller == static_cast<uint8_t>(Controller::GeneralPurpose6)) { // HPF Cutoff
                m_hpfCutoff = val;
                if (const auto p = parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p) {
                    p->get().setAutomationValue(val);
                    syncParameters();
                    changed = true;
                }
            }
        }
    }

    if (changed) {
        emit parametersChanged();
    }
}

void SynthDevice::processMidiAllNotesOff()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    for (auto && voice : m_voices) {
        // A note still waiting out its declick has not sounded yet and must not start now: this is
        // the one place that can reach it before the fade does.
        voice.cancelPendingTrigger();
        if (voice.active) {
            voice.release();
        }
    }
}

void SynthDevice::setBpm(float bpm)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_delay.setBpm(bpm);
}

void SynthDevice::reset()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    Device::reset();
    resetAudio();
    syncParameters();
}

void SynthDevice::resetDeviceAudio()
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_rng.seed(RngSeed);
    initializeVoiceDrift();
    for (auto && voice : m_voices) {
        voice.reset();
    }
    m_chorus.reset();
    m_chorusRunning = false;
    m_delay.reset();
    m_delayLfo.reset();
    m_delayLfo2.reset();
    m_globalLfo.reset();
    m_globalLfo2.reset();
    m_downsamplerL.reset();
    m_downsamplerR.reset();
    m_dcBlockerL.reset();
    m_dcBlockerR.reset();
    m_polyNextVoice = 0;
    m_dualNextPair = 0;
    m_monoPanSlot.reset();
    m_nextTriggerId = 1;
}

double SynthDevice::voiceGlideFrequency(size_t index) const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return index < m_voices.size() ? m_voices.at(index).glideFrequency : 0.0;
}

void SynthDevice::handleNoteOn(uint8_t note, uint8_t velocity)
{
    const double freq = midiNoteToFreq(note);
    const float vel = static_cast<float>(velocity) / 127.0f;
    const float finalVel = std::clamp((1.0f - m_ampVelocitySensitivity) + m_ampVelocitySensitivity * vel, 0.0f, 1.0f);

    const bool silent = std::ranges::none_of(m_voices, [](auto && voice) { return voice.active; });
    if (silent) {
        m_delayLfo.trigger();
        m_delayLfo2.trigger();
    }
    // A free-running LFO only has its delay restarted, and only by a note out of silence. Otherwise
    // it restarts with every note, as the voice the note lands on does.
    const auto restartGlobalLfo = [silent](Lfo & lfo, bool freeRun) {
        if (!freeRun) {
            lfo.trigger();
        } else if (silent) {
            lfo.restartEnvelope();
        }
    };
    restartGlobalLfo(m_globalLfo, m_lfoFreeRun);
    restartGlobalLfo(m_globalLfo2, m_lfo2FreeRun);

    if (m_voiceMode == VoiceMode::Mono) {
        // Mono keeps the sounding voice alive on purpose, so the release-first pass below would undo
        // the legato it exists to produce.
        handleMonoNoteOn(note, freq, finalVel);
        return;
    }

    // First release any existing voices for this note to avoid multiple voices sustaining for the same note in poly
    for (auto && voice : m_voices) {
        if (voice.active && voice.note == note && voice.ampEg.state() != AdsrEnvelope::State::Release) {
            voice.release();
        }
    }

    if (m_voiceMode == VoiceMode::Poly) {
        std::optional<size_t> bestVoice;

        // 1. Try to find an idle voice (Round-Robin) so repeated notes rotate and alternate pan spread
        for (size_t i = 0; i < MaxVoices; i++) {
            const size_t voiceIndex = (m_polyNextVoice + i) % MaxVoices;
            if (!m_voices.at(voiceIndex).active) {
                bestVoice = voiceIndex;
                break;
            }
        }

        // 2. Steal a voice
        if (!bestVoice) {
            // Prefer voices in Release state (quietest first)
            float lowestAmp = 2.0f;
            for (size_t i = 0; i < MaxVoices; i++) {
                if (m_voices.at(i).ampEg.state() == AdsrEnvelope::State::Release) {
                    const float currentAmp = static_cast<float>(m_voices.at(i).ampEg.value());
                    if (currentAmp < lowestAmp) {
                        lowestAmp = currentAmp;
                        bestVoice = i;
                    }
                }
            }

            // If no voice in Release state, steal the oldest voice
            if (!bestVoice) {
                uint64_t oldestTriggerId { std::numeric_limits<uint64_t>::max() };
                for (size_t i = 0; i < MaxVoices; i++) {
                    if (m_voices.at(i).triggerId < oldestTriggerId) {
                        oldestTriggerId = m_voices.at(i).triggerId;
                        bestVoice = i;
                    }
                }
            }
        }

        if (bestVoice) {
            m_polyNextVoice = (bestVoice.value() + 1) % MaxVoices;
            const Trigger trigger { note, m_nextTriggerId++, freq, voiceSpreadPan(bestVoice.value()), finalVel, m_portamento <= 0.001f };
            startVoice(m_voices.at(bestVoice.value()), trigger, 0);
        }
    } else if (isStacked(m_voiceMode)) {
        const uint64_t tid { m_nextTriggerId++ };
        for (size_t i = 0; i < MaxVoices; i++) {
            const double voiceFreq = freq * m_voiceDetuneRatios.at(i);
            const Trigger trigger { note, tid, voiceFreq, voiceSpreadPan(i), finalVel, m_portamento <= 0.001f };
            startVoice(m_voices.at(i), trigger, i);
        }
    } else {
        // Dual: pair voices (0,1), (2,3), (4,5) — each pair plays one note with two detuned sub-voices
        constexpr size_t numPairs = MaxVoices / 2;
        std::optional<size_t> bestPair;

        // 1. Affinity: reuse a pair already playing this note
        for (size_t p = 0; p < numPairs; p++) {
            if (m_voices.at(p * 2).active && m_voices.at(p * 2).note == note) {
                bestPair = p;
                break;
            }
        }

        // 2. Round-robin free pair (both voices must be idle)
        if (!bestPair) {
            for (size_t i = 0; i < numPairs; i++) {
                const size_t p = (m_dualNextPair + i) % numPairs;
                if (!m_voices.at(p * 2).active && !m_voices.at(p * 2 + 1).active) {
                    bestPair = p;
                    m_dualNextPair = (p + 1) % numPairs;
                    break;
                }
            }
        }

        // 3. Steal oldest pair
        if (!bestPair) {
            uint64_t oldestId = std::numeric_limits<uint64_t>::max();
            for (size_t p = 0; p < numPairs; p++) {
                if (m_voices.at(p * 2).triggerId < oldestId) {
                    oldestId = m_voices.at(p * 2).triggerId;
                    bestPair = p;
                }
            }
        }

        if (bestPair) {
            const size_t v0 = bestPair.value() * 2;
            const size_t v1 = v0 + 1;
            const uint64_t tid = m_nextTriggerId++;

            // v0 is always even and v1 always odd, so the detune and the pan follow the voice index
            // exactly as they do in updateVoiceParameters and the two paths cannot drift apart.
            const double freq0 = freq * m_voiceDetuneRatios.at(v0);
            const double freq1 = freq * m_voiceDetuneRatios.at(v1);

            const float pan0 = voiceSpreadPan(v0 % 2);
            const float pan1 = voiceSpreadPan(v1 % 2);
            const bool resetGlide = m_portamento <= 0.001f;

            startVoice(m_voices.at(v0), Trigger { note, tid, freq0, pan0, finalVel, resetGlide }, 0);
            startVoice(m_voices.at(v1), Trigger { note, tid, freq1, pan1, finalVel, resetGlide }, 1);
        }
    }
}

void SynthDevice::handleMonoNoteOn(uint8_t note, double frequency, float velocity)
{
    auto & voice = m_voices.front();

    // A note that starts from silence takes the next pan slot, so a mono line still travels across
    // the field the way successive poly voices would. A note arriving over a sounding one belongs to
    // the same gesture and stays where that gesture began, which also keeps the pan from jumping
    // under a tone that never falls silent between the two.
    if (!voice.active || voice.ampEg.state() == AdsrEnvelope::State::Release) {
        m_monoPanSlot = m_monoPanSlot ? (m_monoPanSlot.value() + 1) % MaxVoices : 0;
    }
    const float pan = voiceSpreadPan(m_monoPanSlot.value_or(0));

    // Every note gets its own attack — the envelopes retrigger even mid-glide, which is what keeps a
    // mono line articulate. With Phase Sync off the pitch is the only thing that carries over: the
    // glide frequency is left where the last note put it, so the oscillators travel to the new note
    // rather than jumping, and their phase runs on undisturbed. Phase Sync trades that continuity
    // for an identical start to every note, which is the point of the switch; the glide is unharmed
    // either way.
    startVoice(voice, Trigger { note, m_nextTriggerId++, frequency, pan, velocity, m_portamento <= 0.001f }, 0);
}

void SynthDevice::startVoice(Voice & voice, const Trigger & trigger, size_t stackIndex)
{
    if (m_vco1Sync) {
        voice.triggerSynced(trigger);
    } else {
        voice.triggerFree(trigger, startPhase(stackIndex));
    }
}

namespace {

//! Where each voice of a stack starts at 0% Phase Randomness, as a fraction of a cycle.
//!
//! Every phase is a multiple of 1/31, and the six multiples form a perfect difference set modulo 31:
//! each of the thirty differences between two of them occurs exactly once. Six copies of a wave at
//! these phases therefore sum, at every harmonic but every 31st, to exactly 5/6 of the power six
//! randomly phased copies give on average -- as even as six phases can be. A stack started from them
//! is never in phase with itself, which is what Phase Sync is and why it sweeps like a laser as the
//! detune pulls the copies apart, and never deep in cancellation, which is what makes one randomly
//! started note quieter than the next.
//!
//! Which voice gets which phase matters as well: the detune moves the voices apart from the moment
//! they start, and this assignment, chosen by measuring the first 50 ms of a saw, square, triangle and
//! sine stack over the playable range at quarter, half and full depth, stays within half a decibel
//! of what random phases give on average. The multiplier of 21 and the order are that search's pick.
constexpr std::array<double, 6> stackStartPhases { 6.0 / 31.0, 13.0 / 31.0, 0.0 / 31.0, 1.0 / 31.0, 21.0 / 31.0, 4.0 / 31.0 };

} // namespace

double SynthDevice::startPhase(size_t stackIndex) const
{
    // Exactly the draw there always was, so that a project left at the default renders sample for
    // sample as it did before the control existed: one draw fewer or more would move every later one.
    if (m_phaseRandomness >= 1.0f) {
        return m_phaseDist(m_rng);
    }
    const double fixed = stackStartPhases.at(stackIndex % stackStartPhases.size());
    if (m_phaseRandomness <= 0.0f) {
        return fixed;
    }
    // Part of the way from the fixed phase towards a random one, the short way round the cycle. The
    // draw comes from the same seeded generator as ever, so any setting renders the same every time.
    return Utils::Dsp::partlyRandomPhase(fixed, m_phaseDist(m_rng), m_phaseRandomness);
}

void SynthDevice::handleNoteOff(uint8_t note)
{
    for (auto && voice : m_voices) {
        if (voice.active && voice.note == note) {
            voice.release();
        }
    }
}

double SynthDevice::midiNoteToFreq(uint8_t note) const
{
    static const auto table = [] {
        std::array<double, 128> frequencies {};
        for (size_t i = 0; i < frequencies.size(); i++) {
            frequencies[i] = 440.0 * std::pow(2.0, (static_cast<int>(i) - 69) / 12.0);
        }
        return frequencies;
    }();
    return table[note & 0x7Fu];
}

SynthDevice::ModulationValues SynthDevice::calculateModulation(Voice & voice, uint32_t frame) const
{
    ModulationValues mods;
    mods.ampEnvelope = voice.ampEg.nextSample();
    const double modEnv = voice.modEg.nextSample() * m_modInt;
    const double lfoVal = (m_lfoFreeRun ? m_globalLfoBlock[frame] : voice.lfo.nextSample()) * m_lfoInt;
    const double lfo2Val = (m_lfo2FreeRun ? m_globalLfo2Block[frame] : voice.lfo2.nextSample()) * m_lfo2Int;

    mods.cutoffMod = (m_modTarget == ModTarget::Cutoff) ? modEnv : 0.0;
    if (m_lfoTarget == LfoTarget::Cutoff) {
        mods.cutoffMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Cutoff) {
        mods.cutoffMod += lfo2Val;
    }

    // The high pass, which used to be the one filter corner nothing could reach. Moving it with the
    // low pass is what carries a band up through the spectrum instead of just opening the top.
    mods.hpfCutoffMod = (m_modTarget == ModTarget::HpfCutoff) ? modEnv : 0.0;
    if (m_lfoTarget == LfoTarget::HpfCutoff) {
        mods.hpfCutoffMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::HpfCutoff) {
        mods.hpfCutoffMod += lfo2Val;
    }

    mods.shapeMod = (m_modTarget == ModTarget::Shape) ? modEnv : 0.0;
    if (m_lfoTarget == LfoTarget::Shape) {
        mods.shapeMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Shape) {
        mods.shapeMod += lfo2Val;
    }

    mods.vco1PitchMod = (m_modTarget == ModTarget::Pitch1) ? modEnv : 0.0;
    mods.vco2PitchMod = (m_modTarget == ModTarget::Pitch2) ? modEnv : 0.0;
    mods.vco3PitchMod = (m_modTarget == ModTarget::Pitch3) ? modEnv : 0.0;
    mods.vco4PitchMod = (m_modTarget == ModTarget::Pitch4) ? modEnv : 0.0;
    if (m_modTarget == ModTarget::Pitch) {
        mods.multiPitchMod += modEnv;
        mods.vco1PitchMod += modEnv;
        mods.vco2PitchMod += modEnv;
        mods.vco3PitchMod += modEnv;
        mods.vco4PitchMod += modEnv;
    }

    if (m_lfoTarget == LfoTarget::Pitch) {
        mods.multiPitchMod += lfoVal;
        mods.vco1PitchMod += lfoVal;
        mods.vco2PitchMod += lfoVal;
        mods.vco3PitchMod += lfoVal;
        mods.vco4PitchMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Pitch) {
        mods.multiPitchMod += lfo2Val;
        mods.vco1PitchMod += lfo2Val;
        mods.vco2PitchMod += lfo2Val;
        mods.vco3PitchMod += lfo2Val;
        mods.vco4PitchMod += lfo2Val;
    }

    if (m_lfoTarget == LfoTarget::Pitch1) {
        mods.vco1PitchMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Pitch1) {
        mods.vco1PitchMod += lfo2Val;
    }
    if (m_lfoTarget == LfoTarget::Pitch2) {
        mods.vco2PitchMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Pitch2) {
        mods.vco2PitchMod += lfo2Val;
    }
    if (m_lfoTarget == LfoTarget::Pitch3) {
        mods.vco3PitchMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Pitch3) {
        mods.vco3PitchMod += lfo2Val;
    }
    if (m_lfoTarget == LfoTarget::Pitch4) {
        mods.vco4PitchMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Pitch4) {
        mods.vco4PitchMod += lfo2Val;
    }

    mods.volumeMod = (m_modTarget == ModTarget::Volume) ? modEnv : 0.0;
    if (m_lfoTarget == LfoTarget::Volume) {
        mods.volumeMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Volume) {
        mods.volumeMod += lfo2Val;
    }

    mods.resonanceMod = (m_modTarget == ModTarget::Resonance) ? modEnv : 0.0;
    if (m_lfoTarget == LfoTarget::Resonance) {
        mods.resonanceMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Resonance) {
        mods.resonanceMod += lfo2Val;
    }

    // The per-oscillator filters. Whichever of the three sources points at one of them adds to that
    // oscillator's own modulation rather than to the voice's filter.
    const auto addVcoFilterMod = [&mods](int target, int firstTarget, double amount) {
        if (const auto hit = sourceFilterTargetOf(target, firstTarget); hit) {
            auto & destination = hit->lowPass ? mods.sourceLpfCutoffMod : mods.sourceHpfCutoffMod;
            destination[hit->sourceIndex] += amount;
        }
    };
    addVcoFilterMod(static_cast<int>(m_modTarget), static_cast<int>(ModTarget::Vco1Lpf), modEnv);
    addVcoFilterMod(static_cast<int>(m_lfoTarget), static_cast<int>(LfoTarget::Vco1Lpf), lfoVal);
    addVcoFilterMod(static_cast<int>(m_lfo2Target), static_cast<int>(LfoTarget::Vco1Lpf), lfo2Val);

    mods.panMod = (m_modTarget == ModTarget::Pan) ? modEnv : 0.0;
    if (m_lfoTarget == LfoTarget::Pan) {
        mods.panMod += lfoVal;
    }
    if (m_lfo2Target == LfoTarget::Pan) {
        mods.panMod += lfo2Val;
    }

    return mods;
}

double SynthDevice::drivenLowPass(Voice & voice, double input, double cutoff, double resonance, uint32_t oversampledRate) const
{
    // The same corner the linear filter would land on, in Hz rather than in knob travel: the two
    // filters map their cutoff differently, and a patch must not change pitch of tone when Drive
    // comes off the stop.
    if (cutoff != voice.lastDrivenCutoff || oversampledRate != voice.lastDrivenSampleRate) {
        const double maxFreq = std::min(20000.0, oversampledRate * 0.49);
        voice.cachedDrivenFreq = 20.0 * std::exp2(cutoff * std::log2(maxFreq / 20.0));
        voice.lastDrivenCutoff = cutoff;
        voice.lastDrivenSampleRate = oversampledRate;
    }
    const double frequency = voice.cachedDrivenFreq;

    // Drive is level into the filter and the same level back out of it, rather than a ceiling that
    // comes down: the loop saturates at unity either way, and dividing out what was put in is what
    // keeps a patch at the level it was while it gains the harmonics. Small signals therefore pass
    // through unchanged and it is the peaks and the resonance that fold, which is what an
    // overdriven VCF does and what no amount of distortion in front of a linear filter can imitate.
    const int stages = static_cast<int>(m_lpfSlope) == 0 ? 1 : 2;

    double value = input * m_drivenGain;
    for (int i = 0; i < stages; i++) {
        auto & stage = voice.drivenLpf[static_cast<size_t>(i)];
        stage.setCutoff(frequency);
        stage.setResonance(resonance);
        stage.setSaturation(1.0);
        value = stage.process(value);
    }
    // What comes back is a few dB louder than what went in, since the fold is what stops the level
    // rising with the gain rather than anything taking it away. Most of that is given back here, so
    // that turning the knob is a change of tone and not a change of level: what is left is the
    // decibel or two an overdriven filter is supposed to gain.
    return value * m_drivenInvMakeup;
}

float SynthDevice::generateVoiceSample(Voice & voice, const ModulationValues & mods, double oversampledRate, double pbRatio)
{
    double vco1Freq = voice.glideFrequency * m_vco1BasePitchRatio * pbRatio;
    double vco2Freq = voice.glideFrequency * m_vco2BasePitchRatio * pbRatio;
    double vco3Freq = voice.glideFrequency * m_vco3BasePitchRatio * pbRatio;
    double vco4Freq = voice.glideFrequency * m_vco4BasePitchRatio * pbRatio;
    // The multi engine's octave counts from 16', so 8' (one) plays the note itself.
    double multiFreq = voice.glideFrequency * m_multiBasePitchRatio * pbRatio;
    if (mods.multiPitchMod != 0.0) {
        multiFreq *= std::exp2(mods.multiPitchMod);
    }

    if (mods.vco1PitchMod != 0.0) {
        vco1Freq *= std::exp2(mods.vco1PitchMod);
    }
    if (mods.vco2PitchMod != 0.0) {
        vco2Freq *= std::exp2(mods.vco2PitchMod);
    }
    if (mods.vco3PitchMod != 0.0) {
        vco3Freq *= std::exp2(mods.vco3PitchMod);
    }
    if (mods.vco4PitchMod != 0.0) {
        vco4Freq *= std::exp2(mods.vco4PitchMod);
    }

    // Drift voice mode has no fixed detune, so the wander is the detune: the depth knob feeds the
    // same per-voice oscillator drift the Drift parameter uses, on top of whatever that is set to.
    // Each voice has its own rate, and the rates are mutually irrational enough that no two voices
    // ever settle into a steady beat, which is what keeps the stack from combing.
    const double driftCents = static_cast<double>(m_oscillatorDrift) * 5.0
      + (m_voiceMode == VoiceMode::Drift ? static_cast<double>(m_voiceDepth) * driftModeMaxCents : 0.0);
    if (driftCents > 0.0) {
        voice.driftPhase = std::fmod(voice.driftPhase + voice.driftRate / oversampledRate, 1.0);
        const double driftRatio = std::exp2(driftCents / 1200.0 * std::sin(voice.driftPhase * (2.0 * M_PI)));
        vco1Freq *= driftRatio;
        vco2Freq *= driftRatio;
        vco3Freq *= driftRatio;
        vco4Freq *= driftRatio;
        multiFreq *= driftRatio;
    }

    // And the same thing one level down, which is the one two oscillators can hear on each other.
    // The drift above moves the whole voice by a single ratio, so a stack of VCOs at one pitch keeps
    // whatever phase relationship it started the note with forever, however far that knob is turned
    // up: it sums to one static waveform. Here each oscillator wanders on a course of its own, so a
    // pair of them beats slowly, never at a steady rate. A single sine each closed them in and parted
    // them again on a regular cycle, which swept the comb of their sum like a flanger.
    const double instabilityCents = static_cast<double>(m_oscillatorInstability) * InstabilityMaxCents;
    if (instabilityCents > 0.0) {
        const auto wander = [&](size_t index) {
            return std::exp2(instabilityCents / 1200.0 * voice.oscDrifts[index].next(oversampledRate));
        };
        vco1Freq *= wander(0);
        vco2Freq *= wander(1);
        vco3Freq *= wander(2);
        vco4Freq *= wander(3);
    }

    // Each source's own filter section, between it and the mix. Skipped whole while nothing has
    // been asked of it, which is where every patch that predates these controls sits.
    const auto filterSource = [this, &voice, &mods](size_t index, double value) {
        if (!m_sourceFilterEngagedThisBlock[index]) {
            return value;
        }
        auto & lpf = voice.sourceLpf[index];
        auto & hpf = voice.sourceHpf[index];
        lpf.setCutoff(std::clamp(static_cast<double>(m_sourceLpfCutoff[index]) + mods.sourceLpfCutoffMod[index], 0.0, 1.0));
        lpf.setResonance(m_sourceLpfResonance[index]);
        lpf.setOrder(static_cast<int>(m_sourceLpfSlope[index]) == 0 ? 2 : 4);
        hpf.setCutoff(std::clamp(static_cast<double>(m_sourceHpfCutoff[index]) + mods.sourceHpfCutoffMod[index], 0.0, 1.0));
        hpf.setOrder(static_cast<int>(m_sourceHpfSlope[index]) == 0 ? 2 : 4);
        return static_cast<double>(hpf.process(lpf.process(value)));
    };

    const auto vcoValues = SynthOscillatorStage::process({ voice.vco1, voice.vco2, voice.vco3, voice.vco4 }, { vco1Freq, vco2Freq, vco3Freq, vco4Freq },
                                                         m_oscillatorsRunningThisBlock, m_oscillatorSettingsThisBlock, mods.shapeMod, oversampledRate);
    double vco1Val = vcoValues.at(0);
    double vco2Val = vcoValues.at(1);
    double vco3Val = vcoValues.at(2);
    double vco4Val = vcoValues.at(3);

    double multiVal = 0.0;
    if (m_multiLevel >= 0.001f) {
        voice.multi.setFrequency(multiFreq);
        multiVal = voice.multi.nextSample();
    }

    // VCO1's filter runs here rather than where the sample was taken: the cross mod above reads the
    // raw oscillator, so filtering it would change the character of every patch that uses cross mod
    // rather than only what VCO1 contributes to the mix.
    vco1Val = filterSource(0, vco1Val);
    vco2Val = filterSource(1, vco2Val);
    vco3Val = filterSource(2, vco3Val);
    vco4Val = filterSource(3, vco4Val);
    multiVal = filterSource(MultiFilterIndex, multiVal);

    const double mix = (vco1Val * m_mixVco1) + (vco2Val * m_mixVco2) + (vco3Val * m_mixVco3) + (vco4Val * m_mixVco4) + (multiVal * m_multiLevel);
    // Headroom for four oscillators and the multi engine. Left where three sources put it: the
    // fourth starts silent, so a patch that never reaches for it keeps the level it always had, and
    // one that does is asking for more sound rather than for the same sound quieter.
    const double mixHeadroom = mix * 0.4;

    // Filter
    const double cutoffMod = mods.cutoffMod + (voice.note - 60.0) / 127.0 * m_filterKeyTrack;
    const double lpfCutoff = std::clamp(m_lpfCutoff + cutoffMod, 0.0, 1.0);
    const float lpfResonance = std::clamp(m_lpfResonance + static_cast<float>(mods.resonanceMod), 0.0f, 1.0f);

    double lowPassed = 0.0;
    if (m_filterDrive > 0.001f) {
        lowPassed = drivenLowPass(voice, mixHeadroom, lpfCutoff, lpfResonance, static_cast<uint32_t>(oversampledRate));
    } else {
        voice.lpf.setCutoff(lpfCutoff);
        voice.lpf.setResonance(lpfResonance);
        // Two poles or four, per filter. Set here with the rest of their settings rather than once when
        // the voice is made, so that changing one reaches a note that is already sounding.
        voice.lpf.setOrder(static_cast<int>(m_lpfSlope) == 0 ? 2 : 4);
        lowPassed = voice.lpf.process(mixHeadroom);
    }
    voice.hpf.setOrder(static_cast<int>(m_hpfSlope) == 0 ? 2 : 4);
    voice.hpf.setCutoff(std::clamp(m_hpfCutoff + mods.hpfCutoffMod, 0.0, 1.0));
    const float filtered = voice.hpf.process(static_cast<float>(lowPassed));
    const float ampMod = static_cast<float>(std::max(0.0, 1.0 + mods.volumeMod));
    return filtered * static_cast<float>(mods.ampEnvelope) * ampMod;
}

int SynthDevice::lpfSlope() const
{
    return static_cast<int>(m_lpfSlope);
}

void SynthDevice::setLpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLpfSlope().toStdString(), slope);
}

int SynthDevice::hpfSlope() const
{
    return static_cast<int>(m_hpfSlope);
}

void SynthDevice::setHpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyHpfSlope().toStdString(), slope);
}

void SynthDevice::syncParameters()
{
    Device::syncParameters();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLpfSlope().toStdString()); p)
        m_lpfSlope = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyHpfSlope().toStdString()); p)
        m_hpfSlope = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco1Waveform().toStdString()); p)
        m_vco1Waveform = static_cast<PolyBlepOscillator::Waveform>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco1Octave().toStdString()); p)
        m_vco1Octave = p->get().xmlValue();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco1Pitch().toStdString()); p)
        m_vco1Pitch = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco1Shape().toStdString()); p)
        m_vco1Shape = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco1Roundness().toStdString()); p)
        m_vco1Roundness = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco1Sync().toStdString()); p)
        m_vco1Sync = p->get().value() > 0.5f;
    if (const auto p = parameter(Constants::NahdXml::xmlKeyPhaseRandomness().toStdString()); p)
        m_phaseRandomness = std::clamp(p->get().value(), 0.0f, 1.0f);

    const double vco1PitchOffset = ParameterMapper::mapCubicCentered(m_vco1Pitch * 2.0 - 1.0, -2400, 2400);
    m_vco1BasePitchRatio = std::pow(2.0, (m_vco1Octave * 12.0 + vco1PitchOffset / 100.0) / 12.0);

    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco2Waveform().toStdString()); p)
        m_vco2Waveform = static_cast<PolyBlepOscillator::Waveform>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco2Octave().toStdString()); p)
        m_vco2Octave = p->get().xmlValue();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco2Pitch().toStdString()); p)
        m_vco2Pitch = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco2Shape().toStdString()); p)
        m_vco2Shape = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco2Roundness().toStdString()); p)
        m_vco2Roundness = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco2Sync().toStdString()); p)
        m_vco2Sync = p->get().value() > 0.5f;
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco2Ring().toStdString()); p)
        m_vco2Ring = p->get().value() > 0.5f;

    const double vco2PitchOffset = ParameterMapper::mapCubicCentered(m_vco2Pitch * 2.0 - 1.0, -2400, 2400);
    m_vco2BasePitchRatio = std::pow(2.0, (m_vco2Octave * 12.0 + vco2PitchOffset / 100.0) / 12.0);

    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco3Waveform().toStdString()); p)
        m_vco3Waveform = static_cast<PolyBlepOscillator::Waveform>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco3Octave().toStdString()); p)
        m_vco3Octave = p->get().xmlValue();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco3Pitch().toStdString()); p)
        m_vco3Pitch = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco3Shape().toStdString()); p)
        m_vco3Shape = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco3Roundness().toStdString()); p)
        m_vco3Roundness = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco3Sync().toStdString()); p)
        m_vco3Sync = p->get().value() > 0.5f;

    const double vco3PitchOffset = ParameterMapper::mapCubicCentered(m_vco3Pitch * 2.0 - 1.0, -2400, 2400);
    m_vco3BasePitchRatio = std::pow(2.0, (m_vco3Octave * 12.0 + vco3PitchOffset / 100.0) / 12.0);

    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco4Waveform().toStdString()); p)
        m_vco4Waveform = static_cast<PolyBlepOscillator::Waveform>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco4Octave().toStdString()); p)
        m_vco4Octave = p->get().xmlValue();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco4Pitch().toStdString()); p)
        m_vco4Pitch = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco4Shape().toStdString()); p)
        m_vco4Shape = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco4Roundness().toStdString()); p)
        m_vco4Roundness = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVco4Sync().toStdString()); p)
        m_vco4Sync = p->get().value() > 0.5f;

    const double vco4PitchOffset = ParameterMapper::mapCubicCentered(m_vco4Pitch * 2.0 - 1.0, -2400, 2400);
    m_vco4BasePitchRatio = std::pow(2.0, (m_vco4Octave * 12.0 + vco4PitchOffset / 100.0) / 12.0);

    if (const auto p = parameter(Constants::NahdXml::xmlKeyMultiMode().toStdString()); p)
        m_multiType = static_cast<MultiEngine::Type>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMultiShape().toStdString()); p)
        m_multiShape = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMultiLevel().toStdString()); p)
        m_multiLevel = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMultiKeyTrack().toStdString()); p)
        m_multiKeyTrack = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMultiEngine().toStdString()); p)
        m_multiEngine = static_cast<MultiEngine::Engine>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMultiOctave().toStdString()); p)
        m_multiOctave = p->get().xmlValue();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmType().toStdString()); p)
        m_vpmType = static_cast<MultiEngine::VpmType>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmRatioOffset().toStdString()); p)
        m_vpmRatioOffset = p->get().xmlValue();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmFeedback().toStdString()); p)
        m_vpmFeedback = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmNoiseDepth().toStdString()); p)
        m_vpmNoiseDepth = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmShapeModInt().toStdString()); p)
        m_vpmShapeModInt = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmModAttack().toStdString()); p)
        m_vpmModAttack = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmModDecay().toStdString()); p)
        m_vpmModDecay = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVpmModKeyTrack().toStdString()); p)
        m_vpmModKeyTrack = p->get().value();

    if (const auto p = parameter(Constants::NahdXml::xmlKeyMixLevel1().toStdString()); p)
        m_mixVco1 = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMixLevel2().toStdString()); p)
        m_mixVco2 = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMixLevel3().toStdString()); p)
        m_mixVco3 = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyMixLevel4().toStdString()); p)
        m_mixVco4 = p->get().value();

    for (size_t i = 0; i < SourceFilterCount; i++) {
        const auto keys = sourceFilterKeys(i);
        if (const auto p = parameter(keys.lpfCutoff); p)
            m_sourceLpfCutoff[i] = p->get().value();
        if (const auto p = parameter(keys.lpfResonance); p)
            m_sourceLpfResonance[i] = p->get().value();
        if (const auto p = parameter(keys.hpfCutoff); p)
            m_sourceHpfCutoff[i] = p->get().value();
        if (const auto p = parameter(keys.lpfSlope); p)
            m_sourceLpfSlope[i] = p->get().value();
        if (const auto p = parameter(keys.hpfSlope); p)
            m_sourceHpfSlope[i] = p->get().value();
    }

    if (const auto p = parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString()); p)
        m_lpfCutoff = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLpfResonance().toStdString()); p)
        m_lpfResonance = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p)
        m_hpfCutoff = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyKeyTrack().toStdString()); p)
        m_filterKeyTrack = p->get().value();

    if (const auto p = parameter(Constants::NahdXml::xmlKeyAmpAttack().toStdString()); p)
        m_ampAttack = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyAmpDecay().toStdString()); p)
        m_ampDecay = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyAmpSustain().toStdString()); p)
        m_ampSustain = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyAmpRelease().toStdString()); p)
        m_ampRelease = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyAmpVelocitySensitivity().toStdString()); p)
        m_ampVelocitySensitivity = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyAmpCurve().toStdString()); p)
        m_ampCurve = p->get().value();

    if (const auto p = parameter(Constants::NahdXml::xmlKeyModAttack().toStdString()); p)
        m_modAttack = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyModDecay().toStdString()); p)
        m_modDecay = p->get().value();

    if (const auto p = parameter(Constants::NahdXml::xmlKeyModSustain().toStdString()); p)
        m_modSustain = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyModIntensity().toStdString()); p)
        m_modInt = ParameterMapper::mapCubicCentered((p->get().value() - 0.5f) * 2.0f, -1.0, 1.0);
    if (const auto p = parameter(Constants::NahdXml::xmlKeyModTarget().toStdString()); p)
        m_modTarget = static_cast<ModTarget>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyModCurve().toStdString()); p)
        m_modCurve = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyEnvLink().toStdString()); p)
        m_envLink = p->get().value() >= 0.5f;

    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoWaveform().toStdString()); p)
        m_lfoWaveform = static_cast<Lfo::Waveform>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoMode().toStdString()); p)
        m_lfoMode = static_cast<Lfo::Mode>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoRate().toStdString()); p)
        m_lfoRate = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoIntensity().toStdString()); p)
        m_lfoInt = ParameterMapper::mapCubicCentered((p->get().value() - 0.5f) * 2.0f, -1.0, 1.0);
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoTarget().toStdString()); p)
        m_lfoTarget = static_cast<LfoTarget>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoDelay().toStdString()); p)
        m_lfoDelay = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoFade().toStdString()); p)
        m_lfoFade = p->get().value();

    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2Waveform().toStdString()); p)
        m_lfo2Waveform = static_cast<Lfo::Waveform>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2Mode().toStdString()); p)
        m_lfo2Mode = static_cast<Lfo::Mode>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2Rate().toStdString()); p)
        m_lfo2Rate = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2Intensity().toStdString()); p)
        m_lfo2Int = ParameterMapper::mapCubicCentered((p->get().value() - 0.5f) * 2.0f, -1.0, 1.0);
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2Target().toStdString()); p)
        m_lfo2Target = static_cast<LfoTarget>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2Delay().toStdString()); p)
        m_lfo2Delay = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2Fade().toStdString()); p)
        m_lfo2Fade = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoRateDivider().toStdString()); p)
        m_lfoRateDivider = std::clamp(p->get().xmlValue(), 1, Lfo::MaxRateDivider);
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2RateDivider().toStdString()); p)
        m_lfo2RateDivider = std::clamp(p->get().xmlValue(), 1, Lfo::MaxRateDivider);
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfoFreeRun().toStdString()); p)
        m_lfoFreeRun = p->get().value() > 0.5f;
    if (const auto p = parameter(Constants::NahdXml::xmlKeyLfo2FreeRun().toStdString()); p)
        m_lfo2FreeRun = p->get().value() > 0.5f;

    if (const auto p = parameter(Constants::NahdXml::xmlKeyVoiceMode().toStdString()); p)
        m_voiceMode = static_cast<VoiceMode>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyVoiceDepth().toStdString()); p)
        m_voiceDepth = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyPortamento().toStdString()); p)
        m_portamento = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyPanSpread().toStdString()); p)
        m_panSpread = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyPitchBendRange().toStdString()); p)
        m_pitchBendRange = static_cast<int>(p->get().xmlValue());

    if (const auto p = parameter(Constants::NahdXml::xmlKeyOscillatorDrift().toStdString()); p)
        m_oscillatorDrift = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyOscillatorInstability().toStdString()); p)
        m_oscillatorInstability = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyFilterDrive().toStdString()); p)
        m_filterDrive = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyCrossModDepth().toStdString()); p)
        m_crossModDepth = p->get().value();

    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayType().toStdString()); p)
        m_delayType = static_cast<Delay::Type>(p->get().xmlValue());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayTime().toStdString()); p)
        m_delayTime = p->get().value() * MaxDelaySeconds;
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayFeedback().toStdString()); p)
        m_delayFeedback = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayDepth().toStdString()); p)
        m_delayDepth = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayMix().toStdString()); p)
        m_delayMix = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelaySync().toStdString()); p)
        m_delaySync = p->get().value() > 0.5f;
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelaySyncDivision().toStdString()); p)
        m_delaySyncDivision = p->get().value();
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString()); p)
        m_delay.setFeedbackLpf(p->get().value());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString()); p)
        m_delay.setFeedbackHpf(p->get().value());

    if (const auto p = parameter(Constants::NahdXml::xmlKeyChorusRate().toStdString()); p)
        m_chorus.setRate(p->get().value());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyChorusDepth().toStdString()); p)
        m_chorus.setDepth(p->get().value());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyChorusDelay().toStdString()); p)
        m_chorus.setDelay(p->get().value());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyChorusWidth().toStdString()); p)
        m_chorus.setWidth(p->get().value());
    if (const auto p = parameter(Constants::NahdXml::xmlKeyChorusMix().toStdString()); p)
        m_chorusMix = p->get().value();
    m_chorus.setMix(m_chorusMix);

    m_delay.setType(m_delayType);
    m_delay.setTime(m_delayTime);
    m_delay.setFeedback(m_delayFeedback);
    m_delay.setDepth(m_delayDepth);
    m_delay.setMix(m_delayMix);
    m_delay.setSync(m_delaySync);
    m_delay.setSyncDivision(m_delaySyncDivision);

    for (auto && voice : m_voices) {
        voice.vco1.setWaveform(m_vco1Waveform);
        voice.vco2.setWaveform(m_vco2Waveform);
        voice.vco3.setWaveform(m_vco3Waveform);
        voice.vco4.setWaveform(m_vco4Waveform);
        voice.vco1.setShape(m_vco1Shape);
        voice.vco2.setShape(m_vco2Shape);
        voice.vco3.setShape(m_vco3Shape);
        voice.vco4.setShape(m_vco4Shape);

        configureLfo1(voice.lfo);
        configureLfo2(voice.lfo2);

        voice.ampEg.setAttackTime(std::max(MinAmpAttackSeconds, ParameterMapper::mapExponential(m_ampAttack, 0.000001, 20.0)));
        voice.ampEg.setDecayTime(ParameterMapper::mapExponential(m_ampDecay, 0.01, 60.0));
        voice.ampEg.setSustainLevel(m_ampSustain);
        voice.ampEg.setReleaseTime(ParameterMapper::mapExponential(m_ampRelease, 0.001, 60.0));
        voice.ampEg.setCurve(m_ampCurve);
        if (m_envLink) {
            voice.modEg.setAttackTime(ParameterMapper::mapExponential(m_ampAttack, 0.000001, 20.0));
            voice.modEg.setDecayTime(ParameterMapper::mapExponential(m_ampDecay, 0.01, 60.0));
            voice.modEg.setSustainLevel(m_ampSustain);
            voice.modEg.setReleaseTime(ParameterMapper::mapExponential(m_ampRelease, 0.001, 60.0));
            voice.modEg.setCurve(m_ampCurve);
        } else {
            voice.modEg.setAttackTime(ParameterMapper::mapExponential(m_modAttack, 0.000001, 20.0));
            voice.modEg.setDecayTime(ParameterMapper::mapExponential(m_modDecay, 0.01, 60.0));
            // Zero leaves it AD: the sweep returns to where it started. Anything above holds the
            // modulation there for as long as the note is held, which is the only way to sweep to a
            // new place and stay.
            voice.modEg.setSustainLevel(m_modSustain);
            voice.modEg.setReleaseTime(ParameterMapper::mapExponential(m_modDecay, 0.01, 60.0));
            voice.modEg.setCurve(m_modCurve);
        }
    }

    configureLfo1(m_delayLfo);
    configureLfo2(m_delayLfo2);
    configureLfo1(m_globalLfo);
    configureLfo2(m_globalLfo2);
    m_globalLfo.setFreeRunning(m_lfoFreeRun);
    m_globalLfo2.setFreeRunning(m_lfo2FreeRun);

    m_multiBasePitchRatio = std::exp2(m_multiOctave - 1);
    m_drivenGain = 1.0 + static_cast<double>(m_filterDrive) * (MaxFilterDriveGain - 1.0);
    m_drivenInvMakeup = 1.0 / (1.0 + static_cast<double>(m_filterDrive) * DriveMakeup);
    for (size_t i = 0; i < MaxVoices; i++) {
        m_voiceDetuneRatios[i] = std::pow(2.0, voiceDetuneSemitones(i) / 12.0);
    }
}

void SynthDevice::configureLfo1(Lfo & lfo) const
{
    lfo.setWaveform(m_lfoWaveform);
    lfo.setMode(m_lfoMode);

    double freq = 0.0;
    if (m_lfoMode == Lfo::Mode::BPM) {
        freq = (m_delay.bpm() / 60.0f) * (0.25f / std::max(0.0001f, m_lfoRate));
    } else {
        freq = static_cast<float>(ParameterMapper::mapLfoFrequency(m_lfoRate, 0.05, 20.0));
    }
    lfo.setFrequency(freq);
    lfo.setDelayTime(ParameterMapper::mapCubic(m_lfoDelay, 0.0, Constants::maxLfoEnvelopeTimeSeconds()));
    lfo.setFadeTime(ParameterMapper::mapCubic(m_lfoFade, 0.0, Constants::maxLfoEnvelopeTimeSeconds()));
    lfo.setRateDivider(m_lfoRateDivider);
}

void SynthDevice::configureLfo2(Lfo & lfo) const
{
    lfo.setWaveform(m_lfo2Waveform);
    lfo.setMode(m_lfo2Mode);

    double freq = 0.0;
    if (m_lfo2Mode == Lfo::Mode::BPM) {
        freq = (m_delay.bpm() / 60.0f) * (0.25f / std::max(0.0001f, m_lfo2Rate));
    } else {
        freq = static_cast<float>(ParameterMapper::mapLfoFrequency(m_lfo2Rate, 0.05, 20.0));
    }
    lfo.setFrequency(freq);
    lfo.setDelayTime(ParameterMapper::mapCubic(m_lfo2Delay, 0.0, Constants::maxLfoEnvelopeTimeSeconds()));
    lfo.setFadeTime(ParameterMapper::mapCubic(m_lfo2Fade, 0.0, Constants::maxLfoEnvelopeTimeSeconds()));
    lfo.setRateDivider(m_lfo2RateDivider);
}

double SynthDevice::delayFilterModulation(LfoTarget target, double lfoValue, double lfo2Value) const
{
    double offset = 0.0;
    if (m_lfoTarget == target) {
        offset += lfoValue;
    }
    if (m_lfo2Target == target) {
        offset += lfo2Value;
    }
    return offset;
}

void SynthDevice::processMidiPitchBend(uint16_t value, uint8_t)
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    m_pitchBend = value;
}

void SynthDevice::processMidiProgramChange(uint8_t program, uint8_t)
{
    // Transport traffic: a program change in a song may move the whole panel, but the patch the
    // user saved has to still be there when playback stops.
    applyPreset(program, false);
}

void SynthDevice::loadPreset(int index)
{
    applyPreset(index, true);
}

void SynthDevice::applyPreset(int index, bool authored)
{
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };

        const auto & presets = SynthPresets::presets();
        if (index < 0 || index >= static_cast<int>(presets.size())) {
            return;
        }
        const std::map<std::string, float> * values = &presets[index].parameters;

        // A preset is the whole panel, so everything it does not name goes back to its default
        // first -- on the same layer the preset itself is about to be written to.
        if (authored) {
            reset();
        } else {
            for (auto && [name, p] : parameters()) {
                p.setAutomationValue(p.defaultValue());
            }
        }

        for (auto && [name, val] : *values) {
            if (const auto p = parameter(name); p) {
                if (authored) {
                    p->get().setValue(val);
                } else {
                    p->get().setAutomationValue(val);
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

// Accessors (VCO1)
PolyBlepOscillator::Waveform SynthDevice::vco1Waveform() const
{
    return m_vco1Waveform;
}

void SynthDevice::setVco1Waveform(PolyBlepOscillator::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco1Waveform().toStdString(), static_cast<int>(wave));
}

int SynthDevice::vco1Octave() const
{
    return m_vco1Octave;
}

void SynthDevice::setVco1Octave(int octave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco1Octave().toStdString(), octave);
}

float SynthDevice::vco1Pitch() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco1Pitch(), m_vco1Pitch);
}

void SynthDevice::setVco1Pitch(float pitch)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco1Pitch().toStdString(), pitch);
}

float SynthDevice::vcoLpfCutoff(size_t vcoIndex) const
{
    return vcoIndex < VcoCount ? m_sourceLpfCutoff[vcoIndex] : 1.0f;
}

void SynthDevice::setVcoLpfCutoff(size_t vcoIndex, float cutoff)
{
    if (vcoIndex < VcoCount) {
        setContinuousParameterValue(Constants::NahdXml::xmlKeyVcoLpfCutoff(vcoIndex).toStdString(), cutoff);
    }
}

float SynthDevice::vcoLpfResonance(size_t vcoIndex) const
{
    return vcoIndex < VcoCount ? m_sourceLpfResonance[vcoIndex] : 0.0f;
}

void SynthDevice::setVcoLpfResonance(size_t vcoIndex, float resonance)
{
    if (vcoIndex < VcoCount) {
        setContinuousParameterValue(Constants::NahdXml::xmlKeyVcoLpfResonance(vcoIndex).toStdString(), resonance);
    }
}

int SynthDevice::vcoLpfSlope(size_t vcoIndex) const
{
    return vcoIndex < VcoCount ? static_cast<int>(m_sourceLpfSlope[vcoIndex]) : 0;
}

void SynthDevice::setVcoLpfSlope(size_t vcoIndex, int slope)
{
    if (vcoIndex < VcoCount) {
        setDiscreteParameterValue(Constants::NahdXml::xmlKeyVcoLpfSlope(vcoIndex).toStdString(), slope);
    }
}

float SynthDevice::vcoHpfCutoff(size_t vcoIndex) const
{
    return vcoIndex < VcoCount ? m_sourceHpfCutoff[vcoIndex] : 0.0f;
}

void SynthDevice::setVcoHpfCutoff(size_t vcoIndex, float cutoff)
{
    if (vcoIndex < VcoCount) {
        setContinuousParameterValue(Constants::NahdXml::xmlKeyVcoHpfCutoff(vcoIndex).toStdString(), cutoff);
    }
}

int SynthDevice::vcoHpfSlope(size_t vcoIndex) const
{
    return vcoIndex < VcoCount ? static_cast<int>(m_sourceHpfSlope[vcoIndex]) : 0;
}

void SynthDevice::setVcoHpfSlope(size_t vcoIndex, int slope)
{
    if (vcoIndex < VcoCount) {
        setDiscreteParameterValue(Constants::NahdXml::xmlKeyVcoHpfSlope(vcoIndex).toStdString(), slope);
    }
}

float SynthDevice::multiLpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMultiLpfCutoff(), m_sourceLpfCutoff[MultiFilterIndex]);
}

void SynthDevice::setMultiLpfCutoff(float cutoff)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMultiLpfCutoff().toStdString(), cutoff);
}

float SynthDevice::multiLpfResonance() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMultiLpfResonance(), m_sourceLpfResonance[MultiFilterIndex]);
}

void SynthDevice::setMultiLpfResonance(float resonance)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMultiLpfResonance().toStdString(), resonance);
}

int SynthDevice::multiLpfSlope() const
{
    return static_cast<int>(m_sourceLpfSlope[MultiFilterIndex]);
}

void SynthDevice::setMultiLpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyMultiLpfSlope().toStdString(), slope);
}

float SynthDevice::multiHpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMultiHpfCutoff(), m_sourceHpfCutoff[MultiFilterIndex]);
}

void SynthDevice::setMultiHpfCutoff(float cutoff)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMultiHpfCutoff().toStdString(), cutoff);
}

int SynthDevice::multiHpfSlope() const
{
    return static_cast<int>(m_sourceHpfSlope[MultiFilterIndex]);
}

void SynthDevice::setMultiHpfSlope(int slope)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyMultiHpfSlope().toStdString(), slope);
}

float SynthDevice::vco1Shape() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco1Shape(), m_vco1Shape);
}

void SynthDevice::setVco1Shape(float shape)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco1Shape().toStdString(), shape);
}

float SynthDevice::vco1Roundness() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco1Roundness(), m_vco1Roundness);
}

void SynthDevice::setVco1Roundness(float roundness)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco1Roundness().toStdString(), roundness);
}

bool SynthDevice::vco1Sync() const
{
    return m_vco1Sync;
}

void SynthDevice::setVco1Sync(bool sync)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco1Sync().toStdString(), sync ? 1.0f : 0.0f);
}

float SynthDevice::phaseRandomness() const
{
    return m_phaseRandomness;
}

void SynthDevice::setPhaseRandomness(float randomness)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyPhaseRandomness().toStdString(), randomness);
}

// Accessors (VCO2)
PolyBlepOscillator::Waveform SynthDevice::vco2Waveform() const
{
    return m_vco2Waveform;
}

void SynthDevice::setVco2Waveform(PolyBlepOscillator::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco2Waveform().toStdString(), static_cast<int>(wave));
}

int SynthDevice::vco2Octave() const
{
    return m_vco2Octave;
}

void SynthDevice::setVco2Octave(int octave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco2Octave().toStdString(), octave);
}

float SynthDevice::vco2Pitch() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco2Pitch(), m_vco2Pitch);
}

void SynthDevice::setVco2Pitch(float pitch)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco2Pitch().toStdString(), pitch);
}

float SynthDevice::vco2Shape() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco2Shape(), m_vco2Shape);
}

void SynthDevice::setVco2Shape(float shape)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco2Shape().toStdString(), shape);
}

float SynthDevice::vco2Roundness() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco2Roundness(), m_vco2Roundness);
}

void SynthDevice::setVco2Roundness(float roundness)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco2Roundness().toStdString(), roundness);
}

bool SynthDevice::vco2Sync() const
{
    return m_vco2Sync;
}

void SynthDevice::setVco2Sync(bool sync)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco2Sync().toStdString(), sync ? 1.0f : 0.0f);
}

bool SynthDevice::vco2Ring() const
{
    return m_vco2Ring;
}

void SynthDevice::setVco2Ring(bool ring)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco2Ring().toStdString(), ring ? 1.0f : 0.0f);
}

// Multi Engine
MultiEngine::Type SynthDevice::multiType() const
{
    return m_multiType;
}

void SynthDevice::setMultiType(MultiEngine::Type type)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyMultiMode().toStdString(), static_cast<int>(type));
}

float SynthDevice::multiShape() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMultiShape(), m_multiShape);
}

void SynthDevice::setMultiShape(float shape)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMultiShape().toStdString(), shape);
}

float SynthDevice::multiLevel() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMultiLevel(), m_multiLevel);
}

void SynthDevice::setMultiLevel(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMultiLevel().toStdString(), level);
}

float SynthDevice::multiKeyTrack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMultiKeyTrack(), m_multiKeyTrack);
}

void SynthDevice::setMultiKeyTrack(float keyTrack)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMultiKeyTrack().toStdString(), keyTrack);
}

MultiEngine::Engine SynthDevice::multiEngine() const
{
    return m_multiEngine;
}

void SynthDevice::setMultiEngine(MultiEngine::Engine engine)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyMultiEngine().toStdString(), static_cast<int>(engine));
}

int SynthDevice::multiOctave() const
{
    return m_multiOctave;
}

void SynthDevice::setMultiOctave(int octave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyMultiOctave().toStdString(), octave);
}

MultiEngine::VpmType SynthDevice::vpmType() const
{
    return m_vpmType;
}

void SynthDevice::setVpmType(MultiEngine::VpmType type)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVpmType().toStdString(), static_cast<int>(type));
}

int SynthDevice::vpmRatioOffset() const
{
    return m_vpmRatioOffset;
}

void SynthDevice::setVpmRatioOffset(int index)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVpmRatioOffset().toStdString(), index);
}

float SynthDevice::vpmFeedback() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVpmFeedback(), m_vpmFeedback);
}

void SynthDevice::setVpmFeedback(float value)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVpmFeedback().toStdString(), value);
}

float SynthDevice::vpmNoiseDepth() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVpmNoiseDepth(), m_vpmNoiseDepth);
}

void SynthDevice::setVpmNoiseDepth(float value)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVpmNoiseDepth().toStdString(), value);
}

float SynthDevice::vpmShapeModInt() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVpmShapeModInt(), m_vpmShapeModInt);
}

void SynthDevice::setVpmShapeModInt(float value)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVpmShapeModInt().toStdString(), value);
}

float SynthDevice::vpmModAttack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVpmModAttack(), m_vpmModAttack);
}

void SynthDevice::setVpmModAttack(float value)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVpmModAttack().toStdString(), value);
}

float SynthDevice::vpmModDecay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVpmModDecay(), m_vpmModDecay);
}

void SynthDevice::setVpmModDecay(float value)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVpmModDecay().toStdString(), value);
}

float SynthDevice::vpmModKeyTrack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVpmModKeyTrack(), m_vpmModKeyTrack);
}

void SynthDevice::setVpmModKeyTrack(float value)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVpmModKeyTrack().toStdString(), value);
}

// Mixer
float SynthDevice::mixVco1() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMixLevel1(), m_mixVco1);
}

void SynthDevice::setMixVco1(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMixLevel1().toStdString(), level);
}

float SynthDevice::mixVco2() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMixLevel2(), m_mixVco2);
}

void SynthDevice::setMixVco2(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMixLevel2().toStdString(), level);
}

// Filter
float SynthDevice::lpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLpfCutoff(), m_lpfCutoff);
}

void SynthDevice::setLpfCutoff(float cutoff)
{
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p = parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString()); p) {
            p->get().setValue(cutoff);
            syncParameters();
            changed = true;
        }
    }
    if (changed)
        emit dataChanged();
}

float SynthDevice::lpfResonance() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLpfResonance(), m_lpfResonance);
}

void SynthDevice::setLpfResonance(float resonance)
{
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p = parameter(Constants::NahdXml::xmlKeyLpfResonance().toStdString()); p) {
            p->get().setValue(resonance);
            syncParameters();
            changed = true;
        }
    }
    if (changed)
        emit dataChanged();
}

float SynthDevice::hpfCutoff() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyHpfCutoff(), m_hpfCutoff);
}

void SynthDevice::setHpfCutoff(float cutoff)
{
    bool changed = false;
    {
        std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p = parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()); p) {
            p->get().setValue(cutoff);
            syncParameters();
            changed = true;
        }
    }
    if (changed)
        emit dataChanged();
}

float SynthDevice::filterKeyTrack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyKeyTrack(), m_filterKeyTrack);
}

void SynthDevice::setFilterKeyTrack(float track)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyKeyTrack().toStdString(), track);
}

// Amp EG
float SynthDevice::ampAttack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAmpAttack(), m_ampAttack);
}

void SynthDevice::setAmpAttack(float a)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(Constants::NahdXml::xmlKeyAmpAttack().toStdString()) }; p) {
            p->get().setValue(a);
            if (m_envLink) {
                if (const auto paired { parameter(Constants::NahdXml::xmlKeyModAttack().toStdString()) }; paired) {
                    paired->get().setValue(a);
                }
            }
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float SynthDevice::ampDecay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAmpDecay(), m_ampDecay);
}

void SynthDevice::setAmpDecay(float d)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(Constants::NahdXml::xmlKeyAmpDecay().toStdString()) }; p) {
            p->get().setValue(d);
            if (m_envLink) {
                if (const auto paired { parameter(Constants::NahdXml::xmlKeyModDecay().toStdString()) }; paired) {
                    paired->get().setValue(d);
                }
            }
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float SynthDevice::ampSustain() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAmpSustain(), m_ampSustain);
}

void SynthDevice::setAmpSustain(float s)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(Constants::NahdXml::xmlKeyAmpSustain().toStdString()) }; p) {
            p->get().setValue(s);
            if (m_envLink) {
                if (const auto paired { parameter(Constants::NahdXml::xmlKeyModSustain().toStdString()) }; paired) {
                    paired->get().setValue(s);
                }
            }
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

float SynthDevice::ampRelease() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAmpRelease(), m_ampRelease);
}

void SynthDevice::setAmpRelease(float r)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyAmpRelease().toStdString(), r);
}

float SynthDevice::ampVelocitySensitivity() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAmpVelocitySensitivity(), m_ampVelocitySensitivity);
}

void SynthDevice::setAmpVelocitySensitivity(float sensitivity)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyAmpVelocitySensitivity().toStdString(), sensitivity);
}

float SynthDevice::ampCurve() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyAmpCurve(), m_ampCurve);
}

void SynthDevice::setAmpCurve(float curve)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(Constants::NahdXml::xmlKeyAmpCurve().toStdString()) }; p) {
            p->get().setValue(curve);
            if (m_envLink) {
                if (const auto paired { parameter(Constants::NahdXml::xmlKeyModCurve().toStdString()) }; paired) {
                    paired->get().setValue(curve);
                }
            }
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

// Mod EG
float SynthDevice::modAttack() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyModAttack(), m_modAttack);
}

void SynthDevice::setModAttack(float a)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyModAttack().toStdString(), a);
}

float SynthDevice::modDecay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyModDecay(), m_modDecay);
}

void SynthDevice::setModDecay(float d)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyModDecay().toStdString(), d);
}

float SynthDevice::modSustain() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyModSustain(), m_modSustain);
}

void SynthDevice::setModSustain(float sustain)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyModSustain().toStdString(), sustain);
}

float SynthDevice::modInt() const
{
    return m_modInt;
}

void SynthDevice::setModInt(float intensity)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyModIntensity().toStdString(), intensity);
}

SynthDevice::ModTarget SynthDevice::modTarget() const
{
    return m_modTarget;
}

void SynthDevice::setModTarget(ModTarget target)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyModTarget().toStdString(), static_cast<int>(target));
}

float SynthDevice::modCurve() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyModCurve(), m_modCurve);
}

void SynthDevice::setModCurve(float curve)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyModCurve().toStdString(), curve);
}

bool SynthDevice::envLink() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyEnvLink(), m_envLink ? 1.0f : 0.0f) >= 0.5f;
}

void SynthDevice::setEnvLink(bool linked)
{
    bool changed { false };
    {
        const std::lock_guard<std::recursive_mutex> lock { mutex() };
        if (const auto p { parameter(Constants::NahdXml::xmlKeyEnvLink().toStdString()) }; p) {
            const bool wasLinked { p->get().xmlValue() != 0 };
            p->get().setFromXml(linked ? 1 : 0);
            if (!wasLinked && linked) {
                const std::array<std::pair<QString, QString>, 4> pairs {
                    std::pair { Constants::NahdXml::xmlKeyAmpAttack(), Constants::NahdXml::xmlKeyModAttack() },
                    std::pair { Constants::NahdXml::xmlKeyAmpDecay(), Constants::NahdXml::xmlKeyModDecay() },
                    std::pair { Constants::NahdXml::xmlKeyAmpSustain(), Constants::NahdXml::xmlKeyModSustain() },
                    std::pair { Constants::NahdXml::xmlKeyAmpCurve(), Constants::NahdXml::xmlKeyModCurve() },
                };
                for (const auto & [srcKey, dstKey] : pairs) {
                    const auto src { parameter(srcKey.toStdString()) };
                    const auto dst { parameter(dstKey.toStdString()) };
                    if (src && dst) {
                        dst->get().setValue(src->get().value());
                    }
                }
            }
            syncParameters();
            changed = true;
        }
    }
    if (changed) {
        emit dataChanged();
    }
}

// Lfo
Lfo::Waveform SynthDevice::lfoWaveform() const
{
    return m_lfoWaveform;
}

void SynthDevice::setLfoWaveform(Lfo::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfoWaveform().toStdString(), static_cast<int>(wave));
}

Lfo::Mode SynthDevice::lfoMode() const
{
    return m_lfoMode;
}

void SynthDevice::setLfoMode(Lfo::Mode mode)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfoMode().toStdString(), static_cast<int>(mode));
}

float SynthDevice::lfoRate() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLfoRate(), m_lfoRate);
}

void SynthDevice::setLfoRate(float rate)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfoRate().toStdString(), rate);
}

float SynthDevice::lfoInt() const
{
    return m_lfoInt;
}

void SynthDevice::setLfoInt(float intensity)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfoIntensity().toStdString(), intensity);
}

SynthDevice::LfoTarget SynthDevice::lfoTarget() const
{
    return m_lfoTarget;
}

void SynthDevice::setLfoTarget(LfoTarget target)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfoTarget().toStdString(), static_cast<int>(target));
}

float SynthDevice::lfoDelay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLfoDelay(), m_lfoDelay);
}

void SynthDevice::setLfoDelay(float delay)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfoDelay().toStdString(), delay);
}

float SynthDevice::lfoFade() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLfoFade(), m_lfoFade);
}

void SynthDevice::setLfoFade(float fade)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfoFade().toStdString(), fade);
}

// Lfo 2
Lfo::Waveform SynthDevice::lfo2Waveform() const
{
    return m_lfo2Waveform;
}

void SynthDevice::setLfo2Waveform(Lfo::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfo2Waveform().toStdString(), static_cast<int>(wave));
}

Lfo::Mode SynthDevice::lfo2Mode() const
{
    return m_lfo2Mode;
}

void SynthDevice::setLfo2Mode(Lfo::Mode mode)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfo2Mode().toStdString(), static_cast<int>(mode));
}

float SynthDevice::lfo2Rate() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLfo2Rate(), m_lfo2Rate);
}

void SynthDevice::setLfo2Rate(float rate)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfo2Rate().toStdString(), rate);
}

float SynthDevice::lfo2Int() const
{
    return m_lfo2Int;
}

void SynthDevice::setLfo2Int(float intensity)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfo2Intensity().toStdString(), intensity);
}

SynthDevice::LfoTarget SynthDevice::lfo2Target() const
{
    return m_lfo2Target;
}

void SynthDevice::setLfo2Target(LfoTarget target)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfo2Target().toStdString(), static_cast<int>(target));
}

float SynthDevice::lfo2Delay() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLfo2Delay(), m_lfo2Delay);
}

void SynthDevice::setLfo2Delay(float delay)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfo2Delay().toStdString(), delay);
}

float SynthDevice::lfo2Fade() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyLfo2Fade(), m_lfo2Fade);
}

void SynthDevice::setLfo2Fade(float fade)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfo2Fade().toStdString(), fade);
}

int SynthDevice::lfoRateDivider() const
{
    return m_lfoRateDivider;
}

void SynthDevice::setLfoRateDivider(int divider)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfoRateDivider().toStdString(), std::clamp(divider, 1, Lfo::MaxRateDivider));
}

int SynthDevice::lfo2RateDivider() const
{
    return m_lfo2RateDivider;
}

void SynthDevice::setLfo2RateDivider(int divider)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyLfo2RateDivider().toStdString(), std::clamp(divider, 1, Lfo::MaxRateDivider));
}

bool SynthDevice::lfoFreeRun() const
{
    return m_lfoFreeRun;
}

void SynthDevice::setLfoFreeRun(bool freeRun)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfoFreeRun().toStdString(), freeRun ? 1.0f : 0.0f);
}

bool SynthDevice::lfo2FreeRun() const
{
    return m_lfo2FreeRun;
}

void SynthDevice::setLfo2FreeRun(bool freeRun)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyLfo2FreeRun().toStdString(), freeRun ? 1.0f : 0.0f);
}

// Voice / Global
SynthDevice::VoiceMode SynthDevice::voiceMode() const
{
    return m_voiceMode;
}

void SynthDevice::setVoiceMode(VoiceMode mode)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVoiceMode().toStdString(), static_cast<int>(mode));
}

float SynthDevice::voiceDepth() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVoiceDepth(), m_voiceDepth);
}

void SynthDevice::setVoiceDepth(float depth)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVoiceDepth().toStdString(), depth);
}

float SynthDevice::portamento() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyPortamento(), m_portamento);
}

void SynthDevice::setPortamento(float val)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyPortamento().toStdString(), val);
}

float SynthDevice::panSpread() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyPanSpread(), m_panSpread);
}

void SynthDevice::setPanSpread(float spread)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyPanSpread().toStdString(), spread);
}

int SynthDevice::pitchBendRange() const
{
    return m_pitchBendRange;
}

void SynthDevice::setPitchBendRange(int range)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyPitchBendRange().toStdString(), range);
}

float SynthDevice::currentPitchBendOffset() const
{
    const std::lock_guard<std::recursive_mutex> lock { mutex() };
    return (static_cast<float>(m_pitchBend) - 8192.0f) / 8192.0f * m_pitchBendRange;
}

void SynthDevice::setPan(float val)
{
    Device::setPan(val);
}

void SynthDevice::setVolume(float vol)
{
    Device::setVolume(vol);
}

float SynthDevice::gain() const
{
    return Device::gain();
}

void SynthDevice::setGain(float val)
{
    Device::setGain(val);
}

// Delay Accessors
Delay::Type SynthDevice::delayType() const
{
    return m_delayType;
}

void SynthDevice::setDelayType(Delay::Type type)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyDelayType().toStdString(), static_cast<int>(type));
}

float SynthDevice::delayTime() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDelayTime(), m_delayTime / MaxDelaySeconds);
}

void SynthDevice::setDelayTime(float time)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelayTime().toStdString(), time);
}

float SynthDevice::delayFeedback() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDelayFeedback(), m_delayFeedback);
}

void SynthDevice::setDelayFeedback(float fb)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelayFeedback().toStdString(), fb);
}

float SynthDevice::delayDepth() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDelayDepth(), m_delayDepth);
}

void SynthDevice::setDelayDepth(float depth)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelayDepth().toStdString(), depth);
}

float SynthDevice::chorusRate() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyChorusRate(), static_cast<float>(m_chorus.rate()));
}

void SynthDevice::setChorusRate(float rate)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyChorusRate().toStdString(), rate);
}

float SynthDevice::chorusDepth() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyChorusDepth(), static_cast<float>(m_chorus.depth()));
}

void SynthDevice::setChorusDepth(float depth)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyChorusDepth().toStdString(), depth);
}

float SynthDevice::chorusDelay() const
{
    return static_cast<float>(m_chorus.delay());
}

void SynthDevice::setChorusDelay(float delay)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyChorusDelay().toStdString(), delay);
}

float SynthDevice::chorusWidth() const
{
    return static_cast<float>(m_chorus.width());
}

void SynthDevice::setChorusWidth(float width)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyChorusWidth().toStdString(), width);
}

float SynthDevice::chorusMix() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyChorusMix(), m_chorusMix);
}

void SynthDevice::setChorusMix(float mix)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyChorusMix().toStdString(), mix);
}

float SynthDevice::delayMix() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDelayMix(), m_delayMix);
}

void SynthDevice::setDelayMix(float mix)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelayMix().toStdString(), mix);
}

bool SynthDevice::delaySync() const
{
    return m_delaySync;
}

void SynthDevice::setDelaySync(bool sync)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelaySync().toStdString(), sync ? 1.0f : 0.0f);
}

float SynthDevice::delaySyncDivision() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDelaySyncDivision(), m_delaySyncDivision);
}

void SynthDevice::setDelaySyncDivision(float division)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelaySyncDivision().toStdString(), division);
}

float SynthDevice::delayFeedbackLpf() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDelayFeedbackLpf(), static_cast<float>(m_delay.feedbackLpf()));
}

void SynthDevice::setFeedbackLpf(float cutoff)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString(), cutoff);
}

float SynthDevice::delayFeedbackHpf() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyDelayFeedbackHpf(), static_cast<float>(m_delay.feedbackHpf()));
}

void SynthDevice::setFeedbackHpf(float cutoff)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString(), cutoff);
}

// Accessors (VCO3)
PolyBlepOscillator::Waveform SynthDevice::vco3Waveform() const
{
    return m_vco3Waveform;
}

void SynthDevice::setVco3Waveform(PolyBlepOscillator::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco3Waveform().toStdString(), static_cast<int>(wave));
}

int SynthDevice::vco3Octave() const
{
    return m_vco3Octave;
}

void SynthDevice::setVco3Octave(int octave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco3Octave().toStdString(), octave);
}

float SynthDevice::vco3Pitch() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco3Pitch(), m_vco3Pitch);
}

void SynthDevice::setVco3Pitch(float pitch)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco3Pitch().toStdString(), pitch);
}

float SynthDevice::vco3Shape() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco3Shape(), m_vco3Shape);
}

void SynthDevice::setVco3Shape(float shape)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco3Shape().toStdString(), shape);
}

float SynthDevice::vco3Roundness() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco3Roundness(), m_vco3Roundness);
}

void SynthDevice::setVco3Roundness(float roundness)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco3Roundness().toStdString(), roundness);
}

bool SynthDevice::vco3Sync() const
{
    return m_vco3Sync;
}

void SynthDevice::setVco3Sync(bool sync)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco3Sync().toStdString(), sync ? 1.0f : 0.0f);
}

float SynthDevice::mixVco3() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMixLevel3(), m_mixVco3);
}

void SynthDevice::setMixVco3(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMixLevel3().toStdString(), level);
}

PolyBlepOscillator::Waveform SynthDevice::vco4Waveform() const
{
    return m_vco4Waveform;
}

void SynthDevice::setVco4Waveform(PolyBlepOscillator::Waveform wave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco4Waveform().toStdString(), static_cast<int>(wave));
}

int SynthDevice::vco4Octave() const
{
    return m_vco4Octave;
}

void SynthDevice::setVco4Octave(int octave)
{
    setDiscreteParameterValue(Constants::NahdXml::xmlKeyVco4Octave().toStdString(), octave);
}

float SynthDevice::vco4Pitch() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco4Pitch(), m_vco4Pitch);
}

void SynthDevice::setVco4Pitch(float pitch)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco4Pitch().toStdString(), pitch);
}

float SynthDevice::vco4Shape() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco4Shape(), m_vco4Shape);
}

void SynthDevice::setVco4Shape(float shape)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco4Shape().toStdString(), shape);
}

float SynthDevice::vco4Roundness() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyVco4Roundness(), m_vco4Roundness);
}

void SynthDevice::setVco4Roundness(float roundness)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco4Roundness().toStdString(), roundness);
}

bool SynthDevice::vco4Sync() const
{
    return m_vco4Sync;
}

void SynthDevice::setVco4Sync(bool sync)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyVco4Sync().toStdString(), sync ? 1.0f : 0.0f);
}

float SynthDevice::mixVco4() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyMixLevel4(), m_mixVco4);
}

void SynthDevice::setMixVco4(float level)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyMixLevel4().toStdString(), level);
}

float SynthDevice::filterDrive() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyFilterDrive(), m_filterDrive);
}

void SynthDevice::setFilterDrive(float drive)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyFilterDrive().toStdString(), drive);
}

float SynthDevice::oscillatorInstability() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyOscillatorInstability(), m_oscillatorInstability);
}

void SynthDevice::setOscillatorInstability(float instability)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyOscillatorInstability().toStdString(), instability);
}

float SynthDevice::oscillatorDrift() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyOscillatorDrift(), m_oscillatorDrift);
}

void SynthDevice::setOscillatorDrift(float drift)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyOscillatorDrift().toStdString(), drift);
}

float SynthDevice::crossModDepth() const
{
    return shownParameterValue(Constants::NahdXml::xmlKeyCrossModDepth(), m_crossModDepth);
}

void SynthDevice::setCrossModDepth(float depth)
{
    setContinuousParameterValue(Constants::NahdXml::xmlKeyCrossModDepth().toStdString(), depth);
}

std::vector<std::string> SynthDevice::modulationPriority() const
{
    namespace NahdXml = Constants::NahdXml;
    return {
        NahdXml::xmlKeyLpfCutoff().toStdString(),
        NahdXml::xmlKeyLpfResonance().toStdString(),
        NahdXml::xmlKeyFilterDrive().toStdString(),
        NahdXml::xmlKeyModIntensity().toStdString(),
        NahdXml::xmlKeyLfoRate().toStdString(),
        NahdXml::xmlKeyLfoIntensity().toStdString(),
        NahdXml::xmlKeyCrossModDepth().toStdString(),
        NahdXml::xmlKeyVoiceDepth().toStdString(),
        NahdXml::xmlKeyDelayMix().toStdString(),
        NahdXml::xmlKeyDelayFeedback().toStdString(),
        NahdXml::xmlKeyChorusMix().toStdString(),
        NahdXml::xmlKeyChorusDepth().toStdString(),
        NahdXml::xmlKeyHpfCutoff().toStdString(),
        NahdXml::xmlKeyPanSpread().toStdString()
    };
}

std::vector<std::string> SynthDevice::modulationWheelTargets() const
{
    return { Constants::NahdXml::xmlKeyLfoIntensity().toStdString() };
}

} // namespace noteahead
