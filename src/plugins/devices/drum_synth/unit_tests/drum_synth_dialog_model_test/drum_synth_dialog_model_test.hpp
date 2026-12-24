// This file is part of Noteahead.
// Copyright (C) 2026 Jussi Lind <jussi.lind@iki.fi>
//
#ifndef DRUM_SYNTH_DIALOG_MODEL_TEST_HPP
#define DRUM_SYNTH_DIALOG_MODEL_TEST_HPP

#include <QObject>

namespace noteahead {

class DrumSynthDialogModelTest : public QObject
{
    Q_OBJECT

private slots:
    void test_waveform_voiceChange_shouldNotRenderInTheCall();
    void test_waveform_rapidChanges_shouldRenderOnce();
    void test_waveform_whileHidden_shouldNotRender();
    void test_waveform_envelopeDrag_shouldMoveTheOverlayOnlyWhenSettled();
    void test_waveform_unrelatedVoiceCc_shouldNotRetriggerRender();
    void test_waveform_destroyedDuringRender_shouldNotCrash();
    void test_sampleRateChange_shouldUpdateHzValues();
    void test_properties_shouldUpdateDeviceAndEmitSignals();
    void test_reset_shouldRestoreDefaultValues();
    void test_presets_init_shouldResetTheKit();
};

} // namespace noteahead

#endif // DRUM_SYNTH_DIALOG_MODEL_TEST_HPP
