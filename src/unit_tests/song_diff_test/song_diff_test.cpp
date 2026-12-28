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

#include "song_diff_test.hpp"

#include "../../application/service/song_diff.hpp"
#include "unit_tests/runner/test_runner.hpp"

namespace noteahead {

namespace {

const QString BaseSong = R"(<?xml version="1.0"?>
<Project fileFormatVersion="1.0" applicationName="Noteahead" applicationVersion="14.0.0" applicationCommit="aaaa" createdDate="2026-01-01T00:00:00.000">
 <Song beatsPerMinute="120" linesPerBeat="4" timeSpent="10">
  <Metadata>
   <Tags>
    <Tag name="Title" value="Test"/>
   </Tags>
   <Notes>Idea</Notes>
  </Metadata>
  <PlayOrder>
   <Position index="0" pattern="0"/>
  </PlayOrder>
  <Mixer/>
  <Automation/>
  <Devices>
   <Device slot="0" name="Noteahead Internal Device 1" typeName="Noteahead Synth" category="Synths" typeId="T1" uuid="U1">
    <InsertEffects enabled="true">
     <Effect slot="0" typeId="E1" type="reverb" id="R1" enabled="true">
      <Parameter name="mix" value="5000" default="5000"/>
     </Effect>
    </InsertEffects>
    <Parameters>
     <Parameter name="lpfCutoff" value="10000" default="10000"/>
     <Parameter name="resonance" value="0" default="0"/>
     <Parameter name="drive" value="0" default="0"/>
     <Parameter name="attack" value="0" default="0"/>
    </Parameters>
   </Device>
   <MasterEffects>
    <InsertEffects enabled="true"/>
    <SendEffects enabled="true"/>
   </MasterEffects>
  </Devices>
  <Patterns>
   <Pattern index="0" lineCount="64" trackCount="2" name="">
    <Tracks>
     <Track index="0" name="Bass" lineCount="64" columnCount="1">
      <Instrument portName="Noteahead Internal Device 1" channel="0" group="0"/>
      <Columns>
       <Column index="0" lineCount="64" name="">
        <Lines>
         <Line index="0">
          <NoteData note="60" type="NoteOn" velocity="100"/>
         </Line>
        </Lines>
       </Column>
      </Columns>
     </Track>
     <Track index="1" name="Lead" lineCount="64" columnCount="1">
      <Columns>
       <Column index="0" lineCount="64" name="">
        <Lines/>
       </Column>
      </Columns>
     </Track>
    </Tracks>
   </Pattern>
  </Patterns>
 </Song>
</Project>
)";

//! The base song with @p before replaced by @p after, which must be there
QString edited(const QString & song, const QString & before, const QString & after)
{
    if (!song.contains(before)) {
        qFatal("Not in the song: %s", qPrintable(before));
    }
    auto result = song;
    return result.replace(before, after);
}

const QString Take = R"(<AudioClip id="1" filePath="nahd://clip-take1.flac" name="take1" line="0" startFrame="0" frameCount="48000" sampleRate="48000"/>)";
const QString TakeData = R"(<Data path="nahd://clip-take1.flac">AAAA</Data>)";

//! The base song with @p clips on the Lead track and @p data embedded
QString withAudioClips(const QString & clips, const QString & data)
{
    const auto song = edited(BaseSong, "<Lines/>", "<Lines/><AudioClips>" + clips + "</AudioClips>");
    return edited(song, "</Project>", data + "</Project>");
}

QStringList changes(const QString & newSong)
{
    return SongDiff {}.changes(BaseSong, newSong);
}

} // namespace

void SongDiffTest::test_changes_identicalSongs_shouldBeEmpty()
{
    QVERIFY(changes(BaseSong).isEmpty());
}

void SongDiffTest::test_changes_buildAttributesOnly_shouldBeEmpty()
{
    auto song = edited(BaseSong, R"(applicationVersion="14.0.0" applicationCommit="aaaa")", R"(applicationVersion="14.1.0" applicationCommit="bbbb")");
    song = edited(song, R"(timeSpent="10")", R"(timeSpent="99")");
    song = edited(song, R"(<Parameter name="lpfCutoff" value="10000" default="10000"/>)", R"(<Parameter name="lpfCutoff" value="10000" default="9000"/>)");

    QVERIFY(changes(song).isEmpty());
}

void SongDiffTest::test_changes_newParameterFromUpdate_shouldBeEmpty()
{
    const auto song = edited(BaseSong, R"(<Parameter name="attack" value="0" default="0"/>)", R"(<Parameter name="attack" value="0" default="0"/><Parameter name="release" value="0" default="0"/>)");

    QVERIFY(changes(song).isEmpty());
}

void SongDiffTest::test_changes_noteEdits_shouldCountLinesPerPatternAndTrack()
{
    auto song = edited(BaseSong, R"(velocity="100")", R"(velocity="80")");
    song = edited(song, "<Lines/>", R"(<Lines><Line index="4"><NoteData note="62" type="NoteOn" velocity="100"/></Line><Line index="8"><NoteData note="64" type="NoteOn" velocity="100"/></Line></Lines>)");

    QCOMPARE(changes(song), QStringList { "Pattern 0: edit Bass (1 line(s)), Lead (2 line(s))" });
}

