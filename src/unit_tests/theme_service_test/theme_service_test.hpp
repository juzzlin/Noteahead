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

#ifndef THEME_SERVICE_TEST_HPP
#define THEME_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class ThemeServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void test_cursorColor_unset_shouldReturnDefault();
    void test_cursorColor_setter_shouldUpdateGetterAndEmitSignal();
    void test_cursorColor_sameValue_shouldNotEmitSignal();
    void test_cursorColor_setter_shouldPersistAcrossInstances();
    void test_audioClipColor_setter_shouldPersistAndFollowTheTheme();

    void test_spectrumColors_init_shouldFollowTheAccent();
    void test_spectrumColors_defaultAccent_shouldBeYellowAndOrange();
    void test_spectrumColors_setter_shouldPersistAcrossInstances();

    void test_themePresets_init_shouldBeTheDefaults();
    void test_themePresets_factory_shouldSetEverySetting();
    void test_loadThemePreset_orange_shouldApplyAndPersist();
    void test_saveUserPreset_shouldListAndReload();
    void test_deleteCurrentUserPreset_shouldRemoveItAndKeepTheLook();
    void test_loadThemePreset_missingSetting_shouldFallBackToInit();

    void test_paletteAccentBlend_setter_shouldUpdateGetterAndEmitSignals();
    void test_paletteAccentBlend_outOfRange_shouldBeClamped();
    void test_paletteAccentBlend_setter_shouldPersistAcrossInstances();

    void test_volumeMeterStyle_unset_shouldDefaultToGradient();
    void test_volumeMeterStyle_setter_shouldUpdateGetterAndEmitSignal();
    void test_volumeMeterStyle_setter_shouldPersistAcrossInstances();
    void test_noteAnimationStyle_unset_shouldDefaultToAccent();
    void test_noteAnimationStyle_setter_shouldUpdateGetterAndEmitSignal();
    void test_noteAnimationStyle_setter_shouldPersistAcrossInstances();
    void test_noteAnimationStyle_factoryPresets_shouldFollowVolumeMeterStyleAfterInit();
    void test_columnFlashEnabled_unset_shouldDefaultToEnabled();
    void test_columnFlashEnabled_setter_shouldUpdateGetterAndEmitSignal();
    void test_columnFlashEnabled_setter_shouldPersistAcrossInstances();

    void test_trackHeaderTextColors_zeroBlend_shouldReturnTheOriginalPalette();
    void test_trackHeaderTextColors_fullBlend_shouldShareTheAccentHue();
    void test_trackHeaderTextColors_blended_shouldBeUnique();
    void test_trackHeaderTextColors_fullBlend_shouldBeLegibleOnBlack();

    void test_automationCurveColors_zeroBlend_shouldReturnTheOriginalPalette();
    void test_automationCurveColors_fullBlend_shouldBeUniqueAndLegible();
};

} // namespace noteahead

#endif // THEME_SERVICE_TEST_HPP
