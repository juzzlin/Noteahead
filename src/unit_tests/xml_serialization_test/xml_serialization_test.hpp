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

#ifndef XML_SERIALIZATION_TEST_HPP
#define XML_SERIALIZATION_TEST_HPP

#include <QObject>

namespace noteahead {

class XmlSerializationTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void test_toXmlFromXml_addTrack_shouldLoadSong();

    void test_toXmlFromXml_columnName_shouldLoadColumnName();
    void test_toXmlFromXml_columnSettings_shouldSaveAndLoad();
    void test_toXmlFromXml_columnDeleted_shouldLoadColumnIndices();
    void test_toXmlFromXml_columnMoved_shouldLoadColumnOrder();
    void test_toXmlFromXml_columnInserted_shouldLoadColumnOrder();
    void test_toXmlFromXml_trackMoved_shouldLoadTrackOrder();
    void test_toXml_noColumnsDeleted_shouldNotWriteColumnIndices();
    void test_fromXml_legacyNoColumnIndices_shouldLoadConsecutiveIndices();

    void test_toXmlFromXml_instrumentSettings_shouldParseInstrumentSettings();
    void test_toXmlFromXml_instrumentSettings_syncedAutoNoteOff_shouldRoundTrip();
    void test_toXmlFromXml_instrument_shouldParseInstrument();

    void test_toXmlFromXml_sideChainService_shouldLoadSideChainService();

    void test_toXmlFromXml_automationService_midiCc_curve_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_midiCc_linearCurve_shouldNotWriteCurveAttribute();
    void test_toXmlFromXml_automationService_midiCc_noModulation_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_midiCc_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_midiCc_withModulation_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_parameter_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_parameter_absolute_shouldNotWriteMode();
    void test_toXmlFromXml_automationService_parameter_device_shouldRoundTrip();
    void test_fromXml_automationService_parameter_withoutOwner_shouldAimAtAnEffect();
    void test_toXmlFromXml_automationService_pitchBend_curve_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_pitchBend_eventsPerBeat_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_drawn_shouldLoadNodes();
    void test_toXmlFromXml_finnishLocale_shouldKeepDecimalPoints();
    void test_toXml_automationService_notDrawn_shouldWriteNoNodes();
    void test_fromXml_automationService_drawnWithoutNodes_shouldRampBetweenEnds();
    void test_toXmlFromXml_automationService_pitchBend_shouldLoadAutomationService();
    void test_toXmlFromXml_automationService_pitchBend_withModulation_shouldLoadAutomationService();

    void test_toXmlFromXml_mixerService_shouldLoadMixerService();

    void test_toXmlFromXml_noteData_noteOff_shouldBeCorrect();
    void test_toXmlFromXml_noteData_noteOn_shouldBeCorrect();
    void test_toXmlFromXml_noteData_delay_shouldSaveAndLoadDelay();
    void test_toXmlFromXml_noteData_pan_shouldSaveAndLoadPan();
    void test_toXmlFromXml_noteData_pan_absent_shouldDefaultToNullopt();
    void test_toXmlFromXml_noteData_pan_panOnly_shouldSaveAndLoad();

