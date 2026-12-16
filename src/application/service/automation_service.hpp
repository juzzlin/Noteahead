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

#ifndef AUTOMATION_SERVICE_HPP
#define AUTOMATION_SERVICE_HPP

#include <QObject>
#include <QVariantList>

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "../../domain/midi/midi_cc_automation.hpp"
#include "../../domain/midi/pitch_bend_automation.hpp"
#include "../../domain/tracker/automation_set.hpp"
#include "../../domain/tracker/event.hpp"
#include "../../domain/tracker/parameter_automation.hpp"

namespace noteahead {

class ProjectReader;
class ProjectWriter;

struct Position;

class ParameterAutomationTarget;
class PropertyService;

class AutomationService : public QObject
{
    Q_OBJECT

public:
    AutomationService(std::shared_ptr<PropertyService> propertyService);

    //! Resolves the MIDI port a track plays through.
    //!
    //! Value ranges are per port — an internal device may accept more than MIDI 1.0 allows — and
    //! that range is not only a clamp here but the scale modulation depth is measured against, so
    //! rendering has to know the destination. Injected rather than depended on directly to keep
    //! this service out of the song's business.
    using PortNameResolver = std::function<QString(size_t track)>;
    void setPortNameResolver(PortNameResolver resolver);

    //! Finds the effect or device a parameter automation names. Injected for the same reason as the
    //! port resolver: where those live is the device service's business, not this one's. Without
    //! it, or for a target that is gone, a parameter automation renders nothing.
    using TargetResolver = std::function<std::shared_ptr<ParameterAutomationTarget>(const ParameterAutomation::Target & target)>;
    void setTargetResolver(TargetResolver resolver);

    void clear();

    void deletePatterns(const std::set<size_t> & patternsToDelete);

    // <-- API for QML/UI -->

    //! Adds automation for MIDI CC events.
    //! \param value0 Start value from 0 to 127.
    //! \param value1 End value from 0 to 127.
    Q_INVOKABLE quint64 addMidiCcAutomation(quint64 pattern, quint64 track, quint64 column, quint8 controller, quint64 line0, quint64 line1, quint8 value0, quint8 value1, QString comment, bool enabled, quint8 eventsPerBeat, quint8 lineOffset);
    Q_INVOKABLE quint64 addMidiCcAutomation(quint64 pattern, quint64 track, quint64 column, quint8 controller, quint64 line0, quint64 line1, quint8 value0, quint8 value1, QString comment, quint8 eventsPerBeat, quint8 lineOffset);
    quint64 addMidiCcAutomation(const MidiCcAutomation & automation);
    void addMidiCcAutomationWithId(const MidiCcAutomation & automation);
    Q_INVOKABLE void addMidiCcModulation(quint64 automationId, int type, quint64 cycles, float amplitude, float offset, bool inverted);
    //! Sets the interpolation curve of an automation that already exists, so the add dialogs can pick
    //! one without every add overload having to carry it. \param curve An Interpolator::CurveType.
    Q_INVOKABLE void setMidiCcAutomationCurve(quint64 automationId, int curve);

    //! Adds automation for MIDI pitch bend.
    //! \param value0 Start value from -100% to +100%.
    //! \param value1 End value from -100% to +100%.
    Q_INVOKABLE quint64 addPitchBendAutomation(quint64 pattern, quint64 track, quint64 column, quint64 line0, quint64 line1, int value0, int value1, QString comment, bool enabled);
    Q_INVOKABLE quint64 addPitchBendAutomation(quint64 pattern, quint64 track, quint64 column, quint64 line0, quint64 line1, int value0, int value1, QString comment);
    quint64 addPitchBendAutomation(const PitchBendAutomation & automation);
    void addPitchBendAutomationWithId(const PitchBendAutomation & automation);
    Q_INVOKABLE void addPitchBendModulation(quint64 automationId, int type, quint64 cycles, float amplitude, float offset, bool inverted);
    //! \see setMidiCcAutomationCurve
    Q_INVOKABLE void setPitchBendAutomationCurve(quint64 automationId, int curve);
    //! A negative @p eventsPerBeat sends once a line, 0 is smooth. \see PitchBendAutomation::eventsPerBeat
    Q_INVOKABLE void setPitchBendAutomationEventsPerBeat(quint64 automationId, int eventsPerBeat, quint8 lineOffset);
    //! Makes the curve Drawn, through @p nodes ([{ line, value }, ...]), fitted to the automation's
    //! lines, whose ends become its start and end values. For the add forms, which draw a curve
    //! before there is an automation to hold it.
    Q_INVOKABLE void setMidiCcAutomationDrawnCurve(quint64 automationId, const QVariantList & nodes);
    Q_INVOKABLE void setPitchBendAutomationDrawnCurve(quint64 automationId, const QVariantList & nodes);
    Q_INVOKABLE void setParameterAutomationDrawnCurve(quint64 automationId, const QVariantList & nodes);
    //! Every automation of the song, flattened into what QML can read straight off a plain list.
    //!
    //! Deliberately not routed through MidiCcAutomationsModel: that model is what the edit dialogs
    //! hold, and a second reader re-scoping it would pull the list out from under an edit in
    //! progress. A snapshot has no such tie, and copying from an automation never writes to it.
    //!
    //! Location keys are included for naming the row; a copy leaves them behind, since the automation
    //! being written belongs where its own form was opened.
    Q_INVOKABLE QVariantList midiCcAutomationsAsVariantList() const;
    Q_INVOKABLE QVariantList pitchBendAutomationsAsVariantList() const;
    //! Values are knob positions as stored, and the target comes as owner, ownerId and parameter.
    Q_INVOKABLE QVariantList parameterAutomationsAsVariantList() const;

