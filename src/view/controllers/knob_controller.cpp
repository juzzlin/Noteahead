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

#include "knob_controller.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../common/parameter_mapper.hpp"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace noteahead {

namespace {

struct ParsedInput
{
    double number = 0;
    QString unit;
};

//! Splits "-6.0 dB" into -6.0 and "db". Composite readouts such as "50.0% / -6.0 dB" stop at the
//! slash, so the first half is read and the string a knob displays is always parseable as-is.
std::optional<ParsedInput> splitNumberAndUnit(const QString & text)
{
    static const QRegularExpression pattern { R"(^([+-]?(?:\d+(?:\.\d*)?|\.\d+))\s*([^/]*))" };
    const QString normalized = QString { text }.trimmed().replace(',', '.');
    if (const auto match = pattern.match(normalized); match.hasMatch()) {
        bool ok = false;
        const double number = match.captured(1).toDouble(&ok);
        if (ok) {
            return ParsedInput { number, match.captured(2).trimmed().toLower() };
        }
    }
    return std::nullopt;
}

//! Reads a typed gain, accepting decibels, percentages and "-inf". A bare number means decibels
//! only where the readout shows nothing else; where a percentage leads the readout, it wins.
std::optional<double> parseLinearGain(const QString & text, bool bareIsDecibel)
{
    if (const auto input = splitNumberAndUnit(text); input) {
        if (input->unit.contains("db") || (input->unit.isEmpty() && bareIsDecibel)) {
            return std::pow(10.0, input->number / 20.0);
        }
        return input->number / 100.0;
    }
    // Silence carries no number at all, only a name
    if (text.toLower().contains("inf") && text.trimmed().startsWith('-')) {
        return 0.0;
    }
    return std::nullopt;
}

//! Seconds per typed time unit, or nothing when the unit is not a time unit at all.
std::optional<double> unitToSeconds(const QString & unit)
{
    if (unit == "s") {
        return 1.0;
    }
    if (unit == "ms") {
        return 0.001;
    }
    if (unit == "us" || unit == "µs" || unit == "μs") {
        return 0.000001;
    }
    return std::nullopt;
}

double clampToPosition(double value)
{
    return std::clamp(value, 0.0, 1.0);
}

} // namespace

static const std::vector<double> syncDivisions = { 1.0, 0.75, 0.5, 0.375, 1.0 / 3.0, 0.25, 0.1875, 1.0 / 6.0, 0.125, 0.09375, 1.0 / 12.0, 0.0625, 0.046875, 1.0 / 24.0, 0.03125, 0.015625 };
static const std::vector<QString> syncLabels = { "1/1", "3/4", "1/2", "3/8", "1/3", "1/4", "3/16", "1/6", "1/8", "3/32", "1/12", "1/16", "3/64", "1/24", "1/32", "1/64" };

KnobController::KnobController(QObject * parent)
  : QObject { parent }
{
}

double KnobController::map(double value, const QString & type, double min, double max) const
{
    if (type == "exponential" || type == "exponentialHz")
        return ParameterMapper::mapExponential(value, min, max);
    if (type == "exponentialFromZero")
        return ParameterMapper::mapExponentialFromZero(value, min, max);
    if (type == "cubic")
        return ParameterMapper::mapCubic(value, min, max);
    if (type == "cubicCentered" || type == "intensity")
        return ParameterMapper::mapCubicCentered(value * 2.0 - 1.0, min, max);
    if (type == "logFrequency" || type == "logFrequencyHighPass")
        return ParameterMapper::mapLogFrequency(value, min, max);
    if (type == "lfoFrequency")
        return ParameterMapper::mapLfoFrequency(value, min, max);
    if (type == "decibel")
        return ParameterMapper::mapDecibel(value, (max - min) / 2.0);
    if (type == "fader")
        return ParameterMapper::mapFader(value);
    // Pan is linear, as its readout and its typed entry both are. "bipolar", "value" and
    // "fineValue" are too:
    // they differ only in how they read out, which format() handles. Neither can use the plain
    // percentage readout, which ignores the range and shows the knob's own position: a control centred on zero would read 50 % at neutral and never read
    // negative, and one running past 100 % would report full travel as 100 % however far it
    // actually goes.
    return min + (value * (max - min)); // linear
}