void SongDiffTest::test_changes_tempo_shouldGiveOldAndNew()
{
    QCOMPARE(changes(edited(BaseSong, R"(beatsPerMinute="120")", R"(beatsPerMinute="124")")), QStringList { "Tempo 120 → 124 BPM" });
}

void SongDiffTest::test_changes_trackAdded_shouldNameIt()
{
    const auto song = edited(BaseSong, "    </Tracks>", R"(<Track index="2" name="Pad" lineCount="64" columnCount="1"/></Tracks>)");

    QCOMPARE(changes(song), QStringList { "Add track Pad" });
}

void SongDiffTest::test_changes_trackRenamed_shouldNameBoth()
{
    QCOMPARE(changes(edited(BaseSong, R"(name="Lead")", R"(name="Arp")")), QStringList { "Rename track Lead to Arp" });
}

void SongDiffTest::test_changes_patternAdded_shouldNameIt()
{
    const auto song = edited(BaseSong, "  </Patterns>", R"(<Pattern index="1" lineCount="64" trackCount="2" name="Chorus"/></Patterns>)");

    QCOMPARE(changes(song), QStringList { "Add pattern 1 (Chorus)" });
}

void SongDiffTest::test_changes_deviceParameter_shouldNameDeviceTrackAndParameter()
{
    const auto song = edited(BaseSong, R"(name="lpfCutoff" value="10000")", R"(name="lpfCutoff" value="4000")");

    QCOMPARE(changes(song), QStringList { "Synth (Bass): lpfCutoff" });
}

void SongDiffTest::test_changes_deviceParameter_resolver_shouldUseGalleryName()
{
    SongDiff::NameResolver resolver;
    resolver.deviceName = [](const QString & typeId) { return typeId == "T1" ? QString { "Synth D" } : QString {}; };
    const auto song = edited(BaseSong, R"(name="lpfCutoff" value="10000")", R"(name="lpfCutoff" value="4000")");

    QCOMPARE(SongDiff { resolver }.changes(BaseSong, song), QStringList { "Synth D (Bass): lpfCutoff" });
}

void SongDiffTest::test_changes_manyParameters_shouldCountThem()
{
    auto song = edited(BaseSong, R"(name="lpfCutoff" value="10000")", R"(name="lpfCutoff" value="4000")");
    song = edited(song, R"(name="resonance" value="0")", R"(name="resonance" value="1")");
    song = edited(song, R"(name="drive" value="0")", R"(name="drive" value="1")");
    song = edited(song, R"(name="attack" value="0")", R"(name="attack" value="1")");

    QCOMPARE(changes(song), QStringList { "Synth (Bass): 4 parameter(s)" });
}

void SongDiffTest::test_changes_deviceAdded_shouldNameIt()
{
    const auto song = edited(BaseSong, "   <MasterEffects>", R"(<Device slot="1" name="Noteahead Internal Device 2" typeName="Noteahead Piano" typeId="T2" uuid="U2"/><MasterEffects>)");

    QCOMPARE(changes(song), QStringList { "Add Piano" });
}

void SongDiffTest::test_changes_deviceReplaced_shouldNameBoth()
{
    const auto song = edited(BaseSong, R"(typeName="Noteahead Synth" category="Synths" typeId="T1" uuid="U1")", R"(typeName="Noteahead Piano" category="Synths" typeId="T2" uuid="U2")");

    QCOMPARE(changes(song), QStringList { "Replace Synth (Bass) with Piano (Bass)" });
}

void SongDiffTest::test_changes_notesIntoEmptyTrack_shouldBeNoteEdits()
{
    const auto song = edited(BaseSong, R"(<Track index="1" name="Lead" lineCount="64" columnCount="1">
      <Columns>
       <Column index="0" lineCount="64" name="">
        <Lines/>
       </Column>
      </Columns>
     </Track>)",
                             R"(<Track index="1" name="Lead" lineCount="64" columnCount="1"/>)");

    QCOMPARE(SongDiff {}.changes(song, edited(BaseSong, "<Lines/>", R"(<Lines><Line index="4"><NoteData note="62" type="NoteOn" velocity="100"/></Line></Lines>)")), QStringList { "Pattern 0: edit Lead (1 line(s))" });
}

void SongDiffTest::test_changes_masterEffectAdded_shouldNameEffectAndRack()
{
    SongDiff::NameResolver resolver;
    resolver.effectName = [](const QString & type) { return type == "limiter" ? QString { "Limiter" } : QString {}; };
    const auto song = edited(BaseSong, R"(<InsertEffects enabled="true"/>)", R"(<InsertEffects enabled="true"><Effect slot="0" type="limiter" id="L1" enabled="true"/></InsertEffects>)");

    QCOMPARE(SongDiff { resolver }.changes(BaseSong, song), QStringList { "Add Limiter to Master" });
}

