// This file is part of Noteahead.
// Copyright (C) 2024 Jussi Lind <jussi.lind@iki.fi>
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

#ifndef EDITOR_SERVICE_TEST_HPP
#define EDITOR_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class EditorServiceTest : public QObject
{
    Q_OBJECT

private slots:

    void test_setPatternName_sameName_shouldNotMarkModified();
    void test_initialize_shouldInitializeCorrectly();
    void test_setSong_shouldNotifyExportMetadataAndNotes();
    void test_setSong_shouldReplaceExportMetadataOfThePreviousSong();

    void test_defaultSong_shouldReturnCorrectProperties();
    void test_defaultSong_shouldNotHaveNoteData();

    void test_insertPattern_shouldInsertPattern();
    void test_removePattern_shouldRemovePattern();
    void test_removePatternFromMiddle_shouldNotRemoveLastPattern();

    void test_selection_afterColumnInsert_shouldFollowDisplayOrder();

    void test_columnCutPaste_equalSizes_shouldCopyColumn();
    void test_columnCutPaste_shorterTarget_shouldCopyColumn();
    void test_columnCopyPaste_equalSizes_shouldCopyColumn();
    void test_columnCopyPaste_shorterTarget_shouldCopyColumn();

    void test_trackCutPaste_equalSizes_shouldCopyTrack();
    void test_columnCopyPasteAllPatterns_twoPatterns_shouldCopyEveryPattern();
    void test_columnCutAllPatterns_twoPatterns_shouldClearEveryPatternInOneUndoStep();
    void test_trackCopyPasteAllPatterns_twoPatterns_shouldCopyEveryPattern();
    void test_trackPasteAllPatterns_patternMadeAfterCopy_shouldLeaveItAlone();
    void test_columnCopy_afterCopyAllPatterns_shouldSwitchThePasteKind();
    void test_trackCutPaste_shorterTarget_shouldCopyTrack();
    void test_trackCopyPaste_equalSizes_shouldCopyTrack();
    void test_trackCopyPaste_shorterTarget_shouldCopyTrack();
    void test_trackCopyPaste_withAutomations_shouldCopyAutomations();
    void test_trackCopyPaste_withParameterAutomations_shouldCopyThem();
    void test_columnCut_withParameterAutomations_shouldRemoveThem();
    void test_columnCopyPaste_withDeviceAutomations_shouldKeepTheirTarget();
    void test_selectionPaste_withParameterAutomations_shouldReplaceOverlappingOnes();

    void test_patternCutPaste_equalSizes_shouldCopyPattern();
    void test_patternCutPaste_shorterTarget_shouldCopyPattern();
    void test_patternCopyPaste_equalSizes_shouldCopyPattern();
    void test_patternCopyPaste_shorterTarget_shouldCopyPattern();
    void test_patternCopyPaste_trackDeleted_shouldCopyPattern();

    void test_selectionCutPaste_shouldCopySelection();
    void test_selectionCopyPaste_shouldCopySelection();

    void test_requestCursorLeft_shouldWrapCorrectly();

    void test_requestDigitSetAtCurrentPosition_velocity_shouldChangeVelocity();

    void test_velocity_input_hundreds_digit_shouldSetVelocity();

    void test_requestHorizontalScrollPositionChange_shouldChangePosition();

    void test_requestNewColumn_shouldAddNewColumn();
    void test_requestColumnDeletion_shouldDeleteColumn();
    void test_requestCurrentColumnDeletion_middleColumn_shouldKeepIndicesOfRemainingColumns();
    void test_requestCurrentColumnDeletion_onlyColumn_shouldFail();
    void test_requestNewColumnToLeft_shouldInsertColumnBeforeCursorColumn();
    void test_requestNewColumnToRight_shouldInsertColumnAfterCursorColumn();
    void test_requestNewColumnToLeft_shouldAddColumnToEveryPattern();
    void test_requestColumnMoveLeft_shouldChangeOrderButKeepCursorOnColumn();
    void test_requestColumnMoveRight_lastColumn_shouldWrapToFirst();
    void test_requestTrackMoveLeft_shouldChangeOrderButKeepCursorOnTrack();
    void test_requestTrackMoveRight_lastTrack_shouldWrapToFirst();
    void test_cursorNavigation_columnDeleted_shouldSkipDeletedColumn();
    void test_columnPositionInUnits_columnMoved_shouldFollowOrder();
    void test_requestNewTrackToRight_shouldAddNewTrack();
    void test_requestNewTrackToLeft_shouldAddNewTrack();
    void test_requestNewTrackToLeft_firstTrack_shouldAddNewTrack();
    void test_requestTrackDeletion_firstTrack_shouldDeleteTrack();

    void test_requestTrackDeletion_lastTrack_shouldDeleteTrack();
    void test_requestTrackDeletion_fewVisibleUnits_shouldKeepMinimumTrackCount();

    void test_setVisibleUnitCount_belowMinimum_shouldClampToMinimum();
    void test_setVisibleUnitCount_aboveTheDefault_shouldBeAccepted();
    void test_setVisibleUnitCount_shouldUpdateScrollBarAndLayout();
    void test_setVisibleUnitCount_allUnitsVisible_shouldResetScrollPosition();
    void test_scrollBarStepSize_allUnitsVisible_shouldNotDivideByZero();

    void test_requestNoteDeletionAtCurrentPosition_shouldDeleteNoteData();
    void test_requestNoteDeletionAtCurrentPosition_shouldDeleteNoteData_shouldShiftNotes();
    void test_requestNoteInsertionAtCurrentPosition_shouldInsertNoteData();
    void test_requestNoteOnAtCurrentPosition_shouldChangeNoteData();
    void test_requestNoteOnAtCurrentPosition_notOnNoteColumn_shouldNotChangeNoteData();
    void test_requestNoteOffAtColumnFirstLine_shouldAddNoteOff();
    void test_requestNoteMove_right_shouldMoveNoteAndItsNoteOff();
    void test_requestNoteMove_up_shouldTranspose();
    void test_requestNoteMove_ontoAnotherEvent_shouldFail();
    void test_requestNoteMove_legato_shouldKeepPreviousNoteLength();
    void test_requestNoteLength_shorter_shouldAddNoteOff();
    void test_requestNoteLength_pastNextNote_shouldEndAtNextNote();
    void test_requestNoteDelete_withNoteOff_shouldDeleteBoth();
    void test_requestNoteDelete_legato_shouldKeepPreviousNoteLength();
    void test_requestNotesDelete_legatoRun_shouldLeaveNoStrayNoteOff();
    void test_requestNotesDelete_twoColumns_shouldBeOneUndoStep();
    void test_requestNotesDelete_noNotes_shouldChangeNothing();
    void test_requestNotesTranspose_shouldTransposeEveryNote();
    void test_requestNotesTranspose_outOfRange_shouldChangeNothing();
    void test_requestNoteOffAtTrackFirstLine_shouldAddNoteOff();
    void test_requestNoteOffAtPatternFirstLine_shouldAddNoteOff();

    void test_requestColumnTranspose_shouldTransposeColumn();
    void test_requestTrackTranspose_shouldTransposeTrack();
    void test_requestTrackTransposeAllPatterns_shouldTransposeTrackInEveryPattern();
    void test_requestColumnTransposeAllPatterns_shouldTransposeColumnInEveryPattern();
    void test_requestColumnSplitByNote_shouldAddNamedColumnAndMoveNotes();
    void test_requestColumnSplitByNote_undo_shouldMoveNotesBack();
    void test_requestPatternTranspose_shouldTransposePattern();
    void test_requestSongTranspose_shouldTransposeSong();
    void test_requestSelectionTranspose_shouldTransposeSelection();

    void test_requestLinearVelocityInterpolationOnColumn_shouldInterpolateVelocities();
    void test_requestLinearVelocityInterpolationOnTrack_shouldInterpolateVelocities();
    void test_requestLinearVelocityInterpolationOnColumn_shouldInterpolateVelocitiesAsPercentages();

    void test_requestPosition_invalidPosition_shouldNotChangePosition();
    void test_requestPosition_validPosition_shouldChangePosition();
    void test_requestPosition_shouldUpdatePosition();
    void test_requestPosition_outOfBounds_shouldNotChangePosition();
    void test_requestPositionByTick_shouldRespectUiUpdatesDisabledSetting();
    void test_resetSongPosition_firstTrackRemoved_shouldResetPosition();

    void test_requestScroll_shouldChangePosition();
    void test_requestScroll_shouldChangeCurrentTime();

    void test_setCurrentLineCount_shouldSetLineCount();

    void test_setCurrentPattern_shouldCreatePattern();
    void test_setCurrentPattern_addColumnFirst_shouldCreatePattern();

    void test_setInstrumentPortName_noInstrument_shouldCreateOne();
    void test_setInstrumentPortName_existingInstrument_shouldKeepItsSettings();
    void test_setInstrumentPortName_staleTrackIndex_shouldDoNothing();
    void test_setInstrumentSettings_shouldSetInstrumentSettings();
    void test_removeInstrumentSettings_shouldRemoveInstrumentSettings();

    void test_setPatternAtSongPosition_shouldCreatePattern();
    void test_setSongPosition_shouldChangePattern();
    void test_setSongPosition_trackDeleted_shouldCreatePattern();

    void test_setPatternName_shouldChangePatternName();
    void test_setTrackName_shouldChangeTrackName();
    void test_setColumnName_shouldChangeColumnName();

    void test_velocityAtPosition_shouldReturnCorrectVelocity();
    void test_midiNotesAtPosition_shouldReturnCorrectNotes();
    void test_setSongLength_clampingPosition_shouldClampCorrectly();
    void test_fromXml_songWithoutTrackIndexZero_shouldNotThrow();
    void test_fromXml_truncated_shouldReportErrorInsteadOfHanging();
    void test_createdDate_reSave_shouldKeepTheOriginalDate();
    void test_createdDate_newSong_shouldStampOnFirstSave();
    void test_toXml_applicationCommit_shouldStampTheBuild();
    void test_savedWithVersion_loadedProject_shouldShowItsVersionAndCommit();
    void test_savedWithVersion_saveAs_shouldShowThisBuild();
    void test_saveAs_shouldAnnounceTheSavedFile();
    void test_loadVersion_shouldKeepTheFileAndBeModified();
    void test_loadUnnamedXml_shouldHaveNoFile();
};

} // namespace noteahead

#endif // EDITOR_SERVICE_TEST_HPP
