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

#ifndef KICK_SYNTH_FM_TEST_HPP
#define KICK_SYNTH_FM_TEST_HPP

#include <QObject>

namespace noteahead {

class KickSynthFmTest : public QObject
{
    Q_OBJECT

private slots:
    void test_identity_andDefaults_shouldBeValid();
    void test_noteOn_shouldProduceAudioAndTrackElapsed();
    void test_operatorAndNoiseToggles_shouldSilenceWithoutLosingKnobValue();
    void test_driveModes_shouldShapeAudioWithinBounds();
    void test_chromaticMode_shouldShiftAndClampPitch();
    void test_serialization_shouldPreserveParameters();
    void test_reset_shouldRestoreDefaultValues();
    void test_presets_count_shouldIncludeInitAndTwentyPresets();
    void test_presets_everyParameter_shouldBeValidAndInRange();
    void test_presets_everyOne_shouldPlayWithoutClipping();
};

} // namespace noteahead

#endif // KICK_SYNTH_FM_TEST_HPP
