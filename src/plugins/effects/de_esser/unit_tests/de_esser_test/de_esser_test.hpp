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

#ifndef DE_ESSER_TEST_HPP
#define DE_ESSER_TEST_HPP

#include <QObject>

namespace noteahead {

class DeEsserTest : public QObject
{
    Q_OBJECT

private slots:
    void test_idleAndZeroRange_shouldLeaveSignalFlat();
    void test_splitBand_shouldAttenuateSibilanceWhilePreservingLows();
    void test_bell_shouldAttenuateTargetWhilePreservingLowsAndAir();
    void test_wideband_shouldAttenuateBroadbandOnSibilance();
    void test_relativeDetector_shouldBeLevelIndependentAndImmuneToVowelsAndSilence();
    void test_absoluteDetector_shouldRespondToAbsoluteLevel();
    void test_range_shouldCapMaximumReduction();
    void test_stereoModes_shouldRouteAndLinkCorrectly();
    void test_listenModes_shouldIsolateSidechainAndDelta();
    void test_settlingResetAndSampleRates_shouldBehaveDeterministically();
    void test_magnitudesDbAt_shouldMatchModes();
    void test_factoryPresets_shouldBeValidAndProcessCleanly();
};

} // namespace noteahead

#endif // DE_ESSER_TEST_HPP
