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

#include "song_diff.hpp"

#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"

#include <QMap>
#include <QXmlStreamReader>

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace noteahead {

namespace {

namespace Xml = Constants::NahdXml;

struct Node
{
    QString tag;
    QMap<QString, QString> attributes;
    QString text;
    std::vector<std::unique_ptr<Node>> children;
    Node * parent = nullptr;

    QString attribute(const QString & name) const
    {
        return attributes.value(name);
    }

    bool hasAttribute(const QString & name) const
    {
        return attributes.contains(name);
    }
};

using NodeU = std::unique_ptr<Node>;

NodeU parse(const QString & xml)
{
    QXmlStreamReader reader { xml };
    NodeU root;
    Node * current = nullptr;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            auto node = std::make_unique<Node>();
            node->tag = reader.name().toString();
            for (auto && attribute : reader.attributes()) {
                node->attributes.insert(attribute.name().toString(), attribute.value().toString());
            }
            node->parent = current;
            const auto pointer = node.get();
            if (current) {
                current->children.push_back(std::move(node));
            } else if (!root) {
                root = std::move(node);
            }
            current = pointer;
        } else if (reader.isCharacters() && !reader.isWhitespace() && current) {
            current->text += reader.text().toString();
        } else if (reader.isEndElement() && current) {
            current = current->parent;
        }
    }
    // A file cut short still compares as far as it goes
    return root;
}

//! What an element is matched by in the other version. Empty for one that is matched by its place
//! among the elements of its kind.
QString identity(const Node & node)
{
    if (node.tag == Xml::xmlKeyAudioClip()) {
        // The id of a deleted clip is given to the next one, but a take is named by its time
        return node.attribute(Xml::xmlKeyId()) + '/' + node.attribute(Xml::xmlKeyName());
    }
    if (node.tag == Xml::xmlKeyData()) {
        return node.attribute(Xml::xmlKeySamplePath());
    }
    for (auto && key : { Xml::xmlKeyUuid(), Xml::xmlKeyId() }) {
        if (node.hasAttribute(key)) {
            return node.attribute(key);
        }
    }
    if (node.tag == Xml::xmlKeySend()) {
        return node.attribute(Xml::xmlKeyDeviceSlot()) + '/' + node.attribute(Xml::xmlKeySubIndex()) + '/' + node.attribute(Xml::xmlKeyEffectSlot());
    }
    if (node.hasAttribute(Xml::xmlKeyTrackAttr()) && node.hasAttribute(Xml::xmlKeyColumnAttr())) {
        return node.attribute(Xml::xmlKeyTrackAttr()) + '/' + node.attribute(Xml::xmlKeyColumnAttr());
    }
    for (auto && key : { Xml::xmlKeyIndex(), Xml::xmlKeySlot(), Xml::xmlKeyName() }) {
        if (node.hasAttribute(key)) {
            return node.attribute(key);
        }
    }
    return {};
}

std::map<QString, const Node *> keyedChildren(const Node & node)
{
    std::map<QString, const Node *> keyed;
    std::map<QString, int> ordinals;
    for (auto && child : node.children) {
        const auto id = identity(*child);
        auto key = child->tag + '\x1f' + id;
        if (id.isEmpty() || keyed.contains(key)) {
            key += '#' + QString::number(ordinals[key]++);
        }
        keyed[key] = child.get();
    }
    return keyed;
}

enum class Kind
{
    Added,
    Removed,
    Changed
};

//! One difference: an element added or removed, or an attribute or the text of an element in both
//! versions changed. The node is the new one, but for a removed element the old one.
struct Event
{
    Kind kind;
    const Node * node;
    QString attribute;
    QString oldValue;
    QString newValue;
};

//! Attributes that say which build wrote the file or how it describes a value, not what the user did
bool isIgnoredAttribute(const Node & node, const QString & attribute)
{
    if (node.tag == Xml::xmlKeyProject()) {
        return true;
    }
    if (node.tag == Xml::xmlKeySong()) {
        return attribute == Xml::xmlKeyTimeSpent();
    }
    if (node.tag == Xml::xmlKeyParameter()) {
        return attribute != Xml::xmlKeyValue();
    }
    if (node.tag == Xml::xmlKeyDevice()) {
        return attribute == Xml::xmlKeyTypeName() || attribute == Xml::xmlKeyCategory();
    }
    if (node.tag == Xml::xmlKeyTrack() || node.tag == Xml::xmlKeyColumn()) {
        // Follow the pattern's length and the columns added
        return attribute == Xml::xmlKeyLineCount() || attribute == Xml::xmlKeyColumnCount();
    }
    if (node.tag == Xml::xmlKeyPattern()) {
        return attribute == Xml::xmlKeyTrackCount();
    }
    if (node.tag == Xml::xmlKeyAudioClip()) {
        // Follows where the song and the audio are saved
        return attribute == Xml::xmlKeyAudioClipFilePath();
    }
    return false;
}

