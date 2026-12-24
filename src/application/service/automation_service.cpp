// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "automation_service.hpp"

#include "../../common/constants/project_keys.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/midi/midi_cc_data.hpp"
#include "../../domain/midi/pitch_bend_data.hpp"
#include "../../domain/tracker/drawn_curve_sync.hpp"
#include "../../domain/tracker/interpolator.hpp"
#include "../../domain/tracker/parameter_data.hpp"
#include "../models/automation_curve_editor.hpp"
#include "../position.hpp"
#include "property_service.hpp"

#include <algorithm>
#include <cmath> // For std::sin and M_PI
#include <random>
#include <ranges>

namespace noteahead {

static const auto TAG = "AutomationService";

namespace {

//! Puts @p automation back where its id says it was. New automations take the next id and go at
//! the end, so a list is in id order, and that order is what the editor colours a pattern's curves
//! by: an undone delete appended instead would shift every colour after it.
void insertById(auto & automations, const auto & automation)
{
    const auto next = std::ranges::find_if(automations, [&](auto && existing) { return existing.id() > automation.id(); });
    automations.insert(next, automation);
}

} // namespace

AutomationService::AutomationService(std::shared_ptr<PropertyService> propertyService)
  : m_propertyService { propertyService }
{
}

void AutomationService::setPortNameResolver(PortNameResolver resolver)
{
    m_portNameResolver = std::move(resolver);
}

void AutomationService::setTargetResolver(TargetResolver resolver)
{
    m_targetResolver = std::move(resolver);
}

int AutomationService::controllerMaxValue(uint8_t controller, size_t track) const
{
    return m_propertyService->maxValue(controller, m_portNameResolver ? m_portNameResolver(track) : QString {});
}

quint64 AutomationService::addMidiCcAutomation(quint64 pattern, quint64 track, quint64 column, quint8 controller, quint64 line0, quint64 line1, quint8 value0, quint8 value1, QString comment, bool enabled, quint8 eventsPerBeat, quint8 lineOffset)
{
    const auto maxIdItem = std::max_element(m_automations.midiCc.begin(), m_automations.midiCc.end(), [](auto && lhs, auto && rhs) { return lhs.id() < rhs.id(); });
    const auto id = maxIdItem != m_automations.midiCc.end() ? (*maxIdItem).id() + 1 : 1;
    const AutomationLocation location = { pattern, track, column };
    const MidiCcAutomation::InterpolationParameters parameters = { line0, line1, value0, value1 };
    auto automation = MidiCcAutomation { id, location, controller, parameters, comment, enabled };
    automation.setEventsPerBeat(eventsPerBeat);
    automation.setLineOffset(lineOffset);
    m_automations.midiCc.push_back(automation);
    notifyChangedLines(pattern, track, column, line0, line1);
    juzzlin::L(TAG).info() << "MIDI CC Automation added: " << automation.toString().toStdString();
    return automation.id();
}

quint64 AutomationService::addMidiCcAutomation(quint64 pattern, quint64 track, quint64 column, quint8 controller, quint64 line0, quint64 line1, quint8 value0, quint8 value1, QString comment, quint8 eventsPerBeat, quint8 lineOffset)
{
    return addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, comment, true, eventsPerBeat, lineOffset);
}

quint64 AutomationService::addMidiCcAutomation(const MidiCcAutomation & automation)
{
    const auto maxIdItem = std::max_element(m_automations.midiCc.begin(), m_automations.midiCc.end(), [](auto && lhs, auto && rhs) { return lhs.id() < rhs.id(); });
    const auto id = maxIdItem != m_automations.midiCc.end() ? (*maxIdItem).id() + 1 : 1;
    auto newAutomation = automation;
    newAutomation.setId(id);
    m_automations.midiCc.push_back(newAutomation);
    notifyChangedLines(newAutomation);
    juzzlin::L(TAG).info() << "MIDI CC Automation added (from object): " << newAutomation.toString().toStdString();
    return newAutomation.id();
}

void AutomationService::addMidiCcAutomationWithId(const MidiCcAutomation & automation)
{
    insertById(m_automations.midiCc, automation);
    notifyChangedLines(automation);
    juzzlin::L(TAG).info() << "MIDI CC Automation added (with ID): " << automation.toString().toStdString();
}

void AutomationService::addMidiCcModulation(quint64 automationId, int type, quint64 cycles, float amplitude, float offset, bool inverted)
{
    if (const auto iter = std::ranges::find_if(m_automations.midiCc, [&](auto && existingAutomation) {
            return automationId == existingAutomation.id();
        });
        iter != m_automations.midiCc.end()) {
        const ModulationParameters modulation { static_cast<ModulationParameters::ModulationType>(type), static_cast<float>(cycles), amplitude, offset, inverted };
        iter->setModulation(modulation);
        notifyChangedLines(*iter);
        juzzlin::L(TAG).info() << "MIDI CC Modulation added to automation id " << automationId;
    } else {
        juzzlin::L(TAG).error() << "No such automation id to add modulation to: " << automationId;
    }
}

void AutomationService::addPitchBendModulation(quint64 automationId, int type, quint64 cycles, float amplitude, float offset, bool inverted)
{
    if (const auto iter = std::ranges::find_if(m_automations.pitchBend, [&](auto && existingAutomation) {
            return automationId == existingAutomation.id();
        });
        iter != m_automations.pitchBend.end()) {
        const ModulationParameters modulation { static_cast<ModulationParameters::ModulationType>(type), static_cast<float>(cycles), amplitude, offset, inverted };
        iter->setModulation(modulation);
        notifyChangedLines(*iter);
        juzzlin::L(TAG).info() << "Pitch Bend Modulation added to automation id " << automationId;
    } else {
        juzzlin::L(TAG).error() << "No such automation id to add modulation to: " << automationId;
    }
}

void AutomationService::setMidiCcAutomationCurve(quint64 automationId, int curve)
{
    if (const auto iter = std::ranges::find_if(m_automations.midiCc, [&](auto && existingAutomation) {
            return automationId == existingAutomation.id();
        });
        iter != m_automations.midiCc.end()) {
        auto interpolation = iter->interpolation();
        interpolation.curve = static_cast<Interpolator::CurveType>(curve);
        syncDrawnCurve(interpolation, iter->interpolation());
        iter->setInterpolation(interpolation);
        notifyChangedLines(*iter);
        juzzlin::L(TAG).info() << "MIDI CC automation curve set on automation id " << automationId;
    } else {
        juzzlin::L(TAG).error() << "No such automation id to set curve on: " << automationId;
    }
}