    void test_toXmlFromXml_playOrder_shouldBeCorrect();
    void test_toXmlFromXml_positionMutes_shouldBeCorrect();
    void test_toXml_noPositionMutes_shouldWriteNoMuteElements();
    void test_toXmlFromXml_removeTrack_shouldLoadSong();
    void test_toXmlFromXml_songProperties_shouldBeCorrect();
    void test_toXmlFromXml_songMetadata_shouldRoundTrip();
    void test_toXmlFromXml_songMetadata_empty_shouldRoundTrip();
    void test_toXmlFromXml_songSettings_milliseconds_shouldRoundTrip();
    void test_toXmlFromXml_songSettings_sync_shouldRoundTrip();
    void test_fromXml_songSettingsMissing_shouldSeedFromApplicationDefault();
    void test_fromXml_legacyAutoNoteOffOffset_shouldLoadAsMilliseconds();
    void test_toXmlFromXml_trackName_shouldLoadTrackName();
    void test_toXmlFromXml_trackDrumTrack_shouldLoadTrackDrumTrack();
    void test_toXmlFromXml_samplerDevice_shouldLoadSamplerDevice();
    void test_fromXml_samplerDevice_legacyAttackAndHold_shouldKeepTheirTimes();
    void test_fromXml_autoPanner_legacyWaveform_shouldPlayAsBefore();
    void test_toXmlFromXml_samplerDevice_padEffectRack_shouldRoundTrip();
    void test_toXmlFromXml_samplerDevice_padTuningTrimAndEnvelope_shouldRoundTrip();
    void test_toXmlFromXml_samplerDevice_padLoopAndChokeGroup_shouldRoundTrip();
    void test_toXmlFromXml_drumSynthDevice_voiceEffectRack_shouldRoundTrip();
    void test_toXmlFromXml_device_uuid_shouldRoundTrip();
    void test_toXmlFromXml_synthDevice_vco2Ring_shouldRoundTrip();
    void test_toXmlFromXml_wavetableSynth_syncAndRing_shouldRoundTrip();
    void test_toXmlFromXml_synthDevice_vpm_shouldRoundTrip();
    void test_toXmlFromXml_device_withoutUuid_shouldBeGivenOne();
    void test_toXmlFromXml_drumSynthV2Device_shouldComeBackAsV2();
    void test_toXmlFromXml_fmDrumsDevice_shouldComeBackAsFmDrums();
    void test_toXmlFromXml_drumSynth808Device_shouldComeBackAsDrumSynth808();
    void test_toXmlFromXml_drumSynth909Device_shouldComeBackAsDrumSynth909();
    void test_toXmlFromXml_juSynthDevice_shouldComeBackAsJuSynth();
    void test_toXmlFromXml_lfoDevice_shouldComeBackWithItsTargets();
    void test_toXmlFromXml_xyPadDevice_shouldComeBackWithItsTargets();
    void test_toXmlFromXml_performancePanel_shouldComeBackInOrder();
    void test_toXmlFromXml_timeSpent_shouldRoundTrip();
    void test_toXml_timeSpent_zero_shouldWriteNothing();
    void test_toXml_performancePanel_empty_shouldWriteNothing();
    void test_toXmlFromXml_samplerDevice_relativePath_shouldLoadCorrectly();
    void test_toXmlFromXml_samplerDevice_unembedding_shouldNotLoseTheSample();
    void test_toXmlFromXml_samplerDevice_saveAs_shouldPreserveEmbeddedData();
    void test_toXml_whileAutomated_shouldSaveAuthoredValues();
    void test_toXmlFromXml_synthDevice_shouldPreserveValuesAndDiscreteFlags();
    void test_fromXml_synthDevice_withoutLfoEngagement_shouldEngageImmediately();
    void test_toXmlFromXml_masterSendEffects_shouldLoadCorrectly();
    void test_toXmlFromXml_sendChains_shouldLoadCorrectly();
    void test_toXmlFromXml_sendChains_none_shouldNotBeWritten();
    void test_toXmlFromXml_sendChains_legacyProjectWithoutThem_shouldLoadWithEmptyChains();
    void test_toXmlFromXml_chorusEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_endlessReverbEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_vintagePassiveEqEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_airBandEqEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_eq32BandGraphicalEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_eqAutoGain_shouldLoadCorrectly();
    void test_toXmlFromXml_phaseScopeEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_dynamicEqEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_resonanceTamerEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_analogBusEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_ambienceEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_shimmerReverbEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_roomMicsEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_reverb224Effect_shouldLoadCorrectly();
    void test_toXmlFromXml_subMixerDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_fmSynthDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_stringEnsembleDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_speechDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_speechV2Device_shouldLoadCorrectly();
    void test_fromXml_speechDevice_withoutVoiceEngine_shouldStayOnTheOldVoice();
    void test_fromXml_drumSynthV2_withoutSustain_shouldKeepTheEnvelopeItWasVoicedWith();
    void test_fromXml_speechDevice_shouldNotSignalWhileHoldingTheLock();
    void test_fromXml_drumSynthV2_shouldNotSignalWhileHoldingTheLock();
    void test_toXmlFromXml_pianoSynthV2Device_shouldLoadCorrectly();
    void test_toXmlFromXml_pianoSynthV3Device_shouldLoadCorrectly();
    void test_toXmlFromXml_kick808Device_shouldLoadCorrectly();
    void test_toXmlFromXml_noiseFxDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_spaceFxDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_kickSynthDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_electricBassDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_pianoSynthAcousticDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_kick909Device_shouldLoadCorrectly();
    void test_toXmlFromXml_kickSynthEdmDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_audioTrackDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_kickSynthFmDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_stereoPercussionsDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_bassSynthTdDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_bassSynthTdV2Device_shouldLoadCorrectly();
    void test_toXmlFromXml_synth5Device_shouldLoadCorrectly();
    void test_toXmlFromXml_synthDDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_snareSynthDevice_shouldLoadCorrectly();
    void test_toXmlFromXml_tubeStage_shouldLoadCorrectly();
    void test_toXmlFromXml_bassGrinder_shouldLoadCorrectly();
    void test_toXmlFromXml_simpleEqEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_stereoExciter_shouldLoadCorrectly();
    void test_toXmlFromXml_stereoEnhancer_shouldLoadCorrectly();
    void test_toXmlFromXml_waveDesigner_shouldLoadCorrectly();
    void test_toXmlFromXml_reverbGate_shouldLoadCorrectly();
    void test_toXmlFromXml_limiterEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_truePeakLimiterEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_magicMasterEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_magicMasterProfile_shouldLoadCorrectly();
    void test_toXmlFromXml_autoDuckerEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_multibandCompressorEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_stereoWidenerEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_stereoFieldMeterEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_analogFuzzEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_gainEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_monitorEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_dimensionEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_doublerEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_compressor2AEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_compressor76Effect_shouldLoadCorrectly();
    void test_toXmlFromXml_compressorVcaEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_deEsserEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_crossfeedEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_referenceEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_earlyReflectionsEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_autoFilterEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_phaserEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_gateEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_bitCrusherEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_flangerEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_tremoloEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_lufsMeterEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_dbtpMeterEffect_shouldLoadCorrectly();
    void test_toXmlFromXml_delayEffectRack_shouldLoadCorrectly();
    void test_fromXml_samplerDevice_missingId_shouldNotThrow();