void SongDiffTest::test_changes_insertEffectBypassed_shouldNameIt()
{
    const auto song = edited(BaseSong, R"(id="R1" enabled="true")", R"(id="R1" enabled="false")");

    QCOMPARE(changes(song), QStringList { "Bypass reverb on Synth (Bass)" });
}

void SongDiffTest::test_changes_automationAdded_shouldCountIt()
{
    const auto song = edited(BaseSong, "<Automation/>", R"(<Automation><MidiCcAutomation controller="1"/><MidiCcAutomation controller="7"/></Automation>)");

    QCOMPARE(changes(song), QStringList { "Add 2 automation(s)" });
}

void SongDiffTest::test_changes_notesAndPlayOrder_shouldBeListed()
{
    auto song = edited(BaseSong, "<Notes>Idea</Notes>", "<Notes>Better idea</Notes>");
    song = edited(song, R"(<Position index="0" pattern="0"/>)", R"(<Position index="0" pattern="0"/><Position index="1" pattern="0"/>)");

    QCOMPARE(changes(song), (QStringList { "Edit the play order", "Edit the song notes" }));
}

void SongDiffTest::test_changes_audioClipAdded_shouldNamePatternAndTrack()
{
    QCOMPARE(changes(withAudioClips(Take, TakeData)), QStringList { "Pattern 0: add 1 audio clip(s) to Lead" });
}

void SongDiffTest::test_changes_audioClipAdded_otherAudioEmbedded_shouldNotReportOtherAudio()
{
    const auto oldSong = withAudioClips(Take, TakeData);
    // Embedded before the audio that was there
    const auto newSong = withAudioClips(Take + R"(<AudioClip id="2" filePath="nahd://clip-a.flac" name="a" line="8" startFrame="0" frameCount="48000" sampleRate="48000"/>)", R"(<Data path="nahd://clip-a.flac">BBBB</Data>)" + TakeData);

    QCOMPARE(SongDiff {}.changes(oldSong, newSong), QStringList { "Pattern 0: add 1 audio clip(s) to Lead" });
}

void SongDiffTest::test_changes_audioClipRemoved_shouldNamePatternAndTrack()
{
    QCOMPARE(SongDiff {}.changes(withAudioClips(Take, TakeData), BaseSong), QStringList { "Pattern 0: remove 1 audio clip(s) from Lead" });
}

void SongDiffTest::test_changes_audioClipRecordedAgain_sameId_shouldBeRemovedAndAdded()
{
    const auto newSong = withAudioClips(edited(Take, "take1", "take2"), edited(TakeData, "take1", "take2"));

    QCOMPARE(SongDiff {}.changes(withAudioClips(Take, TakeData), newSong), (QStringList { "Pattern 0: add 1 audio clip(s) to Lead", "Pattern 0: remove 1 audio clip(s) from Lead" }));
}

void SongDiffTest::test_changes_audioClipMoved_shouldBeMoved()
{
    const auto newSong = withAudioClips(edited(Take, R"(line="0")", R"(line="4" delay="3")"), TakeData);

    QCOMPARE(SongDiff {}.changes(withAudioClips(Take, TakeData), newSong), QStringList { "Pattern 0: move 1 audio clip(s) on Lead" });
}

void SongDiffTest::test_changes_audioClipTrimmed_shouldBeEdited()
{
    // Trimming the start moves it too
    const auto newSong = withAudioClips(edited(Take, R"(line="0" startFrame="0" frameCount="48000")", R"(line="4" startFrame="24000" frameCount="24000")"), TakeData);

    QCOMPARE(SongDiff {}.changes(withAudioClips(Take, TakeData), newSong), QStringList { "Pattern 0: edit 1 audio clip(s) on Lead" });
}

void SongDiffTest::test_changes_audioClipPathOnly_shouldBeEmpty()
{
    const auto newSong = withAudioClips(edited(Take, "nahd://clip-take1.flac", "../take1.wav"), {});

    QVERIFY(SongDiff {}.changes(withAudioClips(Take, TakeData), newSong).isEmpty());
}

void SongDiffTest::test_commitMessage_oneChange_shouldBeTheSubjectAlone()
{
    QCOMPARE(SongDiff::commitMessage({ "Add track Pad" }), QString { "Add track Pad" });
}

void SongDiffTest::test_commitMessage_manyChanges_shouldListThemAsBullets()
{
    QCOMPARE(SongDiff::commitMessage({ "Add track Pad", "Tempo 120 → 124 BPM" }), QString { "Add track Pad, and 1 more\n\n- Add track Pad\n\n- Tempo 120 → 124 BPM" });
}

void SongDiffTest::test_commitMessage_noChanges_shouldSayUpdate()
{
    QCOMPARE(SongDiff::commitMessage({}), QString { "Update the song" });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(song_diff_test, noteahead::SongDiffTest)