double KnobController::unmap(double mappedValue, const QString & type, double min, double max) const
{
    if (type == "exponential" || type == "exponentialHz")
        return ParameterMapper::unmapExponential(mappedValue, min, max);
    if (type == "exponentialFromZero")
        return ParameterMapper::unmapExponentialFromZero(mappedValue, min, max);
    if (type == "cubic")
        return ParameterMapper::unmapCubic(mappedValue, min, max);
    if (type == "cubicCentered" || type == "intensity")
        return (ParameterMapper::unmapCubicCentered(mappedValue, min, max) + 1.0) / 2.0;
    if (type == "logFrequency" || type == "logFrequencyHighPass")
        return ParameterMapper::unmapLogFrequency(mappedValue, min, max);
    if (type == "lfoFrequency")
        return ParameterMapper::unmapLfoFrequency(mappedValue, min, max);
    if (type == "decibel")
        return ParameterMapper::unmapDecibel(mappedValue, (max - min) / 2.0);
    if (type == "fader")
        return ParameterMapper::unmapFader(mappedValue);
    return (max != min) ? (mappedValue - min) / (max - min) : 0.0;
}

QString KnobController::format(double value, const QString & type, const QString & suffix, double min, double max) const
{
    if (type == "pan") {
        return panToString(value, 0.0, 1.0);
    }

    if (type == "volume") {
        const double linearValue = value * Constants::uiInternalScaling();
        const QString pctStr = percentageToString(linearValue);
        const QString dbStr = decibelMultiplierToString(value);
        return QString { "%1 / %2" }.arg(pctStr).arg(dbStr);
    }

    if (type == "fader") {
        // The knob's own position says little once the taper is not linear in gain, so both halves
        // of the readout describe the gain the fader is actually applying
        const double gain = ParameterMapper::mapFader(value);
        const QString pctStr = percentageToString(gain * Constants::uiInternalScaling());
        return QString { "%1 / %2" }.arg(pctStr).arg(decibelMultiplierToString(gain));
    }

    const double mappedValue = map(value, type, min, max);

    // A whole number: no decimal. A bare count carries no unit; if a unit is given, percent sits
    // tight against the number and any other unit takes a space.
    if (type == "integer") {
        const auto rounded { std::llround(mappedValue) };
        const QString unit { suffix.trimmed() };
        if (unit.isEmpty()) {
            return QString { "%1" }.arg(rounded);
        }
        return unit == "%"
          ? QString { "%1%" }.arg(rounded)
          : QString { "%1 %2" }.arg(rounded).arg(unit);
    }
    if (type == "intensity" || type == "cubicCentered" || type == "bipolar") {
        return bipolarToString(mappedValue, suffix, min, max);
    }
    // How far either way of a setting something swings: a modulation depth, in percent of travel
    if (type == "swing") {
        return QString { "±%1%" }.arg(mappedValue, 0, 'f', 1);
    }
    // Reads the mapped value out as the number, in whatever unit the knob is in: a width control
    // runs to 200 %, and renormalising it onto the travel would flatten it back onto 0 - 100 %.
    // Percent sits tight against its number the way it is written everywhere else here; any other
    // unit takes a space.
    // "fineValue" is the same with two decimals, for what is set in hundredths: a detune of a few
    // cents read out to a tenth of a semitone shows as nothing at all.
    if (type == "value" || type == "fineValue") {
        const int decimals = type == "fineValue" ? 2 : 1;
        if (suffix.isEmpty()) {
            return QString { "%1" }.arg(mappedValue, 0, 'f', decimals);
        }
        return suffix == "%"
          ? QString { "%1%" }.arg(mappedValue, 0, 'f', decimals)
          : QString { "%1 %2" }.arg(mappedValue, 0, 'f', decimals).arg(suffix);
    }
    if (type == "logFrequency" || type == "logFrequencyHighPass" || type == "frequency") {
        const double linearValue = value * Constants::uiInternalScaling();
        // A low pass is out of the way at the top of its travel and a high pass at the bottom, which
        // is where each filter switches itself off. The other end is a frequency like any other.
        const bool isHighPass = type == "logFrequencyHighPass";
        const QString freqStr = isHighPass && linearValue <= 0.1 ? tr("Bypass") : frequencyToString(linearValue, mappedValue, isHighPass);
        const QString pctStr = percentageToString(linearValue);
        return QString { "%1 / %2" }.arg(pctStr).arg(freqStr);
    }
    if (type == "decibel") {
        return decibelMultiplierToString(mappedValue);
    }
    if (type == "exponentialHz") {
        return hertzToString(mappedValue);
    }
    if (type == "exponential" && suffix.isEmpty()) {
        return QString { "%1" }.arg(mappedValue, 0, 'f', 2);
    }
    if (suffix == "%") {
        return percentageToString(value * Constants::uiInternalScaling());
    }
    if (suffix == "dB") {
        return decibelToString(mappedValue, min, max);
    }

    // Default to time-like formatting
    return timeToString(mappedValue, suffix);
}

