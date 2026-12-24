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

#include "midi_rt_midi_test.hpp"

#include "../../application/service/midi_service.hpp"
#include "../../infra/midi/implementation/librtmidi/midi_in_rt_midi.hpp"
#include "../../infra/midi/implementation/librtmidi/midi_out_rt_midi.hpp"
#include "../../infra/midi/midi_port.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <stdexcept>

namespace noteahead {

void MidiRtMidiTest::initTestCase()
{
#ifndef Q_OS_LINUX
    QSKIP("Only ALSA can be made unavailable");
#endif
    // Without any ALSA configuration there is no sequencer to open either
    qputenv("ALSA_CONFIG_PATH", "/dev/null");
}

void MidiRtMidiTest::test_midiIn_noMidiSystem_shouldHaveNoPorts()
{
    MidiInRtMidi backend;

    QVERIFY(!backend.isAvailable());
    QVERIFY(backend.midiApiName().empty());
    backend.updatePorts();
    QVERIFY(backend.portNames().empty());
    QVERIFY(backend.availablePortNames().empty());
}

void MidiRtMidiTest::test_midiIn_openPort_noMidiSystem_shouldThrowRuntimeError()
{
    MidiInRtMidi backend;

    QVERIFY_THROWS_EXCEPTION(std::runtime_error, backend.openPort(MidiPort { 0, "Port" }));
}

void MidiRtMidiTest::test_midiOut_noMidiSystem_shouldHaveNoPorts()
{
    MidiOutRtMidi backend;

    QVERIFY(!backend.isAvailable());
    QVERIFY(backend.midiApiName().empty());
    backend.updatePorts();
    QVERIFY(backend.portNames().empty());
    QVERIFY(backend.availablePortNames().empty());
}

void MidiRtMidiTest::test_midiOut_openPort_noMidiSystem_shouldThrowRuntimeError()
{
    MidiOutRtMidi backend;

    QVERIFY_THROWS_EXCEPTION(std::runtime_error, backend.openPort(MidiPort { 0, "Port" }));
}

void MidiRtMidiTest::test_midiService_noMidiSystem_shouldReportUnavailable()
{
    MidiService service { nullptr };

    QVERIFY(!service.isMidiAvailable());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(midi_rt_midi_test, noteahead::MidiRtMidiTest)
