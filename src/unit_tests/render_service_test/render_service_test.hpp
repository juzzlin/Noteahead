#ifndef RENDER_SERVICE_TEST_HPP
#define RENDER_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class RenderServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void test_renderIndividualTracks_shouldSkipNonInternalInstruments();
    void test_renderIndividualTracks_shouldRestoreMixerState();
    void test_renderMaster_secondRender_shouldStartFromZeroProgress();
    void test_renderMaster_shouldGiveTheDeviceTheNoteLength();
    void test_renderMaster_audioClips_takeOverPatternBoundary_shouldPlayWithoutASeam();
    void test_renderMaster_audioClips_shortenedPattern_shouldCutTheClip();
    void test_renderMaster_audioClips_externalInstrument_shouldPlayThroughTheAudioPort();
    void test_renderMaster_audioClips_stereoFileOverPatterns_shouldComeOutUnchanged();
    void test_renderMaster_audioClips_gainAndFade_shouldBeHeard();
    void test_renderMaster_parameterAutomation_shouldSweepTheEffect();
    void test_renderMaster_parameterAutomation_shouldSweepTheDevice();
    void test_renderMaster_masterLatency_shouldBeTakenOut();
    void test_renderMaster_masterLatency_withLeadIn_shouldStartAtLeadIn();
    void test_renderMaster_disabledLatency_shouldNotBeTakenOut();
    void test_renderMaster_shouldTagTheBuild();
    void test_calibrateMasterEffects_shouldCalibrateWithoutEmittingRenderingFinished();
    void test_calibrateMasterEffects_silentSong_shouldNotMarkModified();
    void test_calibrateMasterEffects_shouldStopBeforeConsumerSlotAndUse1xOversampling();
    void test_render_mutedDevice_shouldBeSilentExceptInStems();
    void test_render_soloedDevice_shouldSilenceOthersExceptInStems();
    void test_renderMaster_andIndividualTracks_shouldNotAutoCalibrate();
    void test_cancelRender_whenIdle_shouldBeNoOp();
    void test_cancelRender_duringRenderMaster_shouldCancelCleanlyAndAllowRetry();
    void test_cancelRender_duringRenderIndividualTracks_shouldAbortRemainingTracksAndRestoreMixer();
    void test_renderMaster_elapsedSeconds_shouldAdvanceAndResetOnNextRender();
};

} // namespace noteahead

#endif // RENDER_SERVICE_TEST_HPP