//! An element added or removed. Notes come and go in their lines, so a container of lines that
//! comes or goes, as the columns of a track that had no notes yet, is the lines it holds. The same
//! goes for audio clips.
//! @p withinContainer: whether @p node came or went with a container, so that a column in it was
//! written into rather than added.
void addOrRemove(Kind kind, const Node & node, std::vector<Event> & events, bool withinContainer = false)
{
    const auto isContainer = node.tag == Xml::xmlKeyColumns() || node.tag == Xml::xmlKeyLines() || node.tag == Xml::xmlKeyAudioClips() || (withinContainer && node.tag == Xml::xmlKeyColumn());
    if (!isContainer) {
        events.push_back({ kind, &node, {}, {}, {} });
        return;
    }
    for (auto && child : node.children) {
        if (child->tag != Xml::xmlKeyColumnSettings()) {
            addOrRemove(kind, *child, events, true);
        }
    }
}

void compare(const Node & oldNode, const Node & newNode, std::vector<Event> & events)
{
    auto attributes = oldNode.attributes.keys() + newNode.attributes.keys();
    attributes.removeDuplicates();
    for (auto && attribute : attributes) {
        const auto oldValue = oldNode.attributes.value(attribute);
        const auto newValue = newNode.attributes.value(attribute);
        if (oldValue != newValue && !isIgnoredAttribute(newNode, attribute)) {
            events.push_back({ Kind::Changed, &newNode, attribute, oldValue, newValue });
        }
    }
    if (oldNode.text != newNode.text) {
        events.push_back({ Kind::Changed, &newNode, {}, oldNode.text, newNode.text });
    }

    const auto oldChildren = keyedChildren(oldNode);
    const auto newChildren = keyedChildren(newNode);
    for (auto && [key, oldChild] : oldChildren) {
        if (const auto match = newChildren.find(key); match != newChildren.end()) {
            compare(*oldChild, *match->second, events);
        } else {
            addOrRemove(Kind::Removed, *oldChild, events);
        }
    }
    for (auto && [key, newChild] : newChildren) {
        if (!oldChildren.contains(key)) {
            addOrRemove(Kind::Added, *newChild, events);
        }
    }
}

//! The closest of @p node and its ancestors that is a @p tag, or nullptr
const Node * enclosing(const Node * node, const QString & tag)
{
    while (node && node->tag != tag) {
        node = node->parent;
    }
    return node;
}

const Node * root(const Node * node)
{
    while (node->parent) {
        node = node->parent;
    }
    return node;
}

//! Whether @p node is within a @p tag that is the child of a @p parentTag
bool isWithin(const Node * node, const QString & tag, const QString & parentTag)
{
    for (; node && node->parent; node = node->parent) {
        if (node->tag == tag && node->parent->tag == parentTag) {
            return true;
        }
    }
    return false;
}

//! Whether @p data is the audio of a clip in its version of the song
bool isAudioOfClip(const Node & data, const Node & node)
{
    if (node.tag == Xml::xmlKeyAudioClip()) {
        return node.attribute(Xml::xmlKeyAudioClipFilePath()) == data.attribute(Xml::xmlKeySamplePath());
    }
    return std::ranges::any_of(node.children, [&data](auto && child) { return isAudioOfClip(data, *child); });
}

//! Names listed in full when there are few, otherwise counted
QString nameList(const std::set<QString> & names)
{
    if (names.size() > 3) {
        return SongDiff::tr("%n parameter(s)", nullptr, static_cast<int>(names.size()));
    }
    return QStringList { names.begin(), names.end() }.join(", ");
}

//! Collects the differences under what the user edited, and words them
class Summary
{
public:
    Summary(const SongDiff::NameResolver & nameResolver)
      : m_nameResolver { nameResolver }
    {
    }

