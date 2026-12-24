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

#include "space_fx_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "space_fx_device.hpp"
#include "space_fx_keys.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

namespace NahdXml = Constants::NahdXml;
using Engine = SpaceFxDevice::Engine;
using FilterType = SpaceFxDevice::FilterType;
using Destination = SpaceFxDevice::Destination;
using ModFxMode = SpaceModulator::Mode;
using Parameters = std::map<std::string, float>;

float cutoffKnob(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(std::clamp(hz, 20.0, 20000.0), 20.0, 20000.0));
}

float lpfKnob(double hz)
{
    return static_cast<float>(std::clamp(std::log2(std::clamp(hz, 20.0, 20000.0) / 20.0) / std::log2(1000.0), 0.0, 1.0));
}

float attackKnob(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(std::clamp(seconds, 0.001, 15.0), 0.001, 15.0));
}

float decayKnob(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(std::clamp(seconds, 0.005, 25.0), 0.005, 25.0));
}

float sweepSecondsKnob(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(std::clamp(seconds, 0.01, 60.0), 0.01, 60.0));
}

float lfoRateKnob(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(std::clamp(hz, 0.05, 50.0), 0.05, 50.0));
}

//! The normalized knob position selecting @p bars in SpaceFxDevice::lfoSyncBars().
float lfoSyncDivision(double bars)
{
    const auto & barsList = SpaceFxDevice::lfoSyncBars();
    const auto found = std::ranges::find(barsList, bars);
    const auto index = static_cast<double>(std::distance(barsList.begin(), found));
    return static_cast<float>(index / static_cast<double>(barsList.size() - 1));
}

float depthKnob(double depth)
{
    return static_cast<float>(0.5 + std::clamp(depth, -1.0, 1.0) * 0.5);
}

float pitchKnob(double semitones)
{
    return static_cast<float>(0.5 + std::clamp(semitones / 24.0, -1.0, 1.0) * 0.5);
}

float syncLength(double bars)
{
    const auto & beats = SpaceFxDevice::syncLengthBeats();
    const auto found = std::ranges::find(beats, bars * 4.0);
    return static_cast<float>(std::distance(beats.begin(), found));
}

float ordinal(auto value)
{
    return static_cast<float>(value);
}

std::string key(const QString & k)
{
    return k.toStdString();
}

std::string modFx(const QString & k)
{
    return SpaceFxDevice::modFxKey(k);
}

std::string reverb(const QString & k)
{
    return SpaceFxDevice::reverbKey(k);
}

std::string sweepA(const QString & k)
{
    return SpaceFxDevice::sweepKey(0, k);
}

std::string sweepB(const QString & k)
{
    return SpaceFxDevice::sweepKey(1, k);
}

std::string sweepRoute(size_t sweep, const QString & k, size_t dest)
{
    return SpaceFxDevice::sweepDestinationKey(sweep, k, dest - 1);
}

std::string lfo(const QString & k)
{
    return SpaceFxDevice::lfoKey(k);
}

std::string lfoRoute(const QString & k, size_t dest)
{
    return SpaceFxDevice::lfoDestinationKey(k, dest - 1);
}

constexpr float On { 1.0f };
constexpr float Off { 0.0f };

// Ping-pong delay division indices: 0=1/16, 1=1/8T, 2=1/8, 3=1/8D, 4=1/4T, 5=1/4, 6=1/4D, 7=1/2
constexpr float Delay16th { 0.0f };
constexpr float Delay8th { 2.0f };
constexpr float DelayDotted8th { 3.0f };
constexpr float DelayQuarter { 5.0f };
constexpr float DelayDottedQuarter { 6.0f };

} // namespace

