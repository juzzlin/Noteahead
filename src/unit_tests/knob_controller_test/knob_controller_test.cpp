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

#include "knob_controller_test.hpp"
#include "../../common/constants.hpp"
#include "../../plugins/devices/synth/synth_device.hpp"
#include "../../plugins/effects/auto_filter/auto_filter.hpp"
#include "../../view/controllers/knob_controller.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <cmath>
#include <vector>

namespace noteahead {

void KnobControllerTest::test_intensityMapping_shouldMapValuesCorrectly()
{
    KnobController controller;
    const double from = 0.0;
    const double to = 1000.0;
    const double center = 500.0;

    // Test unmap (from internal value to normalized 0..1)
    QCOMPARE(controller.unmap(center, "intensity", from, to), 0.5);
    QCOMPARE(controller.unmap(to, "intensity", from, to), 1.0);
    QCOMPARE(controller.unmap(from, "intensity", from, to), 0.0);

    // Test map (from slider -1..1 to internal value)
    QCOMPARE(controller.map(0.5, "intensity", from, to), center); // 0.5 slider maps to center
    QCOMPARE(controller.map(1.0, "intensity", from, to), to);
    QCOMPARE(controller.map(0.0, "intensity", from, to), from);
}

void KnobControllerTest::test_intensityToString_shouldFormatPercentageStrings()
{
    KnobController controller;
    const double from = -100.0;
    const double to = 100.0;

    QCOMPARE(controller.bipolarToString(0.0, "%", from, to), QString { "0.0%" });
    QCOMPARE(controller.bipolarToString(100.0, "%", from, to), QString { "+100.0%" });
    QCOMPARE(controller.bipolarToString(-100.0, "%", from, to), QString { "-100.0%" });
    QCOMPARE(controller.bipolarToString(50.0, "%", from, to), QString { "+50.0%" });

    // Test visual snapping removal: 0.04% should now show (rounded) 0.0% but NOT be skipped by threshold
    QCOMPARE(controller.bipolarToString(0.04, "%", from, to), QString { "0.0%" });
}

void KnobControllerTest::test_panMapping_shouldMapValuesCorrectly()
{
    KnobController controller;
    const double from = 0.0;
    const double to = 1000.0;

    // Pan uses the same mapping as intensity
    QCOMPARE(controller.unmapPan(500.0, from, to), 0.0);
    QCOMPARE(controller.mapPan(1.0, from, to), 1000.0);
}

void KnobControllerTest::test_format_swing_shouldReadHalfTheDepthEitherWay()
{
    // A bipolar modulation at 40 % depth swings 20 % of the travel either way of the setting
    KnobController controller;
    QCOMPARE(controller.format(0.4, "swing", "%", 0.0, 50.0), QString { "±20.0%" });
    QCOMPARE(controller.format(1.0, "swing", "%", 0.0, 50.0), QString { "±50.0%" });
    QCOMPARE(controller.format(0.0, "swing", "%", 0.0, 50.0), QString { "±0.0%" });
}

void KnobControllerTest::test_parse_swing_shouldTakeTheSwing()
{
    KnobController controller;
    for (auto && text : { "20", "20%", "±20%", "+20 %" }) {
        QVERIFY2(std::abs(controller.parse(text, "swing", "%", 0.0, 50.0).toDouble() - 0.4) < 1.0e-9, text);
    }
    QCOMPARE(controller.parse("80", "swing", "%", 0.0, 50.0).toDouble(), 1.0);
    QVERIFY(!controller.parse("x", "swing", "%", 0.0, 50.0).isValid());
}

void KnobControllerTest::test_panToString_shouldFormatPanLabels()
{
    KnobController controller;
    const double from = 0.0;
    const double to = 1000.0;

    QCOMPARE(controller.panToString(500.0, from, to), QString { "Center" });
    QCOMPARE(controller.panToString(1000.0, from, to), QString { "+100.0% R" });
    QCOMPARE(controller.panToString(0.0, from, to), QString { "-100.0% L" });
}

void KnobControllerTest::test_timeMapping_shouldMapTimeValuesCorrectly()
{
    KnobController controller;
    const double from = 1.0;
    const double to = 10001.0;

    QCOMPARE(controller.unmapTime(from, from, to), 0.0);
    QCOMPARE(controller.unmapTime(to, from, to), 1.0);

    QCOMPARE(controller.mapTime(0.0, from, to), from);
    QCOMPARE(controller.mapTime(1.0, from, to), to);

    // Cubic mapping: 0.5^3 = 0.125. 1.0 + 0.125 * 10000 = 1251.0
    QCOMPARE(controller.mapTime(0.5, from, to), 1251.0);
}

void KnobControllerTest::test_timeToString_shouldFormatTimeStrings()
{
    KnobController controller;
    QCOMPARE(controller.timeToString(123.4, "ms"), QString { "123.4 ms" });
    QCOMPARE(controller.timeToString(10.0, "s"), QString { "10.0 s" });

    // New handling via ms suffix
    QCOMPARE(controller.timeToString(0.5, "ms"), QString { "0.5 ms" });
    QCOMPARE(controller.timeToString(0.005, "ms"), QString { "5 μs" });
    QCOMPARE(controller.timeToString(2000.0, "ms"), QString { "2.0 s" });
}

void KnobControllerTest::test_percentageToString_shouldFormatPercentageStrings()
{
    KnobController controller;
    QCOMPARE(controller.percentageToString(500.0), QString { "50.0%" });
    QCOMPARE(controller.percentageToString(1000.0), QString { "100.0%" });

    // Custom range
    QCOMPARE(controller.percentageToString(10.0, 0, 100), QString { "10.0%" });
}

void KnobControllerTest::test_decibelToString_shouldFormatDecibelStrings()
{
    KnobController controller;
    // Default 0..1000 -> -30..30
    QCOMPARE(controller.decibelToString(500.0), QString { "0.0 dB" });
    QCOMPARE(controller.decibelToString(1000.0), QString { "+30.0 dB" });
    QCOMPARE(controller.decibelToString(0.0), QString { "-30.0 dB" });

    // Custom range (e.g. Threshold -60..0)
    QCOMPARE(controller.decibelToString(-60.0, -60.0, 0.0), QString { "-60.0 dB" });
    QCOMPARE(controller.decibelToString(-20.0, -60.0, 0.0), QString { "-20.0 dB" });
    QCOMPARE(controller.decibelToString(0.0, -60.0, 0.0), QString { "0.0 dB" });

    // Custom range (e.g. Makeup -12..12)
    QCOMPARE(controller.decibelToString(-12.0, -12.0, 12.0), QString { "-12.0 dB" });
    QCOMPARE(controller.decibelToString(0.0, -12.0, 12.0), QString { "0.0 dB" });
    QCOMPARE(controller.decibelToString(6.0, -12.0, 12.0), QString { "+6.0 dB" });
}

void KnobControllerTest::test_decibelMultiplierToString_shouldFormatDecibelStrings()
{
    KnobController controller;
    QCOMPARE(controller.decibelMultiplierToString(1.0), QString { "0.0 dB" });
    QCOMPARE(controller.decibelMultiplierToString(2.0), QString { "+6.0 dB" });
    QCOMPARE(controller.decibelMultiplierToString(0.5), QString { "-6.0 dB" });
    QCOMPARE(controller.decibelMultiplierToString(0.0), QString { "-inf dB" });
}

void KnobControllerTest::test_valueToString_shouldFormatUnitStrings()
{
    KnobController controller;
    QCOMPARE(controller.valueToString(50.0, "%", 0, 100), QString { "50.0%" });
    QCOMPARE(controller.valueToString(-10.0, "dB", -60, 0), QString { "-10.0 dB" });
    QCOMPARE(controller.valueToString(123.0, "Hz"), QString { "123Hz" });

    // Test s and ms suffixes in valueToString (for linear mapping)
    QCOMPARE(controller.valueToString(500.0, "ms"), QString { "500.0 ms" });
    QCOMPARE(controller.valueToString(2.5, "s"), QString { "2.5 s" });
}

void KnobControllerTest::test_format_shouldHandleMappingAndUnits()
{
    KnobController controller;

    // Test exponential mapping with time suffixes (reproduce attack knob issue)
    // 0.5 normalized value should map to ~7.07 ms
    QCOMPARE(controller.format(0.5, "exponential", "ms", 0.1, 500.0), QString { "7.1 ms" });

    // Test logFrequency mapping (reproduce LPF Bypass issue)
    // Normalized 1.0 should show Bypass
    QCOMPARE(controller.format(1.0, "logFrequency", "%", 20, 20000), QString { "100.0% / Bypass" });

    // Test exponential mapping for Q (reproduce integer formatting issue)
    double normVal = controller.unmap(1.234, "exponential", 0.1, 10.0);
    QCOMPARE(controller.format(normVal, "exponential", "", 0.1, 10.0), QString { "1.23" });
}

void KnobControllerTest::test_parse_shouldReadTypedUnits()
{
    KnobController controller;

    // A threshold knob reads out in dB directly
    QCOMPARE(controller.parse("-3 dB", "linear", "dB", -60.0, 0.0).toDouble(), 57.0 / 60.0);
    QCOMPARE(controller.parse("-3", "linear", "dB", -60.0, 0.0).toDouble(), 57.0 / 60.0);

    // A decimal comma is what a Finnish keyboard offers on the numpad
    QCOMPARE(controller.parse("-6,0 dB", "linear", "dB", -60.0, 0.0).toDouble(), 54.0 / 60.0);

    // Time knobs scale themselves between μs, ms and s, so the typed unit has to be honoured
    QCOMPARE(controller.parse("250 ms", "linear", "ms", 0.0, 1000.0).toDouble(), 0.25);
    QCOMPARE(controller.parse("0.25 s", "linear", "ms", 0.0, 1000.0).toDouble(), 0.25);
    QCOMPARE(controller.parse("250", "linear", "ms", 0.0, 1000.0).toDouble(), 0.25);

    // Frequencies may be typed in kHz
    QCOMPARE(controller.parse("1.5 kHz", "logFrequency", "%", 20.0, 20000.0).toDouble(),
             controller.unmap(1500.0, "logFrequency", 20.0, 20000.0));
    QCOMPARE(controller.parse("Bypass", "logFrequency", "%", 20.0, 20000.0).toDouble(), 1.0);

    // Pan takes a side from either end of the input
    QCOMPARE(controller.parse("Center", "pan", "%", 0.0, 1.0).toDouble(), 0.5);
    QCOMPARE(controller.parse("L50", "pan", "%", 0.0, 1.0).toDouble(), 0.25);
    QCOMPARE(controller.parse("50.0% R", "pan", "%", 0.0, 1.0).toDouble(), 0.75);

    // A fader is typed in dB or in percent, and silence is a legal thing to ask for
    QCOMPARE(controller.parse("0 dB", "fader", "", 0.0, 1.0).toDouble(), controller.unmap(1.0, "fader", 0.0, 1.0));
    QCOMPARE(controller.parse("-inf dB", "fader", "", 0.0, 1.0).toDouble(), 0.0);

    // Out-of-range input lands on the end of the travel rather than off it
    QCOMPARE(controller.parse("+100 dB", "linear", "dB", -60.0, 0.0).toDouble(), 1.0);
    QCOMPARE(controller.parse("-999 dB", "linear", "dB", -60.0, 0.0).toDouble(), 0.0);
}

void KnobControllerTest::test_parse_shouldRoundTripFormattedStrings()
{
    KnobController controller;

    // Whatever a knob displays must read back as the position it was formatted from, so that the
    // string in the editor always means what it says. Composite readouts such as "33.3% / -9.5 dB"
    // are compared up to the slash: the trailing half is derived from a value the leading half has
    // already rounded, so it can land a tenth away and no parser can recover it.
    struct Case
    {
        QString type;
        QString suffix;
        double min = 0;
        double max = 1;
    };

    const std::vector<Case> cases = {
        { "linear", "dB", -60.0, 0.0 },
        { "linear", "%", 0.0, 1000.0 },
        { "linear", ":1", 1.0, 20.0 },
        { "exponential", "ms", 0.1, 500.0 },
        { "exponential", "", 0.1, 10.0 },
        { "cubic", "ms", 1.0, 10001.0 },
        { "logFrequency", "%", 20.0, 20000.0 },
        { "decibel", "", 0.0, 24.0 },
        { "bipolar", "%", -100.0, 100.0 },
        { "value", "%", 0.0, 200.0 },
        { "value", "ms", 0.0, 100.0 },
        { "intensity", "%", 0.0, 1000.0 },
        { "integer", "", 1.0, 16.0 },
        { "integer", "st", -24.0, 24.0 },
        { "integer", " bits", 1.0, 16.0 },
        { "pan", "%", 0.0, 1.0 },
        { "fader", "", 0.0, 1.0 },
        { "volume", "", 0.0, 1.0 }
    };

    for (auto && testCase : cases) {
        for (double position : { 0.0, 0.25, 0.5, 0.75, 1.0 }) {
            const QString formatted = controller.format(position, testCase.type, testCase.suffix, testCase.min, testCase.max);
            const QVariant parsed = controller.parse(formatted, testCase.type, testCase.suffix, testCase.min, testCase.max);
            QVERIFY2(parsed.isValid(), qPrintable(QString { "%1 '%2'" }.arg(testCase.type).arg(formatted)));
            const QString reformatted = controller.format(parsed.toDouble(), testCase.type, testCase.suffix, testCase.min, testCase.max);
            QCOMPARE(reformatted.section('/', 0, 0), formatted.section('/', 0, 0));
        }
    }
}

void KnobControllerTest::test_parse_shouldRejectTextWithoutANumber()
{
    KnobController controller;

    QVERIFY(!controller.parse("", "linear", "dB", -60.0, 0.0).isValid());
    QVERIFY(!controller.parse("nonsense", "linear", "dB", -60.0, 0.0).isValid());
    QVERIFY(!controller.parse("dB", "linear", "dB", -60.0, 0.0).isValid());
    QVERIFY(!controller.parse("inf dB", "fader", "", 0.0, 1.0).isValid());
}

void KnobControllerTest::test_bipolarMapping_shouldReadZeroAtTheCentre()
{
    KnobController controller;

    // A control centred on zero cannot use the plain percentage readout, which ignores the range
    // and reports the knob's own position: neutral would read 50 % and nothing would ever read
    // negative. That is what the Wave Designer's Attack and Sustain showed.
    QCOMPARE(controller.format(0.5, "bipolar", "%", -100.0, 100.0), QString { "0.0%" });
    QCOMPARE(controller.format(0.0, "bipolar", "%", -100.0, 100.0), QString { "-100.0%" });
    QCOMPARE(controller.format(1.0, "bipolar", "%", -100.0, 100.0), QString { "+100.0%" });
    QCOMPARE(controller.format(0.75, "bipolar", "%", -100.0, 100.0), QString { "+50.0%" });

    // Without a unit, as the exciter's Timbre wants it.
    QCOMPARE(controller.format(0.25, "bipolar", "", -50.0, 50.0), QString { "-25.0" });

    // The mapping itself stays linear, so the knob's travel is even.
    QCOMPARE(controller.map(0.5, "bipolar", -100.0, 100.0), 0.0);
    QCOMPARE(controller.map(0.25, "bipolar", -100.0, 100.0), -50.0);
}

void KnobControllerTest::test_fineValueMapping_shouldReadAndParseHundredths()
{
    KnobController controller;

    // A detune of five cents on a ±7 semitone knob, which "value" rounds to a tenth
    const double position = 0.5 + 0.05 / 14.0;
    QCOMPARE(controller.format(position, "fineValue", "", -7.0, 7.0), QString { "0.05" });
    QCOMPARE(controller.format(0.5 - 0.03 / 14.0, "fineValue", "", -7.0, 7.0), QString { "-0.03" });

    QVERIFY(std::abs(controller.parse("0.03", "fineValue", "", -7.0, 7.0).toDouble() - (0.5 + 0.03 / 14.0)) < 1.0e-9);
}

void KnobControllerTest::test_exponentialHzMapping_shouldReadAndParseFrequencies()
{
    KnobController controller;

    // Synth D's cutoff, 10 Hz to 20 kHz: 447 Hz in the middle, where the panel reads 0
    QCOMPARE(controller.format(0.0, "exponentialHz", "Hz", 10.0, 20000.0), QString { "10.0 Hz" });
    QCOMPARE(controller.format(0.5, "exponentialHz", "Hz", 10.0, 20000.0), QString { "447 Hz" });
    QCOMPARE(controller.format(1.0, "exponentialHz", "Hz", 10.0, 20000.0), QString { "20.0 kHz" });
    QCOMPARE(controller.format(controller.unmap(2500.0, "exponentialHz", 10.0, 20000.0), "exponentialHz", "Hz", 10.0, 20000.0), QString { "2.50 kHz" });

    // Synth D's LFO, from a twentieth of a hertz: one decimal would read it as twice that
    QCOMPARE(controller.format(0.0, "exponentialHz", "Hz", 0.05, 200.0), QString { "0.05 Hz" });

    // Typed back in, in either unit
    QVERIFY(std::abs(controller.map(controller.parse("2.5 kHz", "exponentialHz", "Hz", 10.0, 20000.0).toDouble(), "exponentialHz", 10.0, 20000.0) - 2500.0) < 1.0e-6);
    QVERIFY(std::abs(controller.map(controller.parse("447", "exponentialHz", "Hz", 10.0, 20000.0).toDouble(), "exponentialHz", 10.0, 20000.0) - 447.0) < 1.0e-6);
}

void KnobControllerTest::test_valueMapping_shouldReadPastFullScale()
{
    KnobController controller;

    // The plain percentage readout reports the knob's own position and ignores the range, so a
    // control that runs to 200 % showed full travel as 100 %. That is what the Stereo Widener's
    // Width knobs showed.
    QCOMPARE(controller.format(0.0, "value", "%", 0.0, 200.0), QString { "0.0%" });
    QCOMPARE(controller.format(0.5, "value", "%", 0.0, 200.0), QString { "100.0%" });
    QCOMPARE(controller.format(0.75, "value", "%", 0.0, 200.0), QString { "150.0%" });
    QCOMPARE(controller.format(1.0, "value", "%", 0.0, 200.0), QString { "200.0%" });

    // What it reads out is what can be typed back into it, with or without the unit.
    QCOMPARE(controller.parse("150.0%", "value", "%", 0.0, 200.0).toDouble(), 0.75);
    QCOMPARE(controller.parse("100", "value", "%", 0.0, 200.0).toDouble(), 0.5);

    // Out-of-range input lands on the end of the travel rather than off it.
    QCOMPARE(controller.parse("500%", "value", "%", 0.0, 200.0).toDouble(), 1.0);

    // The mapping itself stays linear, so the knob's travel is even.
    QCOMPARE(controller.map(0.5, "value", 0.0, 200.0), 100.0);
}

void KnobControllerTest::test_valueMapping_shouldHonourTheUnit()
{
    KnobController controller;

    // The mapping is not only for percentages: anything whose number means more than the knob's
    // position uses it, and the unit has to survive. A pre-delay reading out in per cent, and a
    // detune reading out in per cent instead of cents, is what this is here to stop.
    QCOMPARE(controller.format(0.5, "value", "ms", 0.0, 100.0), QString { "50.0 ms" });
    QCOMPARE(controller.format(0.5, "value", "c", 0.0, 25.0), QString { "12.5 c" });

    // No unit, no trailing space.
    QCOMPARE(controller.format(0.5, "value", "", 0.0, 10.0), QString { "5.0" });

    // And each reads back as the position it was formatted from.
    QCOMPARE(controller.parse("50.0 ms", "value", "ms", 0.0, 100.0).toDouble(), 0.5);
    QCOMPARE(controller.parse("12.5 c", "value", "c", 0.0, 25.0).toDouble(), 0.5);
}

void KnobControllerTest::test_frequencyToString_shouldFormatFrequencyStrings()
{
    KnobController controller;
    QCOMPARE(controller.frequencyToString(500.0, 440.0, false), QString { "440 Hz" });
    QCOMPARE(controller.frequencyToString(500.0, 1500.0, false), QString { "1.5 kHz" });
    QCOMPARE(controller.frequencyToString(1000.0, 20000.0, false), QString { "Bypass" });
    QCOMPARE(controller.frequencyToString(1000.0, 20000.0, true), QString { "20.0 kHz" });
    QCOMPARE(controller.frequencyToString(0.0, 0.0, false), QString { "0 Hz" });
}

void KnobControllerTest::test_syncLogic_shouldHandleSyncValuesAndLabels()
{
    KnobController controller;
    QCOMPARE(controller.syncCount(), 16);
    QCOMPARE(controller.syncLabel(0), QString { "1/1" });
    QCOMPARE(controller.syncLabel(15), QString { "1/64" });

    // 1/1 = 1.0. 1.0 * 1000 = 1000
    QCOMPARE(controller.syncValue(0), 1000.0);
    QCOMPARE(controller.syncIndex(1000.0), 0);

    // 1/2 = 0.5. 0.5 * 1000 = 500
    QCOMPARE(controller.syncIndex(500.0), 2);
}

void KnobControllerTest::test_map_parameterDisplay_shouldAgreeWithTheDomain()
{
    // The domain names its curves after the knob's, so that a value shown outside a dialog reads as
    // the knob reads it. Two copies of one curve can only stay one curve if something checks them.
    KnobController controller;
    const AutoFilter filter;
    const SynthDevice synth { "Synth" };
    auto parameters = filter.parameters();
    for (auto && [name, parameter] : synth.parameters()) {
        parameters.emplace("synth:" + name, parameter);
    }
    for (const auto & [name, parameter] : parameters) {
        if (const auto & display = parameter.display(); display) {
            const auto mapping = QString::fromStdString(display->mappingName());
            // The fader is one curve read out in two units: the knob maps to the gain it applies,
            // the domain to that gain in decibels. Compared in decibels, away from the silence at
            // the bottom where the domain floors its readout.
            const bool fader = display->mapping == ParameterDisplay::Mapping::Fader;
            for (const double position : { 0.0, 0.2, 0.5, 0.75, 1.0 }) {
                if (fader && position == 0.0) {
                    continue;
                }
                const double knob = controller.map(position, mapping, display->min, display->max);
                const double knobUnits = fader ? 20.0 * std::log10(knob) : knob;
                QVERIFY2(std::abs(knobUnits - display->toUnits(position)) < 1.0e-9, name.c_str());
                QVERIFY2(std::abs(controller.unmap(knob, mapping, display->min, display->max) - display->toPosition(knobUnits)) < 1.0e-9, name.c_str());
            }
        }
    }
}

void KnobControllerTest::test_format_highPass_shouldBypassAtTheBottom()
{
    // A high pass is out of the way at the bottom of its travel, not at the top
    KnobController controller;
    QCOMPARE(controller.format(0.0, "logFrequencyHighPass", "Hz", 20, 20000), QString { "0.0% / Bypass" });
    QCOMPARE(controller.format(1.0, "logFrequencyHighPass", "Hz", 20, 20000), QString { "100.0% / 20.0 kHz" });
    // Same curve as the low pass in between
    QCOMPARE(controller.map(0.5, "logFrequencyHighPass", 20, 20000), controller.map(0.5, "logFrequency", 20, 20000));
    QCOMPARE(controller.format(0.5, "logFrequencyHighPass", "Hz", 20, 20000), controller.format(0.5, "logFrequency", "Hz", 20, 20000));
    // And a low pass is still out of the way at the top
    QCOMPARE(controller.format(1.0, "logFrequency", "Hz", 20, 20000), QString { "100.0% / Bypass" });
    QCOMPARE(controller.format(0.0, "logFrequency", "Hz", 20, 20000), QString { "0.0% / 20 Hz" });
}

void KnobControllerTest::test_parse_highPass_bypass_shouldBeTheBottom()
{
    KnobController controller;
    QCOMPARE(controller.parse("Bypass", "logFrequencyHighPass", "Hz", 20.0, 20000.0).toDouble(), 0.0);
    QCOMPARE(controller.parse("Bypass", "logFrequency", "Hz", 20.0, 20000.0).toDouble(), 1.0);
    QCOMPARE(controller.parse("1.5 kHz", "logFrequencyHighPass", "Hz", 20.0, 20000.0).toDouble(), controller.unmap(1500.0, "logFrequency", 20.0, 20000.0));
}

void KnobControllerTest::test_format_exponentialFromZero_shouldReadNothingAtTheBottom()
{
    // The Sampler's attack and hold: the bottom is an instant start, and it says so instead of
    // naming the 5 ms knee the way the plain exponential's bottom does
    KnobController controller;
    QVERIFY(!controller.format(0.0, "exponentialFromZero", "s", 0.005, 10.0).startsWith("5"));
    QCOMPARE(controller.format(0.0, "exponentialFromZero", "s", 0.005, 10.0), controller.format(0.0, "linear", "s", 0.0, 10.0));
    QCOMPARE(controller.format(1.0, "exponentialFromZero", "s", 0.005, 10.0), controller.format(1.0, "exponential", "s", 0.005, 10.0));
    // A typed time lands where it reads back the same
    const auto position = controller.parse("20 ms", "exponentialFromZero", "s", 0.005, 10.0);
    QVERIFY(position.isValid());
    QCOMPARE(controller.format(position.toDouble(), "exponentialFromZero", "s", 0.005, 10.0), QString { "20.0 ms" });
}

void KnobControllerTest::test_integerMapping_shouldFormatAndParseUnits()
{
    const KnobController controller;

    // Unitless counts have no trailing unit or decimals
    QCOMPARE(controller.format(0.5, "integer", "", -2.0, 2.0), QString { "0" });
    QCOMPARE(controller.format(0.0, "integer", "", -2.0, 2.0), QString { "-2" });
    QCOMPARE(controller.format(1.0, "integer", "", 1.0, 16.0), QString { "16" });

    // Semitones (-24..24 st)
    QCOMPARE(controller.format(0.0, "integer", "st", -24.0, 24.0), QString { "-24 st" });
    QCOMPARE(controller.format(0.25, "integer", "st", -24.0, 24.0), QString { "-12 st" });
    QCOMPARE(controller.format(0.5, "integer", "st", -24.0, 24.0), QString { "0 st" });
    QCOMPARE(controller.format(31.0 / 48.0, "integer", "st", -24.0, 24.0), QString { "7 st" });
    QCOMPARE(controller.format(1.0, "integer", "st", -24.0, 24.0), QString { "24 st" });

    // Leading spaces in suffix are trimmed so there is never a double space
    QCOMPARE(controller.format(7.0 / 15.0, "integer", " bits", 1.0, 16.0), QString { "8 bits" });

    // Percent sits tight against the number
    QCOMPARE(controller.format(0.5, "integer", "%", 0.0, 100.0), QString { "50%" });

    // Typed input parses back to the normalized slider position
    QCOMPARE(controller.parse("0 st", "integer", "st", -24.0, 24.0).toDouble(), 0.5);
    QCOMPARE(controller.parse("-12 st", "integer", "st", -24.0, 24.0).toDouble(), 0.25);
    QVERIFY(std::abs(controller.parse("+7 st", "integer", "st", -24.0, 24.0).toDouble() - 31.0 / 48.0) < 1.0e-9);
    QVERIFY(std::abs(controller.parse("7", "integer", "st", -24.0, 24.0).toDouble() - 31.0 / 48.0) < 1.0e-9);
    QVERIFY(std::abs(controller.parse("8 bits", "integer", " bits", 1.0, 16.0).toDouble() - 7.0 / 15.0) < 1.0e-9);
}

void KnobControllerTest::test_stepDragValue_shouldScaleAndClamp()
{
    const KnobController controller;

    // Normal 1x drag: +50 px over 200 px travel on 0..1000 adds 250
    QCOMPARE(controller.stepDragValue(100.0, 50.0, 200.0, 0.0, 1000.0, 1.0), 350.0);

    // Precision 0.1x drag: +50 px over 200 px travel on 0..1000 adds 25
    QCOMPARE(controller.stepDragValue(100.0, 50.0, 200.0, 0.0, 1000.0, 0.1), 125.0);

    // Mid-drag transitions between 1x and 0.1x accumulate seamlessly without jumping
    double value { 500.0 };
    value = controller.stepDragValue(value, 20.0, 200.0, 0.0, 1000.0, 1.0); // -> 600
    QCOMPARE(value, 600.0);
    value = controller.stepDragValue(value, 20.0, 200.0, 0.0, 1000.0, 0.1); // -> 610
    QCOMPARE(value, 610.0);
    value = controller.stepDragValue(value, -20.0, 200.0, 0.0, 1000.0, 1.0); // -> 510
    QCOMPARE(value, 510.0);

    // Clamping on positive and bipolar ranges
    QCOMPARE(controller.stepDragValue(950.0, 100.0, 200.0, 0.0, 1000.0, 1.0), 1000.0);
    QCOMPARE(controller.stepDragValue(10.0, -100.0, 200.0, 0.0, 1000.0, 1.0), 0.0);
    QCOMPARE(controller.stepDragValue(-11.5, -10.0, 100.0, -12.0, 12.0, 1.0), -12.0);
    QCOMPARE(controller.stepDragValue(11.8, 10.0, 100.0, -12.0, 12.0, 0.1), 12.0);

    // Reversed range (from > to)
    QCOMPARE(controller.stepDragValue(50.0, 20.0, 100.0, 100.0, 0.0, 1.0), 30.0);
    QCOMPARE(controller.stepDragValue(50.0, 20.0, 100.0, 100.0, 0.0, 0.1), 48.0);
    QCOMPARE(controller.stepDragValue(5.0, 50.0, 100.0, 100.0, 0.0, 1.0), 0.0);
    QCOMPARE(controller.stepDragValue(95.0, -50.0, 100.0, 100.0, 0.0, 1.0), 100.0);

    // Guard against non-positive travel still clamps currentValue
    QCOMPARE(controller.stepDragValue(500.0, 25.0, 0.0, 0.0, 1000.0, 1.0), 500.0);
    QCOMPARE(controller.stepDragValue(1500.0, 25.0, -10.0, 0.0, 1000.0, 0.1), 1000.0);
}

void KnobControllerTest::test_positionToValue_shouldMapTrackClicks()
{
    const KnobController controller;

    // padding = 6, handle = 8, availableWidth = 208 -> travel = 200, handle centers at 10..210
    QCOMPARE(controller.positionToValue(10.0, 6.0, 8.0, 208.0, 0.0, 100.0, false), 0.0);
    QCOMPARE(controller.positionToValue(110.0, 6.0, 8.0, 208.0, 0.0, 100.0, false), 50.0);
    QCOMPARE(controller.positionToValue(210.0, 6.0, 8.0, 208.0, 0.0, 100.0, false), 100.0);

    // Vertical (inverted = true): top corresponds to to (+12), bottom to from (-12)
    QCOMPARE(controller.positionToValue(10.0, 6.0, 8.0, 208.0, -12.0, 12.0, true), 12.0);
    QCOMPARE(controller.positionToValue(110.0, 6.0, 8.0, 208.0, -12.0, 12.0, true), 0.0);
    QCOMPARE(controller.positionToValue(210.0, 6.0, 8.0, 208.0, -12.0, 12.0, true), -12.0);

    // Out-of-bounds clicks clamp cleanly
    QCOMPARE(controller.positionToValue(-50.0, 6.0, 8.0, 208.0, -12.0, 12.0, false), -12.0);
    QCOMPARE(controller.positionToValue(500.0, 6.0, 8.0, 208.0, -12.0, 12.0, false), 12.0);
    QCOMPARE(controller.positionToValue(-50.0, 6.0, 8.0, 208.0, -12.0, 12.0, true), 12.0);
    QCOMPARE(controller.positionToValue(500.0, 6.0, 8.0, 208.0, -12.0, 12.0, true), -12.0);

    // Guard when availableExtent <= handleExtent
    QCOMPARE(controller.positionToValue(50.0, 6.0, 8.0, 8.0, -12.0, 12.0, false), -12.0);
    QCOMPARE(controller.positionToValue(50.0, 6.0, 8.0, 4.0, -12.0, 12.0, true), -12.0);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(knob_controller_test, noteahead::KnobControllerTest)
