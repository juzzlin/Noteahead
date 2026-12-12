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

#ifndef SONG_TEST_HPP
#define SONG_TEST_HPP

#include <QObject>

namespace noteahead {

class SongTest : public QObject
{
    Q_OBJECT

private slots:

    void test_autoNoteOffOffset_milliseconds_shouldCalculateCorrectOffset();
    void test_autoNoteOffOffset_sync_shouldCalculateCorrectOffset();
    void test_autoNoteOffOffset_sync_shouldNotDependOnTempo();
    void test_autoNoteOffOffset_notSet_shouldUseDefault();

    void test_createPattern_columnAdded_shouldCreatePattern();

    void test_hasData_emptySong_shouldReturnFalse();
    void test_hasData_noteOnAdded_shouldHaveData();
    void test_hasData_noteOffAdded_shouldHaveData();

    void test_nextNoteDataOnSameColumn_noteOn_shouldFindNoteData();
    void test_nextNoteDataOnSameColumn_noteOff_shouldFindNoteData();

    void test_prevNoteDataOnSameColumn_noteOn_shouldFindNoteData();
    void test_prevNoteDataOnSameColumn_noteOff_shouldFindNoteData();

    void test_renderToEvents_clockEvents_shouldRenderClockEvents();
    void test_renderToEvents_positiveDelaySet_shouldApplyDelay();
    void test_renderToEvents_negativeDelaySet_shouldApplyShiftedDelay();
    void test_renderToEvents_columnDelaySet_shouldApplyDelay();
    void test_renderToEvents_noEvents_shouldAddStartAndEndOfSong();
    void test_renderToEvents_noEvents_transportEnabled_shouldAddStartAndEndOfSong();
    void test_renderToEvents_noteOff_shouldMapNoteOff();
    void test_renderToEvents_autoNoteOffOffsetLongerThanNoteGap_shouldNotLeaveNotesHanging();
    void test_renderToEvents_playOrderSet_shouldRenderMultiplePatterns();
    void test_renderToEvents_trackMutedAtPosition_shouldLeaveOutItsNotesOnlyThere();
    void test_renderToEvents_columnMutedAtPosition_shouldLeaveOutOnlyThatColumn();
    void test_renderToEvents_noteHeldIntoMutedPosition_shouldStopWhereThePositionStarts();
    void test_renderToEvents_noteHeldOutOfMutedPosition_shouldNotSound();
    void test_renderToEvents_startedAtMutedPosition_shouldPlayNothingThere();
    void test_deleteTrack_withPositionMutes_shouldForgetThem();
    void test_deleteColumn_withPositionMutes_shouldForgetThem();
    void test_renderToEvents_singleEvent_shouldRenderEvent();
    void test_renderToEvents_sameColumn_shouldAddNoteOff();

    void test_renderToEvents_midiSideChain_shouldGenerateEvents();
    void test_renderToEvents_midiSideChain_shouldClampReleaseEvents();
    void test_renderToEvents_midiSideChain_shouldClampAttackEvents();

    void test_renderToEvents_chordAutomation_shouldRenderChordNotes();

    void test_renderToEvents_panSetOnFirstColumn_shouldRenderPanEvent();
    void test_renderToEvents_panSetOnSecondColumn_shouldRenderPanEvent();
    void test_renderToEvents_panSetOnTwoColumns_shouldRenderAveragedPanEvent();
    void test_renderToEvents_panSetWithoutNote_shouldRenderPanEvent();
    void test_renderToEvents_panSetOnDelayedNote_shouldRenderPanEventBeforeNote();

    void test_renderToEvents_transposeSet_shouldApplyTranspose();
    void test_renderToEvents_columnTransposeSet_shouldApplyTranspose();
    void test_renderToEvents_midiDelaySet_shouldApplyDelay();
    void test_renderToEvents_velocityJitterSet_shouldApplyVelocityJitter();
    void test_renderToEvents_velocityKeyTrackSet_shouldScaleVelocity();
    void test_renderToEvents_velocityKeyTrackOffsetSet_shouldScaleVelocity();
    void test_renderToEvents_customNoteOffOffsetSet_shouldApplyCorrectOffset();
    void test_renderToEvents_syncedNoteOffOffsetSet_shouldApplyCorrectOffset();