    Q_INVOKABLE bool hasAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    Q_INVOKABLE double automationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const;

    //! One automation's value on each line of a range, normalized to 0..1 so MIDI CC and pitch bend
    //! share an axis. Lines the automation does not cover are left unset, which is what makes the
    //! drawn curve stop at its ends instead of running to the edge of the pattern.
    //! Which list an automation id belongs to: ids are only unique within one kind.
    enum class AutomationKind
    {
        MidiCc,
        PitchBend,
        Parameter
    };

    struct AutomationCurve
    {
        quint64 id { 0 };
        AutomationKind kind { AutomationKind::MidiCc };
        //! Set by whoever asked, not here: a curve is a ghost by virtue of being drawn in a pattern
        //! peek rather than by anything about the automation itself.
        bool isGhost { false };
        //! Where this automation sits among the ones its own pattern has on the column. What the
        //! renderer picks a color by, so a pattern looks the same whether it is the one being
        //! edited or one peeked at from its neighbor.
        size_t indexInPattern { 0 };
        std::vector<std::optional<double>> values;
    };

    using AutomationCurveList = std::vector<AutomationCurve>;
    //! Every automation on a column, sampled per line. One call per repaint rather than one per
    //! line per automation, since sampling walks the automation list and applies its modulation.
    AutomationCurveList automationCurves(quint64 pattern, quint64 track, quint64 column, quint64 startLine, quint64 endLine) const;