    void add(const Event & event)
    {
        const auto node = event.node;
        if (enclosing(node, Xml::xmlKeyAudioRecorder())) {
            // Where the last recording went, not a change to the song
            return;
        }
        if (node->tag == Xml::xmlKeyData() && event.kind != Kind::Changed && isAudioOfClip(*node, *root(node))) {
            // Comes and goes with the clip, which tells of it
            return;
        }
        if (node->tag == Xml::xmlKeySong() && event.kind == Kind::Changed) {
            addSongChange(event);
        } else if (enclosing(node, Xml::xmlKeyNotes())) {
            m_notesChanged = true;
        } else if (enclosing(node, Xml::xmlKeyRenderSettings())) {
            m_renderSettingsChanged = true;
        } else if (enclosing(node, Xml::xmlKeyMetadata())) {
            m_metadataChanged = true;
        } else if (enclosing(node, Xml::xmlKeySongSettings())) {
            m_songSettingsChanged = true;
        } else if (enclosing(node, Xml::xmlKeyPlayOrder())) {
            m_playOrderChanged = true;
        } else if (enclosing(node, Xml::xmlKeyMixer())) {
            m_mixerChanged = true;
        } else if (enclosing(node, Xml::xmlKeySideChain())) {
            m_sideChainChanged = true;
        } else if (enclosing(node, Xml::xmlKeyAutomation())) {
            addAutomationChange(event);
        } else if (enclosing(node, Xml::xmlKeyPatterns())) {
            addPatternChange(event);
        } else if (enclosing(node, Xml::xmlKeyDevices())) {
            addDeviceChange(event);
        } else {
            m_otherChanged = true;
        }
    }

    QStringList changes() const
    {
        QStringList changes;
        for (auto && name : m_tracksAdded) {
            changes << SongDiff::tr("Add track %1").arg(name);
        }
        for (auto && name : m_tracksRemoved) {
            changes << SongDiff::tr("Remove track %1").arg(name);
        }
        for (auto && [oldName, newName] : m_tracksRenamed) {
            changes << SongDiff::tr("Rename track %1 to %2").arg(oldName, newName);
        }
        for (auto && pattern : m_patternsAdded) {
            changes << SongDiff::tr("Add pattern %1").arg(pattern);
        }
        for (auto && pattern : m_patternsRemoved) {
            changes << SongDiff::tr("Remove pattern %1").arg(pattern);
        }
        for (auto && [pattern, name] : m_patternsRenamed) {
            changes << SongDiff::tr("Rename pattern %1 to %2").arg(pattern, name);
        }
        for (auto && [pattern, length] : m_patternLengths) {
            changes << SongDiff::tr("Pattern %1: length %2 → %3 lines").arg(pattern, length.first, length.second);
        }
        for (auto && [pattern, tracks] : m_noteEdits) {
            QStringList edits;
            for (auto && [track, lines] : tracks) {
                edits << SongDiff::tr("%1 (%n line(s))", nullptr, static_cast<int>(lines.size())).arg(track);
            }
            changes << SongDiff::tr("Pattern %1: edit %2").arg(QString::number(pattern), edits.join(", "));
        }
        changes << audioClipChanges();
        if (!m_columnsAdded.empty()) {
            changes << SongDiff::tr("Add columns to %1").arg(QStringList { m_columnsAdded.begin(), m_columnsAdded.end() }.join(", "));
        }
        if (!m_columnsRemoved.empty()) {
            changes << SongDiff::tr("Remove columns from %1").arg(QStringList { m_columnsRemoved.begin(), m_columnsRemoved.end() }.join(", "));
        }
        if (!m_columnsRenamed.empty()) {
            changes << SongDiff::tr("Rename columns on %1").arg(QStringList { m_columnsRenamed.begin(), m_columnsRenamed.end() }.join(", "));
        }
        changes << m_songChanges;
        changes << deviceChanges();
        changes << m_effectChanges;
        for (auto && [device, parameters] : m_deviceParameters) {
            changes << SongDiff::tr("%1: %2").arg(device, nameList(parameters));
        }
        for (auto && [effect, parameters] : m_effectParameters) {
            changes << SongDiff::tr("%1: %2").arg(effect, nameList(parameters));
        }
        for (auto && device : m_deviceSettingsChanged) {
            changes << SongDiff::tr("%1: settings").arg(device);
        }
        if (!m_instrumentsChanged.empty()) {
            changes << SongDiff::tr("Instrument settings on %1").arg(QStringList { m_instrumentsChanged.begin(), m_instrumentsChanged.end() }.join(", "));
        }
        if (!m_columnSettingsChanged.empty()) {
            changes << SongDiff::tr("Column settings on %1").arg(QStringList { m_columnSettingsChanged.begin(), m_columnSettingsChanged.end() }.join(", "));
        }
        if (m_automationsAdded) {
            changes << SongDiff::tr("Add %n automation(s)", nullptr, m_automationsAdded);
        }
        if (m_automationsRemoved) {
            changes << SongDiff::tr("Remove %n automation(s)", nullptr, m_automationsRemoved);
        }
        if (!m_automationsEdited.empty()) {
            changes << SongDiff::tr("Edit %n automation(s)", nullptr, static_cast<int>(m_automationsEdited.size()));
        }
        if (m_sendsChanged) {
            changes << SongDiff::tr("Edit send levels");
        }
        if (m_mixerChanged) {
            changes << SongDiff::tr("Edit the mixer");
        }
        if (m_sideChainChanged) {
            changes << SongDiff::tr("Edit side-chains");
        }
        if (m_playOrderChanged) {
            changes << SongDiff::tr("Edit the play order");
        }
        if (m_metadataChanged) {
            changes << SongDiff::tr("Edit the song info");
        }
        if (m_notesChanged) {
            changes << SongDiff::tr("Edit the song notes");
        }
        if (m_songSettingsChanged) {
            changes << SongDiff::tr("Edit the song settings");
        }
        if (m_renderSettingsChanged) {
            changes << SongDiff::tr("Edit the render settings");
        }
        if (m_otherChanged) {
            changes << SongDiff::tr("Other changes");
        }
        changes.removeDuplicates();
        return changes;
    }

private:
    //! What happened to an audio clip. One both moved and edited is edited, so the order matters.
    enum class AudioClipChange
    {
        Added,
        Removed,
        Moved,
        Edited
    };