QVariant KnobController::parse(const QString & text, const QString & type, const QString & suffix, double min, double max) const
{
    const QString trimmed = text.trimmed();
    const QString lowered = trimmed.toLower();

    if (type == "pan") {
        if (lowered == "c" || lowered == "center" || lowered == tr("Center").toLower()) {
            return clampToPosition(0.5);
        }
        // A side may lead the input ("L30") as well as trail it ("30% L"), so look at both ends.
        const bool leadsLeft = lowered.startsWith("l");
        const bool leadsRight = lowered.startsWith("r");
        const auto input = splitNumberAndUnit(leadsLeft || leadsRight ? trimmed.mid(1) : trimmed);
        if (!input) {
            return {};
        }
        double percentage = input->number;
        if (leadsLeft || input->unit.contains('l')) {
            percentage = -std::abs(percentage);
        } else if (leadsRight || input->unit.contains('r')) {
            percentage = std::abs(percentage);
        }
        return clampToPosition(0.5 + percentage / 200.0);
    }

    if (type == "volume" || type == "fader") {
        const auto gain = parseLinearGain(trimmed, false);
        if (!gain) {
            return {};
        }
        return clampToPosition(type == "fader" ? ParameterMapper::unmapFader(*gain) : *gain);
    }

    if (type == "decibel") {
        const auto gain = parseLinearGain(trimmed, true);
        if (!gain) {
            return {};
        }
        return clampToPosition(ParameterMapper::unmapDecibel(*gain, (max - min) / 2.0));
    }

    if (type == "logFrequency" || type == "logFrequencyHighPass" || type == "frequency") {
        if (lowered == "bypass" || lowered == tr("Bypass").toLower()) {
            return clampToPosition(type == "logFrequencyHighPass" ? 0.0 : 1.0);
        }
        const auto input = splitNumberAndUnit(trimmed);
        if (!input) {
            return {};
        }
        if (input->unit.startsWith('%')) {
            return clampToPosition(input->number / 100.0);
        }
        const double hz = input->number * (input->unit.startsWith('k') ? 1000.0 : 1.0);
        return clampToPosition(unmap(hz, type, min, max));
    }

    if (type == "swing") {
        // The readout leads with a ±, which says nothing a typed number needs to
        const auto swing = splitNumberAndUnit(trimmed.startsWith(QChar { 0x00B1 }) ? trimmed.mid(1) : trimmed);
        return swing ? clampToPosition(unmap(std::abs(swing->number), type, min, max)) : QVariant {};
    }

    const auto input = splitNumberAndUnit(trimmed);
    if (!input) {
        return {};
    }

    // The bipolar family, integers and anything reading out its mapped value take the number as it
    // stands, unit and all.
    if (type == "integer" || type == "intensity" || type == "cubicCentered" || type == "bipolar" || type == "value" || type == "fineValue") {
        return clampToPosition(unmap(input->number, type, min, max));
    }

    // A percentage readout reports the knob's own position and ignores the mapping.
    if (suffix == "%") {
        return clampToPosition(input->number / 100.0);
    }

    double mappedValue = input->number;
    if (suffix == "dB" && min == 0 && max == Constants::uiInternalScaling()) {
        // Legacy: the readout is -30..30 dB across a 0..1000 value
        mappedValue = (input->number / 60.0 + 0.5) * Constants::uiInternalScaling();
    } else if (type == "exponentialHz") {
        mappedValue = input->number * (input->unit == "khz" ? 1000.0 : 1.0);
    } else if (suffix == "s" || suffix == "ms") {
        // Time readouts scale themselves between μs, ms and s, so honour the unit that was typed
        const double seconds = input->number * unitToSeconds(input->unit).value_or(suffix == "s" ? 1.0 : 0.001);
        mappedValue = (suffix == "s") ? seconds : seconds * 1000.0;
    }

    return clampToPosition(unmap(mappedValue, type, min, max));
}