    using MidiCcAutomationList = std::vector<MidiCcAutomation>;
    MidiCcAutomationList midiCcAutomationsByLine(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    MidiCcAutomationList midiCcAutomationsByColumn(quint64 pattern, quint64 track, quint64 column) const;
    MidiCcAutomationList midiCcAutomationsByTrack(quint64 pattern, quint64 track) const;
    MidiCcAutomationList midiCcAutomationsByPattern(quint64 pattern) const;
    MidiCcAutomationList midiCcAutomations() const;

    using PitchBendAutomationList = std::vector<PitchBendAutomation>;
    PitchBendAutomationList pitchBendAutomationsByLine(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    PitchBendAutomationList pitchBendAutomationsByColumn(quint64 pattern, quint64 track, quint64 column) const;
    PitchBendAutomationList pitchBendAutomationsByTrack(quint64 pattern, quint64 track) const;
    PitchBendAutomationList pitchBendAutomationsByPattern(quint64 pattern) const;
    PitchBendAutomationList pitchBendAutomations() const;

    //! Automations that drive a parameter directly rather than through MIDI. See ParameterAutomation.
    using ParameterAutomationList = std::vector<ParameterAutomation>;
    quint64 addParameterAutomation(const ParameterAutomation & automation);
    //! The add dialog's way in. Values are knob positions, 0 to 1, whichever the mode; the dialog
    //! converts from the units it shows them in.
    Q_INVOKABLE quint64 addParameterAutomation(quint64 pattern, quint64 track, quint64 column, const QString & owner, const QString & ownerId, const QString & parameter, int mode, quint64 line0, quint64 line1, double value0, double value1, int curve, const QString & comment, quint8 eventsPerBeat, quint8 lineOffset);
    Q_INVOKABLE void addParameterModulation(quint64 automationId, int type, quint64 cycles, float amplitude, float offset, bool inverted);
    void addParameterAutomationWithId(const ParameterAutomation & automation);
    ParameterAutomationList parameterAutomationsByColumn(quint64 pattern, quint64 track, quint64 column) const;
    ParameterAutomationList parameterAutomationsForDevice(const std::string & deviceUuid) const;
    ParameterAutomationList parameterAutomations() const;

    //! Every kind at once, where an automation is anywhere on the given line, column, track or
    //! pattern. What copying, pasting and undoing work with. See AutomationSet.
    AutomationSet automationsByLine(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    AutomationSet automationsByColumn(quint64 pattern, quint64 track, quint64 column) const;
    AutomationSet automationsByTrack(quint64 pattern, quint64 track) const;
    AutomationSet automationsByPattern(quint64 pattern) const;
    //! The automation of @p kind with id @p automationId, or an empty set when there is none.
    AutomationSet automationById(AutomationKind kind, quint64 automationId) const;

    using EventS = std::shared_ptr<Event>;
    using EventList = std::vector<EventS>;
    EventList renderToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const;
    EventList renderToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const;

    void deserializeFromXml(ProjectReader & reader);
    void serializeToXml(ProjectWriter & writer) const;

public slots:
    void deleteMidiCcAutomation(const MidiCcAutomation & automationToDelete);
    void updateMidiCcAutomation(const MidiCcAutomation & updatedAutomation);
    void deletePitchBendAutomation(const PitchBendAutomation & automationToDelete);
    void updatePitchBendAutomation(const PitchBendAutomation & updatedAutomation);
    void deleteParameterAutomation(const ParameterAutomation & automationToDelete);
    void updateParameterAutomation(const ParameterAutomation & updatedAutomation);

signals:
    void lineDataChanged(const Position & position);

private:
    bool hasMidiCcAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    bool hasPitchBendAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    bool hasParameterAutomations(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    double midiCcAutomationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    double pitchBendAutomationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    double parameterAutomationWeight(quint64 pattern, quint64 track, quint64 column, quint64 line) const;
    //! Interpolation plus modulation for one automation on one line, in the automation's own units.
    //! Shared with the event rendering so what is drawn cannot drift from what is played.
    int midiCcValueAt(const MidiCcAutomation & automation, size_t line) const;
    //! Rounded to whole percent, as every automation saved before Events per Beat was played.
    int pitchBendValueAt(const PitchBendAutomation & automation, size_t line) const;
    void notifyChangedLines(quint64 pattern, quint64 track, quint64 column, quint64 line0, quint64 line1);
    //! The one body of the three set*AutomationDrawnCurve()
    void setDrawnCurve(auto & automations, quint64 automationId, const QVariantList & nodes);
    void notifyChangedLines(const MidiCcAutomation & automation);
    void notifyChangedLinesMerged(const MidiCcAutomation & automation1, const MidiCcAutomation & automation2);
    void notifyChangedLines(const PitchBendAutomation & automation);
    void notifyChangedLinesMerged(const PitchBendAutomation & automation1, const PitchBendAutomation & automation2);
    void notifyChangedLines(const ParameterAutomation & automation);
    void notifyChangedLinesMerged(const ParameterAutomation & automation1, const ParameterAutomation & automation2);
    EventList renderMidiCcToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const;
    EventList renderPitchBendToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const;
    EventList renderMidiCcToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const;
    EventList renderPitchBendToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const;
    EventList renderParameterToEventsByLine(size_t pattern, size_t track, size_t column, size_t line, size_t tick) const;
    EventList renderParameterToEventsByColumn(size_t pattern, size_t track, size_t column, size_t tick, size_t ticksPerLine, size_t linesPerBeat) const;

    //! Interpolation plus modulation of a parameter automation at a point that may fall between
    //! lines, as a knob position.
    double parameterValueAt(const ParameterAutomation & automation, double line) const;

    //! Interpolation plus modulation of a pitch bend automation at a point that may fall between
    //! lines, in percent and unrounded.
    double pitchBendPercentageAt(const PitchBendAutomation & automation, double line) const;

    //! Whether an automation thinned to @p eventsPerBeat, shifted by @p lineOffset, fires on @p line.
    static bool firesOnLine(size_t line, uint8_t eventsPerBeat, uint8_t lineOffset, size_t linesPerBeat);

    double sineModulationValue(const ModulationParameters & modulation, double phase) const;
    double halfSineModulationValue(const ModulationParameters & modulation, double phase) const;
    double randomModulationValue(size_t automationId, const ModulationParameters & modulation, double phase) const;
    double modulationValueAt(size_t automationId, const ModulationParameters & modulation, double phase) const;

    //! Value range of a controller at the given track's destination.
    int controllerMaxValue(uint8_t controller, size_t track) const;

    AutomationSet m_automations;
    std::shared_ptr<PropertyService> m_propertyService;
    PortNameResolver m_portNameResolver;
    TargetResolver m_targetResolver;
};

} // namespace noteahead

#endif // AUTOMATION_SERVICE_HPP