    static QString audioClipChangeText(AudioClipChange change, int count)
    {
        switch (change) {
        case AudioClipChange::Added:
            return SongDiff::tr("Pattern %1: add %n audio clip(s) to %2", nullptr, count);
        case AudioClipChange::Removed:
            return SongDiff::tr("Pattern %1: remove %n audio clip(s) from %2", nullptr, count);
        case AudioClipChange::Moved:
            return SongDiff::tr("Pattern %1: move %n audio clip(s) on %2", nullptr, count);
        case AudioClipChange::Edited:
            return SongDiff::tr("Pattern %1: edit %n audio clip(s) on %2", nullptr, count);
        }
        return {};
    }

    QStringList audioClipChanges() const
    {
        QStringList changes;
        for (auto && [place, clips] : m_audioClipChanges) {
            std::map<AudioClipChange, int> counts;
            for (auto && [clip, change] : clips) {
                counts[change]++;
            }
            for (auto && [change, count] : counts) {
                changes << audioClipChangeText(change, count).arg(QString::number(place.first), place.second);
            }
        }
        return changes;
    }

    static AudioClipChange audioClipChange(const Event & event)
    {
        switch (event.kind) {
        case Kind::Added:
            return AudioClipChange::Added;
        case Kind::Removed:
            return AudioClipChange::Removed;
        case Kind::Changed:
            break;
        }
        const auto isPosition = event.attribute == Xml::xmlKeyLineAttribute() || event.attribute == Xml::xmlKeyDelay();
        return isPosition ? AudioClipChange::Moved : AudioClipChange::Edited;
    }

    //! A device removed and another added in the same slot is a device replaced
    QStringList deviceChanges() const
    {
        QStringList changes;
        for (auto && [slot, label] : m_devicesRemoved) {
            if (const auto added = m_devicesAdded.find(slot); added == m_devicesAdded.end()) {
                changes << SongDiff::tr("Remove %1").arg(label);
            } else if (added->second == label) {
                changes << SongDiff::tr("Replace %1").arg(label);
            } else {
                changes << SongDiff::tr("Replace %1 with %2").arg(label, added->second);
            }
        }
        for (auto && [slot, label] : m_devicesAdded) {
            if (!m_devicesRemoved.contains(slot)) {
                changes << SongDiff::tr("Add %1").arg(label);
            }
        }
        return changes;
    }