void AutomationService::setPitchBendAutomationCurve(quint64 automationId, int curve)
{
    if (const auto iter = std::ranges::find_if(m_automations.pitchBend, [&](auto && existingAutomation) {
            return automationId == existingAutomation.id();
        });
        iter != m_automations.pitchBend.end()) {
        auto interpolation = iter->interpolation();
        interpolation.curve = static_cast<Interpolator::CurveType>(curve);
        syncDrawnCurve(interpolation, iter->interpolation());
        iter->setInterpolation(interpolation);
        notifyChangedLines(*iter);
        juzzlin::L(TAG).info() << "Pitch Bend automation curve set on automation id " << automationId;
    } else {
        juzzlin::L(TAG).error() << "No such automation id to set curve on: " << automationId;
    }
}

void AutomationService::deleteMidiCcAutomation(const MidiCcAutomation & automationToDelete)
{
    if (const auto iter = std::ranges::find_if(m_automations.midiCc, [&](auto && existingAutomation) {
            return automationToDelete.id() == existingAutomation.id();
        });
        iter != m_automations.midiCc.end()) {
        m_automations.midiCc.erase(iter);
        notifyChangedLines(automationToDelete);
        juzzlin::L(TAG).info() << "MIDI CC Automation deleted: " << automationToDelete.toString().toStdString();
    } else {
        juzzlin::L(TAG).error() << "No such automation id to delete: " << automationToDelete.id();
    }
}

void AutomationService::updateMidiCcAutomation(const MidiCcAutomation & updatedAutomation)
{
    if (const auto iter = std::ranges::find_if(m_automations.midiCc, [&](auto && existingAutomation) {
            return updatedAutomation.id() == existingAutomation.id();
        });
        iter != m_automations.midiCc.end()) {
        if (const auto oldAutomation = *iter; oldAutomation != updatedAutomation) {
            *iter = updatedAutomation;
            if (oldAutomation.interpolation() != updatedAutomation.interpolation() || //
                oldAutomation.enabled() != updatedAutomation.enabled() || oldAutomation.modulation() != updatedAutomation.modulation()) {
                notifyChangedLinesMerged(oldAutomation, updatedAutomation);
            }
            juzzlin::L(TAG).info() << "MIDI CC Automation updated: " << updatedAutomation.toString().toStdString();
        } else {
            juzzlin::L(TAG).info() << "No changes for MIDI CC Automation: " << updatedAutomation.toString().toStdString();
        }
    } else {
        juzzlin::L(TAG).error() << "No such automation id: " << updatedAutomation.id();
    }
}

void AutomationService::setPitchBendAutomationEventsPerBeat(quint64 automationId, int eventsPerBeat, quint8 lineOffset)
{
    if (const auto iter = std::ranges::find_if(m_automations.pitchBend, [&](auto && existingAutomation) {
            return automationId == existingAutomation.id();
        });
        iter != m_automations.pitchBend.end()) {
        iter->setEventsPerBeat(eventsPerBeat < 0 ? std::nullopt : std::optional { static_cast<uint8_t>(eventsPerBeat) });
        iter->setLineOffset(lineOffset);
        juzzlin::L(TAG).info() << "Pitch Bend automation events per beat set on automation id " << automationId;
    } else {
        juzzlin::L(TAG).error() << "No such automation id to set events per beat on: " << automationId;
    }
}

void AutomationService::setMidiCcAutomationDrawnCurve(quint64 automationId, const QVariantList & nodes)
{
    setDrawnCurve(m_automations.midiCc, automationId, nodes);
}

void AutomationService::setPitchBendAutomationDrawnCurve(quint64 automationId, const QVariantList & nodes)
{
    setDrawnCurve(m_automations.pitchBend, automationId, nodes);
}

void AutomationService::setParameterAutomationDrawnCurve(quint64 automationId, const QVariantList & nodes)
{
    setDrawnCurve(m_automations.parameter, automationId, nodes);
}

void AutomationService::setDrawnCurve(auto & automations, quint64 automationId, const QVariantList & nodes)
{
    if (const auto iter = std::ranges::find_if(automations, [&](auto && existingAutomation) {
            return automationId == existingAutomation.id();
        });
        iter != automations.end()) {
        auto interpolation = iter->interpolation();
        interpolation.curve = Interpolator::CurveType::Drawn;
        interpolation.drawnCurve = AutomationCurveEditor::fromVariantList(nodes);
        syncDrawnCurve(interpolation, iter->interpolation());
        iter->setInterpolation(interpolation);
        notifyChangedLines(*iter);
        juzzlin::L(TAG).info() << "Drawn curve set on automation id " << automationId;
    } else {
        juzzlin::L(TAG).error() << "No such automation id to set a drawn curve on: " << automationId;
    }
}

quint64 AutomationService::addPitchBendAutomation(quint64 pattern, quint64 track, quint64 column, quint64 line0, quint64 line1, int value0, int value1, QString comment)
{
    return addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, comment, true);
}

quint64 AutomationService::addPitchBendAutomation(quint64 pattern, quint64 track, quint64 column, quint64 line0, quint64 line1, int value0, int value1, QString comment, bool enabled)
{
    const auto maxIdItem = std::max_element(m_automations.pitchBend.begin(), m_automations.pitchBend.end(), [](auto && lhs, auto && rhs) { return lhs.id() < rhs.id(); });
    const auto id = maxIdItem != m_automations.pitchBend.end() ? (*maxIdItem).id() + 1 : 1;
    const AutomationLocation location = { pattern, track, column };
    const PitchBendAutomation::InterpolationParameters parameters = { line0, line1, value0, value1 };
    const auto automation = PitchBendAutomation { id, location, parameters, comment, enabled };
    m_automations.pitchBend.push_back(automation);
    notifyChangedLines(pattern, track, column, line0, line1);
    juzzlin::L(TAG).info() << "Pitch Bend Automation added: " << automation.toString().toStdString();
    return automation.id();
}

void AutomationService::deletePitchBendAutomation(const PitchBendAutomation & automationToDelete)
{
    if (const auto iter = std::ranges::find_if(m_automations.pitchBend, [&](auto && existingAutomation) {
            return automationToDelete.id() == existingAutomation.id();
        });
        iter != m_automations.pitchBend.end()) {
        m_automations.pitchBend.erase(iter);
        notifyChangedLines(automationToDelete);
        juzzlin::L(TAG).info() << "Pitch Bend Automation deleted: " << automationToDelete.toString().toStdString();
    } else {
        juzzlin::L(TAG).error() << "No such automation id to delete: " << automationToDelete.id();
    }
}

void AutomationService::updatePitchBendAutomation(const PitchBendAutomation & updatedAutomation)
{
    if (const auto iter = std::ranges::find_if(m_automations.pitchBend, [&](auto && existingAutomation) {
            return updatedAutomation.id() == existingAutomation.id();
        });
        iter != m_automations.pitchBend.end()) {
        if (const auto oldAutomation = *iter; oldAutomation != updatedAutomation) {
            *iter = updatedAutomation;
            if (oldAutomation.interpolation() != updatedAutomation.interpolation() || //
                oldAutomation.enabled() != updatedAutomation.enabled() || oldAutomation.modulation() != updatedAutomation.modulation()) {
                notifyChangedLinesMerged(oldAutomation, updatedAutomation);
            }
            juzzlin::L(TAG).info() << "Pitch Bend Automation updated: " << updatedAutomation.toString().toStdString();
        } else {
            juzzlin::L(TAG).info() << "No changes for Pitch Bend Automation: " << updatedAutomation.toString().toStdString();
        }
    } else {
        juzzlin::L(TAG).error() << "No such automation id: " << updatedAutomation.id();
    }
}