const std::vector<SynthPreset> & SpaceFxPresets::presets()
{
    static const std::vector<SynthPreset> presetList = [] {
        std::vector<SynthPreset> list;

        // 0: Cosmic 4-bar cluster riser with phaser & shimmer
        list.push_back({ "Init", {} });

        // 1: Long 8-bar BPM-synced reverse cymbal swell crashing tight onto the drop beat
        list.push_back({ "Reverse Crash 8 Bars", Parameters {
                                                   { key(NahdXml::xmlKeyEngine()), ordinal(Engine::MetalCrash) },
                                                   { key(NahdXml::xmlKeyDetune()), 0.45f },
                                                   { key(NahdXml::xmlKeyModDepth()), 0.70f },
                                                   { key(NahdXml::xmlKeyBlend()), 0.42f },
                                                   { key(NahdXml::xmlKeyColor()), 0.85f },
                                                   { key(NahdXml::xmlKeyCutoff()), cutoffKnob(380.0) },
                                                   { key(NahdXml::xmlKeyResonance()), 0.25f },
                                                   { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.15) },
                                                   { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(240.0) },
                                                   { key(NahdXml::xmlKeyKeyTrack()), Off },
                                                   { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.05) },
                                                   { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.03) },
                                                   { sweepA(NahdXml::xmlKeyCurve()), 0.82f },
                                                   { sweepA(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.95) },
                                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.96) },
                                                   { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                   { modFx(NahdXml::xmlKeyMix()), 0.20f },
                                                   { key(NahdXml::xmlKeyDelaySyncDivision()), Delay8th },
                                                   { key(NahdXml::xmlKeyDelayMix()), 0.15f },
                                                   { reverb(NahdXml::xmlKeySize()), 0.82f },
                                                   { reverb(NahdXml::xmlKeyDecay()), 0.80f },
                                                   { reverb(NahdXml::xmlKeyShimmer()), 0.45f },
                                                   { reverb(NahdXml::xmlKeyMix()), 0.42f },
                                                 } });

        // 2: Epic 16-bar breakdown reverse crash riser for long uplifting trance builds
        list.push_back({ "Reverse Crash 16 Bars", Parameters {
                                                    { key(NahdXml::xmlKeyEngine()), ordinal(Engine::MetalCrash) },
                                                    { key(NahdXml::xmlKeyDetune()), 0.55f },
                                                    { key(NahdXml::xmlKeyModDepth()), 0.78f },
                                                    { key(NahdXml::xmlKeyBlend()), 0.48f },
                                                    { key(NahdXml::xmlKeyColor()), 0.88f },
                                                    { key(NahdXml::xmlKeyCutoff()), cutoffKnob(260.0) },
                                                    { key(NahdXml::xmlKeyResonance()), 0.30f },
                                                    { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.22) },
                                                    { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(260.0) },
                                                    { key(NahdXml::xmlKeyKeyTrack()), Off },
                                                    { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.10) },
                                                    { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.03) },
                                                    { sweepA(NahdXml::xmlKeyCurve()), 0.86f },
                                                    { sweepA(NahdXml::xmlKeySyncLength()), syncLength(16.0) },
                                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                    { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.96) },
                                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                    { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.98) },
                                                    { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Shimmer) },
                                                    { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.45) },
                                                    { sweepB(NahdXml::xmlKeySyncLength()), syncLength(16.0) },
                                                    { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Flanger) },
                                                    { modFx(NahdXml::xmlKeyRate()), 0.18f },
                                                    { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.35) },
                                                    { modFx(NahdXml::xmlKeyMix()), 0.25f },
                                                    { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                    { key(NahdXml::xmlKeyDelayMix()), 0.20f },
                                                    { reverb(NahdXml::xmlKeySize()), 0.88f },
                                                    { reverb(NahdXml::xmlKeyDecay()), 0.84f },
                                                    { reverb(NahdXml::xmlKeyShimmer()), 0.40f },
                                                    { reverb(NahdXml::xmlKeyMix()), 0.45f },
                                                  } });

        // 3: Choir-like U -> O -> A -> E -> I vocal vowel riser into wide shimmer tail
        list.push_back({ "Vocal Formant Riser", Parameters {
                                                  { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                  { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                                  { key(NahdXml::xmlKeyDetune()), 0.50f },
                                                  { key(NahdXml::xmlKeyModDepth()), 0.45f },
                                                  { key(NahdXml::xmlKeyBlend()), 0.20f },
                                                  { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::Formant) },
                                                  { key(NahdXml::xmlKeyCutoff()), 0.05f },
                                                  { key(NahdXml::xmlKeyResonance()), 0.65f },
                                                  { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.35) },
                                                  { key(NahdXml::xmlKeyDrive()), 0.25f },
                                                  { sweepA(NahdXml::xmlKeyCurve()), 0.65f },
                                                  { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                  { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                  { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.95) },
                                                  { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                  { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.75) },
                                                  { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                  { modFx(NahdXml::xmlKeyMix()), 0.30f },
                                                  { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                  { key(NahdXml::xmlKeyDelayMix()), 0.30f },
                                                  { reverb(NahdXml::xmlKeySize()), 0.85f },
                                                  { reverb(NahdXml::xmlKeyDecay()), 0.82f },
                                                  { reverb(NahdXml::xmlKeyShimmer()), 0.55f },
                                                  { reverb(NahdXml::xmlKeyMix()), 0.45f },
                                                } });

        // 4: Held atmospheric vocal choir pad morphing slowly through O - A - E formants
        list.push_back({ "Vocal Space Choir", Parameters {
                                                { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                                { key(NahdXml::xmlKeyDetune()), 0.42f },
                                                { key(NahdXml::xmlKeyModDepth()), 0.65f },
                                                { key(NahdXml::xmlKeyBlend()), 0.15f },
                                                { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::Formant) },
                                                { key(NahdXml::xmlKeyCutoff()), 0.48f },
                                                { key(NahdXml::xmlKeyResonance()), 0.55f },
                                                { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.45) },
                                                { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.8) },
                                                { key(NahdXml::xmlKeyAmpRelease()), decayKnob(2.5) },
                                                { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                                { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                                { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Sine) },
                                                { lfo(NahdXml::xmlKeySync()), On },
                                                { lfo(NahdXml::xmlKeyRate()), 0.0f }, // 4/1 bars
                                                { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.32) },
                                                { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::StereoOffset) },
                                                { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.30) },
                                                { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                { modFx(NahdXml::xmlKeyRate()), 0.18f },
                                                { modFx(NahdXml::xmlKeyMix()), 0.35f },
                                                { key(NahdXml::xmlKeyDelayMix()), 0.25f },
                                                { reverb(NahdXml::xmlKeySize()), 0.90f },
                                                { reverb(NahdXml::xmlKeyDecay()), 0.88f },
                                                { reverb(NahdXml::xmlKeyShimmer()), 0.65f },
                                                { reverb(NahdXml::xmlKeyMix()), 0.52f },
                                              } });

        // 5: Metallic FM talking vowel sweep with Ping-Pong formant motion and FreqShift
        list.push_back({ "Alien Vowel Sweep", Parameters {
                                                { key(NahdXml::xmlKeyEngine()), ordinal(Engine::FmSpace) },
                                                { key(NahdXml::xmlKeyDetune()), 0.38f },
                                                { key(NahdXml::xmlKeyModDepth()), 0.62f },
                                                { key(NahdXml::xmlKeyBlend()), 0.22f },
                                                { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::Formant) },
                                                { key(NahdXml::xmlKeyCutoff()), 0.20f },
                                                { key(NahdXml::xmlKeyResonance()), 0.80f },
                                                { key(NahdXml::xmlKeyStereoOffset()), depthKnob(-0.5) },
                                                { key(NahdXml::xmlKeyDrive()), 0.35f },
                                                { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                                { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                                { sweepA(NahdXml::xmlKeySyncLength()), syncLength(2.0) },
                                                { sweepA(NahdXml::xmlKeyCurve()), 0.50f },
                                                { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.70) },
                                                { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::DetuneRatio) },
                                                { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.25) },
                                                { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::FreqShift) },
                                                { modFx(NahdXml::xmlKeyRate()), 0.58f },
                                                { modFx(NahdXml::xmlKeyDepth()), 0.35f },
                                                { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.35) },
                                                { modFx(NahdXml::xmlKeyMix()), 0.40f },
                                                { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                { key(NahdXml::xmlKeyDelayFeedback()), 0.48f },
                                                { key(NahdXml::xmlKeyDelayMix()), 0.35f },
                                                { reverb(NahdXml::xmlKeySize()), 0.78f },
                                                { reverb(NahdXml::xmlKeyDecay()), 0.80f },
                                                { reverb(NahdXml::xmlKeyShimmer()), 0.50f },
                                                { reverb(NahdXml::xmlKeyMix()), 0.42f },
                                              } });

        // 6: Lush euphoric 8-bar fifth chord & air uplifter into towering +12st shimmer
        list.push_back({ "Uplifting Shimmer Riser", Parameters {
                                                      { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                                      { key(NahdXml::xmlKeyDetune()), 0.45f },
                                                      { key(NahdXml::xmlKeyModDepth()), 0.68f },
                                                      { key(NahdXml::xmlKeyBlend()), 0.35f },
                                                      { key(NahdXml::xmlKeyColor()), 0.80f },
                                                      { key(NahdXml::xmlKeyCutoff()), cutoffKnob(180.0) },
                                                      { key(NahdXml::xmlKeyResonance()), 0.45f },
                                                      { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.28) },
                                                      { sweepA(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                      { sweepA(NahdXml::xmlKeyCurve()), 0.78f },
                                                      { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                      { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.92) },
                                                      { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                      { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.85) },
                                                      { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Shimmer) },
                                                      { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.60) },
                                                      { sweepB(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                      { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                      { modFx(NahdXml::xmlKeyRate()), 0.32f },
                                                      { modFx(NahdXml::xmlKeyMix()), 0.32f },
                                                      { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                      { key(NahdXml::xmlKeyDelayFeedback()), 0.45f },
                                                      { key(NahdXml::xmlKeyDelayMix()), 0.28f },
                                                      { reverb(NahdXml::xmlKeySize()), 0.90f },
                                                      { reverb(NahdXml::xmlKeyDecay()), 0.86f },
                                                      { reverb(NahdXml::xmlKeyShimmer()), 0.40f },
                                                      { reverb(NahdXml::xmlKeyMix()), 0.50f },
                                                    } });

        // 7: Classic 4-bar jet flanger stereo flyby sweep
        list.push_back({ "Jet Flanger Sweep 4B", Parameters {
                                                   { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                   { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                                   { key(NahdXml::xmlKeyDetune()), 0.55f },
                                                   { key(NahdXml::xmlKeyBlend()), 0.65f },
                                                   { key(NahdXml::xmlKeyColor()), 0.72f },
                                                   { key(NahdXml::xmlKeyCutoff()), cutoffKnob(220.0) },
                                                   { key(NahdXml::xmlKeyResonance()), 0.40f },
                                                   { key(NahdXml::xmlKeyDrive()), 0.28f },
                                                   { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.88) },
                                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::ModFxDepth) },
                                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.45) },
                                                   { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Flanger) },
                                                   { modFx(NahdXml::xmlKeyRate()), 0.22f },
                                                   { modFx(NahdXml::xmlKeyDepth()), 0.55f },
                                                   { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.82) },
                                                   { modFx(NahdXml::xmlKeyMix()), 0.72f },
                                                   { key(NahdXml::xmlKeyDelaySyncDivision()), Delay8th },
                                                   { key(NahdXml::xmlKeyDelayMix()), 0.22f },
                                                   { reverb(NahdXml::xmlKeyMix()), 0.32f },
                                                 } });

        // 8: Wide descending space downlifter falling out of the drop into echoing shimmer
        list.push_back({ "Cosmic Downlifter", Parameters {
                                                { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                                { key(NahdXml::xmlKeyPitch()), pitchKnob(12.0) },
                                                { key(NahdXml::xmlKeyDetune()), 0.40f },
                                                { key(NahdXml::xmlKeyBlend()), 0.52f },
                                                { key(NahdXml::xmlKeyColor()), 0.75f },
                                                { key(NahdXml::xmlKeyCutoff()), cutoffKnob(180.0) },
                                                { key(NahdXml::xmlKeyResonance()), 0.50f },
                                                { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.35) },
                                                { sweepA(NahdXml::xmlKeyStart()), 1.0f },
                                                { sweepA(NahdXml::xmlKeyEnd()), 0.0f },
                                                { sweepA(NahdXml::xmlKeyCurve()), 0.25f },
                                                { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.90) },
                                                { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.85) },
                                                { sweepB(NahdXml::xmlKeyStart()), 1.0f },
                                                { sweepB(NahdXml::xmlKeyEnd()), 0.0f },
                                                { sweepB(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                                { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.30) },
                                                { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                { key(NahdXml::xmlKeyDelayFeedback()), 0.50f },
                                                { key(NahdXml::xmlKeyDelayMix()), 0.35f },
                                                { reverb(NahdXml::xmlKeySize()), 0.86f },
                                                { reverb(NahdXml::xmlKeyDecay()), 0.85f },
                                                { reverb(NahdXml::xmlKeyShimmer()), 0.50f },
                                                { reverb(NahdXml::xmlKeyMix()), 0.45f },
                                              } });

        // 9: Accelerating pitch + FM index + LFO spiral riser over 8 bars
        list.push_back({ "Hyperdrive Uplifter", Parameters {
                                                  { key(NahdXml::xmlKeyEngine()), ordinal(Engine::FmSpace) },
                                                  { key(NahdXml::xmlKeyPitch()), pitchKnob(-12.0) },
                                                  { key(NahdXml::xmlKeyDetune()), 0.28f },
                                                  { key(NahdXml::xmlKeyModDepth()), 0.25f },
                                                  { key(NahdXml::xmlKeyBlend()), 0.25f },
                                                  { key(NahdXml::xmlKeyCutoff()), cutoffKnob(240.0) },
                                                  { key(NahdXml::xmlKeyResonance()), 0.45f },
                                                  { sweepA(NahdXml::xmlKeyCurve()), 0.72f },
                                                  { sweepA(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                  { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                                  { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.55) },
                                                  { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                                  { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.85) },
                                                  { sweepB(NahdXml::xmlKeyCurve()), 0.70f },
                                                  { sweepB(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                  { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::LfoRate) },
                                                  { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.60) },
                                                  { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::ModDepth) },
                                                  { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.55) },
                                                  { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(1.2) },
                                                  { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pan) },
                                                  { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.65) },
                                                  { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::FreqShift) },
                                                  { modFx(NahdXml::xmlKeyRate()), 0.62f },
                                                  { modFx(NahdXml::xmlKeyMix()), 0.35f },
                                                  { reverb(NahdXml::xmlKeyMix()), 0.38f },
                                                } });

        // 10: Held dark cavernous nebula drone for breakdown intros
        list.push_back({ "Deep Space Drone", Parameters {
                                               { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                               { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                               { key(NahdXml::xmlKeyPitch()), pitchKnob(-12.0) },
                                               { key(NahdXml::xmlKeyDetune()), 0.72f },
                                               { key(NahdXml::xmlKeyModDepth()), 0.55f },
                                               { key(NahdXml::xmlKeyBlend()), 0.30f },
                                               { key(NahdXml::xmlKeyColor()), 0.28f },
                                               { key(NahdXml::xmlKeyCutoff()), cutoffKnob(520.0) },
                                               { key(NahdXml::xmlKeyResonance()), 0.35f },
                                               { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.50) },
                                               { key(NahdXml::xmlKeyAmpAttack()), attackKnob(1.2) },
                                               { key(NahdXml::xmlKeyAmpRelease()), decayKnob(3.5) },
                                               { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                               { lfo(NahdXml::xmlKeyWaveform()), ordinal(SpaceFxDevice::SmoothRandomWaveform) },
                                               { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(0.25) },
                                               { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                               { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.32) },
                                               { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                               { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.45) },
                                               { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                               { modFx(NahdXml::xmlKeyRate()), 0.14f },
                                               { modFx(NahdXml::xmlKeyDepth()), 0.80f },
                                               { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.65) },
                                               { modFx(NahdXml::xmlKeyMix()), 0.45f },
                                               { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDottedQuarter },
                                               { key(NahdXml::xmlKeyDelayFeedback()), 0.52f },
                                               { key(NahdXml::xmlKeyDelayMix()), 0.32f },
                                               { reverb(NahdXml::xmlKeySize()), 0.95f },
                                               { reverb(NahdXml::xmlKeyDecay()), 0.90f },
                                               { reverb(NahdXml::xmlKeyDamping()), 0.50f },
                                               { reverb(NahdXml::xmlKeyShimmer()), 0.55f },
                                               { reverb(NahdXml::xmlKeyMix()), 0.55f },
                                             } });

        // 11: Stepped random FM sci-fi bleeps echoing in stereo dotted-8th ping-pong delay
        list.push_back({ "Alien Telemetry", Parameters {
                                              { key(NahdXml::xmlKeyEngine()), ordinal(Engine::FmSpace) },
                                              { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Sine) },
                                              { key(NahdXml::xmlKeyPitch()), pitchKnob(12.0) },
                                              { key(NahdXml::xmlKeyDetune()), 0.62f },
                                              { key(NahdXml::xmlKeyModDepth()), 0.70f },
                                              { key(NahdXml::xmlKeyBlend()), 0.05f },
                                              { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::BandPass) },
                                              { key(NahdXml::xmlKeyCutoff()), cutoffKnob(2200.0) },
                                              { key(NahdXml::xmlKeyResonance()), 0.55f },
                                              { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                              { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                              { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Random) },
                                              { lfo(NahdXml::xmlKeySync()), On },
                                              { lfo(NahdXml::xmlKeyRate()), 0.8571f }, // 1/16 note
                                              { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                              { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.35) },
                                              { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                              { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.80) },
                                              { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::FreqShift) },
                                              { modFx(NahdXml::xmlKeyRate()), 0.65f },
                                              { modFx(NahdXml::xmlKeyMix()), 0.30f },
                                              { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                              { key(NahdXml::xmlKeyDelayFeedback()), 0.58f },
                                              { key(NahdXml::xmlKeyDelayMix()), 0.45f },
                                              { reverb(NahdXml::xmlKeyMix()), 0.38f },
                                            } });

        // 12: Snappy psytrance 3-octave laser zap into stereo ping-pong
        list.push_back({ "Psytrance Laser Zap", Parameters {
                                                  { key(NahdXml::xmlKeyEngine()), ordinal(Engine::FmSpace) },
                                                  { key(NahdXml::xmlKeyPitch()), pitchKnob(24.0) },
                                                  { key(NahdXml::xmlKeyDetune()), 0.18f },
                                                  { key(NahdXml::xmlKeyModDepth()), 0.45f },
                                                  { key(NahdXml::xmlKeyBlend()), 0.0f },
                                                  { key(NahdXml::xmlKeyCutoff()), cutoffKnob(6000.0) },
                                                  { key(NahdXml::xmlKeyResonance()), 0.62f },
                                                  { key(NahdXml::xmlKeyDrive()), 0.30f },
                                                  { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.001) },
                                                  { key(NahdXml::xmlKeyAmpDecay()), decayKnob(0.28) },
                                                  { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                                  { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.08) },
                                                  { sweepA(NahdXml::xmlKeySync()), Off },
                                                  { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(0.22) },
                                                  { sweepA(NahdXml::xmlKeyCurve()), 0.18f },
                                                  { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                                  { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(-0.82) },
                                                  { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                                  { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(-0.45) },
                                                  { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Off) },
                                                  { key(NahdXml::xmlKeyDelaySyncDivision()), Delay16th },
                                                  { key(NahdXml::xmlKeyDelayFeedback()), 0.52f },
                                                  { key(NahdXml::xmlKeyDelayMix()), 0.38f },
                                                  { reverb(NahdXml::xmlKeyShimmer()), 0.30f },
                                                  { reverb(NahdXml::xmlKeyMix()), 0.25f },
                                                } });

        // 13: Metallic comb resonator opening a wide sci-fi gateway
        list.push_back({ "Orbital Portal", Parameters {
                                             { key(NahdXml::xmlKeyEngine()), ordinal(Engine::RingWarp) },
                                             { key(NahdXml::xmlKeyDetune()), 0.48f },
                                             { key(NahdXml::xmlKeyModDepth()), 0.72f },
                                             { key(NahdXml::xmlKeyBlend()), 0.40f },
                                             { key(NahdXml::xmlKeyColor()), 0.65f },
                                             { key(NahdXml::xmlKeyCutoff()), cutoffKnob(350.0) },
                                             { key(NahdXml::xmlKeyResonance()), 0.30f },
                                             { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                             { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                             { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.80) },
                                             { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::ModFxRate) },
                                             { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.65) },
                                             { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Comb) },
                                             { modFx(NahdXml::xmlKeyRate()), 0.22f },
                                             { modFx(NahdXml::xmlKeyDepth()), 0.75f },
                                             { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.80) },
                                             { modFx(NahdXml::xmlKeyMix()), 0.65f },
                                             { key(NahdXml::xmlKeyDelayMix()), 0.30f },
                                             { reverb(NahdXml::xmlKeyShimmer()), 0.60f },
                                             { reverb(NahdXml::xmlKeyMix()), 0.45f },
                                           } });

        // 14: Bode frequency-shifter endless spiral riser
        list.push_back({ "Frequency Spiral", Parameters {
                                               { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                               { key(NahdXml::xmlKeyDetune()), 0.85f },
                                               { key(NahdXml::xmlKeyModDepth()), 0.65f },
                                               { key(NahdXml::xmlKeyBlend()), 0.30f },
                                               { key(NahdXml::xmlKeyCutoff()), cutoffKnob(300.0) },
                                               { key(NahdXml::xmlKeyResonance()), 0.45f },
                                               { sweepA(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::ModFxRate) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.45) },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.85) },
                                               { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::FreqShift) },
                                               { modFx(NahdXml::xmlKeyRate()), 0.55f },
                                               { modFx(NahdXml::xmlKeyDepth()), 0.85f },
                                               { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.55) },
                                               { modFx(NahdXml::xmlKeyMix()), 0.65f },
                                               { key(NahdXml::xmlKeyDelaySyncDivision()), Delay8th },
                                               { key(NahdXml::xmlKeyDelayMix()), 0.32f },
                                               { reverb(NahdXml::xmlKeyShimmer()), 0.55f },
                                               { reverb(NahdXml::xmlKeyMix()), 0.44f },
                                             } });

        // 15: Heavy sub pitch-diving cinematic drop impact + vast dark tail
        list.push_back({ "Sub Gravity Drop", Parameters {
                                               { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                               { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Sine) },
                                               { key(NahdXml::xmlKeyPitch()), pitchKnob(-12.0) },
                                               { key(NahdXml::xmlKeyDetune()), 0.15f },
                                               { key(NahdXml::xmlKeyModDepth()), 0.65f },
                                               { key(NahdXml::xmlKeyBlend()), 0.32f },
                                               { key(NahdXml::xmlKeyColor()), 0.15f },
                                               { key(NahdXml::xmlKeyCutoff()), cutoffKnob(4000.0) },
                                               { key(NahdXml::xmlKeyResonance()), 0.15f },
                                               { key(NahdXml::xmlKeyDrive()), 0.45f },
                                               { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.002) },
                                               { key(NahdXml::xmlKeyAmpDecay()), decayKnob(3.5) },
                                               { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                               { key(NahdXml::xmlKeyAmpRelease()), decayKnob(1.8) },
                                               { sweepA(NahdXml::xmlKeySync()), Off },
                                               { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(2.2) },
                                               { sweepA(NahdXml::xmlKeyCurve()), 0.20f },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(-0.55) },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(-0.75) },
                                               { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Off) },
                                               { key(NahdXml::xmlKeyDelaySyncDivision()), DelayQuarter },
                                               { key(NahdXml::xmlKeyDelayMix()), 0.25f },
                                               { reverb(NahdXml::xmlKeySize()), 0.92f },
                                               { reverb(NahdXml::xmlKeyDecay()), 0.88f },
                                               { reverb(NahdXml::xmlKeyShimmer()), 0.20f },
                                               { reverb(NahdXml::xmlKeyMix()), 0.48f },
                                             } });

        // 16: High bell shimmer sparkle with crystalline +12st tail
        list.push_back({ "Starlight Sparkle", Parameters {
                                                { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                                { key(NahdXml::xmlKeyPitch()), pitchKnob(12.0) },
                                                { key(NahdXml::xmlKeyDetune()), 0.95f },
                                                { key(NahdXml::xmlKeyModDepth()), 0.80f },
                                                { key(NahdXml::xmlKeyBlend()), 0.12f },
                                                { key(NahdXml::xmlKeyColor()), 0.90f },
                                                { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::HighPass) },
                                                { key(NahdXml::xmlKeyCutoff()), cutoffKnob(650.0) },
                                                { key(NahdXml::xmlKeyResonance()), 0.25f },
                                                { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.35) },
                                                { key(NahdXml::xmlKeyAmpRelease()), decayKnob(2.8) },
                                                { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                                { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                                { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(0.75) },
                                                { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pan) },
                                                { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.75) },
                                                { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                { key(NahdXml::xmlKeyDelayFeedback()), 0.55f },
                                                { key(NahdXml::xmlKeyDelayMix()), 0.36f },
                                                { reverb(NahdXml::xmlKeySize()), 0.88f },
                                                { reverb(NahdXml::xmlKeyDecay()), 0.88f },
                                                { reverb(NahdXml::xmlKeyDamping()), 0.12f },
                                                { reverb(NahdXml::xmlKeyShimmer()), 0.82f },
                                                { reverb(NahdXml::xmlKeyMix()), 0.55f },
                                              } });

        // 17: Deep 6-stage phaser sweeping warm cosmic fifths
        list.push_back({ "Phaser Nebula", Parameters {
                                            { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                            { key(NahdXml::xmlKeyDetune()), 0.42f },
                                            { key(NahdXml::xmlKeyModDepth()), 0.55f },
                                            { key(NahdXml::xmlKeyBlend()), 0.25f },
                                            { key(NahdXml::xmlKeyCutoff()), cutoffKnob(1400.0) },
                                            { key(NahdXml::xmlKeyResonance()), 0.25f },
                                            { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                            { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                            { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                            { sweepA(NahdXml::xmlKeyCurve()), 0.50f },
                                            { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                            { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.45) },
                                            { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                            { modFx(NahdXml::xmlKeyRate()), 0.28f },
                                            { modFx(NahdXml::xmlKeyDepth()), 0.90f },
                                            { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.78) },
                                            { modFx(NahdXml::xmlKeyMix()), 0.72f },
                                            { reverb(NahdXml::xmlKeyMix()), 0.38f },
                                          } });

        // 18: Ring-modulated Doppler flyby panning L -> R across the beat
        list.push_back({ "UFO Flyby", Parameters {
                                        { key(NahdXml::xmlKeyEngine()), ordinal(Engine::RingWarp) },
                                        { key(NahdXml::xmlKeyDetune()), 0.34f },
                                        { key(NahdXml::xmlKeyModDepth()), 0.88f },
                                        { key(NahdXml::xmlKeyBlend()), 0.18f },
                                        { key(NahdXml::xmlKeyCutoff()), cutoffKnob(2600.0) },
                                        { key(NahdXml::xmlKeyResonance()), 0.48f },
                                        { sweepA(NahdXml::xmlKeySyncLength()), syncLength(2.0) },
                                        { sweepA(NahdXml::xmlKeyCurve()), 0.50f },
                                        { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pan) },
                                        { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.95) },
                                        { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::DetuneRatio) },
                                        { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.40) },
                                        { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                        { sweepB(NahdXml::xmlKeySyncLength()), syncLength(2.0) },
                                        { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                        { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.25) },
                                        { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                        { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.75) },
                                        { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(7.5) },
                                        { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                        { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.20) },
                                        { key(NahdXml::xmlKeyDelaySyncDivision()), Delay8th },
                                        { key(NahdXml::xmlKeyDelayMix()), 0.28f },
                                        { reverb(NahdXml::xmlKeyMix()), 0.35f },
                                      } });

        // 19: Self-oscillating liquid psytrance squelch with dotted-8th echoes
        list.push_back({ "Acid Psy Squelch", Parameters {
                                               { key(NahdXml::xmlKeyEngine()), ordinal(Engine::FmSpace) },
                                               { key(NahdXml::xmlKeyPitch()), pitchKnob(-12.0) },
                                               { key(NahdXml::xmlKeyDetune()), 0.22f },
                                               { key(NahdXml::xmlKeyModDepth()), 0.50f },
                                               { key(NahdXml::xmlKeyBlend()), 0.08f },
                                               { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::Formant) },
                                               { key(NahdXml::xmlKeyCutoff()), 0.15f },
                                               { key(NahdXml::xmlKeyResonance()), 0.92f },
                                               { key(NahdXml::xmlKeyDrive()), 0.45f },
                                               { sweepA(NahdXml::xmlKeySyncLength()), syncLength(2.0) },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.80) },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::ModDepth) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.40) },
                                               { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Triangle) },
                                               { lfo(NahdXml::xmlKeySync()), On },
                                               { lfo(NahdXml::xmlKeyRate()), 0.7143f }, // 1/8 note
                                               { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                               { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.28) },
                                               { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                               { key(NahdXml::xmlKeyDelayFeedback()), 0.55f },
                                               { key(NahdXml::xmlKeyDelayMix()), 0.38f },
                                               { reverb(NahdXml::xmlKeyMix()), 0.30f },
                                             } });

        // 20: Exponential backwards-style shimmer crescendo landing sharply on the beat
        list.push_back({ "Reverse Shimmer Swell", Parameters {
                                                    { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                                    { key(NahdXml::xmlKeyDetune()), 0.62f },
                                                    { key(NahdXml::xmlKeyModDepth()), 0.72f },
                                                    { key(NahdXml::xmlKeyBlend()), 0.30f },
                                                    { key(NahdXml::xmlKeyCutoff()), cutoffKnob(300.0) },
                                                    { key(NahdXml::xmlKeyResonance()), 0.35f },
                                                    { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.05) },
                                                    { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.04) },
                                                    { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                    { sweepA(NahdXml::xmlKeyCurve()), 0.85f },
                                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                                    { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.98) },
                                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                                    { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.85) },
                                                    { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                    { modFx(NahdXml::xmlKeyMix()), 0.25f },
                                                    { reverb(NahdXml::xmlKeySize()), 0.85f },
                                                    { reverb(NahdXml::xmlKeyDecay()), 0.85f },
                                                    { reverb(NahdXml::xmlKeyShimmer()), 0.75f },
                                                    { reverb(NahdXml::xmlKeyMix()), 0.58f },
                                                  } });

        // 21: Tight metallic comb sweep over 2 bars for futuristic transitions
        list.push_back({ "Cybernetic Comb Sweep", Parameters {
                                                    { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                    { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                                    { key(NahdXml::xmlKeyBlend()), 0.55f },
                                                    { key(NahdXml::xmlKeyCutoff()), cutoffKnob(3500.0) },
                                                    { key(NahdXml::xmlKeyResonance()), 0.20f },
                                                    { sweepA(NahdXml::xmlKeySyncLength()), syncLength(2.0) },
                                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::ModFxRate) },
                                                    { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.75) },
                                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                                    { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.45) },
                                                    { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Comb) },
                                                    { modFx(NahdXml::xmlKeyRate()), 0.15f },
                                                    { modFx(NahdXml::xmlKeyDepth()), 0.65f },
                                                    { modFx(NahdXml::xmlKeyFeedback()), depthKnob(0.86) },
                                                    { modFx(NahdXml::xmlKeyMix()), 0.80f },
                                                    { key(NahdXml::xmlKeyDelaySyncDivision()), Delay16th },
                                                    { key(NahdXml::xmlKeyDelayMix()), 0.25f },
                                                    { reverb(NahdXml::xmlKeyMix()), 0.30f },
                                                  } });

        // 22: Glassy FM sonar ping ringing through dotted-eighth delay & cosmic reverb
        list.push_back({ "Sonar Ping", Parameters {
                                         { key(NahdXml::xmlKeyEngine()), ordinal(Engine::FmSpace) },
                                         { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Sine) },
                                         { key(NahdXml::xmlKeyPitch()), pitchKnob(12.0) },
                                         { key(NahdXml::xmlKeyDetune()), 0.18f },
                                         { key(NahdXml::xmlKeyModDepth()), 0.22f },
                                         { key(NahdXml::xmlKeyBlend()), 0.0f },
                                         { key(NahdXml::xmlKeyCutoff()), cutoffKnob(7500.0) },
                                         { key(NahdXml::xmlKeyResonance()), 0.15f },
                                         { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.002) },
                                         { key(NahdXml::xmlKeyAmpDecay()), decayKnob(0.45) },
                                         { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                         { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.35) },
                                         { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                         { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                         { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Off) },
                                         { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                         { key(NahdXml::xmlKeyDelayFeedback()), 0.62f },
                                         { key(NahdXml::xmlKeyDelayMix()), 0.50f },
                                         { reverb(NahdXml::xmlKeySize()), 0.88f },
                                         { reverb(NahdXml::xmlKeyDecay()), 0.86f },
                                         { reverb(NahdXml::xmlKeyShimmer()), 0.55f },
                                         { reverb(NahdXml::xmlKeyMix()), 0.48f },
                                       } });

        // 23: Wide 4-pole band-pass trance sweep pulsing gently behind a 2nd chorus; hold a root note
        list.push_back({ "Trance Chorus Sweep 4B", Parameters {
                                                     { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                     { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                                     { key(NahdXml::xmlKeyDetune()), 0.60f },
                                                     { key(NahdXml::xmlKeyModDepth()), 0.25f },
                                                     { key(NahdXml::xmlKeyBlend()), 0.85f },
                                                     { key(NahdXml::xmlKeyColor()), 0.78f },
                                                     { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::BandPass24) },
                                                     { key(NahdXml::xmlKeyCutoff()), cutoffKnob(320.0) },
                                                     { key(NahdXml::xmlKeyResonance()), 0.78f },
                                                     { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.18) },
                                                     { key(NahdXml::xmlKeyDrive()), 0.18f },
                                                     { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(260.0) },
                                                     { key(NahdXml::xmlKeyKeyTrack()), On },
                                                     { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.35) },
                                                     { key(NahdXml::xmlKeyAmpRelease()), decayKnob(1.8) },
                                                     { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                                     { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                                     { sweepA(NahdXml::xmlKeyCurve()), 0.62f },
                                                     { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                     { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                     { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.48) },
                                                     { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Resonance) },
                                                     { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.12) },
                                                     { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                                     { sweepB(NahdXml::xmlKeyCurve()), 0.50f },
                                                     { sweepB(NahdXml::xmlKeySyncLength()), syncLength(2.0) },
                                                     { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::StereoOffset) },
                                                     { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.15) },
                                                     { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                                     { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.20) },
                                                     { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Saw) },
                                                     { lfo(NahdXml::xmlKeySync()), On },
                                                     { lfo(NahdXml::xmlKeyRate()), lfoSyncDivision(0.25) },
                                                     { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                                     { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.42) },
                                                     { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                     { modFx(NahdXml::xmlKeyRate()), 0.20f },
                                                     { modFx(NahdXml::xmlKeyMix()), 0.18f },
                                                     { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                     { key(NahdXml::xmlKeyDelayFeedback()), 0.42f },
                                                     { key(NahdXml::xmlKeyDelayMix()), 0.22f },
                                                     { reverb(NahdXml::xmlKeySize()), 0.80f },
                                                     { reverb(NahdXml::xmlKeyDecay()), 0.76f },
                                                     { reverb(NahdXml::xmlKeyShimmer()), 0.25f },
                                                     { reverb(NahdXml::xmlKeyMix()), 0.35f },
                                                   } });

        // 24: Slow 8-bar euphoric 24 dB LP resonant pad-sweep for full chorus backgrounds
        list.push_back({ "Chorus Resonance Breath", Parameters {
                                                      { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                      { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                                      { key(NahdXml::xmlKeyDetune()), 0.68f },
                                                      { key(NahdXml::xmlKeyModDepth()), 0.20f },
                                                      { key(NahdXml::xmlKeyBlend()), 0.72f },
                                                      { key(NahdXml::xmlKeyColor()), 0.72f },
                                                      { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::LowPass24) },
                                                      { key(NahdXml::xmlKeyCutoff()), cutoffKnob(360.0) },
                                                      { key(NahdXml::xmlKeyResonance()), 0.80f },
                                                      { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.20) },
                                                      { key(NahdXml::xmlKeyDrive()), 0.22f },
                                                      { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(280.0) },
                                                      { key(NahdXml::xmlKeyLpfCutoff()), lpfKnob(14000.0) },
                                                      { key(NahdXml::xmlKeyKeyTrack()), On },
                                                      { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.60) },
                                                      { key(NahdXml::xmlKeyAmpRelease()), decayKnob(2.4) },
                                                      { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                                      { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                                      { sweepA(NahdXml::xmlKeyCurve()), 0.58f },
                                                      { sweepA(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                      { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                      { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.42) },
                                                      { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Sine) },
                                                      { lfo(NahdXml::xmlKeySync()), On },
                                                      { lfo(NahdXml::xmlKeyRate()), lfoSyncDivision(2.0) },
                                                      { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pan) },
                                                      { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.28) },
                                                      { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                                      { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.06) },
                                                      { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                      { modFx(NahdXml::xmlKeyRate()), 0.16f },
                                                      { modFx(NahdXml::xmlKeyMix()), 0.22f },
                                                      { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                      { key(NahdXml::xmlKeyDelayFeedback()), 0.44f },
                                                      { key(NahdXml::xmlKeyDelayMix()), 0.26f },
                                                      { reverb(NahdXml::xmlKeySize()), 0.86f },
                                                      { reverb(NahdXml::xmlKeyDecay()), 0.82f },
                                                      { reverb(NahdXml::xmlKeyShimmer()), 0.30f },
                                                      { reverb(NahdXml::xmlKeyMix()), 0.42f },
                                                    } });

        // 25: Energetic four-on-the-floor quarter-note pumped resonant air wash for choruses
        list.push_back({ "Pumping Reso Wash", Parameters {
                                                { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                { key(NahdXml::xmlKeyBlend()), 1.0f },
                                                { key(NahdXml::xmlKeyColor()), 0.82f },
                                                { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::BandPass24) },
                                                { key(NahdXml::xmlKeyCutoff()), cutoffKnob(420.0) },
                                                { key(NahdXml::xmlKeyResonance()), 0.84f },
                                                { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.22) },
                                                { key(NahdXml::xmlKeyDrive()), 0.20f },
                                                { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(320.0) },
                                                { key(NahdXml::xmlKeyKeyTrack()), Off },
                                                { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.05) },
                                                { key(NahdXml::xmlKeyAmpRelease()), decayKnob(1.4) },
                                                { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                                { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                                { sweepA(NahdXml::xmlKeyCurve()), 0.65f },
                                                { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.44) },
                                                { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Saw) },
                                                { lfo(NahdXml::xmlKeySync()), On },
                                                { lfo(NahdXml::xmlKeyRate()), lfoSyncDivision(0.25) },
                                                { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                                { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.78) },
                                                { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                                { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.08) },
                                                { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Off) },
                                                { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                { key(NahdXml::xmlKeyDelayFeedback()), 0.46f },
                                                { key(NahdXml::xmlKeyDelayMix()), 0.28f },
                                                { reverb(NahdXml::xmlKeySize()), 0.78f },
                                                { reverb(NahdXml::xmlKeyDecay()), 0.72f },
                                                { reverb(NahdXml::xmlKeyShimmer()), 0.18f },
                                                { reverb(NahdXml::xmlKeyMix()), 0.32f },
                                              } });

        // 26: Classic 90s/00s singing self-oscillating 24 dB LP chorus background whistle
        list.push_back({ "Liquid Chorus Whistle", Parameters {
                                                    { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                                    { key(NahdXml::xmlKeyDetune()), 0.40f },
                                                    { key(NahdXml::xmlKeyModDepth()), 0.40f },
                                                    { key(NahdXml::xmlKeyBlend()), 0.90f },
                                                    { key(NahdXml::xmlKeyColor()), 0.55f },
                                                    { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::LowPass24) },
                                                    { key(NahdXml::xmlKeyCutoff()), cutoffKnob(480.0) },
                                                    { key(NahdXml::xmlKeyResonance()), 0.90f },
                                                    { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.14) },
                                                    { key(NahdXml::xmlKeyDrive()), 0.30f },
                                                    { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(320.0) },
                                                    { key(NahdXml::xmlKeyLpfCutoff()), lpfKnob(9000.0) },
                                                    { key(NahdXml::xmlKeyKeyTrack()), On },
                                                    { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.50) },
                                                    { key(NahdXml::xmlKeyAmpRelease()), decayKnob(2.2) },
                                                    { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                                    { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                                    { sweepA(NahdXml::xmlKeyCurve()), 0.50f },
                                                    { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                    { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.35) },
                                                    { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Sine) },
                                                    { lfo(NahdXml::xmlKeySync()), On },
                                                    { lfo(NahdXml::xmlKeyRate()), lfoSyncDivision(0.125) },
                                                    { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                    { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.05) },
                                                    { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                                    { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.35) },
                                                    { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Off) },
                                                    { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                    { key(NahdXml::xmlKeyDelayFeedback()), 0.54f },
                                                    { key(NahdXml::xmlKeyDelayMix()), 0.38f },
                                                    { reverb(NahdXml::xmlKeySize()), 0.86f },
                                                    { reverb(NahdXml::xmlKeyDecay()), 0.82f },
                                                    { reverb(NahdXml::xmlKeyDamping()), 0.40f },
                                                    { reverb(NahdXml::xmlKeyShimmer()), 0.35f },
                                                    { reverb(NahdXml::xmlKeyMix()), 0.45f },
                                                  } });

        // 27: Traditional 4-bar resonant white-noise sweep up into chorus / phrasing boundary
        list.push_back({ "Classic White Reso Up 4B", Parameters {
                                                       { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                       { key(NahdXml::xmlKeyBlend()), 1.0f },
                                                       { key(NahdXml::xmlKeyColor()), 0.88f },
                                                       { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::LowPass24) },
                                                       { key(NahdXml::xmlKeyCutoff()), cutoffKnob(200.0) },
                                                       { key(NahdXml::xmlKeyResonance()), 0.84f },
                                                       { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.16) },
                                                       { key(NahdXml::xmlKeyDrive()), 0.24f },
                                                       { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(220.0) },
                                                       { key(NahdXml::xmlKeyKeyTrack()), Off },
                                                       { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.04) },
                                                       { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.60) },
                                                       { key(NahdXml::xmlKeyPlayToEnd()), On },
                                                       { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::Hold) },
                                                       { sweepA(NahdXml::xmlKeyCurve()), 0.72f },
                                                       { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                       { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                       { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.62) },
                                                       { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                       { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.70) },
                                                       { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Off) },
                                                       { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                       { key(NahdXml::xmlKeyDelayFeedback()), 0.48f },
                                                       { key(NahdXml::xmlKeyDelayMix()), 0.30f },
                                                       { reverb(NahdXml::xmlKeySize()), 0.80f },
                                                       { reverb(NahdXml::xmlKeyDecay()), 0.76f },
                                                       { reverb(NahdXml::xmlKeyShimmer()), 0.20f },
                                                       { reverb(NahdXml::xmlKeyMix()), 0.38f },
                                                     } });

        // 28: Long 8-bar euphoric 24 dB BP build with rising resonance & shimmer into the 2nd chorus
        list.push_back({ "Classic White Reso Up 8B", Parameters {
                                                       { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Harmonic) },
                                                       { key(NahdXml::xmlKeyDetune()), 0.20f },
                                                       { key(NahdXml::xmlKeyModDepth()), 0.45f },
                                                       { key(NahdXml::xmlKeyBlend()), 0.92f },
                                                       { key(NahdXml::xmlKeyColor()), 0.85f },
                                                       { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::BandPass24) },
                                                       { key(NahdXml::xmlKeyCutoff()), cutoffKnob(240.0) },
                                                       { key(NahdXml::xmlKeyResonance()), 0.72f },
                                                       { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.20) },
                                                       { key(NahdXml::xmlKeyDrive()), 0.22f },
                                                       { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(240.0) },
                                                       { key(NahdXml::xmlKeyKeyTrack()), On },
                                                       { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.06) },
                                                       { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.60) },
                                                       { key(NahdXml::xmlKeyPlayToEnd()), On },
                                                       { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::Hold) },
                                                       { sweepA(NahdXml::xmlKeyCurve()), 0.78f },
                                                       { sweepA(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                       { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                       { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.58) },
                                                       { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                       { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.82) },
                                                       { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::Hold) },
                                                       { sweepB(NahdXml::xmlKeyCurve()), 0.75f },
                                                       { sweepB(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                                       { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Resonance) },
                                                       { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.18) },
                                                       { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Shimmer) },
                                                       { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.30) },
                                                       { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Phaser) },
                                                       { modFx(NahdXml::xmlKeyRate()), 0.22f },
                                                       { modFx(NahdXml::xmlKeyMix()), 0.16f },
                                                       { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                       { key(NahdXml::xmlKeyDelayFeedback()), 0.46f },
                                                       { key(NahdXml::xmlKeyDelayMix()), 0.28f },
                                                       { reverb(NahdXml::xmlKeySize()), 0.86f },
                                                       { reverb(NahdXml::xmlKeyDecay()), 0.82f },
                                                       { reverb(NahdXml::xmlKeyShimmer()), 0.25f },
                                                       { reverb(NahdXml::xmlKeyMix()), 0.44f },
                                                     } });

        // 29: Classic 4-bar resonant white-noise downsweeper landing cleanly on a drop or chorus downbeat
        list.push_back({ "Classic Reso Down 4B", Parameters {
                                                   { key(NahdXml::xmlKeyEngine()), ordinal(Engine::Cluster) },
                                                   { key(NahdXml::xmlKeyBlend()), 0.95f },
                                                   { key(NahdXml::xmlKeyColor()), 0.86f },
                                                   { key(NahdXml::xmlKeyFilterType()), ordinal(FilterType::LowPass24) },
                                                   { key(NahdXml::xmlKeyCutoff()), cutoffKnob(180.0) },
                                                   { key(NahdXml::xmlKeyResonance()), 0.82f },
                                                   { key(NahdXml::xmlKeyStereoOffset()), depthKnob(0.18) },
                                                   { key(NahdXml::xmlKeyDrive()), 0.20f },
                                                   { key(NahdXml::xmlKeyHpfCutoff()), lpfKnob(200.0) },
                                                   { key(NahdXml::xmlKeyKeyTrack()), Off },
                                                   { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.015) },
                                                   { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.80) },
                                                   { key(NahdXml::xmlKeyPlayToEnd()), On },
                                                   { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::Hold) },
                                                   { sweepA(NahdXml::xmlKeyStart()), 1.0f },
                                                   { sweepA(NahdXml::xmlKeyEnd()), 0.0f },
                                                   { sweepA(NahdXml::xmlKeyCurve()), 0.28f },
                                                   { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.62) },
                                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.78) },
                                                   { modFx(NahdXml::xmlKeyMode()), ordinal(ModFxMode::Off) },
                                                   { key(NahdXml::xmlKeyDelaySyncDivision()), DelayDotted8th },
                                                   { key(NahdXml::xmlKeyDelayFeedback()), 0.50f },
                                                   { key(NahdXml::xmlKeyDelayMix()), 0.34f },
                                                   { reverb(NahdXml::xmlKeySize()), 0.82f },
                                                   { reverb(NahdXml::xmlKeyDecay()), 0.78f },
                                                   { reverb(NahdXml::xmlKeyShimmer()), 0.22f },
                                                   { reverb(NahdXml::xmlKeyMix()), 0.40f },
                                                 } });

        return list;
    }();
    return presetList;
}

} // namespace noteahead
