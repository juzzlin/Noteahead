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

#include "audio_keys.hpp"

namespace noteahead::Constants {

QString internalDevicePortPrefix()
{
    return "Noteahead Internal Device";
}

double defaultSampleRate()
{
    return 48000.0;
}

int audioCallbackRealTimePriority()
{
    // Modest on purpose: high enough to beat ordinary threads, low enough not to fight the rest of
    // the system. RtAudio otherwise defaults this to 1, the lowest real-time priority there is,
    // which leaves no room for the workers to sit below it.
    return 10;
}

int playbackScheduleMarginMs()
{
    // Enough to absorb an ordinary thread being late to its own wake-up, without adding latency
    // worth noticing to a song that has to hold its MIDI back by the same span.
    return 10;
}

QString pulseLatencyEnvironmentVariable()
{
    return "PULSE_LATENCY_MSEC";
}

int pulseLatencyBufferCount()
{
    return 2;
}

} // namespace noteahead::Constants