    void addSongChange(const Event & event)
    {
        if (event.attribute == Xml::xmlKeyBeatsPerMinute()) {
            m_songChanges << SongDiff::tr("Tempo %1 → %2 BPM").arg(event.oldValue, event.newValue);
        } else if (event.attribute == Xml::xmlKeyLinesPerBeat()) {
            m_songChanges << SongDiff::tr("Lines per beat %1 → %2").arg(event.oldValue, event.newValue);
        } else {
            m_songSettingsChanged = true;
        }
    }

    void addAutomationChange(const Event & event)
    {
        auto automation = enclosing(event.node, Xml::xmlKeyMidiCcAutomation());
        if (!automation) {
            automation = enclosing(event.node, Xml::xmlKeyParameterAutomation());
        }
        if (!automation) {
            m_otherChanged = true;
        } else if (automation == event.node && event.kind == Kind::Added) {
            m_automationsAdded++;
        } else if (automation == event.node && event.kind == Kind::Removed) {
            m_automationsRemoved++;
        } else {
            m_automationsEdited.insert(automation);
        }
    }

    void addPatternChange(const Event & event)
    {
        const auto node = event.node;
        const auto pattern = enclosing(node, Xml::xmlKeyPattern());
        if (!pattern) {
            m_otherChanged = true;
            return;
        }
        const auto patternIndex = pattern->attribute(Xml::xmlKeyIndex());
        const auto patternLabel = pattern->attribute(Xml::xmlKeyName()).isEmpty() ? patternIndex : patternIndex + " (" + pattern->attribute(Xml::xmlKeyName()) + ')';
        if (node == pattern) {
            if (event.kind == Kind::Added) {
                m_patternsAdded.insert(patternLabel);
            } else if (event.kind == Kind::Removed) {
                m_patternsRemoved.insert(patternLabel);
            } else if (event.attribute == Xml::xmlKeyName()) {
                m_patternsRenamed[patternIndex] = event.newValue;
            } else if (event.attribute == Xml::xmlKeyLineCount()) {
                m_patternLengths[patternIndex] = { event.oldValue, event.newValue };
            }
            return;
        }

        const auto track = enclosing(node, Xml::xmlKeyTrack());
        if (!track) {
            m_otherChanged = true;
            return;
        }
        const auto trackName = track->attribute(Xml::xmlKeyName());
        if (node == track) {
            if (event.kind == Kind::Added) {
                m_tracksAdded.insert(trackName);
            } else if (event.kind == Kind::Removed) {
                m_tracksRemoved.insert(trackName);
            } else if (event.attribute == Xml::xmlKeyName()) {
                m_tracksRenamed.insert({ event.oldValue, event.newValue });
            }
            return;
        }
        if (enclosing(node, Xml::xmlKeyInstrument())) {
            m_instrumentsChanged.insert(trackName);
            return;
        }
        if (enclosing(node, Xml::xmlKeyColumnSettings())) {
            m_columnSettingsChanged.insert(trackName);
            return;
        }
        const auto column = enclosing(node, Xml::xmlKeyColumn());
        if (!column) {
            m_otherChanged = true;
            return;
        }
        if (node == column) {
            if (event.kind == Kind::Added) {
                m_columnsAdded.insert(trackName);
            } else if (event.kind == Kind::Removed) {
                m_columnsRemoved.insert(trackName);
            } else {
                m_columnsRenamed.insert(trackName);
            }
            return;
        }
        if (const auto clip = enclosing(node, Xml::xmlKeyAudioClip()); clip) {
            const auto change = audioClipChange(event);
            const auto it = m_audioClipChanges[{ patternIndex.toInt(), trackName }].try_emplace(clip, change).first;
            it->second = std::max(it->second, change);
            return;
        }
        if (const auto line = enclosing(node, Xml::xmlKeyLine()); line) {
            m_noteEdits[patternIndex.toInt()][trackName].insert({ column->attribute(Xml::xmlKeyIndex()).toInt(), line->attribute(Xml::xmlKeyIndex()).toInt() });
        } else {
            // Lines appearing as the pattern grows are its length, not edits
            if (!enclosing(node, Xml::xmlKeyLines())) {
                m_otherChanged = true;
            }
        }
    }

