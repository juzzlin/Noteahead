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

#include "noise_fx_presets.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/parameter_mapper.hpp"
#include "noise_fx_device.hpp"
#include "noise_fx_keys.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

namespace NahdXml = Constants::NahdXml;
using Destination = NoiseFxDevice::Destination;
using Parameters = std::map<std::string, float>;

// Written in the units the patches are thought in and converted here, on the curves the device runs
// its controls on.

float cutoffKnob(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(std::clamp(hz, 20.0, 20000.0), 20.0, 20000.0));
}

float attackKnob(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(seconds, 0.001, 10.0));
}

//! Decay and release share their range.
float decayKnob(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(seconds, 0.005, 20.0));
}

float sweepSecondsKnob(double seconds)
{
    return static_cast<float>(ParameterMapper::unmapExponential(seconds, 0.01, 60.0));
}

float lfoRateKnob(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(hz, 0.05, 50.0));
}

//! The noise level knob, which runs on a squared gain curve, for a level in dB below full.
float noiseLevelKnob(double decibels)
{
    return static_cast<float>(std::sqrt(std::pow(10.0, decibels / 20.0)));
}

float holdRateKnob(double hz)
{
    return static_cast<float>(ParameterMapper::unmapExponential(hz, 50.0, 50000.0));
}

//! A modulation depth, -1..1, as the bipolar knob stores it.
float depthKnob(double depth)
{
    return static_cast<float>(0.5 + std::clamp(depth, -1.0, 1.0) * 0.5);
}

//! A pitch offset, in semitones of the ±24 the knob covers.
float pitchKnob(double semitones)
{
    return static_cast<float>(0.5 + std::clamp(semitones / 24.0, -1.0, 1.0) * 0.5);
}

//! The entry of NoiseFxDevice::syncLengthBeats() that is @p bars long.
float syncLength(double bars)
{
    const auto & beats = NoiseFxDevice::syncLengthBeats();
    const auto found = std::ranges::find(beats, bars * 4.0);
    return static_cast<float>(std::distance(beats.begin(), found));
}

//! The entry of NoiseFxDevice::gateDivisionBeats() that is @p beats long.
float gateDivision(double beats)
{
    const auto & divisions = NoiseFxDevice::gateDivisionBeats();
    const auto found = std::ranges::find(divisions, beats);
    return static_cast<float>(std::distance(divisions.begin(), found));
}

float ordinal(auto value)
{
    return static_cast<float>(value);
}

std::string key(const QString & key)
{
    return key.toStdString();
}

std::string sweepA(const QString & key)
{
    return NoiseFxDevice::sweepKey(0, key);
}

std::string sweepB(const QString & key)
{
    return NoiseFxDevice::sweepKey(1, key);
}

//! Destination @p destination, 1 or 2, of the sweep @p sweep.
std::string sweepRoute(size_t sweep, const QString & key, size_t destination)
{
    return NoiseFxDevice::sweepDestinationKey(sweep, key, destination - 1);
}

std::string lfo(const QString & key)
{
    return NoiseFxDevice::lfoKey(key);
}

std::string lfoRoute(const QString & key, size_t destination)
{
    return NoiseFxDevice::lfoDestinationKey(key, destination - 1);
}

std::string gate(const QString & key)
{
    return NoiseFxDevice::gateKey(key);
}

constexpr float On = 1.0f;
constexpr float Off = 0.0f;

} // namespace

