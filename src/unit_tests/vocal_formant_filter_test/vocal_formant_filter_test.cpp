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

#include "vocal_formant_filter_test.hpp"

#include "../../domain/dsp/vocal_formant_filter.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <cmath>
#include <numbers>
#include <vector>

namespace noteahead {

namespace {

constexpr double SampleRate { 48000.0 };

double sineRms(double vowel01, double freqHz)
{
    VocalFormantFilter filter;
    filter.setSampleRate(SampleRate);
    filter.setVowel(vowel01);
    filter.setResonance(0.6);
    filter.setStereoOffset(0.0);

    double sum { 0.0 };
    const int total { 4096 };
    for (int i = 0; i < total; i++) {
        double l { 0.5 * std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / SampleRate) };
        double r { l };
        filter.processSample(l, r);
        if (i >= 1024) {
            sum += l * l;
        }
    }
    return std::sqrt(sum / static_cast<double>(total - 1024));
}

} // namespace

void VocalFormantFilterTest::test_vowels_shouldShiftFormantPeaks()
{
    // Vowel /a/ (~0.5) has F1 around 730 Hz, while /i/ (1.0) shifts F2 up around 2290 Hz
    const double aAt730 { sineRms(0.5, 730.0) };
    const double uAt730 { sineRms(0.0, 730.0) };
    const double iAt2290 { sineRms(1.0, 2290.0) };
    const double uAt2290 { sineRms(0.0, 2290.0) };

    QVERIFY2(aAt730 > uAt730 * 1.5, qPrintable(QString { "/a/@730=%1 vs /u/@730=%2" }.arg(aAt730).arg(uAt730)));
    QVERIFY2(iAt2290 > uAt2290 * 1.5, qPrintable(QString { "/i/@2290=%1 vs /u/@2290=%2" }.arg(iAt2290).arg(uAt2290)));
}

void VocalFormantFilterTest::test_stereoOffset_shouldSeparateChannels()
{
    VocalFormantFilter filter;
    filter.setSampleRate(SampleRate);
    filter.setVowel(0.5);
    filter.setResonance(0.7);
    filter.setStereoOffset(0.8);

    double maxDiff { 0.0 };
    for (int i = 0; i < 2048; i++) {
        double l { 0.5 * std::sin(2.0 * std::numbers::pi * 1180.0 * static_cast<double>(i) / SampleRate) };
        double r { l };
        filter.processSample(l, r);
        maxDiff = std::max(maxDiff, std::abs(l - r));
    }
    QVERIFY(maxDiff > 1.0e-2);
}

void VocalFormantFilterTest::test_reset_shouldBeDeterministic()
{
    VocalFormantFilter filter;
    filter.setSampleRate(SampleRate);
    filter.setVowel(0.35);
    filter.setResonance(0.5);
    filter.setStereoOffset(-0.4);

    const auto capture = [&filter]() {
        std::vector<double> out(1024 * 2, 0.0);
        for (size_t i = 0; i < 1024; i++) {
            double l { 0.5 * std::sin(2.0 * std::numbers::pi * 600.0 * static_cast<double>(i) / SampleRate) };
            double r { l };
            filter.processSample(l, r);
            out[i * 2] = l;
            out[i * 2 + 1] = r;
        }
        return out;
    };

    filter.reset();
    const auto first { capture() };
    for (int i = 0; i < 512; i++) {
        double l { 0.8 };
        double r { -0.8 };
        filter.processSample(l, r);
    }
    filter.reset();
    const auto second { capture() };
    QCOMPARE(second, first);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(vocal_formant_filter_test, noteahead::VocalFormantFilterTest)