    void addDeviceChange(const Event & event)
    {
        const auto node = event.node;
        if (const auto effect = enclosing(node, Xml::xmlKeyEffect()); effect) {
            addEffectChange(event, *effect);
            return;
        }
        if (enclosing(node, Xml::xmlKeySend())) {
            m_sendsChanged = true;
            return;
        }
        const auto device = enclosing(node, Xml::xmlKeyDevice());
        if (node->tag == Xml::xmlKeyInsertEffects() || node->tag == Xml::xmlKeySendEffects()) {
            const auto rack = rackName(*node);
            m_effectChanges << (node->attribute(Xml::xmlKeyEnabled()) == "false" ? SongDiff::tr("Bypass the effects of %1").arg(rack) : SongDiff::tr("Enable the effects of %1").arg(rack));
            return;
        }
        if (!device) {
            m_otherChanged = true;
            return;
        }
        const auto label = deviceLabel(*device);
        if (node == device) {
            if (event.kind == Kind::Added) {
                m_devicesAdded[device->attribute(Xml::xmlKeySlot())] = label;
            } else if (event.kind == Kind::Removed) {
                m_devicesRemoved[device->attribute(Xml::xmlKeySlot())] = label;
            } else {
                m_deviceSettingsChanged.insert(label);
            }
        } else if (node->tag == Xml::xmlKeyParameter() && event.kind == Kind::Changed) {
            m_deviceParameters[label].insert(node->attribute(Xml::xmlKeyName()));
        } else if (node->tag != Xml::xmlKeyParameter()) {
            // A parameter that comes or goes comes with a new version of Noteahead, not from the user
            m_deviceSettingsChanged.insert(label);
        }
    }

    void addEffectChange(const Event & event, const Node & effect)
    {
        const auto node = event.node;
        const auto name = effectName(effect);
        const auto rack = rackName(effect);
        if (node == &effect) {
            if (event.kind == Kind::Added) {
                m_effectChanges << SongDiff::tr("Add %1 to %2").arg(name, rack);
            } else if (event.kind == Kind::Removed) {
                m_effectChanges << SongDiff::tr("Remove %1 from %2").arg(name, rack);
            } else if (event.attribute == Xml::xmlKeyEnabled()) {
                m_effectChanges << (event.newValue == "false" ? SongDiff::tr("Bypass %1 on %2") : SongDiff::tr("Enable %1 on %2")).arg(name, rack);
            } else if (event.attribute == Xml::xmlKeySlot()) {
                m_effectChanges << SongDiff::tr("Move %1 on %2").arg(name, rack);
            }
            return;
        }
        const auto label = SongDiff::tr("%1 on %2").arg(name, rack);
        if (node->tag == Xml::xmlKeyParameter()) {
            if (event.kind == Kind::Changed) {
                m_effectParameters[label].insert(node->attribute(Xml::xmlKeyName()));
            }
        } else {
            m_effectParameters[label].insert(SongDiff::tr("settings"));
        }
    }

    QString deviceName(const Node & device) const
    {
        if (m_nameResolver.deviceName) {
            if (const auto name = m_nameResolver.deviceName(device.attribute(Xml::xmlKeyTypeId())); !name.isEmpty()) {
                return name;
            }
        }
        auto name = device.attribute(Xml::xmlKeyTypeName());
        if (name.startsWith(Constants::applicationName() + ' ')) {
            name.remove(0, Constants::applicationName().size() + 1);
        }
        return name.isEmpty() ? device.attribute(Xml::xmlKeyName()) : name;
    }

    //! The device's name and the tracks it plays on, as they are named in its version of the song
    QString deviceLabel(const Node & device) const
    {
        QStringList tracks;
        collectTracksOf(*root(&device), device.attribute(Xml::xmlKeyName()), tracks);
        const auto name = deviceName(device);
        return tracks.isEmpty() ? name : SongDiff::tr("%1 (%2)").arg(name, tracks.join(", "));
    }

    static void collectTracksOf(const Node & node, const QString & portName, QStringList & tracks)
    {
        if (node.tag == Xml::xmlKeyInstrument() && node.attribute(Xml::xmlKeyPortName()) == portName && node.parent) {
            if (const auto name = node.parent->attribute(Xml::xmlKeyName()); !tracks.contains(name)) {
                tracks << name;
            }
            return;
        }
        for (auto && child : node.children) {
            collectTracksOf(*child, portName, tracks);
        }
    }