quint64 AutomationService::addPitchBendAutomation(const PitchBendAutomation & automation)
{
    const auto maxIdItem = std::max_element(m_automations.pitchBend.begin(), m_automations.pitchBend.end(), [](auto && lhs, auto && rhs) { return lhs.id() < rhs.id(); });
    const auto id = maxIdItem != m_automations.pitchBend.end() ? (*maxIdItem).id() + 1 : 1;
    auto newAutomation = automation;
    newAutomation.setId(id);
    m_automations.pitchBend.push_back(newAutomation);
    notifyChangedLines(newAutomation);
    juzzlin::L(TAG).info() << "Pitch Bend Automation added (from object): " << newAutomation.toString().toStdString();
    return newAutomation.id();
}

void AutomationService::addPitchBendAutomationWithId(const PitchBendAutomation & automation)
{
    insertById(m_automations.pitchBend, automation);
    notifyChangedLines(automation);
    juzzlin::L(TAG).info() << "Pitch Bend Automation added (with ID): " << automation.toString().toStdString();
}

bool AutomationService::hasAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    return hasMidiCcAutomations(pattern, track, column, line) || hasPitchBendAutomations(pattern, track, column, line) || hasParameterAutomations(pattern, track, column, line);
}

bool AutomationService::hasParameterAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    return std::ranges::any_of(m_automations.parameter, [&](auto && automation) {
        auto && location = automation.location();
        auto && interpolation = automation.interpolation();
        return automation.enabled() && location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1;
    });
}

bool AutomationService::hasMidiCcAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    const auto match = std::ranges::find_if(m_automations.midiCc, [&](auto && automation) {
        auto && location = automation.location();
        auto && interpolation = automation.interpolation();
        return automation.enabled() && location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1;
    });
    return match != m_automations.midiCc.end();
}

bool AutomationService::hasPitchBendAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    const auto match = std::ranges::find_if(m_automations.pitchBend, [&](auto && automation) {
        auto && location = automation.location();
        auto && interpolation = automation.interpolation();
        return automation.enabled() && location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1;
    });
    return match != m_automations.pitchBend.end();
}

AutomationService::AutomationCurveList AutomationService::automationCurves(quint64 pattern, quint64 track, quint64 column, quint64 startLine, quint64 endLine) const
{
    AutomationCurveList curves;
    if (endLine < startLine) {
        return curves;
    }
    const auto lineCount = static_cast<size_t>(endLine - startLine + 1);

    // Values are normalized to 0..1 so both kinds share one axis. Lines the automation does not
    // cover are left unset, which is what breaks the drawn curve instead of running it to the edge.
    const auto collect = [&](quint64 id, AutomationKind kind, quint64 line0, quint64 line1, auto && valueAt) {
        AutomationCurve curve;
        curve.id = id;
        curve.kind = kind;
        curve.values.resize(lineCount);
        bool any = false;
        for (size_t i = 0; i < lineCount; i++) {
            const auto line = startLine + i;
            if (line >= line0 && line <= line1) {
                curve.values[i] = valueAt(static_cast<size_t>(line));
                any = true;
            }
        }
        if (any) {
            curve.indexInPattern = curves.size();
            curves.push_back(std::move(curve));
        }
    };

    for (const auto & automation : m_automations.midiCc) {
        const auto & location = automation.location();
        if (!automation.enabled() || location.pattern() != pattern || location.track() != track || location.column() != column) {
            continue;
        }
        const auto maxValue = controllerMaxValue(automation.controller(), location.track());
        collect(automation.id(), AutomationKind::MidiCc, automation.interpolation().line0, automation.interpolation().line1,
                [&](size_t line) { return maxValue > 0 ? static_cast<double>(midiCcValueAt(automation, line)) / maxValue : 0.0; });
    }

    for (const auto & automation : m_automations.pitchBend) {
        const auto & location = automation.location();
        if (!automation.enabled() || location.pattern() != pattern || location.track() != track || location.column() != column) {
            continue;
        }
        collect(automation.id(), AutomationKind::PitchBend, automation.interpolation().line0, automation.interpolation().line1,
                [&](size_t line) { return (static_cast<double>(pitchBendValueAt(automation, line)) + 100.0) / 200.0; });
    }

    // Already on the shared axis: a knob position, or for a relative automation scaled to 0..1
    for (const auto & automation : m_automations.parameter) {
        const auto & location = automation.location();
        if (!automation.enabled() || location.pattern() != pattern || location.track() != track || location.column() != column) {
            continue;
        }
        const double scale { ParameterAutomation::maxValueForMode(automation.mode()) };
        collect(automation.id(), AutomationKind::Parameter, automation.interpolation().line0, automation.interpolation().line1,
                [&](size_t line) { return parameterValueAt(automation, static_cast<double>(line)) / scale; });
    }

    return curves;
}

double AutomationService::automationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    return std::max({ midiCcAutomationWeight(pattern, track, column, line), pitchBendAutomationWeight(pattern, track, column, line), parameterAutomationWeight(pattern, track, column, line) });
}

double AutomationService::parameterAutomationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    double sum = 0.0;
    int count = 0;
    for (const auto & automation : m_automations.parameter) {
        const auto & location = automation.location();
        const auto & interpolation = automation.interpolation();
        if (automation.enabled() && location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1) {
            sum += parameterValueAt(automation, static_cast<double>(line)) / ParameterAutomation::maxValueForMode(automation.mode());
            count++;
        }
    }
    return count ? sum / count : 0;
}

double AutomationService::midiCcAutomationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    // Sampled directly rather than through the event renderer: this runs for every visible line of
    // every column on every repaint, and rendering allocated a shared Event per automation per call.
    double sum = 0.0;
    int count = 0;
    for (const auto & automation : m_automations.midiCc) {
        const auto & location = automation.location();
        const auto & interpolation = automation.interpolation();
        if (automation.enabled() && location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1) {
            if (const auto maxValue = controllerMaxValue(automation.controller(), location.track()); maxValue > 0) {
                sum += static_cast<double>(midiCcValueAt(automation, static_cast<size_t>(line))) / maxValue;
                count++;
            }
        }
    }
    return count ? sum / count : 0;
}

