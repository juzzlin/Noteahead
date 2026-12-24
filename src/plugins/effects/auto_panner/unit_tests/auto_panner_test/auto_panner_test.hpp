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

#ifndef AUTO_PANNER_TEST_HPP
#define AUTO_PANNER_TEST_HPP

#include <QObject>

namespace noteahead {

class AutoPannerTest : public QObject
{
    Q_OBJECT

private slots:
    void test_process_shouldModulatePanning();
    void test_intensity_shouldScaleModulation();
    void test_setBpm_shouldUpdateLfoFrequencyInSyncMode();
    void test_rateDivider_shouldStretchTheSweep();
    void test_waveform_everyChoice_shouldSurviveXml();
    void test_waveform_olderProject_shouldLoadAsItPlayed();
    void test_sawAndSquare_shouldNotClickOnLfoWrap();
};

} // namespace noteahead

#endif // AUTO_PANNER_TEST_HPP