    QString effectName(const Node & effect) const
    {
        const auto type = effect.attribute(Xml::xmlKeyType());
        if (m_nameResolver.effectName) {
            if (const auto name = m_nameResolver.effectName(type); !name.isEmpty()) {
                return name;
            }
        }
        return type;
    }

    //! What the rack holding @p node belongs to
    QString rackName(const Node & node) const
    {
        if (isWithin(&node, Xml::xmlKeySendEffects(), Xml::xmlKeyMasterEffects())) {
            return SongDiff::tr("the send effects");
        }
        if (enclosing(&node, Xml::xmlKeyMasterEffects())) {
            return SongDiff::tr("Master");
        }
        if (const auto device = enclosing(&node, Xml::xmlKeyDevice()); device) {
            if (const auto voice = enclosing(&node, Xml::xmlKeyVoice()); voice) {
                return SongDiff::tr("%1 voice %2").arg(deviceLabel(*device), voice->attribute(Xml::xmlKeyIndex()));
            }
            return deviceLabel(*device);
        }
        return SongDiff::tr("a rack");
    }

    const SongDiff::NameResolver & m_nameResolver;

    std::set<QString> m_tracksAdded;
    std::set<QString> m_tracksRemoved;
    std::set<std::pair<QString, QString>> m_tracksRenamed;
    std::set<QString> m_patternsAdded;
    std::set<QString> m_patternsRemoved;
    std::map<QString, QString> m_patternsRenamed;
    std::map<QString, std::pair<QString, QString>> m_patternLengths;
    //! Pattern → track → the (column, line) pairs edited
    std::map<int, std::map<QString, std::set<std::pair<int, int>>>> m_noteEdits;
    //! (Pattern, track) → what happened to each clip changed
    std::map<std::pair<int, QString>, std::map<const Node *, AudioClipChange>> m_audioClipChanges;
    std::set<QString> m_columnsAdded;
    std::set<QString> m_columnsRemoved;
    std::set<QString> m_columnsRenamed;
    std::set<QString> m_instrumentsChanged;
    std::set<QString> m_columnSettingsChanged;
    QStringList m_songChanges;
    //! Slot → the device's label
    std::map<QString, QString> m_devicesAdded;
    std::map<QString, QString> m_devicesRemoved;
    QStringList m_effectChanges;
    std::map<QString, std::set<QString>> m_deviceParameters;
    std::map<QString, std::set<QString>> m_effectParameters;
    std::set<QString> m_deviceSettingsChanged;
    int m_automationsAdded = 0;
    int m_automationsRemoved = 0;
    std::set<const Node *> m_automationsEdited;
    bool m_sendsChanged = false;
    bool m_mixerChanged = false;
    bool m_sideChainChanged = false;
    bool m_playOrderChanged = false;
    bool m_metadataChanged = false;
    bool m_notesChanged = false;
    bool m_songSettingsChanged = false;
    bool m_renderSettingsChanged = false;
    bool m_otherChanged = false;
};

} // namespace

SongDiff::SongDiff() = default;

SongDiff::SongDiff(NameResolver nameResolver)
  : m_nameResolver { std::move(nameResolver) }
{
}

QStringList SongDiff::changes(const QString & oldXml, const QString & newXml) const
{
    const auto oldRoot = parse(oldXml);
    const auto newRoot = parse(newXml);
    if (!oldRoot || !newRoot) {
        return newRoot ? QStringList { tr("Add the song") } : QStringList {};
    }

    std::vector<Event> events;
    compare(*oldRoot, *newRoot, events);

    Summary summary { m_nameResolver };
    for (auto && event : events) {
        summary.add(event);
    }
    return summary.changes();
}

QString SongDiff::commitMessage(const QStringList & changes)
{
    if (changes.isEmpty()) {
        return tr("Update the song");
    }
    if (changes.size() == 1) {
        return changes.first();
    }
    QStringList bullets;
    for (auto && change : changes) {
        bullets << "- " + change;
    }
    return tr("%1, and %n more", nullptr, static_cast<int>(changes.size() - 1)).arg(changes.first()) + "\n\n" + bullets.join("\n\n");
}

} // namespace noteahead
