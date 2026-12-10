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

#ifndef BASS_SYNTH_TD_V2_DIALOG_MODEL_TEST_HPP
#define BASS_SYNTH_TD_V2_DIALOG_MODEL_TEST_HPP

#include <QObject>

namespace noteahead {

class BassSynthTdV2DialogModelTest : public QObject
{
    Q_OBJECT

private slots:
    void test_sampleRateChange_shouldUpdateHzValues();
    void test_deserialization_shouldUpdateHzValues();
    void test_properties_shouldUpdateDeviceAndEmitSignals();
    void test_reset_shouldRestoreDefaultValues();
};

} // namespace noteahead

#endif // BASS_SYNTH_TD_V2_DIALOG_MODEL_TEST_HPP