QString KnobController::bipolarToString(double value, const QString & suffix, double /*from*/, double /*to*/) const
{
    const QString sign = { value >= 0.05 ? "+" : (value <= -0.05 ? "-" : "") };
    const double absVal = { std::abs(value) < 0.05 ? 0.0 : std::abs(value) };
    return QString { "%1%2%3" }.arg(sign).arg(absVal, 0, 'f', 1).arg(suffix);
}

double KnobController::mapPan(double value, double from, double to) const
{
    return ParameterMapper::mapCubicCentered(value, from, to);
}

double KnobController::unmapPan(double value, double from, double to) const
{
    return ParameterMapper::unmapCubicCentered(value, from, to);
}

QString KnobController::panToString(double value, double from, double to) const
{
    const double center = { (from + to) / 2.0 };
    const double range = { (to - from) / 2.0 };
    const double panVal = { range != 0 ? ((value - center) / range) * 100.0 : 0 };

    if (qFuzzyIsNull(panVal)) {
        return tr("Center");
    }

    const QString side = { panVal < 0 ? tr(" L") : tr(" R") };
    const QString sign = { panVal >= 0.05 ? "+" : (panVal <= -0.05 ? "-" : "") };
    return QString { "%1%2%%3" }.arg(sign).arg(std::abs(panVal), 0, 'f', 1).arg(side);
}

double KnobController::mapTime(double value, double from, double to) const
{
    return ParameterMapper::mapCubic(value, from, to);
}

double KnobController::unmapTime(double value, double from, double to) const
{
    return ParameterMapper::unmapCubic(value, from, to);
}

QString KnobController::timeToString(double value, const QString & suffix) const
{
    if (suffix == "s" || suffix == "ms") {
        double seconds = (suffix == "s") ? value : value / 1000.0;
        if (seconds < 0.000001) {
            return tr("0 ms");
        }
        if (seconds < 0.0001) {
            return QString { "%1 μs" }.arg(std::round(seconds * 1000000.0));
        }
        if (seconds < 1.0) {
            const double ms = seconds * 1000.0;
            return QString { "%1 ms" }.arg(ms, 0, 'f', 1);
        }
        return QString { "%1 s" }.arg(seconds, 0, 'f', 1);
    }
    return QString { "%1 %2" }.arg(value, 0, 'f', 1).arg(suffix);
}

double KnobController::mapExponential(double value, double min, double max) const
{
    return ParameterMapper::mapExponential(value, min, max);
}

double KnobController::unmapExponential(double value, double min, double max) const
{
    return ParameterMapper::unmapExponential(value, min, max);
}

QString KnobController::percentageToString(double value, double from, double to) const
{
    const double range = to - from;
    const double pct = { range != 0 ? ((value - from) / range) * 100.0 : 0 };
    return QString { "%1%" }.arg(pct, 0, 'f', 1);
}

QString KnobController::decibelToString(double value, double from, double to) const
{
    double db;
    if (from == 0 && to == Constants::uiInternalScaling()) {
        // Legacy: value is 0..1000, map to -30..30 dB
        db = (value / Constants::uiInternalScaling() - 0.5) * 60.0;
    } else {
        // Generic case: value is already in dB
        db = value;
    }
    const QString sign = { db >= 0.05 ? "+" : (db <= -0.05 ? "-" : "") };
    return QString { "%1%2 dB" }.arg(sign).arg(std::abs(db), 0, 'f', 1);
}

