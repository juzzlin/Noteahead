#ifndef RENDERING_TEST_HPP
#define RENDERING_TEST_HPP

#include <QObject>

namespace noteahead {

class RenderingTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void test_renderSynth_shouldPreserveParameters();
    void test_render_lateNote_shouldStartOnItsOwnTick();
    void test_render_everyInstrument_shouldNotBeSilent_data();
    void test_render_everyInstrument_shouldNotBeSilent();
    void test_renderSampler_shouldPreserveParameters();
    void test_renderDrumSynth_shouldPreserveParameters();
    void test_render_shouldNotCrashWithNullInstrumentEvents();
    void test_render_shouldClampSignal();
    void test_render_shouldNotDependOnSessionState();
    void test_render_shouldApplyTrackInstrumentSettings();
    void test_render_midiSideChain_shouldProcessEventWhenSourceTrackIsMuted();
    void test_render_pitchBend_shouldProcessEvent();
    void test_render_shouldTrimAudio();
    void test_render_silence_shouldFitInsideTrim();
    void test_render_silence_withoutTrim_shouldExtendFile();
    void test_render_leadIn_withoutTrim_shouldPrependSilence();
    void test_render_leadIn_withTrim_shouldFitInsideTrim();
    void test_render_leadIn_longerThanTrim_shouldRenderSilence();
    void test_render_fadeIn_shouldRampUpFromZero();
    void test_render_fadeOut_shouldRampDownToZero();
    void test_render_shouldNormalizeAudio();

    void test_render_analysis_shouldWriteReportBesideTheRenderedFile();
    void test_render_analyzeWithoutNormalize_shouldWriteTheFinalFileInOnePass();
    void test_render_analysisDisabled_shouldWriteNoReport();
    void test_render_masterCalibrationReuse_shouldMatchTwoPassBitForBit();
    void test_render_drumPadWithVoiceEqAndCalibration_shouldMatchSecondRenderBitForBit();
    void test_render_preCanceled_shouldEmitCanceledWithoutCreatingFile();
    void test_render_canceledMidRender_shouldRemovePartialFileAndRestoreEngine();
    void test_render_canceledDuringNormalization_shouldRemoveTempAndOutputFiles();
    void test_render_canceledDuringAnalysis_shouldWriteNoReportAndRemoveFile();
    void test_render_canceledDuringMasterCalibration_shouldRestoreBypassAndKeepPriorCalibration();
    void test_render_dither_shouldQuantizeDeterministicallyAndDifferFromOff();
    void test_render_ditherWithNormalize_shouldDitherOnlyFinalPass();
    void test_render_ditherRealDiskWavAndFlac_shouldRoundTripBitExactPcm16();
    void test_masterInsertRack_idleSilence_shouldSkipSettledEffectsAndWakeOnSignal();
};

} // namespace noteahead

#endif // RENDERING_TEST_HPP
