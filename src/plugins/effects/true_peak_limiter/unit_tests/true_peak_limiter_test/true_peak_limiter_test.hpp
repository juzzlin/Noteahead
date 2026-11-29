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

#ifndef TRUE_PEAK_LIMITER_TEST_HPP
#define TRUE_PEAK_LIMITER_TEST_HPP

#include <QObject>

namespace noteahead {

class TruePeakLimiterTest : public QObject
{
    Q_OBJECT

private slots:
    void test_typeAndMetadata_shouldMatchSpecification();
    void test_latencyFrames_beforeProcessing_shouldReflectLookaheadParameter();
    void test_factoryPresets_shouldApplyCleanly();
    void test_hotInterSampleSignal_shouldNeverExceedCeiling();
    void test_truePeakToggle_shouldSwitchBetweenTruePeakAndSamplePeak();
    void test_reset_shouldBeDeterministic();
    void test_dialogModel_shouldExposeMetersAndResetPeakHold();
    void test_offlineBlock_shouldSkipOutputPeakMeterTracking();
    void test_concurrentSyncAndProcess_shouldNotCrash();
};

} // namespace noteahead

#endif // TRUE_PEAK_LIMITER_TEST_HPP