double AutomationService::pitchBendAutomationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    double sum = 0.0;
    int count = 0;
    for (const auto & automation : m_automations.pitchBend) {
        const auto & location = automation.location();
        const auto & interpolation = automation.interpolation();
        if (automation.enabled() && location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1) {
            sum += (static_cast<double>(pitchBendValueAt(automation, static_cast<size_t>(line))) + 100.0) / 200.0;
            count++;
        }
    }
    return count ? sum / count : 0;
}

AutomationService::MidiCcAutomationList AutomationService::midiCcAutomationsByLine(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    MidiCcAutomationList automations;
    std::ranges::copy(m_automations.midiCc
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              auto && interpolation = automation.interpolation();
                              return location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::MidiCcAutomationList AutomationService::midiCcAutomationsByColumn(quint64 pattern, quint64 track, quint64 column) const
{
    MidiCcAutomationList automations;
    std::ranges::copy(m_automations.midiCc
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              return location.pattern() == pattern && location.track() == track && location.column() == column;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::MidiCcAutomationList AutomationService::midiCcAutomationsByTrack(quint64 pattern, quint64 track) const
{
    MidiCcAutomationList automations;
    std::ranges::copy(m_automations.midiCc
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              return location.pattern() == pattern && location.track() == track;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::MidiCcAutomationList AutomationService::midiCcAutomationsByPattern(quint64 pattern) const
{
    MidiCcAutomationList automations;
    std::ranges::copy(m_automations.midiCc
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              return location.pattern() == pattern;
                          }),
                      std::back_inserter(automations));
    return automations;
}

quint64 AutomationService::addParameterAutomation(const ParameterAutomation & automation)
{
    const auto maxIdItem = std::ranges::max_element(m_automations.parameter, [](auto && lhs, auto && rhs) { return lhs.id() < rhs.id(); });
    auto newAutomation = automation;
    newAutomation.setId(maxIdItem != m_automations.parameter.end() ? maxIdItem->id() + 1 : 1);
    m_automations.parameter.push_back(newAutomation);
    notifyChangedLines(newAutomation);
    juzzlin::L(TAG).info() << "Parameter Automation added: " << newAutomation.toString().toStdString();
    return newAutomation.id();
}

quint64 AutomationService::addParameterAutomation(quint64 pattern, quint64 track, quint64 column, const QString & owner, const QString & ownerId, const QString & parameter, int mode, quint64 line0, quint64 line1, double value0, double value1, int curve, const QString & comment, quint8 eventsPerBeat, quint8 lineOffset)
{
    const auto automationMode { static_cast<ParameterAutomation::Mode>(mode) };
    const double maxValue { ParameterAutomation::maxValueForMode(automationMode) };
    ParameterAutomation::InterpolationParameters interpolation { line0, line1, std::clamp(value0, 0.0, maxValue), std::clamp(value1, 0.0, maxValue), static_cast<Interpolator::CurveType>(curve) };
    // Added as Drawn, it starts from the ramp it was given
    syncDrawnCurve(interpolation, interpolation);
    ParameterAutomation automation { 0, AutomationLocation { pattern, track, column }, { ParameterAutomation::Target::ownerFromString(owner), ownerId.toStdString(), parameter.toStdString() }, automationMode, interpolation, {}, comment, true };
    automation.setEventsPerBeat(eventsPerBeat);
    automation.setLineOffset(lineOffset);
    return addParameterAutomation(automation);
}

void AutomationService::addParameterModulation(quint64 automationId, int type, quint64 cycles, float amplitude, float offset, bool inverted)
{
    if (const auto iter = std::ranges::find_if(m_automations.parameter, [&](auto && automation) { return automation.id() == automationId; }); iter != m_automations.parameter.end()) {
        iter->setModulation({ static_cast<ModulationParameters::ModulationType>(type), static_cast<float>(cycles), amplitude, offset, inverted });
        notifyChangedLines(*iter);
    } else {
        juzzlin::L(TAG).error() << "No such automation id to add modulation to: " << automationId;
    }
}

void AutomationService::addParameterAutomationWithId(const ParameterAutomation & automation)
{
    insertById(m_automations.parameter, automation);
    notifyChangedLines(automation);
    juzzlin::L(TAG).info() << "Parameter Automation added (with ID): " << automation.toString().toStdString();
}

void AutomationService::deleteParameterAutomation(const ParameterAutomation & automationToDelete)
{
    if (const auto iter = std::ranges::find_if(m_automations.parameter, [&](auto && existingAutomation) {
            return automationToDelete.id() == existingAutomation.id();
        });
        iter != m_automations.parameter.end()) {
        m_automations.parameter.erase(iter);
        notifyChangedLines(automationToDelete);
        juzzlin::L(TAG).info() << "Parameter Automation deleted: " << automationToDelete.toString().toStdString();
    } else {
        juzzlin::L(TAG).error() << "No such automation id to delete: " << automationToDelete.id();
    }
}

void AutomationService::updateParameterAutomation(const ParameterAutomation & updatedAutomation)
{
    if (const auto iter = std::ranges::find_if(m_automations.parameter, [&](auto && existingAutomation) {
            return updatedAutomation.id() == existingAutomation.id();
        });
        iter != m_automations.parameter.end()) {
        if (const auto oldAutomation = *iter; oldAutomation != updatedAutomation) {
            *iter = updatedAutomation;
            notifyChangedLinesMerged(oldAutomation, updatedAutomation);
            juzzlin::L(TAG).info() << "Parameter Automation updated: " << updatedAutomation.toString().toStdString();
        }
    } else {
        juzzlin::L(TAG).error() << "No such automation id: " << updatedAutomation.id();
    }
}

AutomationService::ParameterAutomationList AutomationService::parameterAutomationsByColumn(quint64 pattern, quint64 track, quint64 column) const
{
    ParameterAutomationList automations;
    std::ranges::copy(m_automations.parameter
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              return location.pattern() == pattern && location.track() == track && location.column() == column;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::ParameterAutomationList AutomationService::parameterAutomationsForDevice(const std::string & deviceUuid) const
{
    ParameterAutomationList automations;
    std::ranges::copy(m_automations.parameter
                        | std::views::filter([&](auto && automation) {
                              const auto & target { automation.target() };
                              return target.owner == ParameterAutomation::Target::Owner::Device && target.ownerId == deviceUuid;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::ParameterAutomationList AutomationService::parameterAutomations() const
{
    return m_automations.parameter;
}

namespace {

//! An automation's own value at @p line, before modulation and in its own units: its drawn curve
//! when it has one, otherwise the ramp between its ends.
double interpolatedValueAt(const auto & interpolation, double line)
{
    if (interpolation.curve == Interpolator::CurveType::Drawn && !interpolation.drawnCurve.isEmpty()) {
        return interpolation.drawnCurve.valueAt(line);
    }
    const double span = static_cast<double>(interpolation.line1) - static_cast<double>(interpolation.line0);
    const double phase = span > 0.0 ? std::clamp((line - static_cast<double>(interpolation.line0)) / span, 0.0, 1.0) : 0.0;
    const auto value0 = static_cast<double>(interpolation.value0);
    return value0 + Interpolator::applyCurve(interpolation.curve, phase) * (static_cast<double>(interpolation.value1) - value0);
}

//! The automations of @p from that @p keep says yes to, of every kind.
AutomationSet filtered(const AutomationSet & from, auto && keep)
{
    AutomationSet result;
    std::ranges::copy_if(from.midiCc, std::back_inserter(result.midiCc), keep);
    std::ranges::copy_if(from.pitchBend, std::back_inserter(result.pitchBend), keep);
    std::ranges::copy_if(from.parameter, std::back_inserter(result.parameter), keep);
    return result;
}

} // namespace

AutomationSet AutomationService::automationsByLine(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    return filtered(m_automations, [&](auto && automation) {
        auto && location = automation.location();
        auto && interpolation = automation.interpolation();
        return location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1;
    });
}

AutomationSet AutomationService::automationsByColumn(quint64 pattern, quint64 track, quint64 column) const
{
    return filtered(m_automations, [&](auto && automation) {
        auto && location = automation.location();
        return location.pattern() == pattern && location.track() == track && location.column() == column;
    });
}

AutomationSet AutomationService::automationsByTrack(quint64 pattern, quint64 track) const
{
    return filtered(m_automations, [&](auto && automation) {
        return automation.location().pattern() == pattern && automation.location().track() == track;
    });
}

AutomationSet AutomationService::automationsByPattern(quint64 pattern) const
{
    return filtered(m_automations, [&](auto && automation) {
        return automation.location().pattern() == pattern;
    });
}

AutomationSet AutomationService::automationById(AutomationKind kind, quint64 automationId) const
{
    AutomationSet result;
    const auto withId = [automationId](auto && automation) {
        return automation.id() == automationId;
    };
    switch (kind) {
    case AutomationKind::MidiCc:
        std::ranges::copy_if(m_automations.midiCc, std::back_inserter(result.midiCc), withId);
        break;
    case AutomationKind::PitchBend:
        std::ranges::copy_if(m_automations.pitchBend, std::back_inserter(result.pitchBend), withId);
        break;
    case AutomationKind::Parameter:
        std::ranges::copy_if(m_automations.parameter, std::back_inserter(result.parameter), withId);
        break;
    }
    return result;
}

AutomationService::MidiCcAutomationList AutomationService::midiCcAutomations() const
{
    return m_automations.midiCc;
}

namespace {

//! The keys every automation shares, which is everything but the controller and the output settings
//! only MIDI CC has.
QVariantMap commonAutomationVariants(const Automation & automation, const auto & interpolation, const ModulationParameters & modulation)
{
    return {
        { "pattern", static_cast<quint64>(automation.location().pattern()) },
        { "track", static_cast<quint64>(automation.location().track()) },
        { "column", static_cast<quint64>(automation.location().column()) },
        { "line0", static_cast<quint64>(interpolation.line0) },
        { "line1", static_cast<quint64>(interpolation.line1) },
        { "value0", static_cast<int>(interpolation.value0) },
        { "value1", static_cast<int>(interpolation.value1) },
        { "curve", static_cast<int>(interpolation.curve) },
        { "drawnCurve", interpolation.curve == Interpolator::CurveType::Drawn ? AutomationCurveEditor::toVariantList(interpolation.drawnCurve) : QVariantList {} },
        { "modulationType", static_cast<int>(modulation.type) },
        { "modulationCycles", modulation.cycles },
        { "modulationAmplitude", modulation.amplitude },
        { "modulationOffset", modulation.offset },
        { "modulationInverted", modulation.inverted },
        { "comment", automation.comment() }
    };
}

} // namespace

QVariantList AutomationService::midiCcAutomationsAsVariantList() const
{
    QVariantList list;
    for (auto && automation : m_automations.midiCc) {
        auto entry = commonAutomationVariants(automation, automation.interpolation(), automation.modulation());
        entry["controller"] = static_cast<int>(automation.controller());
        // The stored value, where zero means "one event per line". Both the add form and the edit
        // model map that against the song's own lines per beat, and neither is reachable here.
        entry["eventsPerBeat"] = static_cast<int>(automation.eventsPerBeat());
        entry["lineOffset"] = static_cast<int>(automation.lineOffset());
        list.append(entry);
    }
    return list;
}

QVariantList AutomationService::pitchBendAutomationsAsVariantList() const
{
    QVariantList list;
    for (auto && automation : m_automations.pitchBend) {
        auto entry = commonAutomationVariants(automation, automation.interpolation(), automation.modulation());
        // -1 for once a line, which is what an automation without the setting does
        entry["eventsPerBeat"] = automation.eventsPerBeat() ? static_cast<int>(*automation.eventsPerBeat()) : -1;
        entry["lineOffset"] = static_cast<int>(automation.lineOffset());
        list.append(entry);
    }
    return list;
}

QVariantList AutomationService::parameterAutomationsAsVariantList() const
{
    QVariantList list;
    for (auto && automation : m_automations.parameter) {
        auto entry = commonAutomationVariants(automation, automation.interpolation(), automation.modulation());
        // Positions between 0 and 1, which the shared keys would round to whole numbers
        entry["value0"] = automation.interpolation().value0;
        entry["value1"] = automation.interpolation().value1;
        entry["owner"] = ParameterAutomation::Target::ownerToString(automation.target().owner);
        entry["ownerId"] = QString::fromStdString(automation.target().ownerId);
        entry["parameter"] = QString::fromStdString(automation.target().parameter);
        entry["mode"] = static_cast<int>(automation.mode());
        entry["eventsPerBeat"] = static_cast<int>(automation.eventsPerBeat());
        entry["lineOffset"] = static_cast<int>(automation.lineOffset());
        list.append(entry);
    }
    return list;
}

AutomationService::PitchBendAutomationList AutomationService::pitchBendAutomationsByLine(quint64 pattern, quint64 track, quint64 column, quint64 line) const
{
    PitchBendAutomationList automations;
    std::ranges::copy(m_automations.pitchBend
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              auto && interpolation = automation.interpolation();
                              return location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::PitchBendAutomationList AutomationService::pitchBendAutomationsByColumn(quint64 pattern, quint64 track, quint64 column) const
{
    PitchBendAutomationList automations;
    std::ranges::copy(m_automations.pitchBend
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              return location.pattern() == pattern && location.track() == track && location.column() == column;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::PitchBendAutomationList AutomationService::pitchBendAutomationsByTrack(quint64 pattern, quint64 track) const
{
    PitchBendAutomationList automations;
    std::ranges::copy(m_automations.pitchBend
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              return location.pattern() == pattern && location.track() == track;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::PitchBendAutomationList AutomationService::pitchBendAutomationsByPattern(quint64 pattern) const
{
    PitchBendAutomationList automations;
    std::ranges::copy(m_automations.pitchBend
                        | std::views::filter([&](auto && automation) {
                              auto && location = automation.location();
                              return location.pattern() == pattern;
                          }),
                      std::back_inserter(automations));
    return automations;
}

AutomationService::PitchBendAutomationList AutomationService::pitchBendAutomations() const
{
    return m_automations.pitchBend;
}

AutomationService::EventList AutomationService::renderToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const
{
    EventList events;
    std::ranges::copy(renderMidiCcToEventsByLine(pattern, track, column, line, tick), std::back_inserter(events));
    std::ranges::copy(renderPitchBendToEventsByLine(pattern, track, column, line, tick), std::back_inserter(events));
    std::ranges::copy(renderParameterToEventsByLine(pattern, track, column, line, tick), std::back_inserter(events));
    return events;
}

int AutomationService::midiCcValueAt(const MidiCcAutomation & automation, size_t line) const
{
    const auto & location = automation.location();
    const auto & interpolation = automation.interpolation();
    const auto & modulation = automation.modulation();

    double interpolatedValue = interpolatedValueAt(interpolation, static_cast<double>(line));

    double totalModulation = 0.0;
    if (modulation.cycles > 0.f || modulation.amplitude > 0.f) {
        const double phase = interpolation.line1 > interpolation.line0 ? static_cast<double>(line - interpolation.line0) / (static_cast<double>(interpolation.line1 - interpolation.line0)) : 0;
        totalModulation = modulationValueAt(automation.id(), modulation, phase) * modulation.amplitude / 100.0; // Amplitude is a percentage
    }
    totalModulation += modulation.offset / 100.0;

    const auto maxValue = controllerMaxValue(automation.controller(), location.track());
    interpolatedValue += totalModulation * maxValue;

    return std::clamp(static_cast<int>(std::round(interpolatedValue)), 0, maxValue); // Value range of the destination
}

AutomationService::EventList AutomationService::renderMidiCcToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const
{
    EventList events;

    for (const auto & automation : m_automations.midiCc) {
        if (automation.enabled()) {
            const auto & location = automation.location();
            const auto & interpolation = automation.interpolation();
            if (location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1) {
                const auto value = midiCcValueAt(automation, line);
                events.push_back(std::make_shared<Event>(tick, MidiCcData { track, column, automation.controller(), static_cast<uint8_t>(value) }));
            }
        }
    }

    return events;
}

double AutomationService::sineModulationValue(const ModulationParameters & modulation, double phase) const
{
    return (modulation.inverted ? -1 : 1) * std::sin(phase * modulation.cycles * 2 * M_PI);
}

double AutomationService::halfSineModulationValue(const ModulationParameters & modulation, double phase) const
{
    const double raw { std::abs(std::sin(phase * modulation.cycles * M_PI)) };
    const double clean { raw < 1.0e-12 ? 0.0 : raw };
    return (modulation.inverted ? -1.0 : 1.0) * clean;
}

double AutomationService::randomModulationValue(size_t automationId, const ModulationParameters & modulation, double phase) const
{
    const int sampleIndex = static_cast<int>(std::floor(phase * modulation.cycles));
    if (sampleIndex < modulation.cycles) {
        std::mt19937 gen(static_cast<uint32_t>(automationId + sampleIndex));
        std::uniform_real_distribution<double> dist(-1.0, 1.0);
        return (modulation.inverted ? -1 : 1) * dist(gen);
    }
    return 0.0; // Return to 0
}

double AutomationService::modulationValueAt(size_t automationId, const ModulationParameters & modulation, double phase) const
{
    switch (modulation.type) {
    case ModulationParameters::ModulationType::Random:
        return randomModulationValue(automationId, modulation, phase);
    case ModulationParameters::ModulationType::HalfSine:
        return halfSineModulationValue(modulation, phase);
    case ModulationParameters::ModulationType::SineWave:
        break;
    }
    return sineModulationValue(modulation, phase);
}

int AutomationService::pitchBendValueAt(const PitchBendAutomation & automation, size_t line) const
{
    return std::clamp(static_cast<int>(std::round(pitchBendPercentageAt(automation, static_cast<double>(line)))), -100, 100);
}

double AutomationService::pitchBendPercentageAt(const PitchBendAutomation & automation, double line) const
{
    const auto & interpolation = automation.interpolation();
    const auto & modulation = automation.modulation();

    const double span = static_cast<double>(interpolation.line1) - static_cast<double>(interpolation.line0);
    const double phase = span > 0.0 ? std::clamp((line - static_cast<double>(interpolation.line0)) / span, 0.0, 1.0) : 0.0;
    double value = interpolatedValueAt(interpolation, line);

    double totalModulation = 0.0;
    if (modulation.cycles > 0.f || modulation.amplitude > 0.f) {
        totalModulation = modulationValueAt(automation.id(), modulation, phase) * modulation.amplitude / 100.0; // Amplitude is a percentage
    }
    totalModulation += modulation.offset / 100.0;
    value += totalModulation * 100.0;

    return std::clamp(value, -100.0, 100.0);
}

AutomationService::EventList AutomationService::renderPitchBendToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const
{
    EventList events;

    for (const auto & automation : m_automations.pitchBend) {
        if (automation.enabled()) {
            const auto & location = automation.location();
            const auto & interpolation = automation.interpolation();
            if (location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1) {
                const auto percentage = automation.eventsPerBeat() ? pitchBendPercentageAt(automation, static_cast<double>(line)) : static_cast<double>(pitchBendValueAt(automation, line));
                events.push_back(std::make_shared<Event>(tick, PitchBendData { track, column, percentage }));
            }
        }
    }

    return events;
}

AutomationService::EventList AutomationService::renderToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const
{
    EventList events;
    std::ranges::copy(renderMidiCcToEventsByColumn(pattern, track, column, tick, ticksPerLine, linesPerBeat), std::back_inserter(events));
    std::ranges::copy(renderPitchBendToEventsByColumn(pattern, track, column, tick, ticksPerLine, linesPerBeat), std::back_inserter(events));
    std::ranges::copy(renderParameterToEventsByColumn(pattern, track, column, tick, ticksPerLine, linesPerBeat), std::back_inserter(events));
    return events;
}

bool AutomationService::firesOnLine(size_t line, uint8_t eventsPerBeat, uint8_t lineOffset, size_t linesPerBeat)
{
    const double interval = static_cast<double>(linesPerBeat) / static_cast<double>(eventsPerBeat);
    const size_t beatRelativeLine = line % linesPerBeat;
    for (int i = 0; i < eventsPerBeat; ++i) {
        if (const size_t fireLine = (static_cast<size_t>(std::round(i * interval)) + lineOffset) % linesPerBeat; beatRelativeLine == fireLine) {
            return true;
        }
    }
    return false;
}

double AutomationService::parameterValueAt(const ParameterAutomation & automation, double line) const
{
    const auto & interpolation = automation.interpolation();
    const auto & modulation = automation.modulation();

    const double span = static_cast<double>(interpolation.line1) - static_cast<double>(interpolation.line0);
    const double phase = span > 0.0 ? std::clamp((line - static_cast<double>(interpolation.line0)) / span, 0.0, 1.0) : 0.0;
    double value = interpolatedValueAt(interpolation, line);

    // Amplitude and offset are percent of the knob's travel (or relative range).
    double totalModulation = 0.0;
    if (modulation.cycles > 0.f || modulation.amplitude > 0.f) {
        totalModulation = modulationValueAt(automation.id(), modulation, phase) * modulation.amplitude / 100.0;
    }
    totalModulation += modulation.offset / 100.0;
    value += totalModulation;

    return std::clamp(value, 0.0, ParameterAutomation::maxValueForMode(automation.mode()));
}

AutomationService::EventList AutomationService::renderParameterToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const
{
    EventList events;
    if (!m_targetResolver) {
        return events;
    }

    for (const auto & automation : m_automations.parameter) {
        const auto & location = automation.location();
        const auto & interpolation = automation.interpolation();
        if (automation.enabled() && location.pattern() == pattern && location.track() == track && location.column() == column && line >= interpolation.line0 && line <= interpolation.line1) {
            if (const auto target = m_targetResolver(automation.target()); target) {
                events.push_back(std::make_shared<Event>(tick, ParameterData { track, column, target, automation.target().parameter, automation.mode(), parameterValueAt(automation, static_cast<double>(line)) }));
            }
        }
    }

    return events;
}

AutomationService::EventList AutomationService::renderParameterToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const
{
    EventList events;
    if (!m_targetResolver || !ticksPerLine) {
        return events;
    }

    // Steps smaller than this are not heard on any control, and leaving them out keeps a sweep from
    // turning every tick of a long automation into an event.
    constexpr double smallestStep = 1.0e-4;

    for (const auto & automation : m_automations.parameter) {
        const auto & location = automation.location();
        if (!automation.enabled() || location.pattern() != pattern || location.track() != track || location.column() != column) {
            continue;
        }

        const auto target = m_targetResolver(automation.target());
        if (!target) {
            juzzlin::L(TAG).debug() << "No target for parameter automation " << automation.id() << ", skipping";
            continue;
        }

        const auto & interpolation = automation.interpolation();
        const auto pushEvent = [&](size_t eventTick, double value) {
            events.push_back(std::make_shared<Event>(eventTick, ParameterData { track, column, target, automation.target().parameter, automation.mode(), value }));
        };

        std::optional<double> previousValue;
        if (automation.eventsPerBeat() > 0) {
            // Thinned on purpose, so stepped on the line grid the way a MIDI CC automation is.
            const auto eventsPerBeat = std::min(automation.eventsPerBeat(), static_cast<uint8_t>(linesPerBeat));
            for (size_t line = interpolation.line0; line <= interpolation.line1; line++) {
                if (!firesOnLine(line, eventsPerBeat, automation.lineOffset(), linesPerBeat) && line != interpolation.line1) {
                    continue;
                }
                if (const auto value = parameterValueAt(automation, static_cast<double>(line)); !previousValue || *previousValue != value) {
                    pushEvent(tick + line * ticksPerLine, value);
                    previousValue = value;
                }
            }
        } else {
            // Every tick rather than every line: a parameter is not held to MIDI's 128 steps, and a
            // filter stepped once a line is heard as a staircase rather than a sweep.
            const size_t firstTick = interpolation.line0 * ticksPerLine;
            const size_t lastTick = interpolation.line1 * ticksPerLine;
            for (size_t lineTick = firstTick; lineTick <= lastTick; lineTick++) {
                const auto value = parameterValueAt(automation, static_cast<double>(lineTick) / static_cast<double>(ticksPerLine));
                // The last one always goes out, so the automation ends exactly where it was written to
                const bool isLast = lineTick == lastTick;
                if (!previousValue || std::abs(*previousValue - value) >= smallestStep || (isLast && *previousValue != value)) {
                    pushEvent(tick + lineTick, value);
                    previousValue = value;
                }
            }
        }
    }

    return events;
}

AutomationService::EventList AutomationService::renderMidiCcToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const
{
    EventList events;

    for (const auto & automation : m_automations.midiCc) {
        if (automation.enabled()) {
            const auto & location = automation.location();
            const auto & interpolation = automation.interpolation();
            if (location.pattern() == pattern && location.track() == track && location.column() == column) {
                const uint8_t eventsPerBeat = automation.eventsPerBeat() > 0 ? std::min(automation.eventsPerBeat(), static_cast<uint8_t>(linesPerBeat)) : static_cast<uint8_t>(linesPerBeat);
                const double interval = static_cast<double>(linesPerBeat) / static_cast<double>(eventsPerBeat);

                juzzlin::L(TAG).debug() << "Rendering MidiCcAutomation " << automation.id() << ": eventsPerBeat=" << (int)eventsPerBeat << ", interval=" << interval << ", lineOffset=" << (int)automation.lineOffset();

                std::optional<int> prevValue;
                for (size_t line = interpolation.line0; line <= interpolation.line1; line++) {
                    if (!firesOnLine(line, eventsPerBeat, automation.lineOffset(), linesPerBeat) && line != interpolation.line1) {
                        continue;
                    }

                    juzzlin::L(TAG).trace() << "Firing event for MidiCcAutomation " << automation.id() << " on line " << line;

                    if (const auto value = midiCcValueAt(automation, line); !prevValue || *prevValue != value) {
                        events.push_back(std::make_shared<Event>(tick + line * ticksPerLine, MidiCcData { track, column, automation.controller(), static_cast<uint8_t>(value) }));
                        prevValue = value;
                    }
                }
            }
        }
    }

    return events;
}

AutomationService::EventList AutomationService::renderPitchBendToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const
{
    EventList events;
    if (!ticksPerLine) {
        return events;
    }

    // A fraction of the whole bend range, so the same whatever resolution the bend is sent at. Finer
    // than any ear follows at ordinary bend ranges, and coarse enough that a slow bend sends at most
    // a few thousand events however long it takes.
    constexpr double smallestStep = 200.0 / 4096.0;

    for (const auto & automation : m_automations.pitchBend) {
        const auto & location = automation.location();
        if (!automation.enabled() || location.pattern() != pattern || location.track() != track || location.column() != column) {
            continue;
        }

        const auto & interpolation = automation.interpolation();
        const auto pushEvent = [&](size_t eventTick, double percentage) {
            events.push_back(std::make_shared<Event>(eventTick, PitchBendData { track, column, percentage }));
        };

        std::optional<double> previousValue;
        if (const auto eventsPerBeat = automation.eventsPerBeat(); !eventsPerBeat) {
            // Once a line in whole percent, exactly as before the setting existed
            for (size_t line = interpolation.line0; line <= interpolation.line1; line++) {
                if (const auto value = static_cast<double>(pitchBendValueAt(automation, line)); !previousValue || *previousValue != value) {
                    pushEvent(tick + line * ticksPerLine, value);
                    previousValue = value;
                }
            }
        } else if (*eventsPerBeat > 0) {
            const auto thinnedEventsPerBeat = std::min(*eventsPerBeat, static_cast<uint8_t>(linesPerBeat));
            for (size_t line = interpolation.line0; line <= interpolation.line1; line++) {
                if (!firesOnLine(line, thinnedEventsPerBeat, automation.lineOffset(), linesPerBeat) && line != interpolation.line1) {
                    continue;
                }
                if (const auto value = pitchBendPercentageAt(automation, static_cast<double>(line)); !previousValue || *previousValue != value) {
                    pushEvent(tick + line * ticksPerLine, value);
                    previousValue = value;
                }
            }
        } else {
            const size_t firstTick = interpolation.line0 * ticksPerLine;
            const size_t lastTick = interpolation.line1 * ticksPerLine;
            for (size_t lineTick = firstTick; lineTick <= lastTick; lineTick++) {
                const auto value = pitchBendPercentageAt(automation, static_cast<double>(lineTick) / static_cast<double>(ticksPerLine));
                // The last one always goes out, so the bend ends exactly where it was written to
                const bool isLast = lineTick == lastTick;
                if (!previousValue || std::abs(*previousValue - value) >= smallestStep || (isLast && *previousValue != value)) {
                    pushEvent(tick + lineTick, value);
                    previousValue = value;
                }
            }
        }
    }

    return events;
}

void AutomationService::clear()
{
    juzzlin::L(TAG).info() << "Clearing";

    m_automations = {};
}

void AutomationService::deletePatterns(const std::set<size_t> & patternsToDelete)
{
    juzzlin::L(TAG).info() << "Deleting automations for patterns: " << patternsToDelete.size();

    std::erase_if(m_automations.midiCc, [&](auto && automation) {
        return patternsToDelete.contains(automation.location().pattern());
    });

    std::erase_if(m_automations.pitchBend, [&](auto && automation) {
        return patternsToDelete.contains(automation.location().pattern());
    });

    std::erase_if(m_automations.parameter, [&](auto && automation) {
        return patternsToDelete.contains(automation.location().pattern());
    });
}

void AutomationService::notifyChangedLines(quint64 pattern, quint64 track, quint64 column, quint64 line0, quint64 line1)
{
    for (auto line = line0; line <= line1; line++) {
        Position changedPosition;
        changedPosition.pattern = pattern;
        changedPosition.track = track;
        changedPosition.column = column;
        changedPosition.line = line;
        emit lineDataChanged(changedPosition);
    }
}

void AutomationService::notifyChangedLines(const MidiCcAutomation & automation)
{
    const auto location = automation.location();
    const auto interpolation = automation.interpolation();
    notifyChangedLines(location.pattern(), location.track(), location.column(), interpolation.line0, interpolation.line1);
}

void AutomationService::notifyChangedLinesMerged(const MidiCcAutomation & automation1, const MidiCcAutomation & automation2)
{
    const auto location = automation1.location();
    const auto interpolation1 = automation1.interpolation();
    const auto interpolation2 = automation2.interpolation();
    notifyChangedLines(location.pattern(), location.track(), location.column(), std::min(interpolation1.line0, interpolation2.line0), std::max(interpolation1.line1, interpolation2.line1));
}

void AutomationService::notifyChangedLines(const PitchBendAutomation & automation)
{
    const auto location = automation.location();
    const auto interpolation = automation.interpolation();
    notifyChangedLines(location.pattern(), location.track(), location.column(), interpolation.line0, interpolation.line1);
}

void AutomationService::notifyChangedLinesMerged(const PitchBendAutomation & automation1, const PitchBendAutomation & automation2)
{
    const auto location = automation1.location();
    const auto interpolation1 = automation1.interpolation();
    const auto interpolation2 = automation2.interpolation();
    notifyChangedLines(location.pattern(), location.track(), location.column(), std::min(interpolation1.line0, interpolation2.line0), std::max(interpolation1.line1, interpolation2.line1));
}

void AutomationService::notifyChangedLines(const ParameterAutomation & automation)
{
    const auto location = automation.location();
    const auto interpolation = automation.interpolation();
    notifyChangedLines(location.pattern(), location.track(), location.column(), interpolation.line0, interpolation.line1);
}

void AutomationService::notifyChangedLinesMerged(const ParameterAutomation & automation1, const ParameterAutomation & automation2)
{
    // Either end may have moved, and the old location may differ from the new one
    notifyChangedLines(automation1);
    notifyChangedLines(automation2);
}

void AutomationService::deserializeFromXml(ProjectReader & reader)
{
    juzzlin::L(TAG).info() << "Deserializing";
    m_automations = {};
    while (!(reader.isEndElement() && !reader.name().compare(Constants::NahdXml::xmlKeyAutomation()))) {
        if (reader.isStartElement() && !reader.name().compare(Constants::NahdXml::xmlKeyMidiCcAutomation())) {
            if (const auto automation = MidiCcAutomation::deserializeFromXml(reader); automation) {
                automation->setId(m_automations.midiCc.size() + 1); // Assign id on-the-fly
                m_automations.midiCc.push_back(*automation);
            }
        } else if (reader.isStartElement() && !reader.name().compare(Constants::NahdXml::xmlKeyPitchBendAutomation())) {
            if (const auto automation = PitchBendAutomation::deserializeFromXml(reader); automation) {
                automation->setId(m_automations.pitchBend.size() + 1); // Assign id on-the-fly
                m_automations.pitchBend.push_back(*automation);
            }
        } else if (reader.isStartElement() && !reader.name().compare(Constants::NahdXml::xmlKeyParameterAutomation())) {
            if (const auto automation = ParameterAutomation::deserializeFromXml(reader); automation) {
                automation->setId(m_automations.parameter.size() + 1); // Assign id on-the-fly
                m_automations.parameter.push_back(*automation);
            }
        }
        reader.readNext();
    }
}

void AutomationService::serializeToXml(ProjectWriter & writer) const
{
    juzzlin::L(TAG).info() << "Serializing";

    writer.writeStartElement(Constants::NahdXml::xmlKeyAutomation());

    for (const auto & automation : m_automations.midiCc) {
        automation.serializeToXml(writer);
    }

    for (const auto & automation : m_automations.pitchBend) {
        automation.serializeToXml(writer);
    }

    for (const auto & automation : m_automations.parameter) {
        automation.serializeToXml(writer);
    }

    writer.writeEndElement(); // AutomationService
}

} // namespace noteahead
