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

#include "theme_service_test.hpp"

#include "../../application/service/theme_service.hpp"
#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../infra/settings.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSet>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cmath>

namespace noteahead {

namespace {

//! Mirrors the legibility floor the generator enforces, so the palettes stay readable as track
//! names and automation traces against the near-black editor background.
constexpr auto minContrastOnBlack = 4.5;

double contrastOnBlack(const QColor & color)
{
    const auto linearize = [](double channel) {
        return channel <= 0.03928 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
    };
    const auto luminance = 0.2126 * linearize(color.redF()) + 0.7152 * linearize(color.greenF()) + 0.0722 * linearize(color.blueF());
    return (luminance + 0.05) / 0.05;
}

// Keeps the settings written by this test process out of the user scope shared by all
// processes. Without it, concurrent runs of this binary (parallel CI workspaces) race on the
// same settings file.
QTemporaryDir & settingsDirectory()
{
    static QTemporaryDir directory;
    return directory;
}

} // namespace

void ThemeServiceTest::initTestCase()
{
    QCoreApplication::setOrganizationName("NoteaheadTest");
    QCoreApplication::setApplicationName("ThemeServiceTest");

    QVERIFY(settingsDirectory().isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory().path());
}

void ThemeServiceTest::cleanupTestCase()
{
    QSettings settings {};
    settings.clear();
}

void ThemeServiceTest::test_spectrumColors_init_shouldFollowTheAccent()
{
    ThemeService themeService;
    themeService.loadThemePreset(0);

    const QSignalSpy spy { &themeService, &ThemeService::spectrumColorsChanged };
    const auto before = themeService.spectrumPostColor();
    themeService.setAccentColor(QColor { "#3080ff" });
    QVERIFY(spy.count() >= 1);
    QVERIFY(themeService.spectrumPostColor() != before);
    // Apart from each other and from the accent the curve is drawn in
    QVERIFY(themeService.spectrumPostColor().hsvHue() != themeService.spectrumPreColor().hsvHue());
    QVERIFY(themeService.spectrumPostColor().hsvHue() != QColor { "#3080ff" }.hsvHue());
    themeService.loadThemePreset(0);
}

void ThemeServiceTest::test_spectrumColors_defaultAccent_shouldBeYellowAndOrange()
{
    ThemeService themeService;
    themeService.loadThemePreset(0);
    const int post = themeService.spectrumPostColor().hsvHue();
    const int pre = themeService.spectrumPreColor().hsvHue();
    QVERIFY2(post >= 40 && post <= 60, qPrintable(QString::number(post)));
    QVERIFY2(pre >= 15 && pre <= 35, qPrintable(QString::number(pre)));
}

void ThemeServiceTest::test_spectrumColors_setter_shouldPersistAcrossInstances()
{
    const QColor post { "#ff00ff" };
    {
        ThemeService themeService;
        themeService.loadThemePreset(0);
        themeService.setSpectrumPostColor(post);
    }

    ThemeService reloaded;
    QCOMPARE(reloaded.spectrumPostColor(), post);
    // Picked by hand, so no longer turned with the accent
    reloaded.setAccentColor(QColor { "#3080ff" });
    QCOMPARE(reloaded.spectrumPostColor(), post);
    reloaded.loadThemePreset(0);
}

void ThemeServiceTest::test_themePresets_init_shouldBeTheDefaults()
{
    const auto & init = ThemeService::factoryThemePresets().front();
    QCOMPARE(init.name, QString { "Init" });
    QCOMPARE(*init.accentColor, ThemeService::defaultAccentColor());
    QCOMPARE(*init.cursorColor, ThemeService::defaultCursorColor());
    QCOMPARE(*init.audioClipColor, ThemeService::defaultAudioClipColor());
    QCOMPARE(*init.paletteAccentBlend, ThemeService::defaultPaletteAccentBlend());
    QCOMPARE(*init.volumeMeterStyle, Constants::defaultVolumeMeterStyle());
    QCOMPARE(*init.noteAnimationStyle, Constants::defaultNoteAnimationStyle());
    QVERIFY(!init.spectrumPostColor && !init.spectrumPreColor);
}

void ThemeServiceTest::test_themePresets_factory_shouldSetEverySetting()
{
    const auto & presets = ThemeService::factoryThemePresets();
    for (size_t i = 0; i < presets.size(); i++) {
        const auto & preset = presets.at(i);
        QVERIFY2(preset.accentColor && preset.cursorColor && preset.audioClipColor && preset.paletteAccentBlend && preset.volumeMeterStyle && preset.noteAnimationStyle, qPrintable(preset.name));
        // Init follows the accent; every other theme names its own spectrum colors
        QVERIFY2(i == 0 || (preset.spectrumPostColor && preset.spectrumPreColor), qPrintable(preset.name));
        // Alphabetical after Init
        QVERIFY2(i < 2 || presets.at(i - 1).name < preset.name, qPrintable(preset.name));
    }
    QVERIFY(std::ranges::any_of(presets, [](auto && preset) { return preset.name == "Orange" && *preset.accentColor == QColor { "orange" }; }));
}

void ThemeServiceTest::test_loadThemePreset_orange_shouldApplyAndPersist()
{
    const auto & presets = ThemeService::factoryThemePresets();
    const auto orange = static_cast<int>(std::distance(presets.begin(), std::ranges::find_if(presets, [](auto && preset) { return preset.name == "Orange"; })));
    {
        ThemeService themeService;
        const QSignalSpy spy { &themeService, &ThemeService::themePresetsChanged };
        themeService.loadThemePreset(orange);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(themeService.accentColor(), QColor { "orange" });
        QCOMPARE(themeService.paletteAccentBlend(), 0);
        QCOMPARE(themeService.spectrumPostColor(), *presets.at(static_cast<size_t>(orange)).spectrumPostColor);
        QCOMPARE(themeService.currentThemePresetIndex(), orange);
    }

    ThemeService reloaded;
    QCOMPARE(reloaded.currentThemePresetIndex(), orange);
    QCOMPARE(reloaded.accentColor(), QColor { "orange" });
    reloaded.loadThemePreset(0);
}

void ThemeServiceTest::test_saveUserPreset_shouldListAndReload()
{
    const auto factoryCount = static_cast<int>(ThemeService::factoryThemePresets().size());
    {
        ThemeService themeService;
        themeService.loadThemePreset(0);
        themeService.setAccentColor(QColor { "#123456" });
        QVERIFY(!themeService.userPresetExists("Mine"));
        QVERIFY(themeService.saveUserPreset("Mine"));
        QVERIFY(themeService.userPresetExists("Mine"));
        QVERIFY(themeService.currentThemePresetIsUserPreset());
        QCOMPARE(themeService.currentUserPresetName(), QString { "Mine" });
        QCOMPARE(themeService.currentThemePresetIndex(), factoryCount);
        QCOMPARE(themeService.themePresetNames().size(), factoryCount + 1);
        QVERIFY(themeService.themePresetNames().last().endsWith("Mine" + Constants::userPresetMarker()));
        themeService.loadThemePreset(0);
    }

    ThemeService reloaded;
    QVERIFY(reloaded.userPresetExists("Mine"));
    reloaded.loadThemePreset(factoryCount);
    QCOMPARE(reloaded.accentColor(), QColor { "#123456" });
    QVERIFY(reloaded.deleteCurrentUserPreset());
    reloaded.loadThemePreset(0);
}

void ThemeServiceTest::test_deleteCurrentUserPreset_shouldRemoveItAndKeepTheLook()
{
    ThemeService themeService;
    themeService.loadThemePreset(0);
    QVERIFY(!themeService.deleteCurrentUserPreset()); // Init is not the user's to delete

    themeService.setAccentColor(QColor { "#654321" });
    QVERIFY(themeService.saveUserPreset("Gone"));
    QVERIFY(themeService.deleteCurrentUserPreset());
    QVERIFY(!themeService.userPresetExists("Gone"));
    QVERIFY(!themeService.currentThemePresetIsUserPreset());
    QCOMPARE(themeService.accentColor(), QColor { "#654321" });

    ThemeService reloaded;
    QVERIFY(!reloaded.userPresetExists("Gone"));
    reloaded.loadThemePreset(0);
}

void ThemeServiceTest::test_loadThemePreset_missingSetting_shouldFallBackToInit()
{
    // As a theme saved before a setting existed: only the accent is named
    Settings::setUserThemePresets({ { .name = "Old", .accentColor = QColor { "#abcdef" } } });
    ThemeService themeService;
    themeService.setCursorColor(QColor { "blue" });
    themeService.setAudioClipColor(QColor { "blue" });
    themeService.setSpectrumPostColor(QColor { "blue" });
    themeService.loadThemePreset(static_cast<int>(ThemeService::factoryThemePresets().size()));
    QCOMPARE(themeService.accentColor(), QColor { "#abcdef" });
    QCOMPARE(themeService.cursorColor(), ThemeService::defaultCursorColor());
    QCOMPARE(themeService.audioClipColor(), ThemeService::defaultAudioClipColor());
    QCOMPARE(themeService.paletteAccentBlend(), ThemeService::defaultPaletteAccentBlend());
    QVERIFY(themeService.spectrumPostColor() != QColor { "blue" });
    QVERIFY(themeService.deleteCurrentUserPreset());
    themeService.loadThemePreset(0);
}

void ThemeServiceTest::test_audioClipColor_setter_shouldPersistAndFollowTheTheme()
{
    const QColor color { "#ffb000" };
    {
        ThemeService themeService;
        themeService.loadThemePreset(0);
        const QSignalSpy spy { &themeService, &ThemeService::audioClipColorChanged };
        themeService.setAudioClipColor(color);
        themeService.setAudioClipColor(color);
        QCOMPARE(spy.count(), 1);
        QVERIFY(themeService.saveUserPreset("Audio"));
        themeService.loadThemePreset(0);
        QCOMPARE(themeService.audioClipColor(), ThemeService::defaultAudioClipColor());
    }

    ThemeService reloaded;
    QCOMPARE(reloaded.audioClipColor(), ThemeService::defaultAudioClipColor());
    reloaded.loadThemePreset(static_cast<int>(ThemeService::factoryThemePresets().size()));
    QCOMPARE(reloaded.audioClipColor(), color);
    QVERIFY(reloaded.deleteCurrentUserPreset());
    QCOMPARE(ThemeService {}.audioClipColor(), color);
    reloaded.loadThemePreset(0);
}

void ThemeServiceTest::test_cursorColor_unset_shouldReturnDefault()
{
    ThemeService themeService;

    QCOMPARE(themeService.cursorColor(), ThemeService::defaultCursorColor());
}

void ThemeServiceTest::test_cursorColor_setter_shouldUpdateGetterAndEmitSignal()
{
    ThemeService themeService;
    QSignalSpy spy { &themeService, &ThemeService::cursorColorChanged };

    const QColor cursorColor { "#00ff88" };
    themeService.setCursorColor(cursorColor);

    QCOMPARE(themeService.cursorColor(), cursorColor);
    QCOMPARE(spy.count(), 1);
}

void ThemeServiceTest::test_cursorColor_sameValue_shouldNotEmitSignal()
{
    ThemeService themeService;
    const QColor cursorColor { "#5555ff" };
    themeService.setCursorColor(cursorColor);

    QSignalSpy spy { &themeService, &ThemeService::cursorColorChanged };
    themeService.setCursorColor(cursorColor);

    QCOMPARE(spy.count(), 0);
}

void ThemeServiceTest::test_cursorColor_setter_shouldPersistAcrossInstances()
{
    const QColor cursorColor { "#ffb000" };
    {
        ThemeService themeService;
        themeService.setCursorColor(cursorColor);
    }

    ThemeService reloaded;

    QCOMPARE(reloaded.cursorColor(), cursorColor);
}

void ThemeServiceTest::test_paletteAccentBlend_setter_shouldUpdateGetterAndEmitSignals()
{
    ThemeService themeService;
    themeService.setPaletteAccentBlend(20);
    QSignalSpy blendSpy { &themeService, &ThemeService::paletteAccentBlendChanged };
    QSignalSpy trackSpy { &themeService, &ThemeService::trackHeaderTextColorsChanged };
    QSignalSpy automationSpy { &themeService, &ThemeService::automationCurveColorsChanged };

    themeService.setPaletteAccentBlend(80);

    QCOMPARE(themeService.paletteAccentBlend(), 80);
    QCOMPARE(blendSpy.count(), 1);
    // Both palettes are derived from the blend, so both must be re-read by the views
    QCOMPARE(trackSpy.count(), 1);
    QCOMPARE(automationSpy.count(), 1);
}

void ThemeServiceTest::test_paletteAccentBlend_outOfRange_shouldBeClamped()
{
    ThemeService themeService;

    themeService.setPaletteAccentBlend(-10);
    QCOMPARE(themeService.paletteAccentBlend(), 0);

    themeService.setPaletteAccentBlend(250);
    QCOMPARE(themeService.paletteAccentBlend(), 100);
}

void ThemeServiceTest::test_paletteAccentBlend_setter_shouldPersistAcrossInstances()
{
    {
        ThemeService themeService;
        themeService.setPaletteAccentBlend(35);
    }

    ThemeService reloaded;

    QCOMPARE(reloaded.paletteAccentBlend(), 35);
}

void ThemeServiceTest::test_volumeMeterStyle_unset_shouldDefaultToGradient()
{
    ThemeService themeService;

    QCOMPARE(themeService.volumeMeterStyle(), static_cast<int>(Constants::VolumeMeterStyle::Gradient));
}

void ThemeServiceTest::test_volumeMeterStyle_setter_shouldUpdateGetterAndEmitSignal()
{
    ThemeService themeService;
    QSignalSpy spy { &themeService, &ThemeService::volumeMeterStyleChanged };

    themeService.setVolumeMeterStyle(static_cast<int>(Constants::VolumeMeterStyle::Lines));

    QCOMPARE(themeService.volumeMeterStyle(), static_cast<int>(Constants::VolumeMeterStyle::Lines));
    QCOMPARE(spy.count(), 1);

    themeService.setVolumeMeterStyle(static_cast<int>(Constants::VolumeMeterStyle::Lines));

    QCOMPARE(spy.count(), 1);
}

void ThemeServiceTest::test_volumeMeterStyle_setter_shouldPersistAcrossInstances()
{
    {
        ThemeService themeService;
        themeService.setVolumeMeterStyle(static_cast<int>(Constants::VolumeMeterStyle::Lines));
    }

    ThemeService reloaded;

    QCOMPARE(reloaded.volumeMeterStyle(), static_cast<int>(Constants::VolumeMeterStyle::Lines));
}

void ThemeServiceTest::test_noteAnimationStyle_unset_shouldDefaultToAccent()
{
    ThemeService themeService;

    QCOMPARE(themeService.noteAnimationStyle(), static_cast<int>(Constants::NoteAnimationStyle::Accent));
}

void ThemeServiceTest::test_noteAnimationStyle_setter_shouldUpdateGetterAndEmitSignal()
{
    ThemeService themeService;
    QSignalSpy spy { &themeService, &ThemeService::noteAnimationStyleChanged };

    themeService.setNoteAnimationStyle(static_cast<int>(Constants::NoteAnimationStyle::Gradient));

    QCOMPARE(themeService.noteAnimationStyle(), static_cast<int>(Constants::NoteAnimationStyle::Gradient));
    QCOMPARE(spy.count(), 1);

    themeService.setNoteAnimationStyle(static_cast<int>(Constants::NoteAnimationStyle::Gradient));

    QCOMPARE(spy.count(), 1);
}

void ThemeServiceTest::test_noteAnimationStyle_setter_shouldPersistAcrossInstances()
{
    {
        ThemeService themeService;
        themeService.setNoteAnimationStyle(static_cast<int>(Constants::NoteAnimationStyle::Gradient));
    }

    ThemeService reloaded;

    QCOMPARE(reloaded.noteAnimationStyle(), static_cast<int>(Constants::NoteAnimationStyle::Gradient));
}

void ThemeServiceTest::test_noteAnimationStyle_factoryPresets_shouldFollowVolumeMeterStyleAfterInit()
{
    const auto lines = static_cast<int>(Constants::VolumeMeterStyle::Lines);
    const auto accent = static_cast<int>(Constants::NoteAnimationStyle::Accent);
    ThemeService themeService;
    const auto & presets = ThemeService::factoryThemePresets();
    for (size_t i = 0; i < presets.size(); i++) {
        // Init has the defaults, the gradient volume meter and the accent notes
        QVERIFY(i == 0 || (*presets.at(i).noteAnimationStyle == accent) == (*presets.at(i).volumeMeterStyle == lines));
        themeService.loadThemePreset(static_cast<int>(i));
        QCOMPARE(themeService.noteAnimationStyle(), *presets.at(i).noteAnimationStyle);
    }
    themeService.loadThemePreset(0);
}

void ThemeServiceTest::test_columnFlashEnabled_unset_shouldDefaultToEnabled()
{
    QSettings {}.remove("Theme/columnFlashEnabled");

    QCOMPARE(ThemeService {}.columnFlashEnabled(), true);
}

void ThemeServiceTest::test_columnFlashEnabled_setter_shouldUpdateGetterAndEmitSignal()
{
    ThemeService themeService;
    themeService.setColumnFlashEnabled(false);
    QSignalSpy spy { &themeService, &ThemeService::columnFlashEnabledChanged };

    themeService.setColumnFlashEnabled(true);
    themeService.setColumnFlashEnabled(true);

    QCOMPARE(themeService.columnFlashEnabled(), true);
    QCOMPARE(spy.count(), 1);
    themeService.setColumnFlashEnabled(false);
}

void ThemeServiceTest::test_columnFlashEnabled_setter_shouldPersistAcrossInstances()
{
    ThemeService {}.setColumnFlashEnabled(true);

    QCOMPARE(ThemeService {}.columnFlashEnabled(), true);
    ThemeService {}.setColumnFlashEnabled(false);
}

void ThemeServiceTest::test_trackHeaderTextColors_zeroBlend_shouldReturnTheOriginalPalette()
{
    ThemeService themeService;
    const QColor accentColor { "#3366cc" };
    themeService.setAccentColor(accentColor);
    themeService.setPaletteAccentBlend(0);

    const auto colors = themeService.trackHeaderTextColors();

    // The palette the editor shipped with, to the byte: the accent, then the fixed sixteen
    QCOMPARE(colors.size(), 16);
    QCOMPARE(qvariant_cast<QColor>(colors.at(0)), accentColor);
    QCOMPARE(qvariant_cast<QColor>(colors.at(1)), QColor { "white" });
    QCOMPARE(qvariant_cast<QColor>(colors.at(2)), QColor { "#ff5555" });
    QCOMPARE(qvariant_cast<QColor>(colors.at(15)), QColor { "#888888" });
}

void ThemeServiceTest::test_trackHeaderTextColors_fullBlend_shouldShareTheAccentHue()
{
    ThemeService themeService;
    const QColor accentColor { "#cc4400" };
    themeService.setAccentColor(accentColor);
    themeService.setPaletteAccentBlend(100);

    for (auto && color : themeService.trackHeaderTextColors()) {
        QCOMPARE(qvariant_cast<QColor>(color).hue(), accentColor.hue());
    }
}

void ThemeServiceTest::test_trackHeaderTextColors_blended_shouldBeUnique()
{
    ThemeService themeService;

    // A blend of 0 is excluded on purpose: it hands back the original palette verbatim, and that
    // one has always put the accent at index 0 next to a fixed white at index 1, so a white accent
    // collides there. Blending separates them, because their accent counterparts differ in lightness.
    for (auto && accentColor : { QColor { "orange" }, QColor { "#2244ff" }, QColor { "#ff00aa" }, QColor { "white" } }) {
        themeService.setAccentColor(accentColor);
        for (auto && blend : { 25, 70, 100 }) {
            themeService.setPaletteAccentBlend(blend);
            const auto colors = themeService.trackHeaderTextColors();
            QSet<QRgb> unique;
            for (auto && color : colors) {
                unique.insert(qvariant_cast<QColor>(color).rgb());
            }
            QCOMPARE(unique.size(), colors.size());
        }
    }
}

void ThemeServiceTest::test_trackHeaderTextColors_fullBlend_shouldBeLegibleOnBlack()
{
    ThemeService themeService;
    themeService.setPaletteAccentBlend(100);

    // Only the accent end is guaranteed legible. At a blend of 0 the original palette is handed
    // back as-is, and two of its entries have always been dimmer than this floor.
    for (auto && accentColor : { QColor { "orange" }, QColor { "#2244ff" }, QColor { "#ff00aa" }, QColor { "black" } }) {
        themeService.setAccentColor(accentColor);
        for (auto && color : themeService.trackHeaderTextColors()) {
            QVERIFY(contrastOnBlack(qvariant_cast<QColor>(color)) >= minContrastOnBlack);
        }
    }
}

void ThemeServiceTest::test_automationCurveColors_zeroBlend_shouldReturnTheOriginalPalette()
{
    ThemeService themeService;
    themeService.setPaletteAccentBlend(0);

    const auto colors = themeService.automationCurveColors();

    QCOMPARE(colors.size(), 6);
    QCOMPARE(qvariant_cast<QColor>(colors.at(0)), QColor { "#ffffff" });
    QCOMPARE(qvariant_cast<QColor>(colors.at(5)), QColor { "#b78cff" });
}

void ThemeServiceTest::test_automationCurveColors_fullBlend_shouldBeUniqueAndLegible()
{
    ThemeService themeService;
    themeService.setAccentColor(QColor { "#22aa88" });
    themeService.setPaletteAccentBlend(100);

    const auto colors = themeService.automationCurveColors();

    QCOMPARE(colors.size(), 6);
    QSet<QRgb> unique;
    for (auto && color : colors) {
        const auto curveColor = qvariant_cast<QColor>(color);
        unique.insert(curveColor.rgb());
        QVERIFY(contrastOnBlack(curveColor) >= minContrastOnBlack);
    }
    QCOMPARE(unique.size(), colors.size());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(theme_service_test, noteahead::ThemeServiceTest)
