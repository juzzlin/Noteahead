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

#ifndef AUDIO_KEYS_HPP
#define AUDIO_KEYS_HPP

#include <cstdint>

#include <QString>

namespace noteahead::Constants {

QString internalDevicePortPrefix();
double defaultSampleRate();

//! Real-time priority requested for the audio callback thread. The playback worker threads sit one
//! step below it, so they can never preempt the thread that is waiting for them.
int audioCallbackRealTimePriority();

//! Added to the lookahead the backend's own behaviour asks for, in milliseconds.
//!
//! An event can only be placed in audio that has not been rendered yet. How far ahead that is comes
//! from the backend and is measured rather than guessed; this covers the jitter in the player
//! thread getting to the event at all. Too small is not a failure: the event is applied at the first
//! frame left, which is exactly what happened before any of this existed.
int playbackScheduleMarginMs();

//! Variable the PulseAudio protocol reads the stream's target latency from.
QString pulseLatencyEnvironmentVariable();

//! How many buffers' worth of latency the PulseAudio stream asks for, matching the number of
//! buffers the stream itself is opened with.
int pulseLatencyBufferCount();

constexpr float minEffectLevel()
{
    return 0.001f;
}

//! Level the Device Rack's meter marker sits at, in dBFS: where a gain staged device should be
//! reading. -18 is the EBU R128 reference; -20 (SMPTE), -14 and -12 are the other common choices,
//! which is why this is a setting rather than a fixed line.
constexpr int defaultGainStagingTargetDb()
{
    return -18;
}

//! Share of the distance to the gain staging target that each step of Gain Stage covers, in percent.
//! A step is taken every gainStagingIntervalMs(); much faster than this overshoots, since the RMS
//! reading it follows lags 300 ms behind.
constexpr int defaultGainStagingSpeedPercent()
{
    return 20;
}

//! Interval of the steps Gain Stage takes while its button is held.
constexpr int gainStagingIntervalMs()
{
    return 100;
}

//! Longest delay or fade an LFO's engagement envelope can be set to, in seconds. The knobs that set
//! it are cubic, so the short times vibrato actually needs keep most of the travel.
constexpr double maxLfoEnvelopeTimeSeconds()
{
    return 5.0;
}

//! Where unity gain sits on a fader's 0..1 throw. Everything above it is boost, so the usable
//! range is -inf .. maxFaderBoostDb(). Chosen so the taper below unity is the linear-amplitude
//! one faders had before the boost range existed, just compressed into the lower part of the throw.
constexpr float faderUnityPosition()
{
    return 0.75f;
}

//! How far a fader can be pushed past unity, in dB.
constexpr float maxFaderBoostDb()
{
    return 10.0f;
}

//! Highest MIDI CC value an internal device's fader accepts.
//!
//! 127 keeps meaning unity, so every stored automation value means exactly what it always did; the
//! values above it are what reaches into the boost range. External gear stays on the MIDI 1.0
//! range — PropertyService is what decides which of the two a port gets.
constexpr int faderMaxMidiCcValue()
{
    return static_cast<int>(127.0f / faderUnityPosition() + 1.0f);
}

static_assert(faderMaxMidiCcValue() > 127 && faderMaxMidiCcValue() <= 255, "The fader's CC range has to extend past MIDI 1.0 and still fit in a byte");

//! MIDI CC controller the tracker's pan column writes to.
constexpr uint8_t panMidiCcController()
{
    return 10;
}

} // namespace noteahead::Constants

#endif // AUDIO_KEYS_HPP