QString KnobController::decibelMultiplierToString(double multiplier) const
{
    if (multiplier <= 0)
        return "-inf dB";
    const double db = 20.0 * std::log10(multiplier);
    const QString sign = { db >= 0.05 ? "+" : (db <= -0.05 ? "-" : "") };
    return QString { "%1%2 dB" }.arg(sign).arg(std::abs(db), 0, 'f', 1);
}

QString KnobController::valueToString(double value, const QString & suffix, double from, double to, bool isInteger) const
{
    if (suffix == "%") {
        return percentageToString(value, from, to);
    }
    if (suffix == "dB") {
        return decibelToString(value, from, to);
    }
    if (suffix == "Hz") {
        return QString::number(static_cast<int>(std::round(value))) + "Hz";
    }
    if (suffix == "s" || suffix == "ms") {
        return timeToString(value, suffix);
    }
    return QString::number(isInteger ? std::round(value) : value, 'f', isInteger ? 0 : 2) + suffix;
}

QString KnobController::hertzToString(double hz) const
{
    // Two significant decimals wherever they still mean something: an LFO at a twentieth of a
    // hertz read to one decimal is 0.1 Hz, twice what it is
    if (hz < 10.0) {
        return QString { "%1 Hz" }.arg(hz, 0, 'f', 2);
    }
    if (hz < 100.0) {
        return QString { "%1 Hz" }.arg(hz, 0, 'f', 1);
    }
    if (hz < 1000.0) {
        return QString { "%1 Hz" }.arg(std::round(hz));
    }
    return QString { "%1 kHz" }.arg(hz / 1000.0, 0, 'f', hz < 10000.0 ? 2 : 1);
}

QString KnobController::frequencyToString(double linearValue, double mappedValue, bool forceHz) const
{
    if (!forceHz && linearValue >= Constants::uiInternalScaling() - 0.1) {
        return tr("Bypass");
    }
    if (mappedValue < 1000.0) {
        return QString { "%1 Hz" }.arg(std::round(mappedValue));
    }
    return QString { "%1 kHz" }.arg(mappedValue / 1000.0, 0, 'f', 1);
}

int KnobController::syncIndex(double value) const
{
    const double internalVal = value / Constants::uiInternalScaling();
    int bestIdx = 0;
    double minDiff = 10.0;
    for (size_t i = 0; i < syncDivisions.size(); ++i) {
        double diff = std::abs(syncDivisions[i] - internalVal);
        if (diff < minDiff) {
            minDiff = diff;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

double KnobController::syncValue(int index) const
{
    if (index < 0 || index >= static_cast<int>(syncDivisions.size()))
        return 0;
    return syncDivisions[static_cast<size_t>(index)] * Constants::uiInternalScaling();
}

QString KnobController::syncLabel(int index) const
{
    if (index < 0 || index >= static_cast<int>(syncLabels.size()))
        return "";
    return syncLabels[static_cast<size_t>(index)];
}

int KnobController::syncCount() const
{
    return static_cast<int>(syncDivisions.size());
}

double KnobController::stepDragValue(double currentValue, double deltaPx, double travelPx, double from, double to, double factor) const
{
    const double lo { std::min(from, to) };
    const double hi { std::max(from, to) };
    if (travelPx <= 0.0) {
        return std::clamp(currentValue, lo, hi);
    }
    const double delta { (deltaPx / travelPx) * (to - from) * factor };
    return std::clamp(currentValue + delta, lo, hi);
}

double KnobController::positionToValue(double posPx, double paddingPx, double handleExtentPx, double availableExtentPx, double from, double to, bool inverted) const
{
    const double travel { availableExtentPx - handleExtentPx };
    const double lo { std::min(from, to) };
    const double hi { std::max(from, to) };
    if (travel <= 0.0) {
        return from;
    }
    const double rawPos { (posPx - paddingPx - handleExtentPx * 0.5) / travel };
    const double normalized { std::clamp(inverted ? 1.0 - rawPos : rawPos, 0.0, 1.0) };
    return std::clamp(from + normalized * (to - from), lo, hi);
}

} // namespace noteahead