    void test_toXmlFromXml_differentSongs_shouldLoadSongs();
    void test_toXmlFromXml_template_shouldLoadTemplate();
    void test_toXmlFromXml_audioRecorder_shouldLoadAudioRecorder();

    void test_fromXml_missingPatterns_shouldRemoveThemFromPlayOrder();
    void test_fromXml_legacyLength_shouldBeSupported();

    void test_stringVoice_legacyFemale8_shouldLoadAsUpperMale8();
    void test_stringVoiceV2_shouldRoundTripThroughTheFactory();
    void test_stringVoiceV3_shouldRoundTripThroughTheFactory();
    void test_stringVoiceV3_legacyXml_shouldLoadIdentically();
    void test_stringVoiceV4_shouldRoundTripThroughTheFactory();
    void test_wavetableSynth_legacyNames_shouldLoadCorrectly();
    void test_wavetableSynth_legacyWavetableRange_shouldPreserveSelection();
    void test_eq8BandParametric_legacyNames_shouldLoadCorrectly();
    void test_drive_legacyDrive_shouldKeepItsGain();
    void test_drumSynthV2_legacyVoiceLevel_shouldKeepItsGain();
    void test_saturator_legacyDrive_shouldKeepItsGain();
    void test_tubeStage_legacyDrive_shouldKeepItsGain();
    void test_chorus_legacyNames_shouldLoadCorrectly();
    void test_clipper_legacyNames_shouldLoadCorrectly();
    void test_reverb_legacyNames_shouldLoadCorrectly();
    void test_allPassFilter_legacyNames_shouldLoadCorrectly();

    void test_toXmlFromXml_audioClips_shouldBeCorrect();
};

} // namespace noteahead

#endif // XML_SERIALIZATION_TEST_HPP
