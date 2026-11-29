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

#ifndef SPACE_FX_TEST_HPP
#define SPACE_FX_TEST_HPP

#include <QObject>

namespace noteahead {

class SpaceFxTest : public QObject
{
    Q_OBJECT

private slots:
    void test_spaceFx_noteOn_shouldProduceAudioAndReturnToSilence();
    void test_spaceFx_untriggered_shouldBeSilent();
    void test_spaceFx_initPeak_shouldStayReasonable();
    void test_spaceFx_allEngines_shouldProduceDistinctAudio();
    void test_spaceFx_formantFilter_shouldShiftVowelSpectrum();
    void test_spaceFx_lp24AndBp24_shouldProduceDistinctSteeperFiltering();
    void test_spaceFx_sawLfoLevelModulation_shouldPumpWithoutClicks();
    void test_spaceFx_resonantTranceSweeps_shouldStayWithinHeadroomAndBreathe();
    void test_spaceFx_playToEnd_reverseCrash_shouldBuildAndRelease();
    void test_spaceFx_keyTrack_shouldScalePitch();
    void test_spaceFx_velocitySensitivity_shouldScaleLevel();
    void test_spaceFx_shimmerAndDelay_shouldExtendStereoTail();
    void test_spaceFx_presets_shouldAllLoadAndBeUniqueAndAudible();
    void test_spaceFx_programChangeAndMidiCc_shouldUpdateDevice();
    void test_spaceFx_resetAudio_shouldBeDeterministic();
};

} // namespace noteahead

#endif // SPACE_FX_TEST_HPP