    void test_deleteColumn_middleColumn_shouldKeepIndicesOfRemainingColumns();
    void test_deleteColumn_middleColumn_shouldApplyToAllPatterns();
    void test_deleteColumn_onlyColumn_shouldFail();
    void test_deleteColumn_deletedColumn_shouldNotRender();
    void test_renderToEvents_middleColumnDeleted_shouldRenderRemainingColumns();
    void test_renderToEvents_middleColumnDeleted_columnDelaySet_shouldApplyDelay();
    void test_addColumn_columnDeleted_shouldRestoreDeletedColumn();
    void test_addColumn_noDeletedColumns_shouldUseSmallestFreeIndex();
    void test_moveColumnLeft_shouldChangeOrderButKeepIndices();
    void test_moveColumnLeft_firstColumn_shouldWrapToLast();
    void test_moveColumnRight_lastColumn_shouldWrapToFirst();
    void test_moveColumn_onlyColumn_shouldFail();
    void test_moveColumnLeft_shouldApplyToAllPatterns();
    void test_createPattern_columnDeleted_shouldCopyColumnIndices();

    void test_moveTrackLeft_shouldChangeOrderButKeepIndices();
    void test_moveTrackRight_shouldChangeOrderButKeepIndices();
    void test_moveTrackLeft_firstTrack_shouldWrapToLast();
    void test_moveTrackRight_lastTrack_shouldWrapToFirst();
    void test_moveTrackLeft_shouldApplyToAllPatterns();
    void test_createPattern_trackMoved_shouldCopyTrackOrder();

    void test_addTrack_shouldUseSmallestFreeId();
    void test_addTrackToLeft_shouldUseSmallestFreeId();
    void test_trackByName_shouldReturnTrack();
    void test_columnByName_shouldReturnColumn();
    void test_trackIndexByPosition_and_trackPositionByIndex_shouldReturnCorrectValues();

    void test_transposeTrackAllPatterns_shouldTransposeTrackInEveryPattern();
    void test_transposeTrackAllPatterns_shouldNotTransposeOtherTracks();
    void test_transposeTrackAllPatterns_drumTrackSet_shouldTransposeDrumTrack();
    void test_transposeTrack_drumTrackSet_shouldTransposeDrumTrack();
    void test_transposeColumn_drumTrackSet_shouldTransposeDrumTrack();
    void test_transposeColumnAllPatterns_shouldTransposeColumnInEveryPattern();
    void test_transposeColumnAllPatterns_shouldNotTransposeOtherColumns();

    void test_splitColumn_keepNoteLengthsOff_shouldMoveOnlyNotes();
    void test_splitColumn_keepNoteLengthsOn_shouldRenderSameNotes();
    void test_splitColumn_keepNoteLengthsOn_shouldMoveNoteOffWithNote();
    void test_splitColumn_patternSet_shouldLeaveOtherPatterns();
    void test_splitColumn_allPatterns_shouldSplitEveryPattern();
    void test_splitColumn_twoTargets_shouldMoveEachNoteToItsColumn();
    void test_splitColumn_targetHasOldData_shouldClearIt();
    void test_columnNoteCounts_shouldCountNotesInScope();
    void test_transposePattern_drumTrackSet_shouldNotTransposeDrumTrack();
    void test_transposeSong_drumTrackSet_shouldNotTransposeDrumTrack();

    void test_renderToEvents_noteOn_shouldCarryItsNoteOffTick();
    void test_renderToEvents_danglingNote_shouldCarryNoLength();
    void test_countNoteOnsByPort_shouldCountPerPort();

    void test_duration_skippedPattern_shouldReturnCorrectDuration();

    void test_deleteUnusedPatterns_shouldRemoveUnusedPatterns();
    void test_deleteUnusedPatterns_skippedButUsed_shouldNotBeRemoved();
    void test_deleteUnusedPatterns_recreatedPatternHasNoNoteData();
    void test_hasPatternInPlayOrder_shouldReturnCorrectValue();
    void test_duration_allPatternsSkipped_shouldReturnZero();

    void test_insertPatternToPlayOrder_atEnd_shouldIncreaseLengthByOne();
    void test_insertPatternToPlayOrder_inMiddle_shouldIncreaseLengthByOne();
    void test_removePatternFromPlayOrder_shouldDecreaseLengthByOne();
    void test_musicalKey_name_shouldFollowKeySignature();
    void test_musicalKey_spell_shouldUseKeyAccidentals();
    void test_detectKeys_emptySong_shouldReturnNothing();
    void test_detectKeys_majorProgression_shouldDetectMajorKey();
    void test_detectKeys_minorProgression_shouldNotMistakeRelativeMajor();
    void test_detectKeys_modulation_shouldChangeAtPosition();
    void test_detectKeys_shortExcursion_shouldKeepKey();
    void test_detectKeys_drumTrack_shouldBeIgnored();
    void test_detectKeys_excludedTrack_shouldBeIgnored();
    void test_detectKeys_skippedPosition_shouldBeIgnored();
    void test_detectKeys_mutedTracks_shouldBeIgnored();
    void test_detectKeys_chromatic_shouldLeaveKeyUndecided();
    void test_detectKeys_transposedInstrument_shouldDetectSoundingKey();
};

} // namespace noteahead

#endif // SONG_TEST_HPP