const std::vector<SynthPreset> & NoiseFxPresets::presets()
{
    static const std::vector<SynthPreset> presetList = [] {
        std::vector<SynthPreset> list;

        // The init patch is itself a riser: Sweep A opens the filter over four bars.
        list.push_back({ "Init", {} });

        // White noise opening up and fading in over eight bars, the build into a drop.
        list.push_back({ "Riser 8 Bars", Parameters {
                                           { key(NahdXml::xmlKeyCutoff()), cutoffKnob(150.0) },
                                           { key(NahdXml::xmlKeyResonance()), 0.55f },
                                           { key(NahdXml::xmlKeyAmpRelease()), decayKnob(1.5) },
                                           { sweepA(NahdXml::xmlKeySyncLength()), syncLength(8.0) },
                                           { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                           { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.9) },
                                         } });

        // A band of noise chopped on the beat, the chops speeding up to sixteenths as it rises.
        list.push_back({ "Snare Roll Build", Parameters {
                                               { key(NahdXml::xmlKeyColor()), 0.6f },
                                               { key(NahdXml::xmlKeyFilterType()), ordinal(NoiseFxDevice::FilterType::BandPass) },
                                               { key(NahdXml::xmlKeyCutoff()), cutoffKnob(500.0) },
                                               { key(NahdXml::xmlKeyResonance()), 0.4f },
                                               { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.6) },
                                               { sweepA(NahdXml::xmlKeyCurve()), 0.6f },
                                               { sweepA(NahdXml::xmlKeySyncLength()), syncLength(4.0) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.6) },
                                               { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::GateRate) },
                                               { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.5) },
                                               { gate(NahdXml::xmlKeyRate()), gateDivision(1.0) },
                                               { gate(NahdXml::xmlKeyDepth()), 1.0f },
                                               { gate(NahdXml::xmlKeyWidth()), 0.35f },
                                               { gate(NahdXml::xmlKeySmoothing()), 0.15f },
                                             } });

        // Bright noise closing down and dying away over two bars, for after the drop.
        list.push_back({ "Downlifter", Parameters {
                                         { key(NahdXml::xmlKeyCutoff()), cutoffKnob(60.0) },
                                         { key(NahdXml::xmlKeyResonance()), 0.45f },
                                         { sweepA(NahdXml::xmlKeyStart()), 1.0f },
                                         { sweepA(NahdXml::xmlKeyEnd()), 0.0f },
                                         { sweepA(NahdXml::xmlKeyCurve()), 0.3f },
                                         { sweepA(NahdXml::xmlKeySyncLength()), syncLength(2.0) },
                                         { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                         { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.8) },
                                       } });

        // A white noise hit that falls in pitch and colour, like a crash played backwards and forwards.
        list.push_back({ "Impact Sweep", Parameters {
                                           { key(NahdXml::xmlKeyCutoff()), cutoffKnob(80.0) },
                                           { key(NahdXml::xmlKeyResonance()), 0.2f },
                                           { key(NahdXml::xmlKeyDrive()), 0.4f },
                                           { key(NahdXml::xmlKeyAmpDecay()), decayKnob(2.5) },
                                           { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                           { sweepA(NahdXml::xmlKeyStart()), 1.0f },
                                           { sweepA(NahdXml::xmlKeyEnd()), 0.0f },
                                           { sweepA(NahdXml::xmlKeyCurve()), 0.15f },
                                           { sweepA(NahdXml::xmlKeySync()), Off },
                                           { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(2.5) },
                                           { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Colour) },
                                           { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.3) },
                                         } });

        // Open-air gusting wind: dark brown noise roaring beneath dual stereo-crossed whistling
        // overtones that rise and drift with each gust.
        list.push_back({ "Wind", Parameters {
                                   { key(NahdXml::xmlKeyFilterType()), ordinal(NoiseFxDevice::FilterType::Whistle) },
                                   { key(NahdXml::xmlKeyColor()), 0.12f },
                                   { key(NahdXml::xmlKeyWidth()), 1.0f },
                                   { key(NahdXml::xmlKeyCutoff()), cutoffKnob(200.0) },
                                   { key(NahdXml::xmlKeyResonance()), 0.48f },
                                   { key(NahdXml::xmlKeyDrive()), 0.14f },
                                   { key(NahdXml::xmlKeyHpfCutoff()), cutoffKnob(38.0) },
                                   { key(NahdXml::xmlKeyAmpAttack()), attackKnob(2.0) },
                                   { key(NahdXml::xmlKeyAmpRelease()), decayKnob(3.2) },
                                   { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                   { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                   { sweepA(NahdXml::xmlKeyCurve()), 0.68f },
                                   { sweepA(NahdXml::xmlKeySync()), Off },
                                   { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(7.3) },
                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.28) },
                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.58) },
                                   { sweepB(NahdXml::xmlKeyStart()), 1.0f },
                                   { sweepB(NahdXml::xmlKeyEnd()), 0.0f },
                                   { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                   { sweepB(NahdXml::xmlKeyCurve()), 0.45f },
                                   { sweepB(NahdXml::xmlKeySync()), Off },
                                   { sweepB(NahdXml::xmlKeyLength()), sweepSecondsKnob(12.7) },
                                   { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Resonance) },
                                   { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.34) },
                                   { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Colour) },
                                   { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.18) },
                                   { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                   { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(0.22) },
                                   { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                   { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.14) },
                                   { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                   { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.36) },
                                 } });

        // Pops and ticks over a faint hiss: a record between the tracks.
        list.push_back({ "Vinyl Crackle", Parameters {
                                            { key(NahdXml::xmlKeyNoiseLevel()), noiseLevelKnob(-30.0) },
                                            { key(NahdXml::xmlKeyColor()), 0.3f },
                                            { key(NahdXml::xmlKeyCrackle()), 0.45f },
                                            { key(NahdXml::xmlKeyWidth()), 0.3f },
                                            { key(NahdXml::xmlKeyCutoff()), cutoffKnob(3000.0) },
                                            { key(NahdXml::xmlKeyResonance()), 0.0f },
                                            { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                            { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                          } });

        // Noise sampled at a falling rate as the filter opens: a riser that turns to grit.
        list.push_back({ "Bitcrush Riser", Parameters {
                                             { key(NahdXml::xmlKeyCutoff()), cutoffKnob(300.0) },
                                             { key(NahdXml::xmlKeyResonance()), 0.35f },
                                             { key(NahdXml::xmlKeySampleHoldRate()), holdRateKnob(16000.0) },
                                             { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.8) },
                                             { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.75) },
                                             { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::SampleHoldRate) },
                                             { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(-0.6) },
                                           } });

        // A saw dropping three octaves in a fifth of a second.
        list.push_back({ "Laser Zap", Parameters {
                                        { key(NahdXml::xmlKeyBlend()), 1.0f },
                                        { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                        { key(NahdXml::xmlKeyPitch()), pitchKnob(24.0) },
                                        { key(NahdXml::xmlKeyCutoff()), cutoffKnob(8000.0) },
                                        { key(NahdXml::xmlKeyResonance()), 0.5f },
                                        { key(NahdXml::xmlKeyAmpDecay()), decayKnob(0.25) },
                                        { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                        { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.05) },
                                        { sweepA(NahdXml::xmlKeyCurve()), 0.2f },
                                        { sweepA(NahdXml::xmlKeySync()), Off },
                                        { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(0.2) },
                                        { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                        { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(-0.75) },
                                      } });

        // An electronic wail: a square through a horn, rising from about 600 Hz to 1400 Hz and back
        // every four and a half seconds on middle C.
        list.push_back({ "Siren", Parameters {
                                    { key(NahdXml::xmlKeyBlend()), 1.0f },
                                    { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Square) },
                                    { key(NahdXml::xmlKeyPitch()), pitchKnob(22.0) },
                                    { key(NahdXml::xmlKeyCutoff()), cutoffKnob(3500.0) },
                                    { key(NahdXml::xmlKeyResonance()), 0.3f },
                                    { key(NahdXml::xmlKeyDrive()), 0.4f },
                                    { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.05) },
                                    { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                    { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                    { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Triangle) },
                                    { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(1.0 / 4.5) },
                                    { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                    { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(7.3 / 48.0) },
                                  } });

        // Noise and a ring modulated square through a filter swinging back and forth on the bar.
        list.push_back({ "Ring Mod Sweep", Parameters {
                                             { key(NahdXml::xmlKeyBlend()), 0.6f },
                                             { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Square) },
                                             { key(NahdXml::xmlKeyRingMod()), 1.0f },
                                             { key(NahdXml::xmlKeyCutoff()), cutoffKnob(200.0) },
                                             { key(NahdXml::xmlKeyResonance()), 0.7f },
                                             { key(NahdXml::xmlKeyDrive()), 0.3f },
                                             { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                             { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                             { sweepA(NahdXml::xmlKeyCurve()), 0.5f },
                                             { sweepA(NahdXml::xmlKeySyncLength()), syncLength(1.0) },
                                             { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.7) },
                                             { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                             { sweepB(NahdXml::xmlKeySyncLength()), syncLength(0.5) },
                                             { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pan) },
                                             { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.6) },
                                           } });

        // Ocean surf: brown noise swelling and ebbing every two bars.
        list.push_back({ "Surf", Parameters {
                                   { key(NahdXml::xmlKeyColor()), 0.1f },
                                   { key(NahdXml::xmlKeyWidth()), 1.0f },
                                   { key(NahdXml::xmlKeyCutoff()), cutoffKnob(400.0) },
                                   { key(NahdXml::xmlKeyResonance()), 0.1f },
                                   { key(NahdXml::xmlKeyAmpAttack()), attackKnob(1.0) },
                                   { key(NahdXml::xmlKeyAmpRelease()), decayKnob(3.0) },
                                   { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                   { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                   { sweepA(NahdXml::xmlKeyCurve()), 0.35f },
                                   { sweepA(NahdXml::xmlKeySyncLength()), syncLength(1.0) },
                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.6) },
                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                   { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.85) },
                                 } });

        // Dark noise driven hard, its filter slamming shut over two seconds while a sine at 65 Hz
        // falls with it: the blast and the thump under it.
        list.push_back({ "Explosion", Parameters {
                                        { key(NahdXml::xmlKeyColor()), 0.35f },
                                        { key(NahdXml::xmlKeyCrackle()), 0.15f },
                                        { key(NahdXml::xmlKeyWidth()), 0.8f },
                                        { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Sine) },
                                        { key(NahdXml::xmlKeyPitch()), pitchKnob(-24.0) },
                                        { key(NahdXml::xmlKeyBlend()), 0.15f },
                                        { key(NahdXml::xmlKeyCutoff()), cutoffKnob(80.0) },
                                        { key(NahdXml::xmlKeyResonance()), 0.15f },
                                        { key(NahdXml::xmlKeyDrive()), 0.6f },
                                        { key(NahdXml::xmlKeyAmpDecay()), decayKnob(3.0) },
                                        { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                        { key(NahdXml::xmlKeyAmpRelease()), decayKnob(1.5) },
                                        { sweepA(NahdXml::xmlKeyStart()), 1.0f },
                                        { sweepA(NahdXml::xmlKeyEnd()), 0.0f },
                                        { sweepA(NahdXml::xmlKeyCurve()), 0.3f },
                                        { sweepA(NahdXml::xmlKeySync()), Off },
                                        { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(2.0) },
                                        { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.8) },
                                        { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pitch) },
                                        { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.25) },
                                      } });

        // The same blast heard from a few kilometres off: the top gone, a long low roll left.
        list.push_back({ "Distant Explosion", Parameters {
                                                { key(NahdXml::xmlKeyColor()), 0.05f },
                                                { key(NahdXml::xmlKeyWidth()), 1.0f },
                                                { key(NahdXml::xmlKeyCutoff()), cutoffKnob(100.0) },
                                                { key(NahdXml::xmlKeyResonance()), 0.1f },
                                                { key(NahdXml::xmlKeyDrive()), 0.3f },
                                                { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.03) },
                                                { key(NahdXml::xmlKeyAmpDecay()), decayKnob(5.0) },
                                                { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                                { key(NahdXml::xmlKeyAmpRelease()), decayKnob(3.0) },
                                                { sweepA(NahdXml::xmlKeyStart()), 1.0f },
                                                { sweepA(NahdXml::xmlKeyEnd()), 0.0f },
                                                { sweepA(NahdXml::xmlKeyCurve()), 0.3f },
                                                { sweepA(NahdXml::xmlKeySync()), Off },
                                                { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(4.0) },
                                                { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.4) },
                                                { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                                { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(3.0) },
                                                { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                                { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.4) },
                                              } });

        // A bang for hits on the beat: a sub boom falling from 260 Hz to 65 Hz under flat white
        // noise, with the mids scooped out by the notch, gone in a third of a second.
        list.push_back({ "Short Bang", Parameters {
                                         { key(NahdXml::xmlKeyColor()), 0.5f },
                                         { key(NahdXml::xmlKeyWidth()), 1.0f },
                                         { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Sine) },
                                         { key(NahdXml::xmlKeyPitch()), pitchKnob(-24.0) },
                                         { key(NahdXml::xmlKeyBlend()), 0.75f },
                                         { key(NahdXml::xmlKeyFilterType()), ordinal(NoiseFxDevice::FilterType::Notch) },
                                         { key(NahdXml::xmlKeyCutoff()), cutoffKnob(800.0) },
                                         { key(NahdXml::xmlKeyResonance()), 0.0f },
                                         { key(NahdXml::xmlKeyDrive()), 0.1f },
                                         { key(NahdXml::xmlKeyAmpDecay()), decayKnob(0.3) },
                                         { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                         { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.3) },
                                         { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                         { sweepB(NahdXml::xmlKeyStart()), 1.0f },
                                         { sweepB(NahdXml::xmlKeyEnd()), 0.0f },
                                         { sweepB(NahdXml::xmlKeyCurve()), 0.2f },
                                         { sweepB(NahdXml::xmlKeySync()), Off },
                                         { sweepB(NahdXml::xmlKeyLength()), sweepSecondsKnob(0.06) },
                                         { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                         { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.5) },
                                       } });

        // A short, bright blast full of crackling debris that turns to grit as it dies away.
        list.push_back({ "Debris Blast", Parameters {
                                           { key(NahdXml::xmlKeyColor()), 0.45f },
                                           { key(NahdXml::xmlKeyCrackle()), 0.6f },
                                           { key(NahdXml::xmlKeyWidth()), 1.0f },
                                           { key(NahdXml::xmlKeyCutoff()), cutoffKnob(200.0) },
                                           { key(NahdXml::xmlKeyResonance()), 0.25f },
                                           { key(NahdXml::xmlKeyDrive()), 0.5f },
                                           { key(NahdXml::xmlKeyAmpDecay()), decayKnob(1.2) },
                                           { key(NahdXml::xmlKeyAmpSustain()), 0.0f },
                                           { key(NahdXml::xmlKeyAmpRelease()), decayKnob(0.8) },
                                           { sweepA(NahdXml::xmlKeyStart()), 1.0f },
                                           { sweepA(NahdXml::xmlKeyEnd()), 0.0f },
                                           { sweepA(NahdXml::xmlKeyCurve()), 0.2f },
                                           { sweepA(NahdXml::xmlKeySync()), Off },
                                           { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(1.2) },
                                           { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.6) },
                                           { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::SampleHoldRate) },
                                           { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.5) },
                                           { key(NahdXml::xmlKeySampleHoldRate()), holdRateKnob(3000.0) },
                                         } });

        // Rain: dense, even crackle over a hiss flickering in level and brightness. High passed, so
        // it stays off the subs and the drops come through bright. Held, it pours.
        list.push_back({ "Rain", Parameters {
                                   { key(NahdXml::xmlKeyColor()), 0.15f },
                                   { key(NahdXml::xmlKeyCrackle()), 0.4f },
                                   { key(NahdXml::xmlKeyWidth()), 0.7f },
                                   { key(NahdXml::xmlKeyFilterType()), ordinal(NoiseFxDevice::FilterType::HighPass) },
                                   { key(NahdXml::xmlKeyCutoff()), cutoffKnob(150.0) },
                                   { key(NahdXml::xmlKeyResonance()), 0.05f },
                                   { key(NahdXml::xmlKeyDrive()), 0.2f },
                                   { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.8) },
                                   { key(NahdXml::xmlKeyAmpRelease()), decayKnob(1.5) },
                                   { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                   { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                   { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(1.5) },
                                   { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                   { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.35) },
                                   { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Cutoff) },
                                   { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.1) },
                                 } });

        // The European hi-lo: a brassy horn alternating a fourth apart, about 587 Hz and 440 Hz on
        // middle C, each tone held for three quarters of a second.
        list.push_back({ "Two-Tone Siren", Parameters {
                                             { key(NahdXml::xmlKeyBlend()), 1.0f },
                                             { key(NahdXml::xmlKeyWaveform()), ordinal(PolyBlepOscillator::Waveform::Saw) },
                                             { key(NahdXml::xmlKeyPitch()), pitchKnob(11.5) },
                                             { key(NahdXml::xmlKeyCutoff()), cutoffKnob(2500.0) },
                                             { key(NahdXml::xmlKeyResonance()), 0.25f },
                                             { key(NahdXml::xmlKeyDrive()), 0.3f },
                                             { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.03) },
                                             { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                             { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                             { lfo(NahdXml::xmlKeyWaveform()), ordinal(Lfo::Waveform::Square) },
                                             { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(1.0 / 1.5) },
                                             { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Pitch) },
                                             { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(2.5 / 48.0) },
                                           } });

        // A fire: a steady low roar of brown noise flickering in level, with a few snaps of wood a
        // second rather than the patter of rain. The filter stays put: swept, it turns into wind.
        // Held, it burns.
        list.push_back({ "Fire", Parameters {
                                   { key(NahdXml::xmlKeyColor()), 0.05f },
                                   { key(NahdXml::xmlKeyCrackle()), 0.26f },
                                   { key(NahdXml::xmlKeyWidth()), 0.6f },
                                   { key(NahdXml::xmlKeyCutoff()), cutoffKnob(2500.0) },
                                   { key(NahdXml::xmlKeyResonance()), 0.0f },
                                   { key(NahdXml::xmlKeyDrive()), 0.35f },
                                   { key(NahdXml::xmlKeyAmpAttack()), attackKnob(0.8) },
                                   { key(NahdXml::xmlKeyAmpRelease()), decayKnob(1.5) },
                                   { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                   { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::None) },
                                   { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                   { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(3.0) },
                                   { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                   { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.2) },
                                 } });

        // Gentle open-air breeze with silky pink noise, soft drifting eddies, and wide stereo calm.
        list.push_back({ "Soft Breeze", Parameters {
                                          { key(NahdXml::xmlKeyColor()), 0.34f },
                                          { key(NahdXml::xmlKeyNoiseLevel()), noiseLevelKnob(-3.0) },
                                          { key(NahdXml::xmlKeyWidth()), 1.0f },
                                          { key(NahdXml::xmlKeyCutoff()), cutoffKnob(520.0) },
                                          { key(NahdXml::xmlKeyResonance()), 0.14f },
                                          { key(NahdXml::xmlKeyDrive()), 0.05f },
                                          { key(NahdXml::xmlKeyHpfCutoff()), cutoffKnob(110.0) },
                                          { key(NahdXml::xmlKeyAmpAttack()), attackKnob(2.5) },
                                          { key(NahdXml::xmlKeyAmpRelease()), decayKnob(3.5) },
                                          { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                          { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                          { sweepA(NahdXml::xmlKeyCurve()), 0.58f },
                                          { sweepA(NahdXml::xmlKeySync()), Off },
                                          { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(8.9) },
                                          { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                          { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.24) },
                                          { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                          { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.48) },
                                          { sweepB(NahdXml::xmlKeyStart()), 1.0f },
                                          { sweepB(NahdXml::xmlKeyEnd()), 0.0f },
                                          { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                          { sweepB(NahdXml::xmlKeyCurve()), 0.48f },
                                          { sweepB(NahdXml::xmlKeySync()), Off },
                                          { sweepB(NahdXml::xmlKeyLength()), sweepSecondsKnob(14.3) },
                                          { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Colour) },
                                          { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.22) },
                                          { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::LfoRate) },
                                          { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.18) },
                                          { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                          { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(0.18) },
                                          { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                          { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.10) },
                                          { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                          { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.42) },
                                        } });

        // Aeolian mountain-pass draft: parallel whistling resonators rising into singing
        // stereo overtones over deep stereo brown noise.
        list.push_back({ "Howling Wind", Parameters {
                                           { key(NahdXml::xmlKeyFilterType()), ordinal(NoiseFxDevice::FilterType::Whistle) },
                                           { key(NahdXml::xmlKeyColor()), 0.10f },
                                           { key(NahdXml::xmlKeyWidth()), 1.0f },
                                           { key(NahdXml::xmlKeyCutoff()), cutoffKnob(240.0) },
                                           { key(NahdXml::xmlKeyResonance()), 0.64f },
                                           { key(NahdXml::xmlKeyDrive()), 0.18f },
                                           { key(NahdXml::xmlKeyHpfCutoff()), cutoffKnob(48.0) },
                                           { key(NahdXml::xmlKeyAmpAttack()), attackKnob(1.8) },
                                           { key(NahdXml::xmlKeyAmpRelease()), decayKnob(3.0) },
                                           { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                           { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                           { sweepA(NahdXml::xmlKeyCurve()), 0.72f },
                                           { sweepA(NahdXml::xmlKeySync()), Off },
                                           { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(6.1) },
                                           { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                           { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.26) },
                                           { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Resonance) },
                                           { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.34) },
                                           { sweepB(NahdXml::xmlKeyStart()), 1.0f },
                                           { sweepB(NahdXml::xmlKeyEnd()), 0.0f },
                                           { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                           { sweepB(NahdXml::xmlKeyCurve()), 0.56f },
                                           { sweepB(NahdXml::xmlKeySync()), Off },
                                           { sweepB(NahdXml::xmlKeyLength()), sweepSecondsKnob(10.9) },
                                           { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                           { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.56) },
                                           { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Colour) },
                                           { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.18) },
                                           { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                           { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(0.26) },
                                           { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                           { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.15) },
                                           { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                           { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.38) },
                                         } });

        // Heavy gale: brown-dominant weight erupting into wide, turbulent whistling gusts.
        list.push_back({ "Storm Gale", Parameters {
                                         { key(NahdXml::xmlKeyFilterType()), ordinal(NoiseFxDevice::FilterType::Whistle) },
                                         { key(NahdXml::xmlKeyColor()), 0.05f },
                                         { key(NahdXml::xmlKeyWidth()), 1.0f },
                                         { key(NahdXml::xmlKeyCutoff()), cutoffKnob(155.0) },
                                         { key(NahdXml::xmlKeyResonance()), 0.56f },
                                         { key(NahdXml::xmlKeyDrive()), 0.32f },
                                         { key(NahdXml::xmlKeyHpfCutoff()), cutoffKnob(32.0) },
                                         { key(NahdXml::xmlKeyLpfCutoff()), cutoffKnob(3600.0) },
                                         { key(NahdXml::xmlKeyAmpAttack()), attackKnob(1.2) },
                                         { key(NahdXml::xmlKeyAmpRelease()), decayKnob(2.8) },
                                         { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                         { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                         { sweepA(NahdXml::xmlKeyCurve()), 0.74f },
                                         { sweepA(NahdXml::xmlKeySync()), Off },
                                         { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(5.3) },
                                         { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                         { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.32) },
                                         { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Level) },
                                         { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.64) },
                                         { sweepB(NahdXml::xmlKeyStart()), 1.0f },
                                         { sweepB(NahdXml::xmlKeyEnd()), 0.0f },
                                         { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                         { sweepB(NahdXml::xmlKeyCurve()), 0.60f },
                                         { sweepB(NahdXml::xmlKeySync()), Off },
                                         { sweepB(NahdXml::xmlKeyLength()), sweepSecondsKnob(9.1) },
                                         { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Resonance) },
                                         { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.36) },
                                         { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Colour) },
                                         { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.22) },
                                         { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                         { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(0.40) },
                                         { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                         { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.16) },
                                         { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                         { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.44) },
                                       } });

        // Cold polar storm: pronounced high-Q stereo Aeolian whistles soaring over dark wind.
        list.push_back({ "Arctic Blizzard", Parameters {
                                              { key(NahdXml::xmlKeyFilterType()), ordinal(NoiseFxDevice::FilterType::Whistle) },
                                              { key(NahdXml::xmlKeyColor()), 0.14f },
                                              { key(NahdXml::xmlKeyWidth()), 1.0f },
                                              { key(NahdXml::xmlKeyCutoff()), cutoffKnob(280.0) },
                                              { key(NahdXml::xmlKeyResonance()), 0.72f },
                                              { key(NahdXml::xmlKeyDrive()), 0.15f },
                                              { key(NahdXml::xmlKeyHpfCutoff()), cutoffKnob(65.0) },
                                              { key(NahdXml::xmlKeyAmpAttack()), attackKnob(1.6) },
                                              { key(NahdXml::xmlKeyAmpRelease()), decayKnob(3.2) },
                                              { key(NahdXml::xmlKeyPlayToEnd()), Off },
                                              { sweepA(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                              { sweepA(NahdXml::xmlKeyCurve()), 0.72f },
                                              { sweepA(NahdXml::xmlKeySync()), Off },
                                              { sweepA(NahdXml::xmlKeyLength()), sweepSecondsKnob(5.7) },
                                              { sweepRoute(0, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                              { sweepRoute(0, NahdXml::xmlKeyDepth(), 1), depthKnob(0.30) },
                                              { sweepRoute(0, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Resonance) },
                                              { sweepRoute(0, NahdXml::xmlKeyDepth(), 2), depthKnob(0.28) },
                                              { sweepB(NahdXml::xmlKeyStart()), 1.0f },
                                              { sweepB(NahdXml::xmlKeyEnd()), 0.0f },
                                              { sweepB(NahdXml::xmlKeyMode()), ordinal(SweepEnvelope::Mode::PingPong) },
                                              { sweepB(NahdXml::xmlKeyCurve()), 0.55f },
                                              { sweepB(NahdXml::xmlKeySync()), Off },
                                              { sweepB(NahdXml::xmlKeyLength()), sweepSecondsKnob(9.7) },
                                              { sweepRoute(1, NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Level) },
                                              { sweepRoute(1, NahdXml::xmlKeyDepth(), 1), depthKnob(0.58) },
                                              { sweepRoute(1, NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Colour) },
                                              { sweepRoute(1, NahdXml::xmlKeyDepth(), 2), depthKnob(0.16) },
                                              { lfo(NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform) },
                                              { lfo(NahdXml::xmlKeyRate()), lfoRateKnob(0.32) },
                                              { lfoRoute(NahdXml::xmlKeyTarget(), 1), ordinal(Destination::Cutoff) },
                                              { lfoRoute(NahdXml::xmlKeyDepth(), 1), depthKnob(0.14) },
                                              { lfoRoute(NahdXml::xmlKeyTarget(), 2), ordinal(Destination::Pan) },
                                              { lfoRoute(NahdXml::xmlKeyDepth(), 2), depthKnob(0.44) },
                                            } });

        return list;
    }();
    return presetList;
}

} // namespace noteahead
