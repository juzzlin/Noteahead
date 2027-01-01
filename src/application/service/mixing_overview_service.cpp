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

#include "mixing_overview_service.hpp"

#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/plugin_type_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/parameter_mapper.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/devices/modulation_source.hpp"
#include "../../domain/dsp/svf_filter.hpp"
#include "../../domain/dsp/synth_d_voice.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/effects/master_calibration.hpp"
#include "../../domain/tracker/parameter.hpp"
#include "../../domain/tracker/parameter_automation.hpp"
#include "../../domain/tracker/render_settings.hpp"
#include "../../domain/tracker/song.hpp"
#include "automation_service.hpp"
#include "device_service.hpp"
#include "editor_service.hpp"
#include "mix_advice_formatter.hpp"
#include "mixer_service.hpp"
#include "side_chain_service.hpp"
#include "song_overview_builder.hpp"

#include <QCoreApplication>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>

namespace noteahead {

namespace {

using Category = MixingOverviewService::Category;
using Severity = MixingOverviewService::Severity;
using Target = MixingOverviewService::Target;
using TargetKind = MixingOverviewService::TargetKind;
using Finding = MixingOverviewService::Finding;
using Report = MixingOverviewService::Report;
using TrackRow = MixingOverviewService::TrackRow;

double linearToDbClamped(double linear)
{
    if (linear <= 1.0e-5) {
        return -96.0;
    }
    return 20.0 * std::log10(linear);
}

std::optional<double> paramRealValue(const Effect & effect, const QString & key)
{
    if (const auto p { effect.parameter(key.toStdString()) }; p) {
        const double scale { static_cast<double>(std::max(1, p->get().xmlScale())) };
        return static_cast<double>(p->get().xmlValue()) / scale;
    }
    return std::nullopt;
}

bool paramBool(const Effect & effect, const QString & key, bool fallback = false)
{
    if (const auto p { effect.parameter(key.toStdString()) }; p) {
        return p->get().value() >= 0.5f;
    }
    return fallback;
}

int paramInt(const Effect & effect, const QString & key, int fallback = 0)
{
    if (const auto p { effect.parameter(key.toStdString()) }; p) {
        return static_cast<int>(std::lround(p->get().value()));
    }
    return fallback;
}

double paramNormalized(const Effect & effect, const QString & key, double fallback = 0.0)
{
    if (const auto p { effect.parameter(key.toStdString()) }; p) {
        return static_cast<double>(p->get().value());
    }
    return fallback;
}

bool isKickDeviceType(const QString & typeName)
{
    return typeName == Constants::kick808DeviceName()
      || typeName == Constants::kick909DeviceName()
      || typeName == Constants::kickSynthDeviceName()
      || typeName == Constants::kickSynthEdmDeviceName()
      || typeName == Constants::kickSynthFmDeviceName();
}

bool isBassDeviceType(const QString & typeName)
{
    return typeName == Constants::bassSynthDeviceName()
      || typeName == Constants::bassSynthTdDeviceName()
      || typeName == Constants::bassSynthTdV2DeviceName()
      || typeName == Constants::electricBassDeviceName();
}

bool isDrumKitDeviceType(const QString & typeName)
{
    return typeName == Constants::drumSynthDeviceName()
      || typeName == Constants::drumSynthV2DeviceName()
      || typeName == Constants::drumSynth808DeviceName()
      || typeName == Constants::drumSynth909DeviceName()
      || typeName == Constants::fmDrumsDeviceName();
}

bool isCompressorEffect(const QString & type)
{
    return type == Constants::RackEffectType::compressor()
      || type == Constants::RackEffectType::compressor2A()
      || type == Constants::RackEffectType::compressor76()
      || type == Constants::RackEffectType::compressorVca()
      || type == Constants::RackEffectType::multibandCompressor();
}

bool isLimiterEffect(const QString & type, const Effect & effect)
{
    if (type == Constants::RackEffectType::limiter() || type == Constants::RackEffectType::truePeakLimiter()) {
        return true;
    }
    if (type == Constants::RackEffectType::magicMaster()) {
        return paramBool(effect, Constants::NahdXml::xmlKeyLimiterEnabled(), true);
    }
    return false;
}

bool isPureMeterOrMonitor(const QString & type)
{
    return type == Constants::RackEffectType::lufsMeter()
      || type == Constants::RackEffectType::dbtpMeter()
      || type == Constants::RackEffectType::rta()
      || type == Constants::RackEffectType::phaseScope()
      || type == Constants::RackEffectType::stereoFieldMeter()
      || type == Constants::RackEffectType::monitor()
      || type == Constants::RackEffectType::reference();
}

QString magicMasterProfileName(int index)
{
    static constexpr std::array<const char *, 12> names {
        "EDM", "Club Bass", "Festival", "House Warm", "Techno Punch", "Trance Air",
        "Synthwave", "Flat Pink", "Pop / Vocal", "Acoustic / Ambient", "Hip-Hop / Trap", "Lo-Fi / Vintage"
    };
    if (index >= 0 && static_cast<size_t>(index) < names.size()) {
        return QString::fromLatin1(names[static_cast<size_t>(index)]);
    }
    return QString::number(index);
}

QString midiNoteName(int midi)
{
    static constexpr std::array<const char *, 12> noteNames {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    const int clamped { std::clamp(midi, 0, 127) };
    const int octave { clamped / 12 - 1 };
    return QString::fromLatin1(noteNames[static_cast<size_t>(clamped % 12)]) + QString::number(octave);
}

double midiToHz(int midi)
{
    return 440.0 * std::exp2((static_cast<double>(std::clamp(midi, 0, 127)) - 69.0) / 12.0);
}

struct LowEndBoostBand
{
    double freqHz { 80.0 };
    double gainDb { 0.0 };
    double q { 1.0 };
    bool isLowShelf { false };

    double gainAtHz(double evalHz) const
    {
        if (gainDb <= 0.0 || evalHz <= 0.0 || freqHz <= 0.0) {
            return 0.0;
        }
        const double ratio { evalHz / freqHz };
        if (isLowShelf) {
            if (ratio <= 1.0) {
                return gainDb;
            }
            const double exponent { 2.0 * std::max(0.3, q) };
            return gainDb / (1.0 + std::pow(ratio, exponent));
        }
        const double detune { (ratio - 1.0 / ratio) * std::max(0.2, q) };
        return gainDb / (1.0 + detune * detune);
    }
};

struct ChainEqAnalysis
{
    double hpfHz { 0.0 };
    bool hasLowMidScoop { false };
    double worstLowMidCutDb { 0.0 };
    bool hasLowEndBoost { false };
    double maxLowEndBoostDb { 0.0 };
    std::vector<LowEndBoostBand> lowEndBoostBands;
    bool hasHighBoost { false };
    bool hasAutoGainOnHpf { false };
    bool hasVintageHfRollOff { false };
    double insertMakeupDb { 0.0 };
    double heavyCutSumDb { 0.0 };
    double heavyBoostSumDb { 0.0 };
    int compressorCount { 0 };
    bool hasLimiterOrClipper { false };
    bool hasEnabledEqOrComp { false };
    bool hasActiveAutoDucker { false };
    double autoDuckerAmountDb { 0.0 };
    std::optional<int> autoDuckerSourceSlot;
    QStringList eqMoves;
    QString duckingSummary;
};

struct NoteSpan
{
    double startLine { 0.0 };
    double endLine { 0.0 };
    int midiPitch { 0 };
};

bool spansOverlap(const std::vector<NoteSpan> & a, const std::vector<NoteSpan> & b, double minWindowA, double minWindowB)
{
    if (a.empty() || b.empty()) {
        return false;
    }
    size_t i { 0 };
    size_t j { 0 };
    while (i < a.size() && j < b.size()) {
        const double aStart { a[i].startLine };
        const double aEnd { std::max(a[i].endLine, aStart + minWindowA) };
        const double bStart { b[j].startLine };
        const double bEnd { std::max(b[j].endLine, bStart + minWindowB) };
        if (aStart < bEnd && bStart < aEnd) {
            return true;
        }
        if (aEnd <= bStart) {
            i++;
        } else {
            j++;
        }
    }
    return false;
}

struct TimeSpan
{
    double start { 0.0 };
    double end { 0.0 };
};

constexpr double kTimeOverlapEpsilon { 1.0e-6 };

std::vector<TimeSpan> mergeTimeSpans(std::vector<TimeSpan> spans)
{
    std::vector<TimeSpan> merged;
    std::ranges::sort(spans, [](const TimeSpan & a, const TimeSpan & b) {
        if (a.start != b.start) {
            return a.start < b.start;
        }
        return a.end < b.end;
    });
    for (const auto & span : spans) {
        if (span.end <= span.start + kTimeOverlapEpsilon) {
            continue;
        }
        if (merged.empty() || span.start > merged.back().end + kTimeOverlapEpsilon) {
            merged.push_back(span);
        } else {
            merged.back().end = std::max(merged.back().end, span.end);
        }
    }
    return merged;
}

std::vector<TimeSpan> buildEffectiveSpans(const std::vector<NoteSpan> & notes, bool percussive, double linesPerBeat)
{
    if (notes.empty()) {
        return {};
    }
    // Percussive hits often lack explicit NoteOff in patterns, so cap their effective low-end body under half a beat
    // so an off-beat bassline doesn't falsely overlap an on-beat kick.
    const double maxPercussiveLines { std::max(0.5, 0.45 * linesPerBeat) };
    std::vector<TimeSpan> spans;
    spans.reserve(notes.size());
    for (const auto & note : notes) {
        const double endLine { percussive ? std::min(note.endLine, note.startLine + maxPercussiveLines) : note.endLine };
        if (endLine > note.startLine + kTimeOverlapEpsilon) {
            spans.push_back({ note.startLine, endLine });
        }
    }
    return mergeTimeSpans(std::move(spans));
}

bool timeSpansOverlap(const std::vector<TimeSpan> & a, const std::vector<TimeSpan> & b)
{
    if (a.empty() || b.empty()) {
        return false;
    }
    size_t i { 0 };
    size_t j { 0 };
    while (i < a.size() && j < b.size()) {
        if (a[i].start + kTimeOverlapEpsilon < b[j].end && b[j].start + kTimeOverlapEpsilon < a[i].end) {
            return true;
        }
        if (a[i].end <= b[j].start + kTimeOverlapEpsilon) {
            i++;
        } else {
            j++;
        }
    }
    return false;
}

struct TimedSource
{
    QString label;
    double weight { 0.0 };
    std::vector<TimeSpan> spans;
};

struct SimultaneousPeak
{
    QStringList names;
    double totalWeight { 0.0 };
};

SimultaneousPeak findPeakSimultaneousSources(const std::vector<TimedSource> & sources,
                                             const std::optional<std::pair<QString, double>> & masterSource)
{
    struct SweepEvent
    {
        double line { 0.0 };
        int delta { 0 };
        size_t sourceIndex { 0 };
    };

    std::vector<SweepEvent> events;
    for (size_t i = 0; i < sources.size(); i++) {
        for (const auto & span : sources[i].spans) {
            events.push_back({ span.start, 1, i });
            events.push_back({ span.end, -1, i });
        }
    }
    if (events.empty()) {
        return {};
    }

    std::ranges::sort(events, [](const SweepEvent & a, const SweepEvent & b) {
        if (a.line != b.line) {
            return a.line < b.line;
        }
        return a.delta < b.delta;
    });

    std::vector<bool> active(sources.size(), false);
    size_t activeCount { 0 };
    size_t bestCount { 0 };
    double bestWeight { -1.0 };
    std::vector<bool> bestActive;

    for (size_t i = 0; i < events.size(); i++) {
        const auto & ev { events[i] };
        if (ev.delta > 0 && !active[ev.sourceIndex]) {
            active[ev.sourceIndex] = true;
            activeCount++;
        } else if (ev.delta < 0 && active[ev.sourceIndex]) {
            active[ev.sourceIndex] = false;
            activeCount--;
        }

        const bool hasNonZeroInterval { i + 1 < events.size() && (events[i + 1].line - ev.line) > kTimeOverlapEpsilon };
        if (!hasNonZeroInterval || activeCount == 0) {
            continue;
        }

        const size_t totalCount { activeCount + (masterSource ? size_t { 1 } : size_t { 0 }) };
        double totalWeight { masterSource ? masterSource->second : 0.0 };
        for (size_t s = 0; s < sources.size(); s++) {
            if (active[s]) {
                totalWeight += sources[s].weight;
            }
        }
        if (totalCount > bestCount || (totalCount == bestCount && totalWeight > bestWeight)) {
            bestCount = totalCount;
            bestWeight = totalWeight;
            bestActive = active;
        }
    }

    SimultaneousPeak peak {};
    if (bestCount == 0) {
        return peak;
    }
    for (size_t s = 0; s < sources.size(); s++) {
        if (bestActive[s]) {
            peak.names << sources[s].label;
        }
    }
    if (masterSource) {
        peak.names << masterSource->first;
    }
    peak.totalWeight = bestWeight;
    return peak;
}

double lowEndBoostAtHz(const ChainEqAnalysis & chain, double hz)
{
    double total { 0.0 };
    for (const auto & band : chain.lowEndBoostBands) {
        total += band.gainAtHz(hz);
    }
    return total;
}

int countKickBassLowEndOverlaps(const std::vector<NoteSpan> & kickSpans,
                                const std::vector<NoteSpan> & bassSpans,
                                int bassOctaveShift,
                                double kickMinWindow,
                                double bassMinWindow,
                                std::optional<int> & lowestOverlapMidi)
{
    constexpr int maxBassOverlapMidi { 52 }; // E3 (~165 Hz) and below overlap kick fundamental/body
    if (kickSpans.empty() || bassSpans.empty()) {
        return 0;
    }
    int hits { 0 };
    size_t j { 0 };
    for (const auto & k : kickSpans) {
        const double kStart { k.startLine };
        const double kEnd { std::max(k.endLine, kStart + kickMinWindow) };
        while (j < bassSpans.size() && std::max(bassSpans[j].endLine, bassSpans[j].startLine + bassMinWindow) <= kStart) {
            j++;
        }
        bool matched { false };
        for (size_t bIdx = j; bIdx < bassSpans.size() && bassSpans[bIdx].startLine < kEnd; bIdx++) {
            const int effPitch { std::clamp(bassSpans[bIdx].midiPitch + bassOctaveShift, 0, 127) };
            if (effPitch <= maxBassOverlapMidi) {
                matched = true;
                if (!lowestOverlapMidi || effPitch < *lowestOverlapMidi) {
                    lowestOverlapMidi = effPitch;
                }
            }
        }
        if (matched) {
            hits++;
        }
    }
    return hits;
}

double eq32CentreFreq(size_t band)
{
    return 1000.0 * std::pow(2.0, (static_cast<double>(band) - 18.0) / 3.0);
}

void inspectEq8(const Effect & effect, ChainEqAnalysis & out)
{
    out.hasEnabledEqOrComp = true;
    const bool autoGain { paramBool(effect, Constants::NahdXml::xmlKeyAutoGain(), false) };
    double maxHpfFound { 0.0 };
    double netBellShelfBoost { 0.0 };

    for (size_t b = 0; b < 8; b++) {
        const auto type { static_cast<SvfFilter::Type>(paramInt(effect, Constants::NahdXml::xmlKeyBandType(b), 0)) };
        if (type == SvfFilter::Type::Bypass) {
            continue;
        }
        const double hz { ParameterMapper::mapLogFrequency(paramNormalized(effect, Constants::NahdXml::xmlKeyBandFreq(b), 0.5), 20.0, 20000.0) };
        const double db { paramRealValue(effect, Constants::NahdXml::xmlKeyBandGain(b)).value_or(0.0) };

        if (type == SvfFilter::Type::LowCut) {
            out.hpfHz = std::max(out.hpfHz, hz);
            maxHpfFound = std::max(maxHpfFound, hz);
            out.eqMoves << QString { "HPF %1 Hz" }.arg(std::lround(hz));
        } else if (type == SvfFilter::Type::Bell || type == SvfFilter::Type::LowShelf || type == SvfFilter::Type::HighShelf) {
            if (std::abs(db) >= 0.4) {
                netBellShelfBoost += db;
                out.eqMoves << QString { "%1%2 dB @ %3 Hz" }.arg(db > 0 ? "+" : "").arg(db, 0, 'f', 1).arg(std::lround(hz));
            }
            if (db < -6.0) {
                out.heavyCutSumDb += std::abs(db);
            } else if (db > 6.0) {
                out.heavyBoostSumDb += db;
            }
            if (hz >= 150.0 && hz <= 450.0 && db <= -2.0) {
                out.hasLowMidScoop = true;
                out.worstLowMidCutDb = std::min(out.worstLowMidCutDb, db);
            }
            if (hz >= 40.0 && hz <= 120.0 && db >= 1.0) {
                out.hasLowEndBoost = true;
                out.maxLowEndBoostDb = std::max(out.maxLowEndBoostDb, db);
            }
            if ((type == SvfFilter::Type::Bell || type == SvfFilter::Type::LowShelf) && hz >= 30.0 && hz <= 130.0 && db >= 1.0) {
                const double q { ParameterMapper::mapExponential(paramNormalized(effect, Constants::NahdXml::xmlKeyBandQ(b), 0.5753), 0.1, 10.0) };
                out.lowEndBoostBands.push_back({ hz, db, q, type == SvfFilter::Type::LowShelf });
            }
            if (hz >= 4000.0 && db >= 1.5) {
                out.hasHighBoost = true;
            }
        }
    }

    if (const auto gainDb { paramRealValue(effect, Constants::NahdXml::xmlKeyGain()) }; gainDb && std::abs(*gainDb) >= 0.1) {
        out.insertMakeupDb += *gainDb;
    }
    if (autoGain && maxHpfFound >= 120.0 && netBellShelfBoost <= 0.5) {
        out.hasAutoGainOnHpf = true;
    }
}

void inspectEq32(const Effect & effect, ChainEqAnalysis & out)
{
    out.hasEnabledEqOrComp = true;
    double lowMidCutPeak { 0.0 };
    double lowEndBoostPeak { 0.0 };

    for (size_t b = 0; b < 32; b++) {
        const double db { paramRealValue(effect, Constants::NahdXml::xmlKeyBandGain(b)).value_or(0.0) };
        const double hz { eq32CentreFreq(b) };
        if (hz >= 150.0 && hz <= 450.0 && db <= -2.0) {
            lowMidCutPeak = std::min(lowMidCutPeak, db);
        }
        if (hz >= 40.0 && hz <= 120.0 && db >= 1.0) {
            lowEndBoostPeak = std::max(lowEndBoostPeak, db);
        }
        if (hz >= 30.0 && hz <= 130.0 && db >= 1.0) {
            out.lowEndBoostBands.push_back({ hz, db, 4.3, false });
        }
        if (hz >= 4000.0 && db >= 1.5) {
            out.hasHighBoost = true;
        }
    }
    if (lowMidCutPeak <= -2.0) {
        out.hasLowMidScoop = true;
        out.worstLowMidCutDb = std::min(out.worstLowMidCutDb, lowMidCutPeak);
        out.eqMoves << QString { "EQ32 %1 dB low-mid" }.arg(lowMidCutPeak, 0, 'f', 1);
    }
    if (lowEndBoostPeak >= 1.0) {
        out.hasLowEndBoost = true;
        out.maxLowEndBoostDb = std::max(out.maxLowEndBoostDb, lowEndBoostPeak);
        out.eqMoves << QString { "EQ32 +%1 dB bass" }.arg(lowEndBoostPeak, 0, 'f', 1);
    }
    if (const auto gainDb { paramRealValue(effect, Constants::NahdXml::xmlKeyGain()) }; gainDb) {
        out.insertMakeupDb += *gainDb;
    }
}

void inspectAirBandEq(const Effect & effect, ChainEqAnalysis & out)
{
    out.hasEnabledEqOrComp = true;
    // Band 1 = 40 Hz, Band 2 = 160 Hz; normalized 0.5 is 0 dB, -5..+5 panel units
    const double b1Pos { (paramNormalized(effect, Constants::NahdXml::xmlKeyBandGain(1), 0.5) - 0.5) * 2.0 };
    const double b2Pos { (paramNormalized(effect, Constants::NahdXml::xmlKeyBandGain(2), 0.5) - 0.5) * 2.0 };
    if (b1Pos >= 0.1) {
        const double approxDb { b1Pos * 15.0 };
        if (approxDb >= 1.0) {
            out.hasLowEndBoost = true;
            out.maxLowEndBoostDb = std::max(out.maxLowEndBoostDb, approxDb);
            out.lowEndBoostBands.push_back({ 40.0, approxDb, 0.7, true });
            out.eqMoves << QString { "Air40 +%1 dB" }.arg(approxDb, 0, 'f', 1);
        }
    }
    if (b2Pos <= -0.45) {
        const double approxDb { b2Pos * 4.5 };
        out.hasLowMidScoop = true;
        out.worstLowMidCutDb = std::min(out.worstLowMidCutDb, approxDb);
        out.eqMoves << QString { "Air160 %1 dB" }.arg(approxDb, 0, 'f', 1);
    }
    if (paramNormalized(effect, Constants::NahdXml::xmlKeyAirGain(), 0.0) > 0.1) {
        out.hasHighBoost = true;
    }
    if (const auto gainDb { paramRealValue(effect, Constants::NahdXml::xmlKeyGain()) }; gainDb) {
        out.insertMakeupDb += *gainDb;
    }
}

void inspectAnalogBus(const Effect & effect, ChainEqAnalysis & out)
{
    const int lowCutMode { paramInt(effect, Constants::NahdXml::xmlKeyLowCutMode(), 0) };
    if (lowCutMode == 1) {
        out.hpfHz = std::max(out.hpfHz, 25.0);
        out.eqMoves << "Bus HPF 25 Hz";
    } else if (lowCutMode == 2) {
        out.hpfHz = std::max(out.hpfHz, 50.0);
        out.eqMoves << "Bus HPF 50 Hz";
    }
    if (paramBool(effect, Constants::NahdXml::xmlKeyVintage(), false)) {
        out.hasVintageHfRollOff = true;
    }
    if (paramBool(effect, Constants::NahdXml::xmlKeyEqEnabled(), true)) {
        const double lowDb { paramRealValue(effect, Constants::NahdXml::xmlKeyLowGain()).value_or(0.0) };
        const double highDb { paramRealValue(effect, Constants::NahdXml::xmlKeyHighGain()).value_or(0.0) };
        const double airDb { paramRealValue(effect, Constants::NahdXml::xmlKeyAirGain()).value_or(0.0) };
        if (lowDb >= 1.0) {
            out.hasLowEndBoost = true;
            out.maxLowEndBoostDb = std::max(out.maxLowEndBoostDb, lowDb);
            out.lowEndBoostBands.push_back({ 80.0, lowDb, 0.7, true });
            out.eqMoves << QString { "Bus Low +%1 dB" }.arg(lowDb, 0, 'f', 1);
        }
        if (highDb >= 1.5 || airDb >= 1.5) {
            out.hasHighBoost = true;
        }
    }
    if (const auto gainDb { paramRealValue(effect, Constants::NahdXml::xmlKeyGain()) }; gainDb) {
        out.insertMakeupDb += *gainDb;
    }
}

void inspectMagicMaster(const Effect & effect, ChainEqAnalysis & out)
{
    if (paramBool(effect, Constants::NahdXml::xmlKeyEqEnabled(), true)) {
        const double lowDb { paramRealValue(effect, Constants::NahdXml::xmlKeyLowGain()).value_or(0.0) };
        // Tone Low is a Pultec contour: boosting >= +1 dB also attenuates ~220 Hz.
        if (lowDb >= 1.0) {
            out.hasLowEndBoost = true;
            out.maxLowEndBoostDb = std::max(out.maxLowEndBoostDb, lowDb);
            out.lowEndBoostBands.push_back({ 60.0, lowDb, 0.8, false });
            out.hasLowMidScoop = true;
            out.worstLowMidCutDb = std::min(out.worstLowMidCutDb, -lowDb * 0.55);
            out.eqMoves << QString { "MM Tone Low +%1 dB" }.arg(lowDb, 0, 'f', 1);
        }
        if (paramRealValue(effect, Constants::NahdXml::xmlKeyHighGain()).value_or(0.0) >= 1.5) {
            out.hasHighBoost = true;
        }
    }
}

ChainEqAnalysis inspectEffectRackChain(const EffectRack & rack)
{
    ChainEqAnalysis out;
    for (const auto & effect : rack.effects()) {
        if (!effect || !effect->enabled()) {
            continue;
        }
        const auto type { QString::fromStdString(effect->type()) };
        if (type == Constants::RackEffectType::eq8BandParametric()) {
            inspectEq8(*effect, out);
        } else if (type == Constants::RackEffectType::eq32BandGraphical()) {
            inspectEq32(*effect, out);
        } else if (type == Constants::RackEffectType::airBandEq()) {
            inspectAirBandEq(*effect, out);
        } else if (type == Constants::RackEffectType::simpleEq()) {
            out.hasEnabledEqOrComp = true;
            const double amount { paramNormalized(*effect, Constants::NahdXml::xmlKeyAmount(), 0.0) };
            if (amount * 3.0 >= 2.0) {
                out.hasLowMidScoop = true;
                out.worstLowMidCutDb = std::min(out.worstLowMidCutDb, -amount * 3.0);
            }
            if (amount * 6.0 >= 1.0) {
                out.hasLowEndBoost = true;
                out.maxLowEndBoostDb = std::max(out.maxLowEndBoostDb, amount * 6.0);
                out.lowEndBoostBands.push_back({ 80.0, amount * 6.0, 0.7, true });
            }
        } else if (type == Constants::RackEffectType::vintagePassiveEq()) {
            out.hasEnabledEqOrComp = true;
            const double lowBoost { paramRealValue(*effect, Constants::NahdXml::xmlKeyLowBoost()).value_or(0.0) };
            if (lowBoost >= 1.0) {
                out.hasLowEndBoost = true;
                out.maxLowEndBoostDb = std::max(out.maxLowEndBoostDb, lowBoost);
                out.lowEndBoostBands.push_back({ 60.0, lowBoost, 0.8, false });
            }
        } else if (type == Constants::RackEffectType::analogBus()) {
            inspectAnalogBus(*effect, out);
        } else if (type == Constants::RackEffectType::magicMaster()) {
            inspectMagicMaster(*effect, out);
        } else if (type == Constants::RackEffectType::autoDucker()) {
            out.hasActiveAutoDucker = true;
            out.autoDuckerAmountDb = paramRealValue(*effect, Constants::NahdXml::xmlKeyAmount()).value_or(-12.0);
            if (const auto src { effect->sidechainSourceDeviceIndex() }; src) {
                out.autoDuckerSourceSlot = static_cast<int>(*src);
                out.duckingSummary = QString { "Duck %1 dB <- Dev %2" }.arg(out.autoDuckerAmountDb, 0, 'f', 1).arg(*src + 1);
            } else {
                out.duckingSummary = QString { "Duck %1 dB (self)" }.arg(out.autoDuckerAmountDb, 0, 'f', 1);
            }
        }

        if (isCompressorEffect(type)) {
            out.hasEnabledEqOrComp = true;
            out.compressorCount++;
            if (const auto makeup { paramRealValue(*effect, Constants::NahdXml::xmlKeyMakeup()) }; makeup) {
                out.insertMakeupDb += *makeup;
            }
            if (const auto gain { paramRealValue(*effect, Constants::NahdXml::xmlKeyGain()) }; gain) {
                out.insertMakeupDb += *gain;
            }
        } else if (type == Constants::RackEffectType::gain()) {
            if (const auto gain { paramRealValue(*effect, Constants::NahdXml::xmlKeyGain()) }; gain) {
                out.insertMakeupDb += *gain;
            }
        } else if (type == Constants::RackEffectType::limiter() || type == Constants::RackEffectType::truePeakLimiter() || type == Constants::RackEffectType::clipper()) {
            out.hasLimiterOrClipper = true;
        }
    }
    return out;
}

double deviceSynthHpfHz(const Device & device)
{
    if (const auto p { device.parameter(Constants::NahdXml::xmlKeyHpfCutoff().toStdString()) }; p) {
        const double normalized { static_cast<double>(p->get().value()) };
        if (normalized > 0.01) {
            return ParameterMapper::mapLogFrequency(normalized, 20.0, 20000.0);
        }
    }
    return 0.0;
}

double deviceParamNormalized(const Device & device, const QString & key, double fallback = 0.0)
{
    if (const auto p { device.parameter(key.toStdString()) }; p) {
        return static_cast<double>(p->get().value());
    }
    return fallback;
}

bool deviceParamBool(const Device & device, const QString & key, bool fallback = false)
{
    if (const auto p { device.parameter(key.toStdString()) }; p) {
        return p->get().value() >= 0.5f;
    }
    return fallback;
}

double estimateSynthDPanSpreadSkewDb(const Device & device, double & panSpreadOut, double & vco1EffOut, double & vco2EffOut)
{
    namespace C = Constants::NahdXml;
    panSpreadOut = std::clamp(deviceParamNormalized(device, C::xmlKeyPanSpread(), 0.0), 0.0, 1.0);
    const double vco1 { deviceParamBool(device, C::xmlKeyVco1On(), false) ? deviceParamNormalized(device, C::xmlKeyVco1Level(), 0.0) : 0.0 };
    const double vco2 { deviceParamBool(device, C::xmlKeyVco2On(), false) ? deviceParamNormalized(device, C::xmlKeyVco2Level(), 0.0) : 0.0 };
    const double vco3 { deviceParamBool(device, C::xmlKeyVco3On(), false) ? deviceParamNormalized(device, C::xmlKeyVco3Level(), 0.0) : 0.0 };
    const double noise { deviceParamBool(device, C::xmlKeyNoiseOn(), false) ? deviceParamNormalized(device, C::xmlKeyNoiseLevel(), 0.0) : 0.0 };
    vco1EffOut = vco1;
    vco2EffOut = vco2;

    const auto panSpreadMode { static_cast<SynthDVoice::PanSpreadMode>(
      std::clamp(static_cast<int>(std::lround(deviceParamNormalized(device, C::xmlKeyPanSpreadMode(), static_cast<double>(SynthDVoice::PanSpreadMode::Oscillators)))), 0, 1)) };
    if (panSpreadOut <= 0.05 || panSpreadMode == SynthDVoice::PanSpreadMode::Alternating) {
        return 0.0;
    }

    // Mirrors SynthDVoice: VCO1 at -panSpread, VCO2 at +panSpread, VCO3 & Noise centered.
    const double far { 1.0 - panSpreadOut };
    const double leftPower { vco1 * vco1 + (vco2 * far) * (vco2 * far) + vco3 * vco3 + noise * noise };
    const double rightPower { (vco1 * far) * (vco1 * far) + vco2 * vco2 + vco3 * vco3 + noise * noise };
    if (leftPower + rightPower <= 1.0e-12) {
        return 0.0;
    }
    return std::clamp(10.0 * std::log10(std::max(leftPower, 1.0e-12) / std::max(rightPower, 1.0e-12)), -24.0, 24.0);
}

QString formatSectionTime(double seconds)
{
    const long totalSec { std::max(0L, std::lround(seconds)) };
    const long mins { totalSec / 60L };
    const long secs { totalSec % 60L };
    return QString { "%1:%2" }.arg(mins).arg(secs, 2, 10, QChar { '0' });
}

bool isEffectParameterValid(const Effect & effect, const std::string & key)
{
    const auto p { effect.parameter(key) };
    return p && p->get().type() == Parameter::Type::Continuous;
}

bool deviceSupportsMidiCc(const Device & device, uint8_t controller)
{
    if (controller >= 120) {
        return true;
    }
    return std::ranges::any_of(device.availableMidiCcControllers(), [controller](const auto & c) {
        return c.number == controller;
    });
}

QString formatListSummary(const std::vector<QString> & items, size_t maxShown = 6)
{
    QStringList shown;
    for (size_t i { 0 }; i < items.size() && i < maxShown; i++) {
        shown << items[i];
    }
    if (items.size() > maxShown) {
        return QString { "%1 +%2" }.arg(shown.join(", ")).arg(items.size() - maxShown);
    }
    return shown.join(", ");
}

QString formatPatternList(const std::set<size_t> & patterns)
{
    std::vector<QString> labels;
    labels.reserve(patterns.size());
    for (const size_t p : patterns) {
        labels.push_back(QString::number(p));
    }
    return formatListSummary(labels);
}

QString formatTrackList(const std::set<QString> & tracks)
{
    return formatListSummary(std::vector<QString> { tracks.begin(), tracks.end() });
}

QString formatTrackLabel(const EditorService * editorService, size_t track)
{
    if (editorService) {
        const auto name { editorService->trackName(track) };
        if (!name.isEmpty()) {
            return name;
        }
    }
    return QObject::tr("Track %1").arg(track);
}

QString formatParameterLabel(const std::string & parameter)
{
    return parameter.empty() ? MixingOverviewService::tr("(unnamed)") : QString::fromStdString(parameter);
}

std::optional<QString> validateAutomationTarget(const DeviceService & deviceService,
                                                const ParameterAutomation::Target & target,
                                                bool allowMidiOwner)
{
    using Owner = ParameterAutomation::Target::Owner;
    if (target.owner == Owner::Device) {
        const auto dev { deviceService.findDevice(target.ownerId) };
        if (!dev) {
            return QObject::tr("Target device no longer exists (removed or replaced).");
        }
        if (!dev->hasAutomatableParameter(target.parameter)) {
            return QObject::tr("Parameter \"%1\" does not exist on %2 (%3).")
              .arg(QString::fromStdString(target.parameter), QString::fromStdString(dev->name()), QString::fromStdString(dev->typeName()));
        }
        return std::nullopt;
    }
    if (target.owner == Owner::Effect) {
        const auto eff { deviceService.findEffect(target.ownerId) };
        if (!eff) {
            return QObject::tr("Target effect no longer exists (removed or its device was replaced).");
        }
        if (!isEffectParameterValid(*eff, target.parameter)) {
            return QObject::tr("Parameter \"%1\" does not exist on effect %2.")
              .arg(QString::fromStdString(target.parameter), QString::fromStdString(eff->type()));
        }
        return std::nullopt;
    }
    if (!allowMidiOwner) {
        return QObject::tr("Parameter automation has an invalid MIDI owner target.");
    }
    const auto addr { target.midiAddress() };
    if (!addr) {
        return QObject::tr("MIDI modulation target \"%1\" is malformed.").arg(QString::fromStdString(target.parameter));
    }
    const auto port { QString::fromStdString(target.ownerId) };
    if (deviceService.isInternalDevice(port)) {
        const auto dev { deviceService.device(target.ownerId) };
        if (!dev) {
            return QObject::tr("Target internal device \"%1\" is no longer loaded.").arg(port);
        }
        if (addr->message == ParameterAutomation::Target::MidiMessage::Cc && !deviceSupportsMidiCc(*dev, addr->controller)) {
            return QObject::tr("Device %1 (%2) does not handle MIDI CC %3.")
              .arg(port, QString::fromStdString(dev->typeName()))
              .arg(addr->controller);
        }
    }
    return std::nullopt;
}

Target makeTarget(TargetKind kind, const QString & label, int deviceSlot = -1, int effectSlot = -1)
{
    return { kind, deviceSlot, effectSlot, label };
}

struct PortUsage
{
    int totalNotes { 0 };
    std::optional<int> lowestMidi;
    std::set<size_t> trackIndices;
    bool anyUnmutedTrack { false };
    bool hasNonDrumTrack { false };
    std::vector<NoteSpan> activeNotes;
};

struct DeviceAudit
{
    int slot { -1 };
    std::shared_ptr<Device> device;
    bool isSubMixer { false };
    int ownerSubMixer { -1 };
    bool muted { false };
    QString label;
    QString typeName;
    QString trackNames;
    double faderDb { 0.0 };
    double gainDb { 0.0 };
    double effectiveHpfHz { 0.0 };
    bool isKick { false };
    bool isBass { false };
    bool isDrumKit { false };
    ChainEqAnalysis chain;
    PortUsage usage;

    Target target(int effectSlot = -1) const
    {
        return { isSubMixer ? TargetKind::SubMixer : TargetKind::Device, slot, effectSlot, label };
    }

    bool isPercussive() const
    {
        return isKick || isDrumKit || typeName == Constants::snareSynthDeviceName()
          || typeName == Constants::stereoPercussionsDeviceName()
          || (!usage.trackIndices.empty() && !usage.hasNonDrumTrack);
    }
};

//! Low-end boosts that hit the same frequency at the same time
struct LowEndStack
{
    double hz { 0.0 };
    int slot { -1 };
    double db { 0.0 };
    QStringList stages {};

    void addStage(const QString & label, const ChainEqAnalysis & chain)
    {
        if (const double boostDb { lowEndBoostAtHz(chain, hz) }; boostDb >= 1.0) {
            db += boostDb;
            stages << QString { "%1 (+%2 dB)" }.arg(label).arg(boostDb, 0, 'f', 1);
        }
    }

    void replaceIfWorse(LowEndStack other)
    {
        if (other.stages.size() >= 2 && other.db >= 4.0 && other.db > db) {
            *this = std::move(other);
        }
    }
};

constexpr std::array<double, 8> lowEndEvalFreqs { 40.0, 48.0, 55.0, 63.0, 72.0, 82.0, 95.0, 110.0 };

struct MasterLimiters
{
    std::optional<size_t> firstLimiterSlot;
    QString firstLimiterName;
    int standaloneLimiterCount { 0 };
    bool magicMasterLimiterActive { false };
    QStringList postLimiterNames;
    std::optional<size_t> firstPostLimiterSlot;
};

//! Automations that lack the same target
struct OrphanGroup
{
    QString reason;
    int count { 0 };
    std::set<size_t> patterns;
    std::set<QString> tracks;

    void add(const QString & newReason, size_t pattern)
    {
        reason = newReason;
        count++;
        patterns.insert(pattern);
    }
};

//! One run of the audit: collects the song and its devices, then applies the rules to them
class MixingAudit
{
    Q_DECLARE_TR_FUNCTIONS(noteahead::MixingOverviewService)

public:
    MixingAudit(DeviceService & deviceService, const EditorService * editorService, const MixerService * mixerService,
                const SideChainService * sideChainService, const AutomationService * automationService, const MixAudioScanResult * audioScan);

    Report run();

private:
    void collectSongPortUsage();
    void collectDeviceAudits();
    std::vector<TimeSpan> auditActiveSpans(const DeviceAudit & audit, bool excludeDrums) const;
    const DeviceAudit * ownerOf(const DeviceAudit & a) const;
    std::vector<int> membersOf(const DeviceAudit & a) const;
    bool isSlotHealthy(int slot) const;
    bool scanClears(std::initializer_list<MixAdvisor::Topic> topics, MixAdvisor::Direction direction) const;
    void addFinding(Finding f);
    void addMeasuredFinding(Finding f);
    void auditDevices();
    void auditGainStaging(const DeviceAudit & a);
    void auditEq(const DeviceAudit & a);
    void auditInsertEffects(const DeviceAudit & a);
    void auditDucking(const DeviceAudit & a);
    void auditRouting(const DeviceAudit & a);
    void auditSynthDPanSpread(const DeviceAudit & a);
    void auditPianoPanSpread(const DeviceAudit & a);
    void auditLowMidScoops();
    bool hasAnyDucking(const DeviceAudit & ba) const;
    bool isBassDuckedByKick(const DeviceAudit & ba, const DeviceAudit & ka) const;
    void findSerialLowEndStack(LowEndStack & worst) const;
    void findParallelLowEndStack(LowEndStack & worst) const;
    void auditLowEndStacks();
    void auditMissingHpf();
    void auditPitchPileup();
    void auditKickBassDucking();
    void auditCompressorStacking();
    void auditDeviceSolo();
    void auditSendSolo();
    void auditMasterRack();
    void auditMasterLimiters(const MasterLimiters & limiters);
    void auditRenderSettings();
    QString withUnusedPatternNote(QString detail, const std::set<size_t> & patterns) const;
    std::optional<QString> missingInstrumentReason(size_t track) const;
    void auditParameterAutomations();
    void auditMidiCcAutomations();
    void auditPitchBendAutomations();
    void auditModulationSources();
    void auditMeasuredBalance();
    void auditMeasuredStereo();
    void auditMeasuredLrBalance();
    void auditMeasuredLoudness();
    void auditMeasuredDevicePeaks();
    void sortFindings();
    TrackRow trackRow(const DeviceAudit & a) const;

    DeviceService * m_deviceService;
    const EditorService * m_editorService;
    const MixerService * m_mixerService;
    const SideChainService * m_sideChainService;
    const AutomationService * m_automationService;
    const MixAudioScanResult * m_audioScan; //!< Null without a valid scan
    std::shared_ptr<Song> m_song;
    ChainEqAnalysis m_masterChain;
    Report m_report;

    std::map<QString, PortUsage> m_portUsage;
    std::map<int, int> m_highRegisterPitchCounts;
    std::map<int, std::set<QString>> m_highRegisterPitchTracks;
    int m_totalHighRegisterHits { 0 };
    int m_totalSongNotes { 0 };
    double m_linesPerBeat { 4.0 };
    std::set<size_t> m_activePatterns;

    std::map<int, DeviceAudit> m_auditsBySlot;
    std::vector<int> m_orderedSlots;
    std::map<int, std::vector<int>> m_subMixerMemberSlots;
    std::map<int, MixAudioScanResult::DevicePeak> m_peaksBySlot;

    std::vector<TimedSource> m_lowMidScoopSources;
    QStringList m_activeLowMidScoopNames;
    std::vector<int> m_lowEndBoostSlots;
    std::map<int, std::vector<TimeSpan>> m_lowEndBoostSpans;
    QStringList m_activeLowEndBoostNames;
    QStringList m_simultaneousLowEndBoostNames;
    QStringList m_missingHpfNames;
    QStringList m_activeLrImbalanceNames;
    int m_firstMissingHpfSlot { -1 };

    std::vector<int> m_activeKickSlots;
    std::vector<int> m_activeBassSlots;
    std::set<int> m_sidechainTargetsInUse;
    double m_noteOverlapWindow { 2.0 };
};

MixingAudit::MixingAudit(DeviceService & deviceService, const EditorService * editorService, const MixerService * mixerService,
                         const SideChainService * sideChainService, const AutomationService * automationService, const MixAudioScanResult * audioScan)
  : m_deviceService { &deviceService }
  , m_editorService { editorService }
  , m_mixerService { mixerService }
  , m_sideChainService { sideChainService }
  , m_automationService { automationService }
  , m_audioScan { audioScan && audioScan->isValid ? audioScan : nullptr }
  , m_song { editorService ? editorService->song() : nullptr }
  , m_masterChain { inspectEffectRackChain(deviceService.insertEffectRack()) }
{
}

Report MixingAudit::run()
{
    collectSongPortUsage();
    collectDeviceAudits();
    auditDevices();

    auditLowMidScoops();
    auditLowEndStacks();
    auditMissingHpf();
    auditPitchPileup();
    auditKickBassDucking();
    auditCompressorStacking();
    auditDeviceSolo();
    auditSendSolo();

    auditMasterRack();
    auditRenderSettings();

    if (m_automationService) {
        auditParameterAutomations();
        if (m_editorService) {
            auditMidiCcAutomations();
            auditPitchBendAutomations();
        }
    }
    auditModulationSources();

    if (m_audioScan) {
        m_report.audioScan = *m_audioScan;
        auditMeasuredBalance();
        auditMeasuredStereo();
        auditMeasuredLrBalance();
        auditMeasuredLoudness();
        auditMeasuredDevicePeaks();
    }

    // Rows count the findings, so they come last
    sortFindings();
    for (const int slot : m_orderedSlots) {
        m_report.tracks.push_back(trackRow(m_auditsBySlot.at(slot)));
    }
    return std::move(m_report);
}

void MixingAudit::collectSongPortUsage()
{
    if (!m_song) {
        return;
    }

    const auto overview { SongOverview::build(*m_song) };
    m_linesPerBeat = static_cast<double>(std::max<size_t>(1, overview.linesPerBeat));
    for (const auto & tr : overview.tracks) {
        const auto port { m_editorService->instrumentPortName(tr.index) };
        const bool muted { m_mixerService ? m_mixerService->isTrackMuted(tr.index) : false };
        const auto inst { m_song->instrument(tr.index) };
        const bool isDrum { inst && inst->settings().drumTrack };
        if (!port.isEmpty()) {
            auto & pu { m_portUsage[port] };
            pu.trackIndices.insert(tr.index);
            if (!muted) {
                pu.anyUnmutedTrack = true;
            }
            if (!isDrum) {
                pu.hasNonDrumTrack = true;
            }
        }
        if (const auto audioPort { m_editorService->audioPortName(tr.index) }; !audioPort.isEmpty() && audioPort != port) {
            auto & pu { m_portUsage[audioPort] };
            pu.trackIndices.insert(tr.index);
            pu.anyUnmutedTrack |= !muted;
            pu.hasNonDrumTrack = true;
        }
    }
    for (const auto & row : overview.rows) {
        if (row.skipped) {
            continue;
        }
        m_activePatterns.insert(row.pattern);
        const auto patIt { overview.patterns.find(row.pattern) };
        if (patIt == overview.patterns.end()) {
            continue;
        }
        for (const auto & note : patIt->second.notes) {
            const bool trackMuted {
                (m_mixerService && (m_mixerService->isTrackMuted(note.track) || m_mixerService->isColumnMuted(note.track, note.column)))
                || row.isSilenced(note.track, note.column)
            };
            m_totalSongNotes++;
            const auto port { m_editorService->instrumentPortName(note.track) };
            if (!port.isEmpty()) {
                auto & pu { m_portUsage[port] };
                pu.totalNotes++;
                if (!pu.lowestMidi || static_cast<int>(note.pitch) < *pu.lowestMidi) {
                    pu.lowestMidi = static_cast<int>(note.pitch);
                }
                if (!trackMuted) {
                    const double absStart { static_cast<double>(row.startLine) + note.startLine };
                    const double absEnd { absStart + std::max(0.5, note.lengthLines) };
                    pu.activeNotes.push_back({ absStart, absEnd, static_cast<int>(note.pitch) });
                }
            }
            if (!trackMuted && note.pitch >= 60) {
                const auto inst { m_song->instrument(note.track) };
                if (!(inst && inst->settings().drumTrack)) {
                    m_highRegisterPitchCounts[note.pitch]++;
                    m_highRegisterPitchTracks[note.pitch].insert(m_editorService->trackName(note.track));
                    m_totalHighRegisterHits++;
                }
            }
        }
    }
    for (auto & [port, pu] : m_portUsage) {
        std::ranges::sort(pu.activeNotes, [](const NoteSpan & a, const NoteSpan & b) {
            return a.startLine < b.startLine;
        });
    }
}

void MixingAudit::collectDeviceAudits()
{
    const int slotCount = static_cast<int>(Constants::deviceRackSize());

    for (int pos = 0; pos < slotCount; pos++) {
        const int slot { static_cast<int>(m_deviceService->slotAt(static_cast<size_t>(pos))) };
        const auto device { m_deviceService->device(static_cast<size_t>(slot)) };
        if (!device || !device->producesAudio()) {
            continue;
        }
        DeviceAudit audit {};
        audit.slot = slot;
        audit.device = device;
        audit.isSubMixer = !m_deviceService->subMixerMembers(slot).isEmpty();
        audit.ownerSubMixer = m_deviceService->subMixerOwningSlot(slot);
        audit.typeName = QString::fromStdString(device->typeName());
        const auto devName { QString::fromStdString(device->name()) };
        if (auto it { m_portUsage.find(devName) }; it != m_portUsage.end()) {
            audit.usage = it->second;
            QStringList names;
            for (const size_t ti : audit.usage.trackIndices) {
                names << m_editorService->trackName(ti);
            }
            audit.trackNames = names.join(", ");
        }
        audit.label = audit.trackNames.isEmpty() ? devName : QString { "%1 (%2)" }.arg(audit.trackNames, audit.typeName);
        audit.muted = device->muted() || m_deviceService->isDeviceSoloSilenced(static_cast<size_t>(slot)) || (!audit.isSubMixer && !audit.usage.trackIndices.empty() && !audit.usage.anyUnmutedTrack);
        audit.faderDb = linearToDbClamped(device->faderGain());
        audit.gainDb = linearToDbClamped(static_cast<double>(device->linearGain()));
        audit.chain = inspectEffectRackChain(device->insertEffectRack());
        audit.effectiveHpfHz = std::max(audit.chain.hpfHz, deviceSynthHpfHz(*device));
        audit.isKick = isKickDeviceType(audit.typeName);
        audit.isBass = isBassDeviceType(audit.typeName);
        audit.isDrumKit = isDrumKitDeviceType(audit.typeName);

        m_orderedSlots.push_back(slot);
        m_auditsBySlot.emplace(slot, std::move(audit));
    }

    // Track SubMixer member flags for downstream checks
    for (const int slot : m_orderedSlots) {
        const auto & a { m_auditsBySlot.at(slot) };
        if (a.ownerSubMixer >= 0) {
            m_subMixerMemberSlots[a.ownerSubMixer].push_back(slot);
        }
    }

    m_noteOverlapWindow = std::max(1.0, 0.5 * m_linesPerBeat);
    if (m_audioScan) {
        for (const auto & dp : m_audioScan->devicePeaks) {
            m_peaksBySlot[dp.slot] = dp;
        }
    }
}

std::vector<TimeSpan> MixingAudit::auditActiveSpans(const DeviceAudit & audit, bool excludeDrums) const
{
    if (!audit.isSubMixer) {
        return buildEffectiveSpans(audit.usage.activeNotes, audit.isPercussive(), m_linesPerBeat);
    }
    std::vector<TimeSpan> combined;
    for (const int ms : membersOf(audit)) {
        const auto & member { m_auditsBySlot.at(ms) };
        if (member.muted || (excludeDrums && (member.isKick || member.isDrumKit || member.typeName == Constants::snareSynthDeviceName()))) {
            continue;
        }
        const auto memberSpans { buildEffectiveSpans(member.usage.activeNotes, member.isPercussive(), m_linesPerBeat) };
        combined.insert(combined.end(), memberSpans.begin(), memberSpans.end());
    }
    return mergeTimeSpans(std::move(combined));
}

const DeviceAudit * MixingAudit::ownerOf(const DeviceAudit & a) const
{
    const auto it { m_auditsBySlot.find(a.ownerSubMixer) };
    return it != m_auditsBySlot.end() ? &it->second : nullptr;
}

std::vector<int> MixingAudit::membersOf(const DeviceAudit & a) const
{
    const auto it { m_subMixerMemberSlots.find(a.slot) };
    return it != m_subMixerMemberSlots.end() ? it->second : std::vector<int> {};
}

bool MixingAudit::isSlotHealthy(int slot) const
{
    const auto it { m_peaksBySlot.find(slot) };
    return it != m_peaksBySlot.end() && !it->second.clipped && it->second.peakDb < -3.0f;
}

bool MixingAudit::scanClears(std::initializer_list<MixAdvisor::Topic> topics, MixAdvisor::Direction direction) const
{
    return m_audioScan && m_audioScan->advice.hasBalance
      && std::ranges::none_of(m_audioScan->advice.findings, [&](const auto & mf) {
               return mf.direction == direction && std::ranges::find(topics, mf.topic) != topics.end();
           });
}

void MixingAudit::addFinding(Finding f)
{
    if (f.severity == Severity::Issue) {
        m_report.issueCount++;
    } else if (f.severity == Severity::Warning) {
        m_report.warningCount++;
    } else {
        m_report.infoCount++;
    }
    m_report.findings.push_back(std::move(f));
}

void MixingAudit::addMeasuredFinding(Finding f)
{
    f.measured = true;
    addFinding(std::move(f));
}

void MixingAudit::auditDevices()
{
    for (const int slot : m_orderedSlots) {
        const auto & a { m_auditsBySlot.at(slot) };
        if (!a.muted && a.isKick && !a.usage.activeNotes.empty()) {
            m_activeKickSlots.push_back(slot);
        }
        if (!a.muted && a.isBass && !a.usage.activeNotes.empty()) {
            m_activeBassSlots.push_back(slot);
        }
        auditGainStaging(a);
        auditEq(a);
        auditInsertEffects(a);
        auditDucking(a);
        auditRouting(a);
        auditSynthDPanSpread(a);
        auditPianoPanSpread(a);
    }
}

void MixingAudit::auditGainStaging(const DeviceAudit & a)
{
    if (a.muted) {
        return;
    }

    const auto owner { ownerOf(a) };

    // Hot faders
    if (a.faderDb > 0.5) {
        const bool ownerAlsoHot { owner && !owner->muted && owner->faderDb > 0.5 };
        addFinding({ "fader_hot", Category::GainStaging, ownerAlsoHot ? Severity::Warning : Severity::Info, a.target(),
                     tr("%1 fader pushed above 0 dB (%2 dB)").arg(a.label).arg(a.faderDb, 0, 'f', 1),
                     ownerAlsoHot
                       ? tr("Both this channel (+%1 dB) and its SubMixer %2 (+%3 dB) boost above unity.").arg(a.faderDb, 0, 'f', 1).arg(owner->label).arg(owner->faderDb, 0, 'f', 1)
                       : tr("Fader sits +%1 dB above unity instead of leaving headroom for mix summing.").arg(a.faderDb, 0, 'f', 1),
                     tr("Keep faders at or below 0 dB where possible, or pull downstream gain/master threshold to match.") });
    }

    // Cumulative downstream positive gain / cut-boost fighting
    const double ownerGainDb { owner ? owner->gainDb : 0.0 };
    const double ownerInsertDb { owner ? owner->chain.insertMakeupDb : 0.0 };
    const double downstreamGainDb { a.chain.insertMakeupDb + ownerGainDb + ownerInsertDb };
    const bool scanConfirmsGainHealthy { isSlotHealthy(a.slot) && (!owner || isSlotHealthy(owner->slot)) };
    if (downstreamGainDb > 6.0 && !scanConfirmsGainHealthy) {
        addFinding({ "gain_stacked", Category::GainStaging, Severity::Warning, a.target(),
                     tr("%1 stacks +%2 dB of downstream makeup/bus gain").arg(a.label).arg(downstreamGainDb, 0, 'f', 1),
                     tr("Insert makeup (%1 dB) and SubMixer gain/makeup (%2 dB) combine into +%3 dB downstream of input Gain.")
                       .arg(a.chain.insertMakeupDb, 0, 'f', 1)
                       .arg(ownerGainDb + ownerInsertDb, 0, 'f', 1)
                       .arg(downstreamGainDb, 0, 'f', 1),
                     tr("Reduce insert makeup or SubMixer gain so nonlinear effects and buses keep headroom; use device Gain for -18 dB input staging.") });
    } else if (a.gainDb <= -8.0 && a.chain.insertMakeupDb >= 8.0) {
        addFinding({ "gain_cut_boost_fight", Category::GainStaging, Severity::Info, a.target(),
                     tr("%1 cuts gain then boosts it back in inserts").arg(a.label),
                     tr("Input Gain is %1 dB while inserts add +%2 dB of makeup/trim.").arg(a.gainDb, 0, 'f', 1).arg(a.chain.insertMakeupDb, 0, 'f', 1),
                     tr("Re-balance Gain vs. insert makeup or set Compressor Auto/Match once Gain Stage is set.") });
    }

    // SubMixer running hot with multiple members and no safety limiter
    if (a.isSubMixer) {
        const size_t memberCount { membersOf(a).size() };
        if (memberCount >= 2 && (a.faderDb + a.gainDb) > 1.0 && !a.chain.hasLimiterOrClipper) {
            addFinding({ "submixer_hot", Category::GainStaging, Severity::Warning, a.target(),
                         tr("SubMixer %1 boosts +%2 dB across %3 summed channels").arg(a.label).arg(a.faderDb + a.gainDb, 0, 'f', 1).arg(memberCount),
                         tr("Combined fader + gain exceeds unity with no clipper/limiter on the bus."),
                         tr("Pull the SubMixer fader back to 0 dB (7500) or insert a gentle Clipper/Limiter if pushing bus saturation.") });
        }
    }
}

void MixingAudit::auditEq(const DeviceAudit & a)
{
    if (a.muted) {
        return;
    }

    const auto owner { ownerOf(a) };
    if (a.chain.hasLowMidScoop && !a.isKick && !a.isDrumKit && a.typeName != Constants::snareSynthDeviceName()) {
        auto spans { auditActiveSpans(a, true) };
        if (!spans.empty()) {
            const QString label { QString { "%1 (%2 dB)" }.arg(a.label).arg(a.chain.worstLowMidCutDb, 0, 'f', 1) };
            m_activeLowMidScoopNames << label;
            m_lowMidScoopSources.push_back({ label, std::abs(a.chain.worstLowMidCutDb), std::move(spans) });
        }
    }
    if (!a.chain.lowEndBoostBands.empty() && (a.isKick || a.isBass || a.isSubMixer)) {
        auto spans { auditActiveSpans(a, false) };
        if (!spans.empty()) {
            m_lowEndBoostSlots.push_back(a.slot);
            m_lowEndBoostSpans.emplace(a.slot, std::move(spans));
            m_activeLowEndBoostNames << QString { "%1 (+%2 dB)" }.arg(a.label).arg(a.chain.maxLowEndBoostDb, 0, 'f', 1);
        }
    }

    // Missing HPF on non-bass, non-kick harmonic/percussive sources
    const bool isSubBassLowest { a.usage.lowestMidi && *a.usage.lowestMidi < 48 };
    if (!a.isSubMixer && !a.isKick && !a.isBass && !isSubBassLowest && a.usage.totalNotes > 0 && a.effectiveHpfHz <= 0.0) {
        if (!owner || owner->effectiveHpfHz <= 0.0) {
            m_missingHpfNames << a.label;
            if (m_firstMissingHpfSlot < 0) {
                m_firstMissingHpfSlot = a.slot;
            }
        }
    }

    // Vintage switch on drum SubMixer
    if (a.isSubMixer && a.chain.hasVintageHfRollOff) {
        const bool claimsDrums { std::ranges::any_of(membersOf(a), [this](int ms) {
            const auto & member { m_auditsBySlot.at(ms) };
            return member.isDrumKit || member.typeName == Constants::snareSynthDeviceName() || member.typeName == Constants::stereoPercussionsDeviceName();
        }) };
        if (claimsDrums) {
            addFinding({ "vintage_on_drums", Category::EqBalance, Severity::Warning, a.target(),
                         tr("Analog Bus Vintage roll-off active on drum bus %1").arg(a.label),
                         tr("Vintage engages a 6 dB/oct high-frequency roll-off across hats, cymbals, and snare transients."),
                         tr("Turn Vintage off on %1 unless a deliberately dark/lo-fi drum kit is intended.").arg(a.label) });
        }
    }

    // Auto Gain enabled on high-passed EQ
    if (a.chain.hasAutoGainOnHpf) {
        addFinding({ "auto_gain_on_hpf", Category::EqBalance, Severity::Info, a.target(),
                     tr("Auto Gain enabled alongside high-pass filter on %1").arg(a.label),
                     tr("EQ Auto Gain measures 20 Hz-20 kHz pink-noise power, so a high-pass >= 120 Hz can boost output level unexpectedly."),
                     tr("Turn Auto Gain off for corrective high-pass cleanup; reserve Auto Gain for tonal balancing on full-range buses.") });
    }
}

void MixingAudit::auditInsertEffects(const DeviceAudit & a)
{
    const auto rackEffects { a.device->insertEffectRack().effects() };
    for (size_t ei = 0; ei < rackEffects.size(); ei++) {
        const auto & eff { rackEffects[ei] };
        if (!eff || !eff->enabled()) {
            continue;
        }
        const auto etype { QString::fromStdString(eff->type()) };
        if (const auto scSrc { eff->sidechainSourceDeviceIndex() }; scSrc) {
            m_sidechainTargetsInUse.insert(static_cast<int>(*scSrc));
            const int srcSlot { static_cast<int>(*scSrc) };
            const auto srcIt { m_auditsBySlot.find(srcSlot) };
            if (srcIt == m_auditsBySlot.end() || srcIt->second.muted) {
                addFinding({ "broken_sidechain", Category::Dynamics, Severity::Issue, a.target(static_cast<int>(ei)),
                             tr("Sidechain input on %1 points to %2").arg(a.label, srcIt == m_auditsBySlot.end() ? tr("an empty slot") : tr("a muted device")),
                             tr("%1 listens to device slot %2, which currently produces no trigger signal.").arg(etype).arg(srcSlot + 1),
                             tr("Point the sidechain source to an active kick/trigger slot or bypass %1.").arg(etype) });
            }
        }
        if (eff->solo()) {
            addFinding({ "solo_left_on", Category::Routing, Severity::Warning, a.target(static_cast<int>(ei)),
                         tr("Effect Solo left active on %1 (%2)").arg(a.label, etype),
                         tr("A soloed insert effect silences everything outside that band/wet path in the mix and exports."),
                         tr("Disable Solo inside %1 unless actively auditioning.").arg(etype) });
        }
    }
}

void MixingAudit::auditDucking(const DeviceAudit & a)
{
    if (!a.muted && a.chain.hasActiveAutoDucker && a.chain.autoDuckerAmountDb <= -8.0 && a.effectiveHpfHz >= 100.0) {
        bool triggerOverlaps { true };
        if (a.chain.autoDuckerSourceSlot) {
            const auto srcIt { m_auditsBySlot.find(*a.chain.autoDuckerSourceSlot) };
            if (srcIt != m_auditsBySlot.end() && !srcIt->second.isSubMixer) {
                triggerOverlaps = spansOverlap(a.usage.activeNotes, srcIt->second.usage.activeNotes, 0.5, m_noteOverlapWindow);
            }
        }
        if (triggerOverlaps) {
            addFinding({ "heavy_mid_ducking", Category::Dynamics, Severity::Info, a.target(),
                         tr("Deep ducking (%1 dB) on high-passed track %2").arg(a.chain.autoDuckerAmountDb, 0, 'f', 1).arg(a.label),
                         tr("%1 already cuts sub-bass (%2 Hz HPF), so %3 dB pumping pulls down mid/low-mid weight.").arg(a.label).arg(std::lround(a.effectiveHpfHz)).arg(a.chain.autoDuckerAmountDb, 0, 'f', 1),
                         tr("Ease AutoDucker Amount toward -3 to -5 dB if the mid layer feels hollowed out on beats.") });
        }
    }
}

void MixingAudit::auditRouting(const DeviceAudit & a)
{
    const auto owner { ownerOf(a) };

    if (owner && !a.muted && owner->chain.hasEnabledEqOrComp) {
        // Either send tap is after the member's own inserts
        const bool memberShapesOwnSend { a.chain.hasEnabledEqOrComp || a.effectiveHpfHz > 0.0 };
        if (!memberShapesOwnSend) {
            bool sendsSomewhere { false };
            for (size_t s = 0; s < a.device->reverbSendCount(); s++) {
                if (a.device->reverbSend(s) > 0.01f) {
                    sendsSomewhere = true;
                    break;
                }
            }
            if (sendsSomewhere || a.device->hasSendSources()) {
                addFinding({ "send_before_submixer_eq", Category::Routing, Severity::Info, a.target(),
                             tr("%1 sends audio before SubMixer %2 processing").arg(a.label, owner->label),
                             tr("Member device sends always tap off before entering %1 (regardless of Pre/Post-Fader), so %2 currently sends without EQ or compression.").arg(owner->label, a.label),
                             tr("Either move the send to %1, or add corrective EQ on %2 (with Post-Fader send or Post-Inserts fader) if unwanted low-end or resonances leak into reverb.").arg(owner->label, a.label) });
            }
        }
    }

    const auto & rack { a.device->insertEffectRack() };
    if (!rack.enabled()) {
        const bool anyEnabledInside { std::ranges::any_of(rack.effects(), [](const auto & e) { return e && e->enabled(); }) };
        if (anyEnabledInside) {
            addFinding({ "bypassed_insert_rack", Category::Routing, Severity::Info, a.target(),
                         tr("Insert rack bypassed on %1").arg(a.label),
                         tr("The channel's insert rack is switched off while holding enabled effects."),
                         tr("Re-enable the insert rack or bypass individual effects if intentional.") });
        }
    }

    if (!a.isSubMixer && !a.muted && m_totalSongNotes > 0 && a.usage.totalNotes == 0 && !m_sidechainTargetsInUse.contains(a.slot)) {
        addFinding({ "unused_active_device", Category::Routing, Severity::Info, a.target(),
                     tr("Device slot %1 (%2) has no notes in the play order").arg(a.slot + 1).arg(a.label),
                     tr("Loaded instrument produces no triggered notes across active song patterns."),
                     tr("Assign a track, remove unused devices to save CPU, or mute if kept for live sketching.") });
    }
}

void MixingAudit::auditSynthDPanSpread(const DeviceAudit & a)
{
    if (a.isSubMixer || a.muted || a.usage.activeNotes.empty() || a.typeName != Constants::synthDDeviceName()) {
        return;
    }

    double panSpread { 0.0 };
    double vco1Eff { 0.0 };
    double vco2Eff { 0.0 };
    const double skewDb { estimateSynthDPanSpreadSkewDb(*a.device, panSpread, vco1Eff, vco2Eff) };
    if (std::abs(skewDb) >= 1.5) {
        const QString sideName = skewDb > 0.0 ? tr("Left") : tr("Right");
        addFinding({ "osc_pan_spread_imbalance", Category::EqBalance, std::abs(skewDb) >= 4.0 ? Severity::Issue : Severity::Warning, a.target(),
                     tr("%1 L/R imbalance from Pan Spread (~%2 dB %3)")
                       .arg(a.label)
                       .arg(std::abs(skewDb), 0, 'f', 1)
                       .arg(sideName),
                     tr("SynthD pans VCO 1 Left and VCO 2 Right at Pan Spread = %1%, while effective levels differ (VCO 1 %2%, VCO 2 %3%).")
                       .arg(std::lround(panSpread * 100.0))
                       .arg(std::lround(vco1Eff * 100.0))
                       .arg(std::lround(vco2Eff * 100.0)),
                     tr("Lower Pan Spread toward 0%, or match VCO 1 and VCO 2 levels if stereo oscillator split is desired.") });
        m_activeLrImbalanceNames << a.label;
    }
}

void MixingAudit::auditPianoPanSpread(const DeviceAudit & a)
{
    if (a.isSubMixer || a.muted || a.usage.activeNotes.empty() || a.typeName != Constants::pianoSynthAcousticDeviceName()) {
        return;
    }

    const double panSpread { std::clamp(deviceParamNormalized(*a.device, Constants::NahdXml::xmlKeyPanSpread(), 0.0), 0.0, 1.0) };
    if (panSpread > 0.25) {
        double sumKeyPan { 0.0 };
        for (const auto & note : a.usage.activeNotes) {
            sumKeyPan += std::clamp(0.5 + 0.5 * panSpread * std::tanh((static_cast<double>(note.midiPitch) - 60.0) / 18.0), 0.0, 1.0);
        }
        const double meanKeyPan { sumKeyPan / static_cast<double>(a.usage.activeNotes.size()) };
        const double keyOffset { meanKeyPan - 0.5 };
        const double channelPan { static_cast<double>(a.device->pan()) };
        const double channelOffset { channelPan - 0.5 };
        const double combined { std::clamp(keyOffset + channelOffset, -0.5, 0.5) };
        const bool sameDirection { (keyOffset > 0.03 && channelOffset > 0.05) || (keyOffset < -0.03 && channelOffset < -0.05) };
        if (std::abs(combined) >= 0.35 && (std::abs(keyOffset) >= 0.08 || sameDirection)) {
            const QString sideName = combined < 0.0 ? tr("Left") : tr("Right");
            const int panPct { static_cast<int>(std::lround((channelPan - 0.5) * 200.0)) };
            addFinding({ "key_pan_spread_skew", Category::EqBalance, Severity::Warning, a.target(),
                         tr("%1 key Pan Spread and channel pan pull %2").arg(a.label, sideName),
                         tr("Pan Spread (%1%) maps notes asymmetrically across stereo and stacks with channel Pan (%2% %3).")
                           .arg(std::lround(panSpread * 100.0))
                           .arg(std::abs(panPct))
                           .arg(panPct < 0 ? tr("L") : tr("R")),
                         tr("Center the channel Pan closer to 0% or reduce Pan Spread so keyboard pan and channel pan do not stack.") });
            m_activeLrImbalanceNames << a.label;
        }
    }
}

void MixingAudit::auditLowMidScoops()
{
    std::optional<std::pair<QString, double>> masterLowMidScoop;
    if (m_masterChain.hasLowMidScoop) {
        const QString masterLabel { QString { "Master (%1 dB)" }.arg(m_masterChain.worstLowMidCutDb, 0, 'f', 1) };
        m_activeLowMidScoopNames << masterLabel;
        masterLowMidScoop = { masterLabel, std::abs(m_masterChain.worstLowMidCutDb) };
    }

    const auto peakScoop { findPeakSimultaneousSources(m_lowMidScoopSources, masterLowMidScoop) };
    if (peakScoop.names.size() >= 3 && !scanClears({ MixAdvisor::Topic::LowMid }, MixAdvisor::Direction::Below)) {
        addFinding({ "cumulative_low_mid_scoop", Category::EqBalance, Severity::Warning, makeTarget(TargetKind::MasterRack, tr("Master & Mix")),
                     tr("Cumulative low-mid scoop (150-450 Hz) across %1 sources").arg(peakScoop.names.size()),
                     tr("Multiple channels cut low-mids together: %1.").arg(peakScoop.names.join(", ")),
                     tr("Soften or narrow cuts on pads/leads/bass, or zero Magic Master Tone Low if it is dipping ~220 Hz.") });
    }
}

bool MixingAudit::hasAnyDucking(const DeviceAudit & ba) const
{
    if (ba.chain.hasActiveAutoDucker) {
        return true;
    }
    if (m_sideChainService && std::ranges::any_of(ba.usage.trackIndices, [this](size_t ti) {
            return m_sideChainService->settings(ti).enabled;
        })) {
        return true;
    }
    for (const auto & eff : ba.device->insertEffectRack().effects()) {
        if (eff && eff->enabled() && eff->sidechainSourceDeviceIndex().has_value()) {
            return true;
        }
    }
    return false;
}

bool MixingAudit::isBassDuckedByKick(const DeviceAudit & ba, const DeviceAudit & ka) const
{
    if (!hasAnyDucking(ba)) {
        return false;
    }
    if (ba.chain.hasActiveAutoDucker && ba.chain.autoDuckerSourceSlot) {
        const int src { *ba.chain.autoDuckerSourceSlot };
        if (src == ka.slot || (ka.ownerSubMixer >= 0 && src == ka.ownerSubMixer)) {
            return true;
        }
        for (const auto & eff : ba.device->insertEffectRack().effects()) {
            if (eff && eff->enabled() && eff->sidechainSourceDeviceIndex()) {
                const int effSrc { static_cast<int>(*eff->sidechainSourceDeviceIndex()) };
                if (effSrc == ka.slot || (ka.ownerSubMixer >= 0 && effSrc == ka.ownerSubMixer)) {
                    return true;
                }
            }
        }
        return false;
    }
    return true;
}

void MixingAudit::findSerialLowEndStack(LowEndStack & worst) const
{
    for (const int slot : m_lowEndBoostSlots) {
        const auto & a { m_auditsBySlot.at(slot) };
        const auto owner { ownerOf(a) };
        for (const double hz : lowEndEvalFreqs) {
            LowEndStack stack { hz, slot };
            stack.addStage(a.label, a.chain);
            if (owner && !owner->muted) {
                stack.addStage(owner->label, owner->chain);
            }
            stack.addStage("Master", m_masterChain);
            worst.replaceIfWorse(std::move(stack));
        }
    }
}

void MixingAudit::findParallelLowEndStack(LowEndStack & worst) const
{
    for (size_t i = 0; i < m_lowEndBoostSlots.size(); i++) {
        const auto & a { m_auditsBySlot.at(m_lowEndBoostSlots[i]) };
        for (size_t j = i + 1; j < m_lowEndBoostSlots.size(); j++) {
            const auto & b { m_auditsBySlot.at(m_lowEndBoostSlots[j]) };
            if (a.ownerSubMixer == b.slot || b.ownerSubMixer == a.slot
                || !timeSpansOverlap(m_lowEndBoostSpans.at(a.slot), m_lowEndBoostSpans.at(b.slot))
                || (a.isKick && b.isBass && isBassDuckedByKick(b, a))
                || (b.isKick && a.isBass && isBassDuckedByKick(a, b))) {
                continue;
            }
            for (const double hz : lowEndEvalFreqs) {
                LowEndStack stack { hz, a.slot };
                stack.addStage(a.label, a.chain);
                stack.addStage(b.label, b.chain);
                if (stack.stages.size() == 2) {
                    stack.addStage("Master", m_masterChain);
                    worst.replaceIfWorse(std::move(stack));
                }
            }
        }
    }
}

void MixingAudit::auditLowEndStacks()
{
    if (scanClears({ MixAdvisor::Topic::Sub, MixAdvisor::Topic::LowEnd }, MixAdvisor::Direction::Above)) {
        return;
    }

    LowEndStack worst;
    findSerialLowEndStack(worst);
    findParallelLowEndStack(worst);
    if (worst.slot < 0) {
        return;
    }

    m_simultaneousLowEndBoostNames = worst.stages;
    addFinding({ "stacked_low_end_boost", Category::EqBalance, Severity::Warning, makeTarget(TargetKind::Device, tr("Low-End Path"), worst.slot),
                 tr("Stacked low-end boosts (~%1 Hz, +%2 dB) across %3 stages")
                   .arg(std::lround(worst.hz))
                   .arg(worst.db, 0, 'f', 1)
                   .arg(worst.stages.size()),
                 tr("Simultaneous overlapping boosts combine around %1 Hz: %2.").arg(std::lround(worst.hz)).arg(worst.stages.join(", ")),
                 tr("Narrow EQ bell Q, lower gain, duck Bass under Kick, or keep boost at one stage so ~%1 Hz doesn't choke the limiter.").arg(std::lround(worst.hz)) });
}

void MixingAudit::auditMissingHpf()
{
    if (m_missingHpfNames.size() >= 2 && m_firstMissingHpfSlot >= 0) {
        addFinding({ "missing_hpf",
                     Category::EqBalance,
                     m_missingHpfNames.size() >= 4 ? Severity::Warning : Severity::Info,
                     makeTarget(TargetKind::Device, m_missingHpfNames.first(), m_firstMissingHpfSlot),
                     tr("%1 non-bass tracks have no high-pass filter").arg(m_missingHpfNames.size()),
                     tr("Unfiltered sub-bass leakage from: %1.").arg(m_missingHpfNames.join(", ")),
                     tr("Add a gentle 12 dB/oct HPF (70-120 Hz on keys/pads/leads, 150-300 Hz on percussion/hats) to keep sub headroom clean.") });
    }
}

void MixingAudit::auditPitchPileup()
{
    if (m_totalHighRegisterHits < 40) {
        return;
    }

    int worstPitch { -1 };
    int worstCount { 0 };
    for (const auto & [pitch, cnt] : m_highRegisterPitchCounts) {
        if (cnt > worstCount && m_highRegisterPitchTracks[pitch].size() >= 2) {
            worstCount = cnt;
            worstPitch = pitch;
        }
    }
    if (worstPitch >= 0 && worstCount >= 40 && static_cast<double>(worstCount) / static_cast<double>(m_totalHighRegisterHits) >= 0.25) {
        const double pct { 100.0 * static_cast<double>(worstCount) / static_cast<double>(m_totalHighRegisterHits) };
        const QStringList trkList { m_highRegisterPitchTracks[worstPitch].begin(), m_highRegisterPitchTracks[worstPitch].end() };
        addFinding({ "pitch_pileup", Category::EqBalance, Severity::Info, makeTarget(TargetKind::MasterRack, tr("Arrangement")),
                     tr("Note %1 (%2 Hz) repeats heavily across %3 tracks").arg(midiNoteName(worstPitch)).arg(std::lround(midiToHz(worstPitch))).arg(trkList.size()),
                     tr("%1 accounts for %2% of upper-register hits (%3 times) across %4.")
                       .arg(midiNoteName(worstPitch))
                       .arg(pct, 0, 'f', 0)
                       .arg(worstCount)
                       .arg(trkList.join(", ")),
                     tr("If that note sounds pokey in the spectrum, add a narrow dynamic or parametric cut near %1 Hz on the loudest lead.").arg(std::lround(midiToHz(worstPitch))) });
    }
}

void MixingAudit::auditKickBassDucking()
{
    for (const int bSlot : m_activeBassSlots) {
        const auto & ba { m_auditsBySlot.at(bSlot) };
        if (ba.effectiveHpfHz >= 120.0 || hasAnyDucking(ba)) {
            continue;
        }
        const int bassOctaveShift { ba.device->supportsOctave() ? ba.device->octave() * 12 : 0 };
        int overlapHits { 0 };
        std::optional<int> lowestOverlapMidi;
        for (const int kSlot : m_activeKickSlots) {
            const auto & ka { m_auditsBySlot.at(kSlot) };
            overlapHits += countKickBassLowEndOverlaps(
              ka.usage.activeNotes, ba.usage.activeNotes, bassOctaveShift, m_noteOverlapWindow, 0.5, lowestOverlapMidi);
        }
        if (overlapHits > 0 && lowestOverlapMidi) {
            addFinding({ "kick_bass_no_ducking", Category::Dynamics, Severity::Info, makeTarget(TargetKind::Device, ba.label, bSlot),
                         tr("Active Kick & Bass (%1) have no sidechain ducking").arg(ba.label),
                         tr("Kick and Bass overlap on %1 low-register hit(s) (down to %2) without AutoDucker, sidechain compression, or MIDI sidechain.")
                           .arg(overlapHits)
                           .arg(midiNoteName(*lowestOverlapMidi)),
                         tr("Consider a subtle -3 to -5 dB AutoDucker keyed to Kick for cleaner low-end punch.") });
        }
    }
}

void MixingAudit::auditCompressorStacking()
{
    for (const int slot : m_orderedSlots) {
        const auto & a { m_auditsBySlot.at(slot) };
        if (a.isSubMixer || a.muted) {
            continue;
        }
        const auto owner { ownerOf(a) };
        const int ownerComps { owner ? owner->chain.compressorCount : 0 };
        const int totalComps { a.chain.compressorCount + ownerComps + m_masterChain.compressorCount };
        if (totalComps >= 3) {
            addFinding({ "compressor_stacking", Category::Dynamics, Severity::Info, a.target(),
                         tr("%1 passes through %2 compressors in series").arg(a.label).arg(totalComps),
                         tr("Track (%1) + Group (%2) + Master (%3) stages compress the signal sequentially.")
                           .arg(a.chain.compressorCount)
                           .arg(ownerComps)
                           .arg(m_masterChain.compressorCount),
                         tr("Verify each stage is intentional and not squeezing life/LRA out of transients.") });
        }
    }
}

void MixingAudit::auditDeviceSolo()
{
    QStringList soloedDeviceLabels;
    Target firstSoloTarget;
    for (const int slot : m_orderedSlots) {
        const auto & a { m_auditsBySlot.at(slot) };
        if (a.device && a.device->producesAudio() && a.device->soloed()) {
            if (soloedDeviceLabels.isEmpty()) {
                firstSoloTarget = a.target();
            }
            soloedDeviceLabels << a.label;
        }
    }
    if (!soloedDeviceLabels.isEmpty()) {
        addFinding({ "device_solo_active", Category::Routing, Severity::Warning, firstSoloTarget,
                     tr("Mixer Solo left active on %1").arg(soloedDeviceLabels.join(", ")),
                     tr("Soloing a device in the Mixer silences non-soloed channels on the master, sends, and sidechains in playback and master exports."),
                     tr("Clear Solo in the Mixer unless actively auditioning.") });
    }
}

void MixingAudit::auditSendSolo()
{
    const auto sendEffects { m_deviceService->sendEffectRack().effects() };
    for (size_t si = 0; si < sendEffects.size(); si++) {
        const auto & eff { sendEffects[si] };
        if (eff && eff->enabled() && eff->solo()) {
            addFinding({ "solo_left_on", Category::Routing, Severity::Warning, makeTarget(TargetKind::SendRack, tr("Send Rack"), -1, static_cast<int>(si)),
                         tr("Send effect Solo left active (%1)").arg(QString::fromStdString(eff->type())),
                         tr("Soloing a send bus mutes the dry mix in playback and exports."),
                         tr("Turn Solo off on the Send Effect.") });
        }
    }
}

void MixingAudit::auditMasterRack()
{
    auto & masterRack { m_deviceService->insertEffectRack() };
    const auto masterEffects { masterRack.effects() };

    auto & master { m_report.master };
    master.rackEnabled = masterRack.enabled();
    QStringList masterNames;
    MasterLimiters limiters;

    for (size_t i = 0; i < masterEffects.size(); i++) {
        const auto & eff { masterEffects[i] };
        if (!eff || !eff->enabled()) {
            continue;
        }
        master.enabledEffectCount++;
        const auto type { QString::fromStdString(eff->type()) };
        masterNames << type;

        if (eff->solo()) {
            addFinding({ "solo_left_on", Category::Routing, Severity::Warning, makeTarget(TargetKind::MasterRack, tr("Master Rack"), -1, static_cast<int>(i)),
                         tr("Master effect Solo left active (%1)").arg(type),
                         tr("Soloing %1 isolates only part of the master signal.").arg(type),
                         tr("Disable Solo in Master Effects -> %1.").arg(type) });
        }

        if (const auto consumer { std::dynamic_pointer_cast<MasterCalibrationConsumer>(eff) }; consumer) {
            master.hasMagicMaster = true;
            master.magicMasterCalibrated = consumer->calibration().valid;
            master.magicMasterProfile = magicMasterProfileName(paramInt(*eff, Constants::NahdXml::xmlKeyEqProfile(), 0));
            if (!consumer->calibration().valid) {
                addFinding({ "magic_master_uncalibrated",
                             Category::MasterChain,
                             Severity::Warning,
                             makeTarget(TargetKind::MasterRack, tr("Magic Master"), -1, static_cast<int>(i)),
                             tr("Magic Master is not calibrated for the current song"),
                             tr("Auto EQ and Multiband reference targets fall back to live guessing without an Analyze pass."),
                             tr("Open Magic Master and click Analyze (or re-Analyze after major mix edits).") });
            }
        }

        const bool isLim { isLimiterEffect(type, *eff) };
        if (type == Constants::RackEffectType::limiter() || type == Constants::RackEffectType::truePeakLimiter()) {
            limiters.standaloneLimiterCount++;
        } else if (type == Constants::RackEffectType::magicMaster() && isLim) {
            limiters.magicMasterLimiterActive = true;
        }

        if (limiters.firstLimiterSlot && !isPureMeterOrMonitor(type)) {
            limiters.postLimiterNames << type;
            if (!limiters.firstPostLimiterSlot) {
                limiters.firstPostLimiterSlot = i;
            }
        }
        if (isLim && !limiters.firstLimiterSlot) {
            limiters.firstLimiterSlot = i;
            limiters.firstLimiterName = type;
            master.hasLimiter = true;
        }
    }

    master.chainSummary = masterNames.isEmpty() ? tr("(empty)") : masterNames.join(" -> ");
    const auto renderSampleRate { m_song ? static_cast<double>(m_song->metadata().renderSettings().sampleRate()) : Constants::defaultSampleRate() };
    master.masterLatencyMs = 1000.0 * static_cast<double>(masterRack.latencyFrames(renderSampleRate)) / std::max(1.0, renderSampleRate);

    if (!masterRack.enabled() && master.enabledEffectCount > 0) {
        addFinding({ "master_rack_bypassed", Category::MasterChain, Severity::Warning, makeTarget(TargetKind::MasterRack, tr("Master Rack")),
                     tr("Master Insert Effect Rack is bypassed"),
                     tr("%1 enabled master effect(s) (%2) are currently skipped.").arg(master.enabledEffectCount).arg(master.chainSummary),
                     tr("Enable Insert Effects in Master Effect Rack.") });
    }

    auditMasterLimiters(limiters);
}

void MixingAudit::auditMasterLimiters(const MasterLimiters & limiters)
{
    if (limiters.firstPostLimiterSlot) {
        addFinding({ "effect_after_limiter",
                     Category::MasterChain,
                     Severity::Issue,
                     makeTarget(TargetKind::MasterRack, tr("Master Rack"), -1, static_cast<int>(*limiters.firstPostLimiterSlot)),
                     tr("Audio effect placed after %1 on Master Rack").arg(limiters.firstLimiterName),
                     tr("%1 process audio after %2, which can push peaks past the true-peak ceiling.").arg(limiters.postLimiterNames.join(", "), limiters.firstLimiterName),
                     tr("Move limiting/Magic Master to the end of the Master audio chain (followed only by meters).") });
    }

    if ((limiters.magicMasterLimiterActive && limiters.standaloneLimiterCount >= 1) || limiters.standaloneLimiterCount >= 2) {
        addFinding({ "double_limiting", Category::Dynamics, Severity::Warning, makeTarget(TargetKind::MasterRack, tr("Master Rack")),
                     tr("Multiple master limiters enabled in series"),
                     tr("Running two limiters on the master bus can crush transients and distort peaks unnecessarily."),
                     tr("Use either Magic Master's Limiter or one dedicated True Peak Limiter.") });
    }
}

void MixingAudit::auditRenderSettings()
{
    if (!m_song) {
        return;
    }

    auto & master { m_report.master };
    const auto & rs { m_song->metadata().renderSettings() };
    const int bitDepthEnum { rs.bitDepth() };
    master.bitDepth = (bitDepthEnum == 0) ? 16 : (bitDepthEnum == 1) ? 24
                                                                     : 32;
    master.bitDepthLabel = (bitDepthEnum == 0) ? tr("16-bit")
      : (bitDepthEnum == 1)                    ? tr("24-bit")
      : (bitDepthEnum == 2)                    ? tr("32-bit")
                                               : tr("32-bit float");
    master.ditherOffOn16Bit = (bitDepthEnum == 0 && rs.ditherMode() == 0);
    if (master.ditherOffOn16Bit) {
        addFinding({ "dither_off_16bit", Category::MasterChain, Severity::Info, makeTarget(TargetKind::RenderSettings, tr("Export Settings")),
                     tr("Dithering is Off for 16-bit export"),
                     tr("Truncating 32/64-bit audio to 16-bit without dithering introduces audible quantization distortion on quiet tails."),
                     tr("Enable Noise-Shaped or TPDF dither in Audio Render settings.") });
    }
    if (!master.hasLimiter && !rs.normalizeEnabled() && m_totalSongNotes > 0) {
        addFinding({ "no_master_limiter", Category::MasterChain, Severity::Info, makeTarget(TargetKind::MasterRack, tr("Master Rack")),
                     tr("No master limiter or export normalization active"),
                     tr("Uncontrolled transient peaks could clip above 0 dBFS during playback or fixed-point export."),
                     tr("Add Magic Master or True Peak Limiter (at -1.0 to -1.2 dBTP) before mastering export.") });
    }
}

QString MixingAudit::withUnusedPatternNote(QString detail, const std::set<size_t> & patterns) const
{
    if (m_song && !patterns.empty() && std::ranges::none_of(patterns, [this](size_t p) { return m_activePatterns.contains(p); })) {
        detail += " " + tr("Note: only appears in unused pattern(s) outside the play order.");
    }
    return detail;
}

std::optional<QString> MixingAudit::missingInstrumentReason(size_t track) const
{
    const auto port { m_editorService->instrumentPortName(track) };
    if (port.isEmpty()) {
        return tr("Track has no instrument port assigned.");
    }
    if (m_deviceService->isInternalDevice(port) && !m_deviceService->device(port.toStdString())) {
        return tr("Target internal device \"%1\" is no longer loaded.").arg(port);
    }
    return std::nullopt;
}

void MixingAudit::auditParameterAutomations()
{
    std::map<std::tuple<int, std::string, std::string>, OrphanGroup> groups;
    for (const auto & automation : m_automationService->parameterAutomations()) {
        const auto & t { automation.target() };
        if (!automation.enabled()) {
            continue;
        }
        if (const auto reason { validateAutomationTarget(*m_deviceService, t, false) }; reason) {
            auto & g { groups[{ static_cast<int>(t.owner), t.ownerId, t.parameter }] };
            g.add(*reason, automation.location().pattern());
            g.tracks.insert(formatTrackLabel(m_editorService, automation.location().track()));
        }
    }
    for (const auto & [key, g] : groups) {
        const auto paramLabel { formatParameterLabel(std::get<2>(key)) };
        const QString detail { tr("%1 %2 targeting \"%3\" on %4 (pattern(s) %5). %6")
                                 .arg(g.count)
                                 .arg(g.count == 1 ? tr("enabled parameter automation is") : tr("enabled parameter automations are"))
                                 .arg(paramLabel, formatTrackList(g.tracks), formatPatternList(g.patterns), g.reason) };
        addFinding({ "parameter_automation_missing_target",
                     Category::Routing,
                     Severity::Warning,
                     makeTarget(TargetKind::ParameterAutomations, tr("Parameter Automations")),
                     tr("Parameter automation has no valid target (%1)").arg(paramLabel),
                     withUnusedPatternNote(detail, g.patterns),
                     tr("Open Edit Parameter Automations to re-target or delete obsolete entries.") });
    }
}

void MixingAudit::auditMidiCcAutomations()
{
    std::map<std::pair<size_t, uint8_t>, OrphanGroup> groups;
    for (const auto & cc : m_automationService->midiCcAutomations()) {
        if (!cc.enabled()) {
            continue;
        }
        const size_t track { cc.location().track() };
        auto reason { missingInstrumentReason(track) };
        if (!reason) {
            const auto port { m_editorService->instrumentPortName(track) };
            const auto dev { m_deviceService->isInternalDevice(port) ? m_deviceService->device(port.toStdString()) : nullptr };
            if (dev && !deviceSupportsMidiCc(*dev, cc.controller())) {
                reason = tr("Device %1 (%2) does not handle MIDI CC %3.")
                           .arg(port, QString::fromStdString(dev->typeName()))
                           .arg(cc.controller());
            }
        }
        if (reason) {
            groups[{ track, cc.controller() }].add(*reason, cc.location().pattern());
        }
    }
    for (const auto & [key, g] : groups) {
        const auto controller { key.second };
        const auto trackLabel { formatTrackLabel(m_editorService, key.first) };
        const QString detail { tr("%1 enabled CC %2 automation(s) on %3 (pattern(s) %4). %5")
                                 .arg(g.count)
                                 .arg(controller)
                                 .arg(trackLabel, formatPatternList(g.patterns), g.reason) };
        addFinding({ "midi_cc_automation_missing_target", Category::Routing, Severity::Warning, makeTarget(TargetKind::MidiCcAutomations, tr("MIDI CC Automations")),
                     tr("MIDI CC %1 automation has no valid target on %2").arg(controller).arg(trackLabel),
                     withUnusedPatternNote(detail, g.patterns),
                     tr("Open Edit MIDI CC Automations to update or remove obsolete CC lanes, or map CC %1 on the device.").arg(controller) });
    }
}

void MixingAudit::auditPitchBendAutomations()
{
    std::map<size_t, OrphanGroup> groups;
    for (const auto & pb : m_automationService->pitchBendAutomations()) {
        if (!pb.enabled()) {
            continue;
        }
        if (const auto reason { missingInstrumentReason(pb.location().track()) }; reason) {
            groups[pb.location().track()].add(*reason, pb.location().pattern());
        }
    }
    for (const auto & [track, g] : groups) {
        const auto trackLabel { formatTrackLabel(m_editorService, track) };
        const QString detail { tr("%1 enabled Pitch Bend automation(s) on %2 (pattern(s) %3). %4")
                                 .arg(g.count)
                                 .arg(trackLabel, formatPatternList(g.patterns), g.reason) };
        addFinding({ "pitch_bend_automation_missing_target",
                     Category::Routing,
                     Severity::Warning,
                     makeTarget(TargetKind::PitchBendAutomations, tr("Pitch Bend Automations")),
                     tr("Pitch Bend automation has no target device on %1").arg(trackLabel),
                     withUnusedPatternNote(detail, g.patterns),
                     tr("Assign an instrument port to %1 or remove unused lanes in Edit Pitch Bend Automations.").arg(trackLabel) });
    }
}

void MixingAudit::auditModulationSources()
{
    // All device slots, as the sources (LFO, XY Pad) make no audio
    const int slotCount = static_cast<int>(Constants::deviceRackSize());
    for (int pos = 0; pos < slotCount; pos++) {
        const int slot { static_cast<int>(m_deviceService->slotAt(static_cast<size_t>(pos))) };
        const auto device { m_deviceService->device(static_cast<size_t>(slot)) };
        const auto modSource { std::dynamic_pointer_cast<ModulationSource>(device) };
        if (!modSource) {
            continue;
        }
        QStringList brokenDescriptions;
        for (const auto & t : modSource->modulationTargets()) {
            if (t.ownerId.empty() && t.parameter.empty()) {
                continue;
            }
            if (const auto reason { validateAutomationTarget(*m_deviceService, t, true) }; reason) {
                brokenDescriptions << QString { "%1: %2" }.arg(formatParameterLabel(t.parameter), *reason);
            }
        }
        if (!brokenDescriptions.isEmpty()) {
            const auto devLabel { QString { "%1 (%2)" }.arg(QString::fromStdString(device->name()), QString::fromStdString(device->typeName())) };
            addFinding({ "modulation_source_missing_target", Category::Routing, Severity::Warning, makeTarget(TargetKind::Device, devLabel, slot),
                         tr("%1 has %2 modulation target(s) without a valid destination").arg(devLabel).arg(brokenDescriptions.size()),
                         brokenDescriptions.join(" "),
                         tr("Open %1 and re-assign or clear the missing modulation target(s).").arg(devLabel) });
        }
    }
}

void MixingAudit::auditMeasuredBalance()
{
    for (const auto & mf : m_audioScan->advice.findings) {
        if (mf.topic == MixAdvisor::Topic::Tilt
            || mf.topic == MixAdvisor::Topic::Balanced
            || mf.topic == MixAdvisor::Topic::StereoBalance
            || mf.topic == MixAdvisor::Topic::SectionStereoBalance) {
            continue;
        }
        const QString sentence { MixAdviceFormatter::sentence(mf) };
        if (mf.topic == MixAdvisor::Topic::TruePeak) {
            const bool hardClip { mf.valueDb >= -0.1f };
            addMeasuredFinding({ "measured_true_peak",
                                 Category::MasterChain,
                                 hardClip ? Severity::Issue : Severity::Warning,
                                 makeTarget(TargetKind::MasterRack, tr("Master Rack")),
                                 tr("Measured true peak is %1 dBTP").arg(static_cast<double>(mf.valueDb), 0, 'f', 1),
                                 sentence,
                                 tr("Lower Master Limiter ceiling or Magic Master output trim to -1.0..-1.2 dBTP.") });
            continue;
        }

        QString detail { sentence };
        if (mf.topic == MixAdvisor::Topic::LowMid && mf.direction == MixAdvisor::Direction::Below && !m_activeLowMidScoopNames.isEmpty()) {
            detail += " " + tr("Likely contributors from static EQ audit: %1.").arg(m_activeLowMidScoopNames.join(", "));
        } else if ((mf.topic == MixAdvisor::Topic::Sub || mf.topic == MixAdvisor::Topic::LowEnd) && mf.direction == MixAdvisor::Direction::Above) {
            if (!m_simultaneousLowEndBoostNames.isEmpty()) {
                detail += " " + tr("Simultaneous static low boosts: %1.").arg(m_simultaneousLowEndBoostNames.join(", "));
            } else if (!m_activeLowEndBoostNames.isEmpty()) {
                detail += " " + tr("Active static low boosts: %1.").arg(m_activeLowEndBoostNames.join(", "));
            }
        }

        QString suggestion;
        if (mf.topic == MixAdvisor::Topic::Resonance && mf.frequencyHz > 0.0) {
            suggestion = tr("Inspect the track(s) carrying content near %1 Hz and tame with a narrow parametric cut or Resonance Tamer.").arg(std::lround(mf.frequencyHz));
        } else if (mf.topic == MixAdvisor::Topic::Mid && mf.direction == MixAdvisor::Direction::Above) {
            suggestion = tr("Dip 1.5-3 dB around 400-1000 Hz on the dominant synths, pads, or leads, or enable Magic Master Resonance Tamer / lower Mid tone slightly.");
        } else if (mf.topic == MixAdvisor::Topic::LowMid && mf.direction == MixAdvisor::Direction::Above) {
            suggestion = tr("High-pass non-bass layers above 120-200 Hz or add a light 150-350 Hz cut on crowded pads, chords, or bass harmonics.");
        } else if (mf.topic == MixAdvisor::Topic::LowMid && mf.direction == MixAdvisor::Direction::Below) {
            suggestion = tr("Ease overlapping 150-400 Hz EQ cuts on synths/pads or reduce Magic Master Tone Low if its 220 Hz dip is thinning the body.");
        } else {
            suggestion = tr("Adjust channel EQ or Magic Master tonal balance and re-scan to confirm.");
        }

        addMeasuredFinding({ QString { "measured_spectral_%1" }.arg(static_cast<int>(mf.topic)),
                             Category::EqBalance,
                             mf.severity == MixAdvisor::Severity::Caution ? Severity::Warning : Severity::Info,
                             makeTarget(TargetKind::MasterRack, tr("Measured Mix")),
                             sentence,
                             detail,
                             suggestion });
    }
}

void MixingAudit::auditMeasuredStereo()
{
    const auto & st { m_audioScan->stereo };
    if (st.bass.hasEnergy && st.bass.correlation < 0.85) {
        addMeasuredFinding({ "bass_stereo_phase", Category::EqBalance, Severity::Warning, makeTarget(TargetKind::MasterRack, tr("Low End (< 125 Hz)")),
                             tr("Sub/Bass stereo correlation is low (%1)").arg(st.bass.correlation, 0, 'f', 2),
                             tr("Stereo width or phase difference below 125 Hz can weaken punch and cancel on mono playback systems."),
                             tr("Enable Magic Master Sub Clean or narrow stereo width below 100-120 Hz on bass/pad layers.") });
    }
    if (st.overall.hasEnergy && st.overall.correlation < 0.25) {
        const bool negative { st.overall.correlation < 0.0 };
        addMeasuredFinding({ "overall_phase_issue",
                             Category::MasterChain,
                             negative ? Severity::Issue : Severity::Warning,
                             makeTarget(TargetKind::MasterRack, tr("Measured Mix")),
                             tr("Overall stereo phase correlation is %1").arg(st.overall.correlation, 0, 'f', 2),
                             tr("Excessive anti-phase side energy across the mix risks hollow mono fold-down."),
                             tr("Check wide choruses, delays, stereo wideners, or inverted L/R inserts across active tracks.") });
    } else if (st.overall.hasEnergy && st.overall.sideToMidRatio < 0.12) {
        addMeasuredFinding({ "narrow_stereo_mix", Category::EqBalance, Severity::Info, makeTarget(TargetKind::MasterRack, tr("Measured Mix")),
                             tr("Mix stereo image is very narrow (S/M %1)").arg(st.overall.sideToMidRatio, 0, 'f', 2),
                             tr("Side energy is low relative to mid, making the mix read near-mono."),
                             tr("Spread complementary harmonies, hats, or sends in pan/width if more stereo depth is desired.") });
    }
}

void MixingAudit::auditMeasuredLrBalance()
{
    const auto & st { m_audioScan->stereo };
    const QString contributors { m_activeLrImbalanceNames.isEmpty() ? QString {} : " " + tr("Likely contributors from static audit: %1.").arg(m_activeLrImbalanceNames.join(", ")) };
    if (st.overall.hasEnergy && std::abs(st.overall.balanceDb) >= 1.5) {
        const QString sideName = st.overall.balanceDb > 0.0 ? tr("Left") : tr("Right");
        QString detail = tr("Full-mix energy sits %1 dB heavier on the %2 channel.").arg(std::abs(st.overall.balanceDb), 0, 'f', 1).arg(sideName);
        detail += contributors;
        addMeasuredFinding({ "lr_balance_overall",
                             Category::EqBalance,
                             std::abs(st.overall.balanceDb) >= 3.0 ? Severity::Issue : Severity::Warning,
                             makeTarget(TargetKind::MasterRack, tr("Measured Mix")),
                             tr("Overall mix leans %1 dB to the %2").arg(std::abs(st.overall.balanceDb), 0, 'f', 1).arg(sideName),
                             detail,
                             tr("Check channel pan positions, stereo effects, and oscillator Pan Spread on active tracks.") });
    }

    if (st.hasSectionBalance && std::abs(st.worstWindowBalanceDb) >= 2.5) {
        const QString sideName = st.worstWindowBalanceDb > 0.0 ? tr("Left") : tr("Right");
        const QString timeStr { formatSectionTime(st.worstWindowTimeSeconds) };
        QString detail { tr("A sustained 3-second passage around %1 leans %2 dB to the %3.")
                           .arg(timeStr)
                           .arg(std::abs(st.worstWindowBalanceDb), 0, 'f', 1)
                           .arg(sideName) };
        if (st.maxBalanceSwingDb >= 3.5) {
            detail += " " + tr("Total L/R balance swing across sections reaches %1 dB.").arg(st.maxBalanceSwingDb, 0, 'f', 1);
        }
        detail += contributors;
        addMeasuredFinding({ "lr_balance_section",
                             Category::EqBalance,
                             std::abs(st.worstWindowBalanceDb) >= 4.0 ? Severity::Issue : Severity::Warning,
                             makeTarget(TargetKind::MasterRack, tr("Measured Mix")),
                             tr("Section around %1 leans %2 dB to the %3")
                               .arg(timeStr)
                               .arg(std::abs(st.worstWindowBalanceDb), 0, 'f', 1)
                               .arg(sideName),
                             detail,
                             tr("Inspect the instruments active at %1 for off-center panning or asymmetric Pan Spread.").arg(timeStr) });
    }
}

void MixingAudit::auditMeasuredLoudness()
{
    const auto & ld { m_audioScan->loudness };
    if (ld.integratedLoudness > -7.5f) {
        addMeasuredFinding({ "lufs_very_loud", Category::MasterChain, Severity::Warning, makeTarget(TargetKind::MasterRack, tr("Master Rack")),
                             tr("Integrated loudness is very hot (%1 LUFS)").arg(static_cast<double>(ld.integratedLoudness), 0, 'f', 1),
                             tr("Driving the master this hard leaves little headroom and increases limiter pumping/inter-sample distortion."),
                             tr("Ease master input drive or pull back channel faders if transient crunch is unintended.") });
    } else if (ld.integratedLoudness > -60.0f && ld.integratedLoudness < -24.0f) {
        addMeasuredFinding({ "lufs_very_quiet", Category::GainStaging, Severity::Info, makeTarget(TargetKind::MasterRack, tr("Master Rack")),
                             tr("Overall mix level is quiet (%1 LUFS)").arg(static_cast<double>(ld.integratedLoudness), 0, 'f', 1),
                             tr("Rendered mix sits well below typical mastering/playback targets (-14 to -9 LUFS)."),
                             tr("Raise master limiter threshold/makeup or use Gain Staging on quiet channels before export.") });
    }
    if (ld.loudnessRange > 0.0f && ld.loudnessRange < 3.0f && ld.integratedLoudness > -20.0f) {
        addMeasuredFinding({ "lra_overcompressed", Category::Dynamics, Severity::Warning, makeTarget(TargetKind::MasterRack, tr("Master Rack")),
                             tr("Narrow loudness range (%1 LU) indicates heavy compression").arg(static_cast<double>(ld.loudnessRange), 0, 'f', 1),
                             tr("Little dynamic contrast remains between transients/sections and sustained elements."),
                             tr("Back off limiter drive, multiband compression, or excessive channel compression to restore dynamics.") });
    }
}

void MixingAudit::auditMeasuredDevicePeaks()
{
    for (const auto & dp : m_audioScan->devicePeaks) {
        const auto aIt { m_auditsBySlot.find(dp.slot) };
        if (aIt == m_auditsBySlot.end() || aIt->second.muted) {
            continue;
        }
        const auto & a { aIt->second };
        if (dp.clipped || dp.peakDb >= -0.1f) {
            addMeasuredFinding({ "device_clipped", Category::GainStaging, Severity::Issue, a.target(),
                                 tr("%1 clipped during audio scan (%2 dBFS)").arg(a.label).arg(static_cast<double>(dp.peakDb), 0, 'f', 1),
                                 tr("Channel output reached full scale (0 dBFS) during the 1x offline mix pass."),
                                 tr("Lower Gain/Fader or tame peaks with a channel Limiter/Clipper before summing.") });
        } else if (dp.peakDb >= -1.5f) {
            addMeasuredFinding({ "device_peak_hot", Category::GainStaging, Severity::Warning, a.target(),
                                 tr("%1 peaks near full scale (%2 dBFS)").arg(a.label).arg(static_cast<double>(dp.peakDb), 0, 'f', 1),
                                 tr("Channel peaks sit within 1.5 dB of 0 dBFS during the 1x offline mix pass."),
                                 tr("Run Gain Stage or trim channel Gain slightly to preserve summing headroom.") });
        }
    }
}

void MixingAudit::sortFindings()
{
    // Sort findings: Issue -> Warning -> Info, then Category, then Slot
    std::ranges::stable_sort(m_report.findings, [](const Finding & a, const Finding & b) {
        if (a.severity != b.severity) {
            return static_cast<int>(a.severity) > static_cast<int>(b.severity);
        }
        if (a.category != b.category) {
            return static_cast<int>(a.category) < static_cast<int>(b.category);
        }
        return a.target.deviceSlot < b.target.deviceSlot;
    });
}

TrackRow MixingAudit::trackRow(const DeviceAudit & a) const
{
    TrackRow row;
    row.slot = a.slot;
    row.name = QString::fromStdString(a.device->name());
    row.typeName = a.typeName;
    row.trackNames = a.trackNames;
    if (a.ownerSubMixer >= 0) {
        const auto owner { ownerOf(a) };
        row.routedTo = owner ? QString::fromStdString(owner->device->name()) : QString { "Slot %1" }.arg(a.ownerSubMixer + 1);
    } else {
        row.routedTo = tr("Master");
    }
    row.isSubMixer = a.isSubMixer;
    row.muted = a.muted;
    row.faderDb = a.faderDb;
    row.gainDb = a.gainDb;
    row.pan = static_cast<double>(a.device->pan());
    row.width = static_cast<double>(a.device->width());
    row.hpfHz = a.effectiveHpfHz;
    row.eqSummary = a.chain.eqMoves.isEmpty() ? tr("Flat") : a.chain.eqMoves.join(", ");
    row.duckingSummary = a.chain.duckingSummary.isEmpty() ? tr("-") : a.chain.duckingSummary;
    for (const auto & eff : a.device->insertEffectRack().effects()) {
        if (eff && eff->enabled()) {
            row.enabledInsertCount++;
        }
    }
    row.noteCount = a.usage.totalNotes;
    if (const auto pkIt { m_peaksBySlot.find(a.slot) }; pkIt != m_peaksBySlot.end()) {
        row.hasMeasuredPeak = true;
        row.peakDb = static_cast<double>(pkIt->second.peakDb);
        row.clipped = pkIt->second.clipped || pkIt->second.peakDb >= -0.1f;
    }

    for (const auto & f : m_report.findings) {
        if (f.target.deviceSlot == a.slot && (f.target.kind == TargetKind::Device || f.target.kind == TargetKind::SubMixer)) {
            row.findingCount++;
            if (!row.hasFindings || static_cast<int>(f.severity) > static_cast<int>(row.worstSeverity)) {
                row.worstSeverity = f.severity;
            }
            row.hasFindings = true;
        }
    }
    return row;
}

} // namespace

MixingOverviewService::MixingOverviewService(DeviceServiceS deviceService,
                                             EditorServiceS editorService,
                                             MixerServiceS mixerService,
                                             SideChainServiceS sideChainService,
                                             AutomationServiceS automationService,
                                             QObject * parent)
  : QObject { parent }
  , m_deviceService { std::move(deviceService) }
  , m_editorService { std::move(editorService) }
  , m_mixerService { std::move(mixerService) }
  , m_sideChainService { std::move(sideChainService) }
  , m_automationService { std::move(automationService) }
{
}

MixingOverviewService::Report MixingOverviewService::analyze(const MixAudioScanResult * audioScan) const
{
    if (!m_deviceService) {
        return {};
    }
    return MixingAudit { *m_deviceService, m_editorService.get(), m_mixerService.get(), m_sideChainService.get(), m_automationService.get(), audioScan }.run();
}

} // namespace noteahead
