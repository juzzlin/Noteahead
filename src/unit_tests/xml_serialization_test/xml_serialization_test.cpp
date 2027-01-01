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

#include "xml_serialization_test.hpp"

#include "../../application/models/performance_panel_model.hpp"
#include "../../application/position.hpp"
#include "../../application/service/application_service.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/dummy_audio_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/jack_service.hpp"
#include "../../application/service/mixer_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/settings_service.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/plugin_type_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../common/parameter_mapper.hpp"
#include "../../domain/devices/device_factory.hpp"
#include "../../domain/effects/effect_factory.hpp"
#include "../../domain/tracker/auto_note_off_offset.hpp"
#include "../../domain/tracker/column_settings.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/interpolator.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../domain/tracker/song_settings.hpp"
#include "../../domain/tracker/track.hpp"
#include "../../domain/utility/dbtp_meter.hpp"
#include "../../domain/utility/lufs_meter.hpp"
#include "../../domain/utility/stereo_field_meter.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/audio/backend/audio_file_reader.hpp"
#include "../../infra/data_service.hpp"
#include "../../infra/xml/nahd_xml_reader.hpp"
#include "../../infra/xml/nahd_xml_writer.hpp"
#include "../../plugins/devices/audio_track/audio_track_device.hpp"
#include "../../plugins/devices/bass_synth_td/bass_synth_td_device.hpp"
#include "../../plugins/devices/bass_synth_td_v2/bass_synth_td_v2_device.hpp"
#include "../../plugins/devices/drum_synth/drum_synth_constants.hpp"
#include "../../plugins/devices/drum_synth/drum_synth_device.hpp"
#include "../../plugins/devices/drum_synth_808/drum_synth_808_device.hpp"
#include "../../plugins/devices/drum_synth_808/drum_synth_808_keys.hpp"
#include "../../plugins/devices/drum_synth_909/drum_synth_909_device.hpp"
#include "../../plugins/devices/drum_synth_v2/drum_synth_v2_constants.hpp"
#include "../../plugins/devices/drum_synth_v2/drum_synth_v2_device.hpp"
#include "../../plugins/devices/electric_bass/electric_bass_device.hpp"
#include "../../plugins/devices/electric_bass/electric_bass_keys.hpp"
#include "../../plugins/devices/fm_drums/fm_drums_device.hpp"
#include "../../plugins/devices/fm_synth/fm_synth_device.hpp"
#include "../../plugins/devices/ju_synth/ju_synth_device.hpp"
#include "../../plugins/devices/kick_808/kick_808_device.hpp"
#include "../../plugins/devices/kick_909/kick_909_device.hpp"
#include "../../plugins/devices/kick_synth/kick_synth_device.hpp"
#include "../../plugins/devices/kick_synth/kick_synth_keys.hpp"
#include "../../plugins/devices/kick_synth_edm/kick_synth_edm_device.hpp"
#include "../../plugins/devices/kick_synth_edm/kick_synth_edm_keys.hpp"
#include "../../plugins/devices/kick_synth_fm/kick_synth_fm_device.hpp"
#include "../../plugins/devices/kick_synth_fm/kick_synth_fm_keys.hpp"
#include "../../plugins/devices/lfo/lfo_device.hpp"
#include "../../plugins/devices/noise_fx/noise_fx_device.hpp"
#include "../../plugins/devices/piano_synth_acoustic/piano_synth_acoustic_device.hpp"
#include "../../plugins/devices/piano_synth_v2/piano_synth_v2_device.hpp"
#include "../../plugins/devices/piano_synth_v3/piano_synth_v3_device.hpp"
#include "../../plugins/devices/sampler/sampler_device.hpp"
#include "../../plugins/devices/sampler/sampler_keys.hpp"
#include "../../plugins/devices/snare_synth/snare_synth_device.hpp"
#include "../../plugins/devices/space_fx/space_fx_device.hpp"
#include "../../plugins/devices/speech/speech_device.hpp"
#include "../../plugins/devices/speech_v2/speech_v2_device.hpp"
#include "../../plugins/devices/stereo_percussions/stereo_percussions_device.hpp"
#include "../../plugins/devices/stereo_percussions/stereo_percussions_keys.hpp"
#include "../../plugins/devices/string_ensemble/string_ensemble_device.hpp"
#include "../../plugins/devices/string_voice/string_voice_device.hpp"
#include "../../plugins/devices/string_voice_v2/string_voice_v2_device.hpp"
#include "../../plugins/devices/string_voice_v3/string_voice_v3_device.hpp"
#include "../../plugins/devices/string_voice_v4/string_voice_v4_device.hpp"
#include "../../plugins/devices/sub_mixer/sub_mixer_device.hpp"
#include "../../plugins/devices/synth/synth_device.hpp"
#include "../../plugins/devices/synth/synth_keys.hpp"
#include "../../plugins/devices/synth_5/synth_5_device.hpp"
#include "../../plugins/devices/synth_5/synth_5_keys.hpp"
#include "../../plugins/devices/synth_d/synth_d_device.hpp"
#include "../../plugins/devices/synth_d/synth_d_keys.hpp"
#include "../../plugins/devices/wavetable_synth/wavetable_synth_device.hpp"
#include "../../plugins/devices/xy_pad/xy_pad_device.hpp"
#include "../../plugins/devices/xy_pad/xy_pad_keys.hpp"
#include "../../plugins/effects/air_band_eq/air_band_eq.hpp"
#include "../../plugins/effects/air_band_eq/air_band_eq_keys.hpp"
#include "../../plugins/effects/all_pass_filter/all_pass_filter.hpp"
#include "../../plugins/effects/ambience/ambience.hpp"
#include "../../plugins/effects/ambience/ambience_keys.hpp"
#include "../../plugins/effects/analog_bus/analog_bus.hpp"
#include "../../plugins/effects/analog_bus/analog_bus_keys.hpp"
#include "../../plugins/effects/analog_fuzz/analog_fuzz.hpp"
#include "../../plugins/effects/analog_fuzz/analog_fuzz_keys.hpp"
#include "../../plugins/effects/auto_ducker/auto_ducker.hpp"
#include "../../plugins/effects/auto_filter/auto_filter.hpp"
#include "../../plugins/effects/auto_panner/auto_panner.hpp"
#include "../../plugins/effects/bass_grinder/bass_grinder.hpp"
#include "../../plugins/effects/bass_grinder/bass_grinder_keys.hpp"
#include "../../plugins/effects/bit_crusher/bit_crusher.hpp"
#include "../../plugins/effects/chorus/chorus.hpp"
#include "../../plugins/effects/clipper/clipper.hpp"
#include "../../plugins/effects/compressor_2a/compressor_2a.hpp"
#include "../../plugins/effects/compressor_2a/compressor_2a_keys.hpp"
#include "../../plugins/effects/compressor_76/compressor_76.hpp"
#include "../../plugins/effects/compressor_vca/compressor_vca.hpp"
#include "../../plugins/effects/crossfeed/crossfeed.hpp"
#include "../../plugins/effects/de_esser/de_esser.hpp"
#include "../../plugins/effects/delay/delay.hpp"
#include "../../plugins/effects/dimension/dimension.hpp"
#include "../../plugins/effects/doubler/doubler.hpp"
#include "../../plugins/effects/drive/drive.hpp"
#include "../../plugins/effects/dynamic_eq/dynamic_eq.hpp"
#include "../../plugins/effects/dynamic_eq/dynamic_eq_keys.hpp"
#include "../../plugins/effects/early_reflections/early_reflections.hpp"
#include "../../plugins/effects/endless_reverb/endless_reverb.hpp"
#include "../../plugins/effects/eq_32_band_graphical/eq_32_band_graphical.hpp"
#include "../../plugins/effects/eq_8_band_parametric/eq_8_band_parametric.hpp"
#include "../../plugins/effects/flanger/flanger.hpp"
#include "../../plugins/effects/gain/gain.hpp"
#include "../../plugins/effects/gate/gate.hpp"
#include "../../plugins/effects/limiter/limiter.hpp"
#include "../../plugins/effects/magic_master/magic_master.hpp"
#include "../../plugins/effects/magic_master/magic_master_keys.hpp"
#include "../../plugins/effects/monitor/monitor.hpp"
#include "../../plugins/effects/multiband_compressor/multiband_compressor.hpp"
#include "../../plugins/effects/multiband_compressor/multiband_compressor_keys.hpp"
#include "../../plugins/effects/phase_scope/phase_scope.hpp"
#include "../../plugins/effects/phase_scope/phase_scope_keys.hpp"
#include "../../plugins/effects/phaser/phaser.hpp"
#include "../../plugins/effects/reference/reference.hpp"
#include "../../plugins/effects/reference/reference_environments.hpp"
#include "../../plugins/effects/reference/reference_keys.hpp"
#include "../../plugins/effects/resonance_tamer/resonance_tamer.hpp"
#include "../../plugins/effects/resonance_tamer/resonance_tamer_keys.hpp"
#include "../../plugins/effects/reverb/reverb.hpp"
#include "../../plugins/effects/reverb/reverb_keys.hpp"
#include "../../plugins/effects/reverb_224/reverb_224.hpp"
#include "../../plugins/effects/reverb_224/reverb_224_keys.hpp"
#include "../../plugins/effects/room_mics/room_mics.hpp"
#include "../../plugins/effects/room_mics/room_mics_keys.hpp"
#include "../../plugins/effects/saturator/saturator.hpp"
#include "../../plugins/effects/shimmer_reverb/shimmer_reverb.hpp"
#include "../../plugins/effects/simple_eq/simple_eq.hpp"
#include "../../plugins/effects/stereo_enhancer/stereo_enhancer.hpp"
#include "../../plugins/effects/stereo_enhancer/stereo_enhancer_keys.hpp"
#include "../../plugins/effects/stereo_exciter/stereo_exciter.hpp"
#include "../../plugins/effects/stereo_exciter/stereo_exciter_keys.hpp"
#include "../../plugins/effects/stereo_widener/stereo_widener.hpp"
#include "../../plugins/effects/stereo_widener/stereo_widener_keys.hpp"
#include "../../plugins/effects/tremolo/tremolo.hpp"
#include "../../plugins/effects/true_peak_limiter/true_peak_limiter.hpp"
#include "../../plugins/effects/tube_stage/tube_stage.hpp"
#include "../../plugins/effects/vintage_passive_eq/vintage_passive_eq.hpp"
#include "../../plugins/effects/vintage_passive_eq/vintage_passive_eq_keys.hpp"
#include "../../plugins/effects/wave_designer/wave_designer.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QLocale>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QTest>

#include <array>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace noteahead {

void XmlSerializationTest::initTestCase()
{
    EffectFactory::init();
}

void XmlSerializationTest::cleanupTestCase()
{
    EffectFactory::clear();
}

namespace {

class MockAudioFileReader : public AudioFileReader
{
public:
    bool open(const std::string &, Mode, Info & info) override
    {
        info.frames = 1000;
        info.samplerate = static_cast<uint32_t>(Constants::defaultSampleRate());
        info.channels = 2;
        m_info = info;
        m_isOpen = true;
        return true;
    }

    void close() override
    {
        m_isOpen = false;
    }

    void setTag(TagType type, const std::string & value) override
    {
        (void)type;
        (void)value;
    }

    int64_t readFloat(std::span<float> data) override
    {
        std::fill(data.begin(), data.end(), 0.0f);
        return static_cast<int64_t>(data.size() / static_cast<size_t>(m_info.channels));
    }

    int64_t readDouble(std::span<double> data) override
    {
        std::fill(data.begin(), data.end(), 0.0);
        return static_cast<int64_t>(data.size() / static_cast<size_t>(m_info.channels));
    }

    int64_t readInt(std::span<int32_t> data) override
    {
        std::fill(data.begin(), data.end(), 0);
        return static_cast<int64_t>(data.size() / static_cast<size_t>(m_info.channels));
    }

    int64_t writeFloat(std::span<const float> data) override
    {
        return static_cast<int64_t>(data.size() / static_cast<size_t>(m_info.channels));
    }

    int64_t writeInt(std::span<const int32_t> data) override
    {
        return static_cast<int64_t>(data.size() / static_cast<size_t>(m_info.channels));
    }

    bool seek(int64_t, int) override
    {
        return true;
    }

    bool isOpen() const override
    {
        return m_isOpen;
    }

    Info info() const override
    {
        return m_info;
    }

private:
    bool m_isOpen = false;
    Info m_info;
};

} // namespace

void XmlSerializationTest::test_toXmlFromXml_playOrder_shouldBeCorrect()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.setPatternAtSongPosition(1, 11);
    editorServiceOut.setPatternAtSongPosition(2, 22);
    editorServiceOut.setPatternAtSongPosition(3, 33);

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.patternAtSongPosition(0), 0);
    QCOMPARE(editorServiceIn.patternAtSongPosition(1), 11);
    QCOMPARE(editorServiceIn.patternAtSongPosition(2), 22);
    QCOMPARE(editorServiceIn.patternAtSongPosition(3), 33);
}

void XmlSerializationTest::test_toXmlFromXml_positionMutes_shouldBeCorrect()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.setSongLength(3);
    editorServiceOut.setTrackMutedAtPosition(1, 2, true);
    editorServiceOut.setColumnMutedAtPosition(2, 0, 0, true);
    editorServiceOut.setTrackMutedAtPosition(2, 3, true);
    editorServiceOut.setSkipped(2, true);

    const auto xml = editorServiceOut.toXml();
    QVERIFY(xml.contains(Constants::NahdXml::xmlKeyMutedTrack()));
    QVERIFY(xml.contains(Constants::NahdXml::xmlKeyMutedColumn()));

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.songLength(), 3);
    QVERIFY(!editorServiceIn.hasMutesAtPosition(0));
    QVERIFY(editorServiceIn.isTrackMutedAtPosition(1, 2));
    QVERIFY(!editorServiceIn.isTrackMutedAtPosition(2, 2));
    QVERIFY(editorServiceIn.isColumnMutedAtPosition(2, 0, 0));
    QVERIFY(!editorServiceIn.isColumnMutedAtPosition(1, 0, 0));
    QVERIFY(editorServiceIn.isTrackMutedAtPosition(2, 3));
    QVERIFY(editorServiceIn.isSkipped(2));
}

void XmlSerializationTest::test_toXml_noPositionMutes_shouldWriteNoMuteElements()
{
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorService.setSongLength(3);
    // Muted and unmuted again leaves nothing behind
    editorService.setTrackMutedAtPosition(1, 2, true);
    editorService.setTrackMutedAtPosition(1, 2, false);

    const auto xml = editorService.toXml();

    QVERIFY(!xml.contains(Constants::NahdXml::xmlKeyMutedTrack()));
    QVERIFY(!xml.contains(Constants::NahdXml::xmlKeyMutedColumn()));
}

void XmlSerializationTest::test_toXmlFromXml_songProperties_shouldBeCorrect()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.setBeatsPerMinute(666);
    editorServiceOut.setLinesPerBeat(42);
    editorServiceOut.setPatternName(0, "patternName");
    editorServiceOut.setSongLength(16);

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QSignalSpy songChangedSpy { &editorServiceIn, &EditorService::songChanged };
    QSignalSpy positionChangedSpy { &editorServiceIn, &EditorService::positionChanged };
    QSignalSpy beatsPerMinuteChangedSpy { &editorServiceIn, &EditorService::beatsPerMinuteChanged };
    QSignalSpy linesPerBeatChangedSpy { &editorServiceIn, &EditorService::linesPerBeatChanged };
    editorServiceIn.fromXml(xml);

    QCOMPARE(songChangedSpy.count(), 1);
    QCOMPARE(positionChangedSpy.count(), 2);
    QCOMPARE(beatsPerMinuteChangedSpy.count(), 1);
    QCOMPARE(linesPerBeatChangedSpy.count(), 1);
    QCOMPARE(editorServiceIn.beatsPerMinute(), editorServiceOut.beatsPerMinute());
    QCOMPARE(editorServiceIn.linesPerBeat(), editorServiceOut.linesPerBeat());
    QCOMPARE(editorServiceIn.patternName(0), editorServiceOut.patternName(0));
    QCOMPARE(editorServiceIn.songLength(), editorServiceOut.songLength());
}

void XmlSerializationTest::test_toXmlFromXml_songMetadata_shouldRoundTrip()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.setSongMetadataTitle("Song Title");
    editorServiceOut.setSongMetadataArtist("Song Artist");
    editorServiceOut.setSongMetadataAlbum("Song Album");
    editorServiceOut.setSongMetadataDate("2026");
    editorServiceOut.setSongMetadataGenre("Chiptune");
    editorServiceOut.setSongMetadataTrackNumber("3");
    editorServiceOut.setSongMetadataComment("Song Comment");

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.songMetadataTitle(), editorServiceOut.songMetadataTitle());
    QCOMPARE(editorServiceIn.songMetadataArtist(), editorServiceOut.songMetadataArtist());
    QCOMPARE(editorServiceIn.songMetadataAlbum(), editorServiceOut.songMetadataAlbum());
    QCOMPARE(editorServiceIn.songMetadataDate(), editorServiceOut.songMetadataDate());
    QCOMPARE(editorServiceIn.songMetadataGenre(), editorServiceOut.songMetadataGenre());
    QCOMPARE(editorServiceIn.songMetadataTrackNumber(), editorServiceOut.songMetadataTrackNumber());
    QCOMPARE(editorServiceIn.songMetadataComment(), editorServiceOut.songMetadataComment());
}

void XmlSerializationTest::test_toXmlFromXml_songMetadata_empty_shouldRoundTrip()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.songMetadataTitle(), QString {});
    QCOMPARE(editorServiceIn.songMetadataArtist(), QString {});
    QCOMPARE(editorServiceIn.songMetadataComment(), QString {});
}

void XmlSerializationTest::test_toXmlFromXml_songSettings_milliseconds_shouldRoundTrip()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.song()->settings().setAutoNoteOffOffset(AutoNoteOffOffset { std::chrono::milliseconds { 333 } });

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    const auto offsetIn = editorServiceIn.song()->settings().autoNoteOffOffset();
    QVERIFY(offsetIn.has_value());
    QVERIFY(!offsetIn->syncEnabled());
    QCOMPARE(offsetIn->milliseconds(), std::chrono::milliseconds { 333 });
}

void XmlSerializationTest::test_toXmlFromXml_songSettings_sync_shouldRoundTrip()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    AutoNoteOffOffset offsetOut { 64 };
    offsetOut.setMilliseconds(std::chrono::milliseconds { 42 });
    editorServiceOut.song()->settings().setAutoNoteOffOffset(offsetOut);

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    const auto offsetIn = editorServiceIn.song()->settings().autoNoteOffOffset();
    QVERIFY(offsetIn.has_value());
    QVERIFY(offsetIn->syncEnabled());
    QCOMPARE(offsetIn->syncDenominator(), 64);
    // The inactive mode's value survives the trip, so switching back in the UI restores it.
    QCOMPARE(offsetIn->milliseconds(), std::chrono::milliseconds { 42 });
}

void XmlSerializationTest::test_fromXml_songSettingsMissing_shouldSeedFromApplicationDefault()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto xml = editorServiceOut.toXml();

    // A project saved before the setting moved into the song has no SongSettings element at all.
    xml.remove(QRegularExpression { "<SongSettings[^>]*/>" });
    QVERIFY(!xml.contains(Constants::NahdXml::xmlKeySongSettings()));

    const auto settingsService = std::make_shared<SettingsService>();
    settingsService->setAutoNoteOffOffset(200);
    EditorService editorServiceIn { std::make_shared<SelectionService>(), settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    // Such a song used to play with the application-wide offset, so it still does.
    const auto offsetIn = editorServiceIn.song()->settings().autoNoteOffOffset();
    QVERIFY(offsetIn.has_value());
    QVERIFY(!offsetIn->syncEnabled());
    QCOMPARE(offsetIn->milliseconds(), std::chrono::milliseconds { 200 });
}

void XmlSerializationTest::test_fromXml_legacyAutoNoteOffOffset_shouldLoadAsMilliseconds()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);

    auto instrumentSettingsOut = std::make_shared<InstrumentSettings>();
    instrumentSettingsOut->timing.autoNoteOffOffset = AutoNoteOffOffset { std::chrono::milliseconds { 666 } };
    editorServiceOut.setInstrumentSettingsAtCurrentPosition(instrumentSettingsOut);

    // Strip everything sync mode added, leaving the milliseconds attribute a pre-sync project had.
    auto xml = editorServiceOut.toXml();
    xml.remove(QRegularExpression { " autoNoteOffSync[A-Za-z]*=\"[^\"]*\"" });
    QVERIFY(xml.contains(Constants::NahdXml::xmlKeyAutoNoteOffOffset()));
    QVERIFY(!xml.contains(Constants::NahdXml::xmlKeyAutoNoteOffSyncEnabled()));

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);
    editorServiceIn.requestPosition(0, 0, 0, 0, 0);

    const auto instrumentSettingsIn = editorServiceIn.instrumentSettingsAtCurrentPosition();
    QVERIFY(instrumentSettingsIn);
    QVERIFY(instrumentSettingsIn->timing.autoNoteOffOffset.has_value());
    QVERIFY(!instrumentSettingsIn->timing.autoNoteOffOffset->syncEnabled());
    QCOMPARE(instrumentSettingsIn->timing.autoNoteOffOffset->milliseconds(), std::chrono::milliseconds { 666 });
}

void XmlSerializationTest::test_toXmlFromXml_columnName_shouldLoadColumnName()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.setColumnName(0, 0, "columnName0_0");
    editorServiceOut.setColumnName(1, 0, "columnName1_0");

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.columnName(0, 0), editorServiceOut.columnName(0, 0));
    QCOMPARE(editorServiceIn.columnName(1, 0), editorServiceOut.columnName(1, 0));
}

void XmlSerializationTest::test_toXmlFromXml_trackName_shouldLoadTrackName()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.setTrackName(0, "trackName0");
    editorServiceOut.setTrackName(1, "trackName1");

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.trackName(0), editorServiceOut.trackName(0));
    QCOMPARE(editorServiceIn.trackName(1), editorServiceOut.trackName(1));
}

void XmlSerializationTest::test_toXmlFromXml_columnSettings_shouldSaveAndLoad()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto settingsOut = std::make_shared<ColumnSettings>();
    settingsOut->delay = std::chrono::milliseconds { 123 };
    settingsOut->midiDelayEnabled = true;
    settingsOut->midiDelayLines = 1.5;
    settingsOut->midiDelayFeedback = 75;
    settingsOut->midiDelayMaxRepetitions = 12;
    settingsOut->transpose = -12;
    settingsOut->chordAutomationSettings.note1.offset = 4;
    settingsOut->chordAutomationSettings.note1.velocity = 80;
    settingsOut->chordAutomationSettings.note2.offset = 7;
    settingsOut->chordAutomationSettings.note2.velocity = 60;
    settingsOut->chordAutomationSettings.note3.offset = 12;
    settingsOut->chordAutomationSettings.note3.velocity = 90;
    settingsOut->chordAutomationSettings.arpeggiator.enabled = true;
    settingsOut->chordAutomationSettings.arpeggiator.pattern = Arpeggiator::Pattern::Down;
    settingsOut->chordAutomationSettings.arpeggiator.eventsPerBeat = 8;
    editorServiceOut.setColumnSettings(1, 0, settingsOut);

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    const auto settingsIn = editorServiceIn.columnSettings(1, 0);

    QVERIFY(settingsIn);
    QCOMPARE(settingsIn->delay, settingsOut->delay);
    QCOMPARE(settingsIn->midiDelayEnabled, settingsOut->midiDelayEnabled);
    QCOMPARE(settingsIn->midiDelayLines, settingsOut->midiDelayLines);
    QCOMPARE(settingsIn->midiDelayFeedback, settingsOut->midiDelayFeedback);
    QCOMPARE(settingsIn->midiDelayMaxRepetitions, settingsOut->midiDelayMaxRepetitions);
    QCOMPARE(settingsIn->transpose, settingsOut->transpose);
    QCOMPARE(settingsIn->chordAutomationSettings.note1.offset, settingsOut->chordAutomationSettings.note1.offset);
    QCOMPARE(settingsIn->chordAutomationSettings.note1.velocity, settingsOut->chordAutomationSettings.note1.velocity);
    QCOMPARE(settingsIn->chordAutomationSettings.note2.offset, settingsOut->chordAutomationSettings.note2.offset);
    QCOMPARE(settingsIn->chordAutomationSettings.note2.velocity, settingsOut->chordAutomationSettings.note2.velocity);
    QCOMPARE(settingsIn->chordAutomationSettings.note3.offset, settingsOut->chordAutomationSettings.note3.offset);
    QCOMPARE(settingsIn->chordAutomationSettings.note3.velocity, settingsOut->chordAutomationSettings.note3.velocity);
    QCOMPARE(settingsIn->chordAutomationSettings.arpeggiator.enabled, settingsOut->chordAutomationSettings.arpeggiator.enabled);
    QCOMPARE(settingsIn->chordAutomationSettings.arpeggiator.pattern, settingsOut->chordAutomationSettings.arpeggiator.pattern);
    QCOMPARE(settingsIn->chordAutomationSettings.arpeggiator.eventsPerBeat, settingsOut->chordAutomationSettings.arpeggiator.eventsPerBeat);
}

void XmlSerializationTest::test_toXmlFromXml_columnDeleted_shouldLoadColumnIndices()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto songOut = editorServiceOut.song();
    songOut->addColumn(0);
    songOut->addColumn(0);
    const Position deletedColumnPosition = { 0, 0, 1, 0, 0 };
    songOut->noteDataAtPosition(deletedColumnPosition)->setAsNoteOn(60, 100);
    const Position lastColumnPosition = { 0, 0, 2, 0, 0 };
    songOut->noteDataAtPosition(lastColumnPosition)->setAsNoteOn(64, 100);
    QVERIFY(songOut->deleteColumn(0, 1));

    // Rendering for playback walks every column of the track and used to trip over the gap
    songOut->renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);
    const auto songIn = editorServiceIn.song();

    QCOMPARE(songIn->columnIndices(0), Song::ColumnIndexList({ 0, 2 }));
    QCOMPARE(songIn->noteDataAtPosition(lastColumnPosition)->note(), std::optional<uint8_t> { 64 });
    songIn->renderToEvents(std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>(), 0);

    // The soft delete survives the save: adding a column back brings its data with it
    songIn->addColumn(0);
    QCOMPARE(songIn->columnIndices(0), Song::ColumnIndexList({ 0, 2, 1 }));
    QCOMPARE(songIn->noteDataAtPosition(deletedColumnPosition)->note(), std::optional<uint8_t> { 60 });
}

void XmlSerializationTest::test_toXmlFromXml_columnMoved_shouldLoadColumnOrder()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto songOut = editorServiceOut.song();
    songOut->addColumn(0);
    songOut->addColumn(0);
    QVERIFY(songOut->moveColumnLeft(0, 2));

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.song()->columnIndices(0), Song::ColumnIndexList({ 0, 2, 1 }));
}

void XmlSerializationTest::test_toXmlFromXml_columnInserted_shouldLoadColumnOrder()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto songOut = editorServiceOut.song();
    songOut->addColumn(0);
    QVERIFY(songOut->addColumnToLeftOf(0, 1));
    QCOMPARE(songOut->columnIndices(0), Song::ColumnIndexList({ 0, 2, 1 }));

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.song()->columnIndices(0), Song::ColumnIndexList({ 0, 2, 1 }));
}

void XmlSerializationTest::test_toXmlFromXml_trackMoved_shouldLoadTrackOrder()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto songOut = editorServiceOut.song();
    const auto trackIndices = songOut->trackIndices();
    QVERIFY(songOut->moveTrackLeft(trackIndices.at(2)));
    QVERIFY(songOut->moveTrackRight(trackIndices.back()));

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.song()->trackIndices(), songOut->trackIndices());
}

void XmlSerializationTest::test_toXml_noColumnsDeleted_shouldNotWriteColumnIndices()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.song()->addColumn(0);

    // A project with the plain column order has to serialize exactly as it did before the attribute existed
    QVERIFY(!editorServiceOut.toXml().contains(Constants::NahdXml::xmlKeyColumnIndices()));
}

void XmlSerializationTest::test_fromXml_legacyNoColumnIndices_shouldLoadConsecutiveIndices()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.song()->addColumn(0);
    editorServiceOut.song()->addColumn(0);

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.song()->columnIndices(0), Song::ColumnIndexList({ 0, 1, 2 }));
}

void XmlSerializationTest::test_toXmlFromXml_automationService_midiCc_shouldLoadAutomationService()
{
    const quint8 controller = 64;
    const quint8 line0 = 4;
    const quint8 line1 = 12;
    const quint8 value0 = 0;
    const quint8 value1 = 100;
    const auto comment = "MIDI CC Automation Test";

    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    size_t id = 1;
    for (size_t pattern = 0; pattern < 10; pattern++) {
        for (size_t track = 0; track < 8; track++) {
            for (size_t column = 0; column < 3; column++) {
                const auto newId = automationServiceOut.addMidiCcAutomation(pattern, track, column, controller, line0, line1, value0, value1, comment, track % 2 == 0, 8, 0);
                QCOMPARE(newId, id);
                id++;
            }
        }
    }

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    for (size_t pattern = 0; pattern < 10; pattern++) {
        for (size_t track = 0; track < 8; track++) {
            for (size_t column = 0; column < 3; column++) {
                // Only an enabled automation counts as present, which is what keeps a disabled one
                // from colouring its column. The round trip itself is asserted just below.
                const bool enabled = track % 2 == 0;
                QCOMPARE(automationServiceIn.hasAutomations(pattern, track, column, line0), enabled);
                QCOMPARE(automationServiceIn.hasAutomations(pattern, track, column, line1), enabled);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).size(), 1);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).at(0).controller(), controller);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line0, line0);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line1, line1);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value0, value0);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value1, value1);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).at(0).comment(), comment);
                QCOMPARE(automationServiceIn.midiCcAutomationsByLine(pattern, track, column, line0).at(0).enabled(), track % 2 == 0);
            }
        }
    }
}

void XmlSerializationTest::test_toXmlFromXml_automationService_midiCc_curve_shouldLoadAutomationService()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addMidiCcAutomation(0, 0, 0, 64, 0, 8, 0, 100, {}, true, 8, 0);
    auto automationOut = automationServiceOut.midiCcAutomations().at(0);
    auto interpolationOut = automationOut.interpolation();
    interpolationOut.curve = Interpolator::CurveType::EaseInOut;
    automationOut.setInterpolation(interpolationOut);
    automationServiceOut.updateMidiCcAutomation(automationOut);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    QCOMPARE(automationServiceIn.midiCcAutomations().at(0).interpolation().curve, Interpolator::CurveType::EaseInOut);
}

void XmlSerializationTest::test_toXmlFromXml_automationService_midiCc_linearCurve_shouldNotWriteCurveAttribute()
{
    // A linear automation must stay on the pre-curve XML shape, so that projects written before
    // curves existed keep loading exactly as they did and re-saving them does not add anything
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addMidiCcAutomation(0, 0, 0, 64, 0, 8, 0, 100, {}, true, 8, 0);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    const auto xml = editorService.toXml();
    QVERIFY(!xml.contains("curve="));

    // The same XML an older Noteahead would have written loads back as linear
    editorService.fromXml(xml);

    QCOMPARE(automationServiceIn.midiCcAutomations().at(0).interpolation().curve, Interpolator::CurveType::Linear);
}

void XmlSerializationTest::test_toXmlFromXml_automationService_parameter_shouldLoadAutomationService()
{
    // Everything an automation carries, set away from its default, so that nothing can be dropped
    // on the way through without this noticing. Fractional positions too: they are written as
    // doubles, and must not come back rounded onto a coarser grid.
    ModulationParameters modulation;
    modulation.type = ModulationParameters::ModulationType::Random;
    modulation.cycles = 4.0f;
    modulation.amplitude = 25.0f;
    modulation.offset = -10.0f;
    modulation.inverted = true;
    ParameterAutomation automationOut { 0, AutomationLocation { 2, 3, 1 }, { ParameterAutomation::Target::Owner::Effect, "0b5c3e2a-1d4f-4e8b-9a7c-6f2e1d3c4b5a", "cutoff" }, ParameterAutomation::Mode::Relative, { 4, 28, 0.123456789, 0.987654321, Interpolator::CurveType::EaseInOut }, modulation, "Filter sweep", false };
    automationOut.setEventsPerBeat(16);
    automationOut.setLineOffset(2);

    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addParameterAutomation(automationOut);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    QCOMPARE(automationServiceIn.parameterAutomations().size(), size_t { 1 });
    QCOMPARE(automationServiceIn.parameterAutomations().at(0), automationServiceOut.parameterAutomations().at(0));
}

void XmlSerializationTest::test_toXmlFromXml_automationService_parameter_absolute_shouldNotWriteMode()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "effect", "cutoff" }, ParameterAutomation::Mode::Absolute, { 0, 8, 0.0, 1.0 }, {}, {}, true });

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    const auto xml = editorService.toXml();
    // Absolute is the plain case, so only relative says what it is
    QVERIFY(xml.contains("ParameterAutomation"));
    QVERIFY(!xml.contains("relative"));

    editorService.fromXml(xml);

    QCOMPARE(automationServiceIn.parameterAutomations().at(0).mode(), ParameterAutomation::Mode::Absolute);
}

void XmlSerializationTest::test_toXmlFromXml_automationService_midiCc_withModulation_shouldLoadAutomationService()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    const auto automationId = automationServiceOut.addMidiCcAutomation(0, 0, 0, 0, 0, 1, 0, 1, {}, true, 8, 0);
    automationServiceOut.addMidiCcModulation(automationId, 0, 1, 50.0f, 0.0f, true);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    const auto automation = automationServiceIn.midiCcAutomations().at(0);
    QCOMPARE(automation.modulation().cycles, 1.0f);
    QCOMPARE(automation.modulation().amplitude, 50.0f);
    QCOMPARE(automation.modulation().inverted, true);
}

void XmlSerializationTest::test_toXmlFromXml_automationService_midiCc_noModulation_shouldLoadAutomationService()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addMidiCcAutomation(0, 0, 0, 0, 0, 1, 0, 1, {}, true, 8, 0);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    const auto automation = automationServiceIn.midiCcAutomations().at(0);
    QCOMPARE(automation.modulation().cycles, 0.0f);
    QCOMPARE(automation.modulation().amplitude, 0.0f);
    QCOMPARE(automation.modulation().inverted, false);
}

void XmlSerializationTest::test_toXmlFromXml_automationService_pitchBend_curve_shouldLoadAutomationService()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addPitchBendAutomation(0, 0, 0, 0, 8, -100, 100, {}, true);
    auto automationOut = automationServiceOut.pitchBendAutomations().at(0);
    auto interpolationOut = automationOut.interpolation();
    interpolationOut.curve = Interpolator::CurveType::Exponential;
    automationOut.setInterpolation(interpolationOut);
    automationServiceOut.updatePitchBendAutomation(automationOut);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    QCOMPARE(automationServiceIn.pitchBendAutomations().at(0).interpolation().curve, Interpolator::CurveType::Exponential);
}

void XmlSerializationTest::test_toXmlFromXml_automationService_pitchBend_eventsPerBeat_shouldLoadAutomationService()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addPitchBendAutomation(0, 0, 0, 0, 8, -100, 100, {}, true);
    const auto smoothId = automationServiceOut.addPitchBendAutomation(0, 0, 1, 0, 8, -100, 100, {}, true);
    automationServiceOut.setPitchBendAutomationEventsPerBeat(smoothId, 0, 0);
    const auto thinnedId = automationServiceOut.addPitchBendAutomation(0, 0, 2, 0, 8, -100, 100, {}, true);
    automationServiceOut.setPitchBendAutomationEventsPerBeat(thinnedId, 3, 2);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    const auto xml = editorService.toXml();
    // Unset is left out, so an automation saved before the setting existed reads back the same
    QCOMPARE(xml.count(Constants::NahdXml::xmlKeyEventsPerBeat()), 2);
    QCOMPARE(xml.count(Constants::NahdXml::xmlKeyLineOffset()), 1);

    editorService.fromXml(xml);

    const auto automations = automationServiceIn.pitchBendAutomations();
    QCOMPARE(automations.size(), size_t { 3 });
    QVERIFY(!automations.at(0).eventsPerBeat().has_value());
    QCOMPARE(automations.at(0).lineOffset(), 0);
    QCOMPARE(automations.at(1).eventsPerBeat(), std::optional<uint8_t> { 0 });
    QCOMPARE(automations.at(2).eventsPerBeat(), std::optional<uint8_t> { 3 });
    QCOMPARE(automations.at(2).lineOffset(), 2);
}

void XmlSerializationTest::test_toXmlFromXml_automationService_drawn_shouldLoadNodes()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    const AutomationCurve ccCurve { { { 0, 0 }, { 3, 127 }, { 8, 64 } } };
    automationServiceOut.addMidiCcAutomation(0, 0, 0, 74, 0, 8, 0, 64, {}, true, 0, 0);
    auto cc = automationServiceOut.midiCcAutomations().at(0);
    auto ccInterpolation = cc.interpolation();
    ccInterpolation.curve = Interpolator::CurveType::Drawn;
    ccInterpolation.drawnCurve = ccCurve;
    cc.setInterpolation(ccInterpolation);
    automationServiceOut.updateMidiCcAutomation(cc);

    // Between lines, and a value no whole percent reaches
    const AutomationCurve pitchBendCurve { { { 0, -100 }, { 2.5, 33.333333 }, { 8, 0 } } };
    automationServiceOut.addPitchBendAutomation(0, 0, 1, 0, 8, -100, 0, {}, true);
    auto pitchBend = automationServiceOut.pitchBendAutomations().at(0);
    auto pitchBendInterpolation = pitchBend.interpolation();
    pitchBendInterpolation.curve = Interpolator::CurveType::Drawn;
    pitchBendInterpolation.drawnCurve = pitchBendCurve;
    pitchBend.setInterpolation(pitchBendInterpolation);
    automationServiceOut.updatePitchBendAutomation(pitchBend);

    const AutomationCurve parameterCurve { { { 0, 0.125 }, { 1.03125, 0.987654321 }, { 8, 0.5 } } };
    ParameterAutomation::InterpolationParameters parameterInterpolation { 0, 8, 0.125, 0.5, Interpolator::CurveType::Drawn };
    parameterInterpolation.drawnCurve = parameterCurve;
    automationServiceOut.addParameterAutomation({ 0, AutomationLocation { 0, 0, 2 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, parameterInterpolation, {}, {}, true });

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    QCOMPARE(automationServiceIn.midiCcAutomations().at(0).interpolation().curve, Interpolator::CurveType::Drawn);
    QCOMPARE(automationServiceIn.midiCcAutomations().at(0).interpolation().drawnCurve, ccCurve);
    QCOMPARE(automationServiceIn.pitchBendAutomations().at(0).interpolation().curve, Interpolator::CurveType::Drawn);
    QCOMPARE(automationServiceIn.pitchBendAutomations().at(0).interpolation().drawnCurve, pitchBendCurve);
    QCOMPARE(automationServiceIn.parameterAutomations().at(0).interpolation().curve, Interpolator::CurveType::Drawn);
    QCOMPARE(automationServiceIn.parameterAutomations().at(0).interpolation().drawnCurve, parameterCurve);
}

void XmlSerializationTest::test_toXmlFromXml_finnishLocale_shouldKeepDecimalPoints()
{
    // Finnish writes a decimal comma, both in C's locale and in Qt's: a project must not, and has to
    // read back the same wherever it is opened
    const std::string previousCLocale { std::setlocale(LC_ALL, nullptr) };
    const QLocale previousQLocale;
    const bool hasFinnishCLocale = std::setlocale(LC_ALL, "fi_FI.UTF-8") || std::setlocale(LC_ALL, "fi_FI.utf8");
    QLocale::setDefault(QLocale { QLocale::Finnish, QLocale::Finland });
    const auto restore = qScopeGuard([&] {
        std::setlocale(LC_ALL, previousCLocale.c_str());
        QLocale::setDefault(previousQLocale);
    });
    // The locales really are in effect, so the checks below can fail
    QCOMPARE(QLocale {}.toString(0.5), QString { "0,5" });
    if (hasFinnishCLocale) {
        std::array<char, 16> text {};
        std::snprintf(text.data(), text.size(), "%g", 0.5);
        QCOMPARE(QString { text.data() }, QString { "0,5" });
    } else {
        qInfo() << "fi_FI is not installed: checking Qt's locale only";
    }

    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    const AutomationCurve curve { { { 0, 0.125 }, { 1.03125, 0.987654321 }, { 8, 0.5 } } };
    ParameterAutomation::InterpolationParameters interpolation { 0, 8, 0.125, 0.5, Interpolator::CurveType::Drawn };
    interpolation.drawnCurve = curve;
    automationServiceOut.addParameterAutomation({ 0, AutomationLocation { 0, 0, 2 }, { ParameterAutomation::Target::Owner::Effect, "effect-1", "cutoff" }, ParameterAutomation::Mode::Absolute, interpolation, {}, {}, true });

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    const auto xml = editorService.toXml();
    QVERIFY(xml.contains("\"0.987654321\""));
    QVERIFY(xml.contains("\"1.03125\""));
    QVERIFY(!xml.contains("0,987654321"));

    editorService.fromXml(xml);
    QCOMPARE(automationServiceIn.parameterAutomations().at(0).interpolation().value0, 0.125);
    QCOMPARE(automationServiceIn.parameterAutomations().at(0).interpolation().drawnCurve, curve);
}

void XmlSerializationTest::test_toXml_automationService_notDrawn_shouldWriteNoNodes()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addMidiCcAutomation(0, 0, 0, 74, 0, 8, 0, 64, {}, true, 0, 0);
    auto cc = automationServiceOut.midiCcAutomations().at(0);
    auto interpolation = cc.interpolation();
    // Nodes left over from a curve drawn and then set back to a ramp are not the automation's
    interpolation.drawnCurve = AutomationCurve::ramp(0, 0, 8, 64);
    cc.setInterpolation(interpolation);
    automationServiceOut.updateMidiCcAutomation(cc);
    automationServiceOut.addPitchBendAutomation(0, 0, 1, 0, 8, -100, 0, {}, true);

    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);

    const auto xml = editorService.toXml();

    QVERIFY(!xml.contains("<" + Constants::NahdXml::xmlKeyNode()));
    QVERIFY(!xml.contains(Constants::NahdXml::xmlValueDrawn()));
}

void XmlSerializationTest::test_fromXml_automationService_drawnWithoutNodes_shouldRampBetweenEnds()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addMidiCcAutomation(0, 0, 0, 74, 2, 6, 10, 50, {}, true, 0, 0);
    auto cc = automationServiceOut.midiCcAutomations().at(0);
    auto interpolation = cc.interpolation();
    interpolation.curve = Interpolator::CurveType::Drawn;
    interpolation.drawnCurve = AutomationCurve { { { 2, 10 }, { 4, 127 }, { 6, 50 } } };
    cc.setInterpolation(interpolation);
    automationServiceOut.updateMidiCcAutomation(cc);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    auto xml = editorService.toXml();
    xml.remove(QRegularExpression { "<" + Constants::NahdXml::xmlKeyNode() + "[^>]*/>" });
    editorService.fromXml(xml);

    QCOMPARE(automationServiceIn.midiCcAutomations().at(0).interpolation().drawnCurve, AutomationCurve::ramp(2, 10, 6, 50));
}

void XmlSerializationTest::test_toXmlFromXml_automationService_pitchBend_shouldLoadAutomationService()
{
    const quint8 line0 = 4;
    const quint8 line1 = 12;
    const int value0 = -100;
    const int value1 = +100;
    const auto comment = "Pitch Bend Automation Test";

    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    size_t id = 1;
    for (size_t pattern = 0; pattern < 10; pattern++) {
        for (size_t track = 0; track < 8; track++) {
            for (size_t column = 0; column < 3; column++) {
                const auto newId = automationServiceOut.addPitchBendAutomation(pattern, track, column, line0, line1, value0, value1, comment, track % 2 == 0);
                QCOMPARE(newId, id);
                id++;
            }
        }
    }

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    for (size_t pattern = 0; pattern < 10; pattern++) {
        for (size_t track = 0; track < 8; track++) {
            for (size_t column = 0; column < 3; column++) {
                // Only an enabled automation counts as present, which is what keeps a disabled one
                // from colouring its column. The round trip itself is asserted just below.
                const bool enabled = track % 2 == 0;
                QCOMPARE(automationServiceIn.hasAutomations(pattern, track, column, line0), enabled);
                QCOMPARE(automationServiceIn.hasAutomations(pattern, track, column, line1), enabled);
                QCOMPARE(automationServiceIn.pitchBendAutomationsByLine(pattern, track, column, line0).size(), 1);
                QCOMPARE(automationServiceIn.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line0, line0);
                QCOMPARE(automationServiceIn.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().line1, line1);
                QCOMPARE(automationServiceIn.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value0, value0);
                QCOMPARE(automationServiceIn.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).interpolation().value1, value1);
                QCOMPARE(automationServiceIn.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).comment(), comment);
                QCOMPARE(automationServiceIn.pitchBendAutomationsByLine(pattern, track, column, line0).at(0).enabled(), track % 2 == 0);
            }
        }
    }
}

void XmlSerializationTest::test_toXmlFromXml_automationService_pitchBend_withModulation_shouldLoadAutomationService()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    const auto automationId = automationServiceOut.addPitchBendAutomation(0, 0, 0, 0, 1, 0, 1, {}, true);
    automationServiceOut.addPitchBendModulation(automationId, 1, 5, 25.0f, 10.0f, true);

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    const auto automation = automationServiceIn.pitchBendAutomations().at(0);
    QCOMPARE(static_cast<int>(automation.modulation().type), 1);
    QCOMPARE(automation.modulation().cycles, 5.0f);
    QCOMPARE(automation.modulation().amplitude, 25.0f);
    QCOMPARE(automation.modulation().offset, 10.0f);
    QCOMPARE(automation.modulation().inverted, true);
}

void XmlSerializationTest::test_toXmlFromXml_mixerService_shouldLoadMixerService()
{
    MixerService mixerServiceOut;
    mixerServiceOut.muteTrack(1, true);
    mixerServiceOut.soloTrack(2, true);
    mixerServiceOut.muteColumn(3, 0, true);
    mixerServiceOut.soloColumn(4, 1, true);
    mixerServiceOut.setColumnVelocityScale(1, 2, 42);
    mixerServiceOut.setTrackVelocityScale(3, 66);
    connect(&mixerServiceOut, &MixerService::trackIndicesRequested, this, [&]() {
        mixerServiceOut.setTrackIndices({ 0, 1, 2, 3, 4 });
    });
    connect(&mixerServiceOut, &MixerService::columnIndicesOfTrackRequested, this, [&](auto && trackIndex) {
        mixerServiceOut.setColumnIndices(trackIndex, { 0, 1, 2 });
    });

    MixerService mixerServiceIn;
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::mixerSerializationRequested, &mixerServiceOut, &MixerService::serializeToXml);
    connect(&editorService, &EditorService::mixerDeserializationRequested, &mixerServiceIn, &MixerService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    QVERIFY(mixerServiceIn.isTrackMuted(1));
    QVERIFY(mixerServiceIn.isTrackSoloed(2));
    QVERIFY(mixerServiceIn.isColumnMuted(3, 0));
    QVERIFY(mixerServiceIn.isColumnSoloed(4, 1));
    QCOMPARE(mixerServiceIn.columnVelocityScale(1, 2), 42);
    QCOMPARE(mixerServiceIn.trackVelocityScale(3), 66);
}

void XmlSerializationTest::test_toXmlFromXml_instrumentSettings_shouldParseInstrumentSettings()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);

    auto instrumentSettingsOut = std::make_shared<InstrumentSettings>();
    instrumentSettingsOut->patch = 42;
    instrumentSettingsOut->bank = { 10, 20, true };
    instrumentSettingsOut->transpose = -12;
    instrumentSettingsOut->timing.sendMidiClock = true;
    instrumentSettingsOut->timing.autoNoteOffOffset = AutoNoteOffOffset { std::chrono::milliseconds { 666 } };
    instrumentSettingsOut->timing.delay = std::chrono::milliseconds { -666 };
    instrumentSettingsOut->midiEffects.velocityJitter = 42;
    instrumentSettingsOut->midiCcSettings = {
        { true, 7, 80 },
        { false, 10, 127 }
    };

    editorServiceOut.setInstrumentSettingsAtCurrentPosition(instrumentSettingsOut);

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    editorServiceIn.requestPosition(0, 0, 0, 0, 0);
    const auto instrumentSettingsIn = editorServiceIn.instrumentSettingsAtCurrentPosition();

    QVERIFY(instrumentSettingsIn);

    QCOMPARE(instrumentSettingsIn->bank->byteOrderSwapped, instrumentSettingsOut->bank->byteOrderSwapped);
    QCOMPARE(instrumentSettingsIn->bank->lsb, instrumentSettingsOut->bank->lsb);
    QCOMPARE(instrumentSettingsIn->bank->msb, instrumentSettingsOut->bank->msb);
    QCOMPARE(instrumentSettingsIn->bank.has_value(), true);

    QCOMPARE(instrumentSettingsIn->patch, instrumentSettingsOut->patch);

    QCOMPARE(instrumentSettingsIn->transpose, instrumentSettingsOut->transpose);

    QCOMPARE(instrumentSettingsIn->timing.autoNoteOffOffset, instrumentSettingsOut->timing.autoNoteOffOffset);
    QCOMPARE(instrumentSettingsIn->timing.delay, instrumentSettingsOut->timing.delay);
    QCOMPARE(instrumentSettingsIn->timing.sendMidiClock, instrumentSettingsOut->timing.sendMidiClock);

    QCOMPARE(instrumentSettingsIn->midiEffects.velocityJitter, instrumentSettingsOut->midiEffects.velocityJitter);

    QCOMPARE(instrumentSettingsIn->midiCcSettings.size(), instrumentSettingsOut->midiCcSettings.size());
    for (size_t i = 0; i < instrumentSettingsOut->midiCcSettings.size(); ++i) {
        QCOMPARE(instrumentSettingsIn->midiCcSettings.at(i).enabled(), instrumentSettingsOut->midiCcSettings.at(i).enabled());
        QCOMPARE(instrumentSettingsIn->midiCcSettings.at(i).controller(), instrumentSettingsOut->midiCcSettings.at(i).controller());
        QCOMPARE(instrumentSettingsIn->midiCcSettings.at(i).value(), instrumentSettingsOut->midiCcSettings.at(i).value());
    }
}

void XmlSerializationTest::test_toXmlFromXml_sideChainService_shouldLoadSideChainService()
{
    SideChainService sideChainServiceOut;
    SideChainSettings settings;
    settings.enabled = true;
    settings.sourceTrackIndex = 1;
    settings.sourceColumnIndex = 2;
    settings.lookahead = std::chrono::milliseconds(10);
    settings.release = std::chrono::milliseconds(100);
    settings.targets.push_back({ true, 7, 127, 0 });
    settings.targets.push_back({ false, 10, 100, 10 });
    sideChainServiceOut.setSettings(0, settings);

    SideChainService sideChainServiceIn;
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::sideChainSerializationRequested, &sideChainServiceOut, &SideChainService::serializeToXml);
    connect(&editorService, &EditorService::sideChainDeserializationRequested, &sideChainServiceIn, &SideChainService::deserializeFromXml);

    editorService.fromXml(editorService.toXml());

    const auto settingsIn = sideChainServiceIn.settings(0);

    QCOMPARE(settingsIn.enabled, settings.enabled);
    QCOMPARE(settingsIn.sourceTrackIndex, settings.sourceTrackIndex);
    QCOMPARE(settingsIn.sourceColumnIndex, settings.sourceColumnIndex);
    QCOMPARE(settingsIn.lookahead, settings.lookahead);
    QCOMPARE(settingsIn.release, settings.release);
    QCOMPARE(settingsIn.targets.size(), settings.targets.size());
    for (size_t i = 0; i < settings.targets.size(); ++i) {
        QCOMPARE(settingsIn.targets.at(i).enabled, settings.targets.at(i).enabled);
        QCOMPARE(settingsIn.targets.at(i).controller, settings.targets.at(i).controller);
        QCOMPARE(settingsIn.targets.at(i).targetValue, settings.targets.at(i).targetValue);
        QCOMPARE(settingsIn.targets.at(i).releaseValue, settings.targets.at(i).releaseValue);
    }
}

void XmlSerializationTest::test_toXmlFromXml_noteData_noteOn_shouldBeCorrect()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(1, 3, 64);

    editorServiceOut.requestPosition(0, 0, 0, 2, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(3, 3, 80);

    editorServiceOut.requestPosition(0, 1, 0, 0, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(2, 4, 100);

    editorServiceOut.requestPosition(0, 1, 0, 2, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(3, 4, 127);

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    auto noteData = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 });
    QCOMPARE(noteData->track(), 0);
    QCOMPARE(noteData->column(), 0);
    QCOMPARE(editorServiceIn.displayNoteAtPosition(0, 0, 0, 0), "C-3");
    QCOMPARE(editorServiceIn.displayVelocityAtPosition(0, 0, 0, 0), "064");

    noteData = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 2, 0 });
    QCOMPARE(noteData->track(), 0);
    QCOMPARE(noteData->column(), 0);
    QCOMPARE(editorServiceIn.displayNoteAtPosition(0, 0, 0, 2), "D-3");
    QCOMPARE(editorServiceIn.displayVelocityAtPosition(0, 0, 0, 2), "080");

    noteData = editorServiceIn.song()->noteDataAtPosition({ 0, 1, 0, 0, 0 });
    QCOMPARE(noteData->track(), 1);
    QCOMPARE(noteData->column(), 0);
    QCOMPARE(editorServiceIn.displayNoteAtPosition(0, 1, 0, 0), "C#4");
    QCOMPARE(editorServiceIn.displayVelocityAtPosition(0, 1, 0, 0), "100");

    noteData = editorServiceIn.song()->noteDataAtPosition({ 0, 1, 0, 2, 0 });
    QCOMPARE(noteData->track(), 1);
    QCOMPARE(noteData->column(), 0);
    QCOMPARE(editorServiceIn.displayNoteAtPosition(0, 1, 0, 2), "D-4");
    QCOMPARE(editorServiceIn.displayVelocityAtPosition(0, 1, 0, 2), "127");
}

void XmlSerializationTest::test_toXmlFromXml_noteData_delay_shouldSaveAndLoadDelay()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(1, 3, 64);
    editorServiceOut.setDelayOnCurrentLine(12);

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);
    QCOMPARE(editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 })->delay(), 12);

    editorServiceIn.requestPosition(0, 0, 0, 0, 0);
    QCOMPARE(editorServiceIn.delayAtCurrentPosition(), 12);

    editorServiceIn.requestPosition(0, 0, 0, 1, 0);
    QCOMPARE(editorServiceIn.delayAtCurrentPosition(), 0);
}

void XmlSerializationTest::test_toXmlFromXml_noteData_pan_shouldSaveAndLoadPan()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(1, 3, 64);
    const auto noteData = editorServiceOut.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 });
    QVERIFY(noteData);
    noteData->setPan(42);

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);
    const auto loaded = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 });
    QVERIFY(loaded);
    QVERIFY(loaded->pan().has_value());
    QCOMPARE(*loaded->pan(), 42);
}

void XmlSerializationTest::test_toXmlFromXml_noteData_pan_absent_shouldDefaultToNullopt()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(1, 3, 64);

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);
    const auto loaded = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 });
    QVERIFY(loaded);
    QVERIFY(!loaded->pan().has_value());
}

void XmlSerializationTest::test_toXmlFromXml_noteData_pan_panOnly_shouldSaveAndLoad()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    const auto noteData = editorServiceOut.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 });
    QVERIFY(noteData);
    QCOMPARE(noteData->type(), NoteData::Type::None);
    noteData->setPan(99);

    const auto xml = editorServiceOut.toXml();
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);
    const auto loaded = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 });
    QVERIFY(loaded);
    QCOMPARE(loaded->type(), NoteData::Type::None);
    QVERIFY(loaded->pan().has_value());
    QCOMPARE(*loaded->pan(), 99);
}

void XmlSerializationTest::test_toXmlFromXml_noteData_noteOff_shouldBeCorrect()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    editorServiceOut.requestNoteOffAtCurrentPosition();

    editorServiceOut.requestPosition(0, 0, 0, 2, 0);
    editorServiceOut.requestNoteOnAtCurrentPosition(3, 3, 80);

    editorServiceOut.requestPosition(0, 0, 0, 4, 0);
    editorServiceOut.requestNoteOffAtCurrentPosition();

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    auto noteData = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 0, 0 });
    QCOMPARE(noteData->track(), 0);
    QCOMPARE(noteData->column(), 0);
    QCOMPARE(editorServiceIn.displayNoteAtPosition(0, 0, 0, 0), "OFF");
    QCOMPARE(editorServiceIn.displayVelocityAtPosition(0, 0, 0, 0), "---");

    noteData = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 2, 0 });
    QCOMPARE(noteData->track(), 0);
    QCOMPARE(noteData->column(), 0);
    QCOMPARE(editorServiceIn.displayNoteAtPosition(0, 0, 0, 2), "D-3");
    QCOMPARE(editorServiceIn.displayVelocityAtPosition(0, 0, 0, 2), "080");

    noteData = editorServiceIn.song()->noteDataAtPosition({ 0, 0, 0, 4, 0 });
    QCOMPARE(noteData->track(), 0);
    QCOMPARE(noteData->column(), 0);
    QCOMPARE(editorServiceIn.displayNoteAtPosition(0, 0, 0, 4), "OFF");
    QCOMPARE(editorServiceIn.displayVelocityAtPosition(0, 0, 0, 4), "---");
}

void XmlSerializationTest::test_toXmlFromXml_instrumentSettings_syncedAutoNoteOff_shouldRoundTrip()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);

    auto instrumentSettingsOut = std::make_shared<InstrumentSettings>();
    instrumentSettingsOut->timing.autoNoteOffOffset = AutoNoteOffOffset { 32 };
    editorServiceOut.setInstrumentSettingsAtCurrentPosition(instrumentSettingsOut);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(editorServiceOut.toXml());
    editorServiceIn.requestPosition(0, 0, 0, 0, 0);

    const auto instrumentSettingsIn = editorServiceIn.instrumentSettingsAtCurrentPosition();
    QVERIFY(instrumentSettingsIn);
    QCOMPARE(instrumentSettingsIn->timing.autoNoteOffOffset, instrumentSettingsOut->timing.autoNoteOffOffset);
    QVERIFY(instrumentSettingsIn->timing.autoNoteOffOffset->syncEnabled());
    QCOMPARE(instrumentSettingsIn->timing.autoNoteOffOffset->syncDenominator(), 32);
}

void XmlSerializationTest::test_toXmlFromXml_instrument_shouldParseInstrument()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };

    // Set up the instrument with all possible properties
    const auto instrumentOut = std::make_shared<Instrument>("Test Port");
    auto address = instrumentOut->midiAddress();
    address.setChannel(10); // Example channel
    instrumentOut->setMidiAddress(address);
    auto settings = instrumentOut->settings();
    settings.patch = 42; // Optional patch
    settings.bank = {
        static_cast<uint8_t>(21), // Bank LSB
        static_cast<uint8_t>(34), // Bank MSB
        true // Byte order swapped
    };
    instrumentOut->setSettings(settings);
    editorServiceOut.setInstrument(0, instrumentOut);

    // Serialize to XML
    const auto xml = editorServiceOut.toXml();

    // Deserialize from XML
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    // Retrieve the instrument
    const auto instrumentIn = editorServiceIn.instrument(0);

    // Validate the instrument
    QVERIFY(instrumentIn);
    QCOMPARE(instrumentIn->midiAddress().portName(), instrumentOut->midiAddress().portName());
    QCOMPARE(instrumentIn->midiAddress().channel(), instrumentOut->midiAddress().channel());

    // Validate optional properties
    QCOMPARE(instrumentIn->settings().patch.has_value(), instrumentOut->settings().patch.has_value());
    if (instrumentIn->settings().patch && instrumentOut->settings().patch) {
        QCOMPARE(*instrumentIn->settings().patch, *instrumentOut->settings().patch);
    }

    QCOMPARE(instrumentIn->settings().bank.has_value(), instrumentOut->settings().bank.has_value());
    if (instrumentIn->settings().bank && instrumentOut->settings().bank) {
        QCOMPARE(instrumentIn->settings().bank->lsb, instrumentOut->settings().bank->lsb);
        QCOMPARE(instrumentIn->settings().bank->msb, instrumentOut->settings().bank->msb);
        QCOMPARE(instrumentIn->settings().bank->byteOrderSwapped, instrumentOut->settings().bank->byteOrderSwapped);
    }
}

void XmlSerializationTest::test_toXmlFromXml_addTrack_shouldLoadSong()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    editorServiceOut.requestNewTrackToRight();

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.trackCount(), editorServiceOut.trackCount());
    QCOMPARE(editorServiceIn.trackIndices(), editorServiceOut.trackIndices());
}

void XmlSerializationTest::test_toXmlFromXml_removeTrack_shouldLoadSong()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.requestPosition(0, 0, 0, 0, 0);
    editorServiceOut.requestTrackDeletion();

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.trackCount(), editorServiceOut.trackCount());
    QCOMPARE(editorServiceIn.trackIndices(), editorServiceOut.trackIndices());
}

void XmlSerializationTest::test_toXmlFromXml_template_shouldLoadTemplate()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.setPatternAtSongPosition(0, 15);

    const auto xml = editorServiceOut.toXmlAsTemplate();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.patternAtSongPosition(0), 0);
    QCOMPARE(editorServiceIn.patternCount(), 1);
}

void XmlSerializationTest::test_toXmlFromXml_differentSongs_shouldLoadSongs()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.patternAtSongPosition(0), 0);
    QCOMPARE(editorServiceIn.patternCount(), 1);

    editorServiceOut.setPatternAtSongPosition(0, 15);
    xml = editorServiceOut.toXml();

    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.patternAtSongPosition(0), 15);
    QCOMPARE(editorServiceIn.patternCount(), 2);

    EditorService editorServiceOut2 { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    xml = editorServiceOut2.toXml();

    editorServiceIn.fromXml(xml);
    QCOMPARE(editorServiceIn.patternAtSongPosition(0), 0);
    QCOMPARE(editorServiceIn.patternCount(), 1);
}

void XmlSerializationTest::test_toXmlFromXml_trackDrumTrack_shouldLoadTrackDrumTrack()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    auto instrument = std::make_shared<Instrument>("");
    auto settings = instrument->settings();
    settings.drumTrack = true;
    instrument->setSettings(settings);
    editorServiceOut.setInstrument(0, instrument);

    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    QCOMPARE(editorServiceIn.instrument(0)->settings().drumTrack, true);
}

void XmlSerializationTest::test_toXmlFromXml_samplerDevice_shouldLoadSamplerDevice()
{
    const std::string fileName = "test.wav";
    const auto samplerName = "Noteahead Internal Device 1";

    const auto engine = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engine, std::make_shared<DataService>() };
    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    // This case is about the path being stored, so embedding -- which replaces the path with a
    // nahd:// reference -- is turned off rather than left at its default
    samplerOut->setEmbedWaveData(false);
    samplerOut->loadSample(60, fileName);
    samplerOut->setSamplePan(60, 0.75f);
    samplerOut->setSampleVolume(60, 0.8f);
    samplerOut->setSampleCutoff(60, 0.4f);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn->setDevice(0, samplerIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(samplerIn->id(), 0ull);
    const auto sample = samplerIn->sample(60);
    QVERIFY(sample);
    QCOMPARE(sample->filePath, fileName);
    QCOMPARE(samplerIn->samplePan(60), 0.75f);
    QCOMPARE(samplerIn->sampleVolume(60), 0.8f);
    QCOMPARE(samplerIn->sampleCutoff(60), 0.4f);
}

void XmlSerializationTest::test_toXmlFromXml_samplerDevice_padLoopAndChokeGroup_shouldRoundTrip()
{
    const std::string fileName = "test.wav";
    const auto samplerName = "Noteahead Internal Device 1";

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    samplerOut->loadSample(60, fileName);
    samplerOut->setSampleLoop(60, true);
    samplerOut->setSampleLoopStart(60, 0.01);
    samplerOut->setSampleChokeGroup(60, 5);
    samplerOut->loadSample(62, fileName);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn->setDevice(0, samplerIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(samplerIn->sampleLoop(60), true);
    QVERIFY(std::abs(samplerIn->sampleLoopStart(60) - 0.01) < 0.001);
    QCOMPARE(samplerIn->sampleChokeGroup(60), 5);

    // An untouched pad neither loops nor belongs to a group, and loops its whole range when it does,
    // which is how every pad saved before these settings existed has to come back.
    QCOMPARE(samplerIn->sampleLoop(62), false);
    QCOMPARE(samplerIn->sampleLoopStart(62), 0.0);
    QCOMPARE(samplerIn->sampleChokeGroup(62), 0);
}

void XmlSerializationTest::test_toXmlFromXml_samplerDevice_padTuningTrimAndEnvelope_shouldRoundTrip()
{
    const std::string fileName = "test.wav";
    const auto samplerName = "Noteahead Internal Device 1";

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    samplerOut->loadSample(60, fileName);
    samplerOut->setSampleTune(60, 0.75f);
    samplerOut->setSampleDetune(60, 0.25f);
    samplerOut->setSampleAttack(60, 0.2f);
    samplerOut->setSampleHold(60, 0.45f);
    samplerOut->setSampleDecay(60, 0.3f);
    samplerOut->setSampleSustain(60, 0.4f);
    samplerOut->setSampleRelease(60, 0.6f);
    samplerOut->setSampleCurve(60, 0.8f);
    samplerOut->setSampleReverse(60, true);
    samplerOut->setSampleEndOffset(60, 0.01);
    // The pad next door keeps the defaults, so the round trip also covers the case that has to keep
    // playing the way it did before any of these settings existed.
    samplerOut->loadSample(62, fileName);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn->setDevice(0, samplerIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(SamplerDevice::tuneSemitones(samplerIn->sampleTune(60)), 12);
    QVERIFY(std::abs(SamplerDevice::detuneCents(samplerIn->sampleDetune(60)) + 50.0) < 0.5);
    QVERIFY(std::abs(samplerIn->sampleAttack(60) - 0.2f) < 0.001f);
    QVERIFY(std::abs(samplerIn->sampleHold(60) - 0.45f) < 0.001f);
    // The pad that was never given a hold reads back without one, which is the stage being absent
    // rather than merely short.
    QCOMPARE(samplerIn->sampleHold(62), 0.0f);
    QVERIFY(std::abs(samplerIn->sampleDecay(60) - 0.3f) < 0.001f);
    QVERIFY(std::abs(samplerIn->sampleSustain(60) - 0.4f) < 0.001f);
    QVERIFY(std::abs(samplerIn->sampleRelease(60) - 0.6f) < 0.001f);
    QVERIFY(std::abs(samplerIn->sampleCurve(60) - 0.8f) < 0.001f);
    QCOMPARE(samplerIn->sampleReverse(60), true);
    QVERIFY(std::abs(samplerIn->sampleEndOffset(60) - 0.01) < 0.001);

    // An untouched pad comes back untouched: unity tuning, no trim, no reverse, full sustain.
    QCOMPARE(SamplerDevice::tuneSemitones(samplerIn->sampleTune(62)), 0);
    QCOMPARE(samplerIn->sampleDetune(62), 0.5f);
    QCOMPARE(samplerIn->sampleAttack(62), 0.0f);
    QCOMPARE(samplerIn->sampleSustain(62), 1.0f);
    QCOMPARE(samplerIn->sampleRelease(62), 0.0f);
    // Straight segments, which is what every pad had before the curve existed.
    QCOMPARE(samplerIn->sampleCurve(62), 0.0f);
    QCOMPARE(samplerIn->sampleReverse(62), false);
    QCOMPARE(samplerIn->sampleEndOffset(62), 0.0);
}

void XmlSerializationTest::test_fromXml_autoPanner_legacyWaveform_shouldPlayAsBefore()
{
    // Before the waveform was stored as its number, the Auto Panner saved a third of it, rounded,
    // as "waveform": a Sine was saved as 1, and 1 is what played as Sine
    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto pannerOut = std::make_shared<AutoPanner>();
    pannerOut->parameter(Constants::NahdXml::xmlKeyLfoWaveform().toStdString())->get().update(static_cast<float>(Lfo::Waveform::Sine));
    deviceServiceOut.sendEffectRack().setEffect(0, pannerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    auto xml = editorServiceOut.toXml();
    QVERIFY(xml.contains(R"(name="lfoWaveform" valueType="int" value="3")"));
    xml.replace(R"(name="lfoWaveform" valueType="int" value="3")", R"(name="waveform" valueType="int" value="1")");

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto pannerIn = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(pannerIn);
    QCOMPARE(pannerIn->parameter(Constants::NahdXml::xmlKeyLfoWaveform().toStdString())->get().xmlValue(), static_cast<int>(Lfo::Waveform::Sine));
}

void XmlSerializationTest::test_fromXml_samplerDevice_legacyAttackAndHold_shouldKeepTheirTimes()
{
    // A project from before the envelope curve was made continuous stores a pad's attack and hold as
    // "attack" and "hold", positions on the old curve. Loading it has to give the pad the times it
    // was saved with, which are now at other positions under the new names.
    const std::string fileName = "test.wav";
    const auto samplerName = "Noteahead Internal Device 1";

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    samplerOut->loadSample(60, fileName);
    samplerOut->setSampleAttack(60, 0.5f);
    samplerOut->setSampleHold(60, 0.5f);
    samplerOut->loadSample(62, fileName);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    auto xml = editorServiceOut.toXml();

    // Rewritten as the old format had it: the old names, and old-curve positions of 0.2 and 0.45 on
    // the pad that has them. The pad left at zero stays at zero under the old names too.
    QVERIFY(xml.contains(R"(name="attackTime")"));
    xml.replace(QRegularExpression { R"lit(name="attackTime" valueType="float" value="5000")lit" }, R"lit(name="attack" valueType="float" value="2000")lit");
    xml.replace(QRegularExpression { R"lit(name="holdTime" valueType="float" value="5000")lit" }, R"lit(name="hold" valueType="float" value="4500")lit");
    xml.replace(QRegularExpression { R"lit(name="(attack|hold)Time")lit" }, R"lit(name="\1")lit");
    QVERIFY(!xml.contains(R"(name="attackTime")"));
    QVERIFY(xml.contains(R"(name="attack" valueType="float" value="2000")"));

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn->setDevice(0, samplerIn);
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    // The old curve: exponential over 5 ms to 10 s above zero
    const auto oldSeconds = [](double position) { return 0.005 * std::pow(2000.0, position); };
    const double attack = SamplerDevice::attackSeconds(samplerIn->sampleAttack(60));
    const double hold = SamplerDevice::holdSeconds(samplerIn->sampleHold(60));
    QVERIFY2(std::abs(attack / oldSeconds(0.2) - 1.0) < 0.001, qPrintable(QString::number(attack)));
    QVERIFY2(std::abs(hold / oldSeconds(0.45) - 1.0) < 0.001, qPrintable(QString::number(hold)));
    QCOMPARE(samplerIn->sampleAttack(62), 0.0f);
    QCOMPARE(samplerIn->sampleHold(62), 0.0f);
}

void XmlSerializationTest::test_toXmlFromXml_samplerDevice_padEffectRack_shouldRoundTrip()
{
    const std::string fileName = "test.wav";
    const auto samplerName = "Noteahead Internal Device 1";

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    samplerOut->loadSample(60, fileName);
    const auto reverbOut = std::make_shared<Reverb>();
    reverbOut->setEnabled(false);
    samplerOut->sampleEffectRack(60).setEffect(0, reverbOut);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn->setDevice(0, samplerIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QVERIFY(samplerIn->sample(60));
    const auto effect = samplerIn->sampleEffectRack(60).effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), reverbOut->typeId());
    QCOMPARE(effect->id(), reverbOut->id());
    QVERIFY(!effect->enabled());
    // A pad without an added effect must not gain a phantom rack entry.
    QVERIFY(!samplerIn->sampleEffectRack(61).hasEffects());
}

void XmlSerializationTest::test_toXmlFromXml_device_uuid_shouldRoundTrip()
{
    DeviceFactory::init();

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<SynthDevice>("Noteahead Internal Device 1");
    deviceServiceOut.setDevice(0, synthOut);
    QVERIFY(!synthOut->uuid().empty());

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    // An automation aimed at the device has to find it again after the project is reloaded
    QVERIFY(deviceServiceIn.device(0));
    QCOMPARE(deviceServiceIn.device(0)->uuid(), synthOut->uuid());
}

void XmlSerializationTest::test_toXmlFromXml_synthDevice_vco2Ring_shouldRoundTrip()
{
    DeviceFactory::init();

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<SynthDevice>("Noteahead Internal Device 1");
    synthOut->setVco2Ring(true);
    deviceServiceOut.setDevice(0, synthOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto synthIn = std::dynamic_pointer_cast<SynthDevice>(deviceServiceIn.device(0));
    QVERIFY(synthIn);
    QVERIFY(synthIn->vco2Ring());
}

void XmlSerializationTest::test_toXmlFromXml_wavetableSynth_syncAndRing_shouldRoundTrip()
{
    DeviceFactory::init();

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<WavetableSynthDevice>("Noteahead Internal Device 1");
    synthOut->setOsc2Sync(true);
    synthOut->setOsc2Ring(true);
    synthOut->setOsc3Sync(true);
    synthOut->setOsc3Ring(true);
    deviceServiceOut.setDevice(0, synthOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto synthIn = std::dynamic_pointer_cast<WavetableSynthDevice>(deviceServiceIn.device(0));
    QVERIFY(synthIn);
    QVERIFY(synthIn->osc2Sync());
    QVERIFY(synthIn->osc2Ring());
    QVERIFY(synthIn->osc3Sync());
    QVERIFY(synthIn->osc3Ring());
}

void XmlSerializationTest::test_toXmlFromXml_synthDevice_vpm_shouldRoundTrip()
{
    DeviceFactory::init();

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<SynthDevice>("Noteahead Internal Device 1");
    synthOut->setMultiEngine(MultiEngine::Engine::Vpm);
    synthOut->setMultiOctave(0);
    synthOut->setVpmType(MultiEngine::VpmType::Throat);
    synthOut->setVpmRatioOffset(0);
    synthOut->setVpmShapeModInt(0.0f);
    deviceServiceOut.setDevice(0, synthOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto synthIn = std::dynamic_pointer_cast<SynthDevice>(deviceServiceIn.device(0));
    QVERIFY(synthIn);
    QCOMPARE(synthIn->multiEngine(), MultiEngine::Engine::Vpm);
    QCOMPARE(synthIn->multiOctave(), 0);
    QCOMPARE(synthIn->vpmType(), MultiEngine::VpmType::Throat);
    QCOMPARE(synthIn->vpmRatioOffset(), 0);
    QCOMPARE(synthIn->vpmShapeModInt(), 0.0f);
}

void XmlSerializationTest::test_toXmlFromXml_device_withoutUuid_shouldBeGivenOne()
{
    DeviceFactory::init();

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    deviceServiceOut.setDevice(0, std::make_shared<SynthDevice>("Noteahead Internal Device 1"));

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    // A project saved before devices had ids
    auto xml = editorServiceOut.toXml();
    xml.remove(QRegularExpression { R"( uuid="[^"]*")" });
    QVERIFY(!xml.contains("uuid="));

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    QVERIFY(deviceServiceIn.device(0));
    QVERIFY(!deviceServiceIn.device(0)->uuid().empty());
}

void XmlSerializationTest::test_toXmlFromXml_drumSynthDevice_voiceEffectRack_shouldRoundTrip()
{
    const auto drumName = "Noteahead Internal Device 1";

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto drumOut = std::make_shared<DrumSynthDevice>(drumName);
    const auto reverbOut = std::make_shared<Reverb>();
    reverbOut->setEnabled(false);
    drumOut->voiceEffectRack(1).setEffect(0, reverbOut);
    deviceServiceOut.setDevice(0, drumOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto drumIn = std::make_shared<DrumSynthDevice>(drumName);
    deviceServiceIn->setDevice(0, drumIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = drumIn->voiceEffectRack(1).effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), reverbOut->typeId());
    QCOMPARE(effect->id(), reverbOut->id());
    QVERIFY(!effect->enabled());
    // A voice without an added effect must not gain one.
    QVERIFY(!drumIn->voiceEffectRack(0).hasEffects());
}

void XmlSerializationTest::test_toXmlFromXml_drumSynthV2Device_shouldComeBackAsV2()
{
    // The device is not pre-created on the way back in, so the factory is what has to hand back a V2
    // rather than a V1. A V2 registered under V1's type id would come back as a V1 with every voice
    // intact and nothing to show for it but the missing V2 features.
    DeviceFactory::init();

    const auto drumName = "Noteahead Internal Device 1";

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto drumOut = std::make_shared<DrumSynthV2Device>(drumName);
    const std::string tuneKey { DrumSynthV2::voiceId(0) + "_" + Constants::NahdXml::xmlKeyTune().toStdString() };
    if (auto p = drumOut->parameter(tuneKey); p) {
        p->get().setValue(0.75f);
    }
    deviceServiceOut.setDevice(0, drumOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto drumIn = deviceServiceIn->device(0);
    QVERIFY(drumIn);
    QCOMPARE(drumIn->typeId(), DrumSynthV2Device::typeIdString());
    const auto tune = drumIn->parameter(tuneKey);
    QVERIFY(tune.has_value());
    QCOMPARE(tune->get().value(), 0.75f);
}

void XmlSerializationTest::test_toXmlFromXml_fmDrumsDevice_shouldComeBackAsFmDrums()
{
    // Not pre-created on the way back in, so this also proves the factory knows the type
    DeviceFactory::init();

    const auto drumName = "Noteahead Internal Device 1";
    const auto snare = static_cast<int>(DrumSynthV2::VoiceIndex::Snare);

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto drumOut = std::make_shared<FmDrumsDevice>(drumName);
    drumOut->updateVoiceParameter(snare, Constants::NahdXml::xmlKeyOperatorRatio(2).toStdString(), 0.61f);
    drumOut->updateVoiceParameter(snare, Constants::NahdXml::xmlKeyNoiseFilterMode().toStdString(), 2.0f);
    const auto reverbOut = std::make_shared<Reverb>();
    drumOut->voiceEffectRack(snare).setEffect(0, reverbOut);
    deviceServiceOut.setDevice(0, drumOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto drumIn = std::dynamic_pointer_cast<FmDrumsDevice>(deviceServiceIn->device(0));
    QVERIFY(drumIn);
    QCOMPARE(drumIn->voiceParameterValue(snare, Constants::NahdXml::xmlKeyOperatorRatio(2).toStdString()), 0.61f);
    QCOMPARE(drumIn->voiceParameterValue(snare, Constants::NahdXml::xmlKeyNoiseFilterMode().toStdString()), 2.0f);
    const auto effect = drumIn->voiceEffectRack(snare).effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->id(), reverbOut->id());
}

void XmlSerializationTest::test_toXmlFromXml_drumSynth808Device_shouldComeBackAsDrumSynth808()
{
    // Not pre-created on the way back in, so this also proves the factory knows the type
    DeviceFactory::init();

    const auto drumName = "Noteahead Internal Device 1";
    const auto snare = static_cast<int>(DrumSynthV2::VoiceIndex::Snare);
    const auto lowTom = static_cast<int>(DrumSynthV2::VoiceIndex::LowTom);

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto drumOut = std::make_shared<DrumSynth808Device>(drumName);
    drumOut->updateVoiceParameter(snare, Constants::NahdXml::xmlKeySnappy().toStdString(), 0.8f);
    drumOut->updateVoiceParameter(lowTom, Constants::NahdXml::xmlKeyVoiceSwitch().toStdString(), 1.0f);
    deviceServiceOut.setDevice(0, drumOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto drumIn = std::dynamic_pointer_cast<DrumSynth808Device>(deviceServiceIn->device(0));
    QVERIFY(drumIn);
    QCOMPARE(drumIn->voiceParameterValue(snare, Constants::NahdXml::xmlKeySnappy().toStdString()), 0.8f);
    QCOMPARE(drumIn->voiceParameterValue(lowTom, Constants::NahdXml::xmlKeyVoiceSwitch().toStdString()), 1.0f);
}

void XmlSerializationTest::test_toXmlFromXml_drumSynth909Device_shouldComeBackAsDrumSynth909()
{
    // Not pre-created on the way back in, so this also proves the factory knows the type
    DeviceFactory::init();

    const auto drumName = "Noteahead Internal Device 1";
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    const auto snare = static_cast<int>(DrumSynthV2::VoiceIndex::Snare);
    const auto openHat = static_cast<int>(DrumSynthV2::VoiceIndex::OpenHiHat);

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto drumOut = std::make_shared<DrumSynth909Device>(drumName);
    drumOut->updateVoiceParameter(kick, Constants::NahdXml::xmlKeyEnhancedDecay().toStdString(), 0.0f);
    drumOut->updateVoiceParameter(snare, Constants::NahdXml::xmlKeySnappy().toStdString(), 0.8f);
    drumOut->updateVoiceParameter(openHat, Constants::NahdXml::xmlKeyTune().toStdString(), 0.3f);
    deviceServiceOut.setDevice(0, drumOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto drumIn = std::dynamic_pointer_cast<DrumSynth909Device>(deviceServiceIn->device(0));
    QVERIFY(drumIn);
    QCOMPARE(drumIn->voiceParameterValue(kick, Constants::NahdXml::xmlKeyEnhancedDecay().toStdString()), 0.0f);
    QCOMPARE(drumIn->voiceParameterValue(snare, Constants::NahdXml::xmlKeySnappy().toStdString()), 0.8f);
    QCOMPARE(drumIn->voiceParameterValue(openHat, Constants::NahdXml::xmlKeyTune().toStdString()), 0.3f);
}

void XmlSerializationTest::test_toXmlFromXml_juSynthDevice_shouldComeBackAsJuSynth()
{
    // Not pre-created on the way back in, so this also proves the factory knows the type
    DeviceFactory::init();

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<JuSynthDevice>("Noteahead Internal Device 1");
    synthOut->setChorusMode(JunoChorus::Mode::II);
    synthOut->setPwmSource(JuSynthDevice::PwmSource::Lfo);
    synthOut->setPulseWidth(0.6f);
    synthOut->setLpfResonance(0.7f);
    deviceServiceOut.setDevice(0, synthOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto synthIn = std::dynamic_pointer_cast<JuSynthDevice>(deviceServiceIn->device(0));
    QVERIFY(synthIn);
    QCOMPARE(synthIn->chorusMode(), JunoChorus::Mode::II);
    QCOMPARE(synthIn->pwmSource(), JuSynthDevice::PwmSource::Lfo);
    QVERIFY(std::abs(synthIn->pulseWidth() - 0.6f) < 0.001f);
    QVERIFY(std::abs(synthIn->lpfResonance() - 0.7f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_lfoDevice_shouldComeBackWithItsTargets()
{
    // Not pre-created on the way back in, so this also proves the factory knows the type
    DeviceFactory::init();

    const auto lfoName = "Noteahead Internal Device 1";
    const ParameterAutomation::Target target { ParameterAutomation::Target::Owner::Device, "some-synth", Constants::NahdXml::xmlKeyLpfCutoff().toStdString() };

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto lfoOut = std::make_shared<LfoDevice>(lfoName);
    lfoOut->setTarget(2, target);
    lfoOut->updateLfoParameter(2, Constants::NahdXml::xmlKeyRateDivider(), 8.0f);
    deviceServiceOut.setDevice(0, lfoOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto lfoIn = std::dynamic_pointer_cast<LfoDevice>(deviceServiceIn->device(0));
    QVERIFY(lfoIn);
    QCOMPARE(lfoIn->target(2), target);
    QCOMPARE(lfoIn->lfoParameterValue(2, Constants::NahdXml::xmlKeyRateDivider()), 8.0f);
}

void XmlSerializationTest::test_toXmlFromXml_xyPadDevice_shouldComeBackWithItsTargets()
{
    // Not pre-created on the way back in, so this also proves the factory knows the type
    DeviceFactory::init();

    const auto padName = "Noteahead Internal Device 1";
    const ParameterAutomation::Target target { ParameterAutomation::Target::Owner::Effect, "some-delay", Constants::NahdXml::xmlKeyFeedback().toStdString() };

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto padOut = std::make_shared<XyPadDevice>(padName);
    padOut->setTarget(3, XyPadDevice::Axis::Y, target);
    padOut->updatePadParameter(3, Constants::NahdXml::xmlKeyReturnTime(), 0.0f);
    deviceServiceOut.setDevice(0, padOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto padIn = std::dynamic_pointer_cast<XyPadDevice>(deviceServiceIn->device(0));
    QVERIFY(padIn);
    QCOMPARE(padIn->target(3, XyPadDevice::Axis::Y), target);
    QVERIFY(padIn->target(3, XyPadDevice::Axis::X).ownerId.empty());
    QCOMPARE(padIn->padParameterValue(3, Constants::NahdXml::xmlKeyReturnTime()), 0.0f);
}

void XmlSerializationTest::test_toXmlFromXml_performancePanel_shouldComeBackInOrder()
{
    PerformancePanelModel panelOut;
    panelOut.addElement(Constants::PanelElementType::xyPad(), "second-pad");
    panelOut.addElement(Constants::PanelElementType::xyPad(), "first-pad");
    panelOut.addElement(Constants::PanelElementType::magicMaster(), "master-effect");
    // A type a later version added: kept, so that saving here does not drop it
    panelOut.addElement("somethingNew", "some-effect");

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::performancePanelSerializationRequested, &panelOut, &PerformancePanelModel::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    PerformancePanelModel panelIn;
    panelIn.addElement(Constants::PanelElementType::xyPad(), "left-over-from-the-last-project");
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::performancePanelDeserializationRequested, &panelIn, &PerformancePanelModel::deserializeFromXml);
    connect(&editorServiceIn, &EditorService::aboutToChangeSong, &panelIn, &PerformancePanelModel::clear);
    editorServiceIn.fromXml(xml);

    QCOMPARE(panelIn.elements(), panelOut.elements());
}

void XmlSerializationTest::test_toXmlFromXml_timeSpent_shouldRoundTrip()
{
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceOut.song()->setTimeSpentSeconds(43210);
    const auto xml = editorServiceOut.toXml();

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);
    QCOMPARE(editorServiceIn.song()->timeSpentSeconds(), size_t { 43210 });
}

void XmlSerializationTest::test_toXml_timeSpent_zero_shouldWriteNothing()
{
    // A project that never ran the timer is saved as before, and one saved before loads at zero
    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    const auto xml = editorServiceOut.toXml();
    QVERIFY(!xml.contains(Constants::NahdXml::xmlKeyTimeSpent()));

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.song()->setTimeSpentSeconds(99);
    editorServiceIn.fromXml(xml);
    QCOMPARE(editorServiceIn.song()->timeSpentSeconds(), size_t { 0 });
}

void XmlSerializationTest::test_toXml_performancePanel_empty_shouldWriteNothing()
{
    PerformancePanelModel panel;
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::performancePanelSerializationRequested, &panel, &PerformancePanelModel::serializeToXml);

    QVERIFY(!editorService.toXml().contains(Constants::NahdXml::xmlKeyPerformancePanel()));
}

void XmlSerializationTest::test_toXmlFromXml_samplerDevice_relativePath_shouldLoadCorrectly()
{
    const std::string projectPath = "/tmp/noteahead_test";
    const std::string relativePath = "samples/kick.wav";
    const std::string absolutePath = QDir(QString::fromStdString(projectPath)).absoluteFilePath(QString::fromStdString(relativePath)).toStdString();
    const auto samplerName = "Noteahead Internal Device 1";

    const auto engine = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engine, std::make_shared<DataService>() };
    deviceServiceOut.setProjectPath(projectPath);

    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    samplerOut->setEmbedWaveData(false);
    samplerOut->loadSample(60, absolutePath);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    deviceServiceIn->setProjectPath(projectPath);

    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn->setDevice(0, samplerIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(samplerIn->absoluteFilePath(60), absolutePath);
}

void XmlSerializationTest::test_toXmlFromXml_samplerDevice_unembedding_shouldNotLoseTheSample()
{
    // Turning "Embed wave data" off on a project whose samples only ever existed inside it. The
    // pads point at nahd:// paths, which resolve through the temporary directory the data was
    // extracted into and nowhere else, so saving without embedding has to put the audio somewhere
    // real -- otherwise the project is written referring to files that stop existing when the
    // application does.
    const std::string projectPath { "/tmp/noteahead_unembed_test" };
    const std::string absolutePath { QDir(QString::fromStdString(projectPath)).absoluteFilePath("samples/kick.wav").toStdString() };
    QDir().mkpath(QFileInfo(QString::fromStdString(absolutePath)).absolutePath());
    QFile source { QString::fromStdString(absolutePath) };
    QVERIFY(source.open(QIODevice::WriteOnly));
    source.write("dummy-wav-data");
    source.close();

    const auto samplerName = "Noteahead Internal Device 1";
    const auto engine = std::make_shared<AudioEngine>();
    const auto dataService = std::make_shared<DataService>();
    DeviceService deviceServiceOut { engine, dataService };
    deviceServiceOut.setProjectPath(projectPath);
    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    samplerOut->loadSample(60, absolutePath);
    samplerOut->setEmbedWaveData(true);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), dataService };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    connect(&editorServiceOut, &EditorService::dataSerializationRequested, [&deviceServiceOut, dataService](ProjectWriter & writer) {
        dataService->serializeDataToXml(writer, deviceServiceOut.getFilesToEmbed());
    });
    const auto xml = editorServiceOut.toXml();

    // The original is gone: all that is left of the sample is what the project carries.
    QFile::remove(QString::fromStdString(absolutePath));

    const auto engine2 = std::make_shared<AudioEngine>();
    const auto dataService2 = std::make_shared<DataService>();
    DeviceService deviceServiceIn { engine2, dataService2 };
    deviceServiceIn.setProjectPath(projectPath);
    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn.setDevice(0, samplerIn);
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), dataService2 };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    connect(&editorServiceIn, &EditorService::devicesSerializationRequested, &deviceServiceIn, &DeviceService::serializeToXml);
    connect(&editorServiceIn, &EditorService::dataSerializationRequested, [&deviceServiceIn, dataService2](ProjectWriter & writer) {
        dataService2->serializeDataToXml(writer, deviceServiceIn.getFilesToEmbed());
    });
    editorServiceIn.fromXml(xml);
    QVERIFY(samplerIn->sample(60));

    // The user unticks embedding and saves.
    samplerIn->setEmbedWaveData(false);
    const auto xml2 = editorServiceIn.toXml();

    // Whatever the project now says about that pad has to still be there next time it is opened.
    QVERIFY2(!xml2.contains(Constants::NahdXml::embeddedDataPathPrefix()),
             "the project still points into the extracted data it no longer carries");
    const auto written = samplerIn->absoluteFilePath(60);
    QVERIFY2(QFile::exists(QString::fromStdString(written)),
             qPrintable(QString { "the pad points at %1, which does not exist" }.arg(QString::fromStdString(written))));

    QFile::remove(QString::fromStdString(written));
    QDir { QString::fromStdString(projectPath) }.removeRecursively();
}

void XmlSerializationTest::test_toXmlFromXml_samplerDevice_saveAs_shouldPreserveEmbeddedData()
{
    const std::string projectPath { "/tmp/noteahead_test" };
    const std::string relativePath { "samples/kick.wav" };
    const std::string absolutePath { QDir(QString::fromStdString(projectPath)).absoluteFilePath(QString::fromStdString(relativePath)).toStdString() };

    // Create the dummy directory and file on disk so serializeDataToXml can open it
    QDir().mkpath(QFileInfo(QString::fromStdString(absolutePath)).absolutePath());
    QFile dummyFile { QString::fromStdString(absolutePath) };
    QVERIFY(dummyFile.open(QIODevice::WriteOnly));
    dummyFile.write("dummy-wav-data");
    dummyFile.close();

    const auto samplerName = "Noteahead Internal Device 1";

    const auto engine = std::make_shared<AudioEngine>();
    const auto dataService = std::make_shared<DataService>();
    DeviceService deviceServiceOut { engine, dataService };
    deviceServiceOut.setProjectPath(projectPath);

    const auto samplerOut = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    samplerOut->loadSample(60, absolutePath);
    samplerOut->setEmbedWaveData(true);
    deviceServiceOut.setDevice(0, samplerOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), dataService };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    connect(&editorServiceOut, &EditorService::dataSerializationRequested, [&deviceServiceOut, dataService](ProjectWriter & writer) {
        const auto files = deviceServiceOut.getFilesToEmbed();
        dataService->serializeDataToXml(writer, files);
    });

    const auto xml = editorServiceOut.toXml();

    // Now load it in a new setup
    const auto engine2 = std::make_shared<AudioEngine>();
    const auto dataService2 = std::make_shared<DataService>();
    DeviceService deviceServiceIn { engine2, dataService2 };
    deviceServiceIn.setProjectPath(projectPath);

    const auto samplerIn = std::make_shared<SamplerDevice>(samplerName, std::make_unique<MockAudioFileReader>());
    deviceServiceIn.setDevice(0, samplerIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), dataService2 };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    connect(&editorServiceIn, &EditorService::devicesSerializationRequested, &deviceServiceIn, &DeviceService::serializeToXml);
    connect(&editorServiceIn, &EditorService::dataSerializationRequested, [&deviceServiceIn, dataService2](ProjectWriter & writer) {
        const auto files = deviceServiceIn.getFilesToEmbed();
        dataService2->serializeDataToXml(writer, files);
    });

    editorServiceIn.fromXml(xml);

    // Verify it is loaded and its path in memory is absolute (our fix!)
    QVERIFY(samplerIn->sample(60));
    const auto expectedMemoryPath = samplerIn->sample(60)->filePath;
    // It should start with nahd:// because it was deserialized as embedded
    QVERIFY(QString::fromStdString(expectedMemoryPath).startsWith(Constants::NahdXml::embeddedDataPathPrefix()));

    // Now simulate "Save As" by changing project path to a new location
    const std::string newProjectPath { "/tmp/noteahead_test_new" };
    deviceServiceIn.setProjectPath(newProjectPath);

    // Serialize again! If the bug exists, this will fail or serialize empty data
    // because absoluteFilePath(60) would be resolved relative to the new path and point to a non-existent file
    const auto xml2 = editorServiceIn.toXml();

    // Verify the second XML has the embedded data block
    QVERIFY(xml2.contains("<Data"));
    QVERIFY(xml2.contains("nahd://kick.flac"));

    // Cleanup
    QFile::remove(QString::fromStdString(absolutePath));
    QDir().rmdir(QFileInfo(QString::fromStdString(absolutePath)).absolutePath());
}

void XmlSerializationTest::test_toXml_whileAutomated_shouldSaveAuthoredValues()
{
    // Saving while a song plays is a normal thing to do -- it sounds good, so it gets saved. What
    // the automation happens to be doing at that moment is not part of the patch and must not end
    // up in the file.
    const auto deviceName = "Noteahead Internal Device 1";

    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<SynthDevice>(deviceName);
    synthOut->setLpfCutoff(0.3f);
    synthOut->setVco1Roundness(0.8f);
    synthOut->setVco2Roundness(0.2f);
    synthOut->setPan(0.25f);
    deviceServiceOut.setDevice(0, synthOut);

    const auto kickHpfKey = DrumSynth::voiceId(static_cast<int>(DrumSynth::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyHpfCutoff().toStdString();
    const auto drumOut = std::make_shared<DrumSynthDevice>("Noteahead Internal Device 2");
    drumOut->updateVoiceParameter(0, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), 0.25f);
    deviceServiceOut.setDevice(1, drumOut);

    // Automation runs over all of them
    synthOut->processMidiCc(74, 127, 0); // Cutoff
    synthOut->processMidiCc(10, 127, 0); // Pan
    drumOut->processMidiCc(16, 127, 0); // Kick HPF
    QCOMPARE(synthOut->lpfCutoff(), 1.0f);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto synthIn = std::make_shared<SynthDevice>(deviceName);
    deviceServiceIn->setDevice(0, synthIn);
    const auto drumIn = std::make_shared<DrumSynthDevice>("Noteahead Internal Device 2");
    deviceServiceIn->setDevice(1, drumIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(synthIn->lpfCutoff(), 0.3f);
    QCOMPARE(synthIn->vco1Roundness(), 0.8f);
    QCOMPARE(synthIn->vco2Roundness(), 0.2f);
    QCOMPARE(synthIn->pan(), 0.25f);
    QCOMPARE(drumIn->parameter(kickHpfKey)->get().value(), 0.25f);
}

void XmlSerializationTest::test_fromXml_synthDevice_withoutLfoEngagement_shouldEngageImmediately()
{
    // A project saved before the LFO delay and fade existed names neither key, and must sound
    // exactly as it did: the LFO engages on the note, at full depth.
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<SynthDevice>("Test Synth");
    synthOut->setLfoDelay(0.45f);
    synthOut->setLfoFade(0.55f);
    synthOut->setLfo2Delay(0.35f);
    synthOut->setLfo2Fade(0.65f);
    deviceServiceOut.setDevice(0, synthOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    auto xml = editorServiceOut.toXml();
    // Renaming the keys is how the older file is simulated: a name the device does not know is
    // skipped, which is exactly what happens when the attribute is simply absent.
    for (const auto & key : { Constants::NahdXml::xmlKeyLfoDelay(), Constants::NahdXml::xmlKeyLfoFade(),
                              Constants::NahdXml::xmlKeyLfo2Delay(), Constants::NahdXml::xmlKeyLfo2Fade() }) {
        const auto attribute = QString { "\"%1\"" }.arg(key);
        QVERIFY2(xml.contains(attribute), qPrintable(key));
        xml.replace(attribute, QString { "\"unknown%1\"" }.arg(key));
    }

    const auto engineIn = std::make_shared<AudioEngine>();
    const auto deviceServiceIn = std::make_shared<DeviceService>(engineIn, std::make_shared<DataService>());
    const auto synthIn = std::make_shared<SynthDevice>("Test Synth");
    deviceServiceIn->setDevice(0, synthIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(synthIn->lfoDelay(), 0.0f);
    QCOMPARE(synthIn->lfoFade(), 0.0f);
    QCOMPARE(synthIn->lfo2Delay(), 0.0f);
    QCOMPARE(synthIn->lfo2Fade(), 0.0f);
}

void XmlSerializationTest::test_toXmlFromXml_synthDevice_shouldPreserveValuesAndDiscreteFlags()
{
    const auto synthName = "Noteahead Internal Device 1";

    const auto engine = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engine, std::make_shared<DataService>() };
    const auto synthOut = std::make_shared<SynthDevice>(synthName);
    synthOut->setVco1Waveform(PolyBlepOscillator::Waveform::Saw);
    synthOut->setVco1Octave(1);
    synthOut->setMixVco2(0.75f);
    synthOut->setLpfCutoff(0.3f);
    synthOut->setAmpAttack(0.2f);
    synthOut->setAmpVelocitySensitivity(0.7f);
    synthOut->setAmpCurve(0.65f);
    synthOut->setModCurve(0.35f);
    synthOut->setEnvLink(true);
    synthOut->setMultiType(MultiEngine::Type::Decim);
    synthOut->setMultiShape(0.42f);
    synthOut->setMultiLevel(0.88f);
    synthOut->setMultiKeyTrack(0.5f);
    synthOut->setPan(0.12f);
    synthOut->setDelayType(Delay::Type::PingPong);
    synthOut->setDelaySync(true);
    synthOut->setDelaySyncDivision(0.25f);
    synthOut->setFeedbackLpf(0.6f);
    synthOut->setFeedbackHpf(0.2f);
    synthOut->setLfoWaveform(Lfo::Waveform::Saw);
    synthOut->setLfoMode(Lfo::Mode::OneShot);
    synthOut->setLfoRate(0.4f);
    synthOut->setLfoInt(0.6f);
    // The per-oscillator targets are the highest ordinals, so they are what proves the parameter
    // range is wide enough to store every destination the UI offers.
    synthOut->setLfoTarget(SynthDevice::LfoTarget::Pitch2);
    synthOut->setLfoDelay(0.45f);
    synthOut->setLfoFade(0.55f);
    synthOut->setLfo2Waveform(Lfo::Waveform::Square);
    synthOut->setLfo2Mode(Lfo::Mode::OneShot);
    synthOut->setLfo2Rate(0.3f);
    synthOut->setLfo2Int(0.7f);
    synthOut->setLfo2Target(SynthDevice::LfoTarget::Pitch3);
    synthOut->setLfo2Delay(0.35f);
    synthOut->setLfo2Fade(0.65f);
    deviceServiceOut.setDevice(0, synthOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto deviceServiceIn = std::make_shared<DeviceService>(std::make_shared<AudioEngine>(), std::make_shared<DataService>());
    const auto synthIn = std::make_shared<SynthDevice>(synthName);
    deviceServiceIn->setDevice(0, synthIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, deviceServiceIn.get(), &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(synthIn->id(), 0ull);
    QCOMPARE(synthIn->vco1Waveform(), PolyBlepOscillator::Waveform::Saw);
    QCOMPARE(synthIn->vco1Octave(), 1);
    QCOMPARE(synthIn->mixVco2(), 0.75f);
    QCOMPARE(synthIn->lpfCutoff(), 0.3f);
    QCOMPARE(synthIn->ampAttack(), 0.2f);
    QCOMPARE(synthIn->ampVelocitySensitivity(), 0.7f);
    QCOMPARE(synthIn->ampCurve(), 0.65f);
    QCOMPARE(synthIn->modCurve(), 0.65f);
    QCOMPARE(synthIn->envLink(), true);
    QCOMPARE(synthIn->multiType(), MultiEngine::Type::Decim);
    QCOMPARE(synthIn->multiShape(), 0.42f);
    QCOMPARE(synthIn->multiLevel(), 0.88f);
    QCOMPARE(synthIn->multiKeyTrack(), 0.5f);
    QCOMPARE(synthIn->pan(), 0.12f);
    QCOMPARE(synthIn->delayType(), Delay::Type::PingPong);
    QCOMPARE(synthIn->delaySync(), true);
    QCOMPARE(synthIn->delaySyncDivision(), 0.25f);
    QCOMPARE(synthIn->delayFeedbackLpf(), 0.6f);
    QCOMPARE(synthIn->delayFeedbackHpf(), 0.2f);
    QCOMPARE(synthIn->lfoWaveform(), Lfo::Waveform::Saw);
    QCOMPARE(synthIn->lfoMode(), Lfo::Mode::OneShot);
    QCOMPARE(synthIn->lfoRate(), 0.4f);
    QCOMPARE(synthIn->lfoTarget(), SynthDevice::LfoTarget::Pitch2);
    QCOMPARE(synthIn->lfoDelay(), 0.45f);
    QCOMPARE(synthIn->lfoFade(), 0.55f);
    QCOMPARE(synthIn->lfo2Waveform(), Lfo::Waveform::Square);
    QCOMPARE(synthIn->lfo2Mode(), Lfo::Mode::OneShot);
    QCOMPARE(synthIn->lfo2Rate(), 0.3f);
    QCOMPARE(synthIn->lfo2Target(), SynthDevice::LfoTarget::Pitch3);
    QCOMPARE(synthIn->lfo2Delay(), 0.35f);
    QCOMPARE(synthIn->lfo2Fade(), 0.65f);

    // Verify discrete flags
    const auto vco1Wave = synthIn->parameter(Constants::NahdXml::xmlKeyVco1Waveform().toStdString());
    QVERIFY(vco1Wave.has_value());
    QVERIFY(vco1Wave->get().isDiscrete());

    const auto vco1Octave = synthIn->parameter(Constants::NahdXml::xmlKeyVco1Octave().toStdString());
    QVERIFY(vco1Octave.has_value());
    QVERIFY(vco1Octave->get().isDiscrete());

    const auto lpfCutoff = synthIn->parameter(Constants::NahdXml::xmlKeyLpfCutoff().toStdString());
    QVERIFY(lpfCutoff.has_value());
    QVERIFY(!lpfCutoff->get().isDiscrete());

    const auto multiShape = synthIn->parameter(Constants::NahdXml::xmlKeyMultiShape().toStdString());
    QVERIFY(multiShape.has_value());
    QVERIFY(!multiShape->get().isDiscrete());

    const auto lfoWaveform = synthIn->parameter(Constants::NahdXml::xmlKeyLfoWaveform().toStdString());
    QVERIFY(lfoWaveform.has_value());
    QVERIFY(lfoWaveform->get().isDiscrete());

    const auto lfoMode = synthIn->parameter(Constants::NahdXml::xmlKeyLfoMode().toStdString());
    QVERIFY(lfoMode.has_value());
    QVERIFY(lfoMode->get().isDiscrete());

    const auto lfoRate = synthIn->parameter(Constants::NahdXml::xmlKeyLfoRate().toStdString());
    QVERIFY(lfoRate.has_value());
    QVERIFY(!lfoRate->get().isDiscrete());

    const auto lfoIntensity = synthIn->parameter(Constants::NahdXml::xmlKeyLfoIntensity().toStdString());
    QVERIFY(lfoIntensity.has_value());
    QCOMPARE(lfoIntensity->get().value(), 0.6f);
    QVERIFY(!lfoIntensity->get().isDiscrete());

    const auto lfoTarget = synthIn->parameter(Constants::NahdXml::xmlKeyLfoTarget().toStdString());
    QVERIFY(lfoTarget.has_value());
    QVERIFY(lfoTarget->get().isDiscrete());

    const auto lfo2Waveform = synthIn->parameter(Constants::NahdXml::xmlKeyLfo2Waveform().toStdString());
    QVERIFY(lfo2Waveform.has_value());
    QVERIFY(lfo2Waveform->get().isDiscrete());

    const auto lfo2Mode = synthIn->parameter(Constants::NahdXml::xmlKeyLfo2Mode().toStdString());
    QVERIFY(lfo2Mode.has_value());
    QVERIFY(lfo2Mode->get().isDiscrete());

    const auto lfo2Rate = synthIn->parameter(Constants::NahdXml::xmlKeyLfo2Rate().toStdString());
    QVERIFY(lfo2Rate.has_value());
    QVERIFY(!lfo2Rate->get().isDiscrete());

    const auto lfo2Intensity = synthIn->parameter(Constants::NahdXml::xmlKeyLfo2Intensity().toStdString());
    QVERIFY(lfo2Intensity.has_value());
    QCOMPARE(lfo2Intensity->get().value(), 0.7f);
    QVERIFY(!lfo2Intensity->get().isDiscrete());

    const auto lfo2Target = synthIn->parameter(Constants::NahdXml::xmlKeyLfo2Target().toStdString());
    QVERIFY(lfo2Target.has_value());
    QVERIFY(lfo2Target->get().isDiscrete());
}

void XmlSerializationTest::test_toXmlFromXml_masterSendEffects_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    // Add a reverb effect to slot 0 of master send rack
    auto reverb = std::make_shared<Reverb>();
    reverb->setDecay(0.75f); // internal value
    reverb->setLpfCutoff(0.72f);
    reverb->setHpfCutoff(0.28f);
    deviceServiceOut.sendEffectRack().setEffect(0, reverb);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Reverb::typeIdString());
    auto restoredReverb = std::dynamic_pointer_cast<Reverb>(effect);
    QVERIFY(restoredReverb);
    QCOMPARE(restoredReverb->decay(), 0.75f);
    QCOMPARE(restoredReverb->lpfCutoff(), 0.72f);
    QCOMPARE(restoredReverb->hpfCutoff(), 0.28f);
    QCOMPARE(restoredReverb->id(), reverb->id());
}

void XmlSerializationTest::test_toXmlFromXml_sendChains_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    // A reverb on send bus 0, with an EQ after it -- the case the chains exist for.
    auto reverb = std::make_shared<Reverb>();
    reverb->setDecay(0.75f);
    deviceServiceOut.sendEffectRack().setEffect(0, reverb);
    auto chorus = std::make_shared<Chorus>();
    chorus->setWidth(0.42f);
    deviceServiceOut.sendChainRack(0).setEffect(1, chorus);
    // A second bus, to prove the chains are kept apart rather than pooled.
    auto tail = std::make_shared<Reverb>();
    tail->setDecay(0.33f);
    deviceServiceOut.sendChainRack(2).setEffect(0, tail);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QVERIFY(deviceServiceIn.sendEffectRack().effect(0));

    // The slot within the chain is kept, not just the order.
    const auto restoredChorus = std::dynamic_pointer_cast<Chorus>(deviceServiceIn.sendChainRack(0).effect(1));
    QVERIFY(restoredChorus);
    QCOMPARE(restoredChorus->width(), 0.42f);
    QCOMPARE(restoredChorus->id(), chorus->id());
    QVERIFY(!deviceServiceIn.sendChainRack(0).effect(0));

    const auto restoredTail = std::dynamic_pointer_cast<Reverb>(deviceServiceIn.sendChainRack(2).effect(0));
    QVERIFY(restoredTail);
    QCOMPARE(restoredTail->decay(), 0.33f);

    QVERIFY(!deviceServiceIn.sendChainRack(1).hasEffects());
}

void XmlSerializationTest::test_toXmlFromXml_sendChains_none_shouldNotBeWritten()
{
    // A song with no chains has to serialize to the file it would have before chains existed, so
    // that saving an old project does not rewrite it.
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };
    deviceServiceOut.sendEffectRack().setEffect(0, std::make_shared<Reverb>());

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    QVERIFY(!editorServiceOut.toXml().contains(Constants::NahdXml::xmlKeySendChains()));

    // And the moment one is filled, it is.
    deviceServiceOut.sendChainRack(0).setEffect(0, std::make_shared<Chorus>());
    QVERIFY(editorServiceOut.toXml().contains(Constants::NahdXml::xmlKeySendChains()));
}

void XmlSerializationTest::test_toXmlFromXml_sendChains_legacyProjectWithoutThem_shouldLoadWithEmptyChains()
{
    // Loading a project that predates the chains must leave them empty -- including when something
    // with chains was open beforehand, which is what makes this more than the round-trip above.
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };
    deviceServiceOut.sendEffectRack().setEffect(0, std::make_shared<Reverb>());

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto chainlessXml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    deviceServiceIn.sendChainRack(0).setEffect(0, std::make_shared<Chorus>());
    deviceServiceIn.sendChainRack(0).setEnabled(false);

    editorServiceIn.fromXml(chainlessXml);

    QVERIFY(!deviceServiceIn.sendChainRack(0).hasEffects());
    QVERIFY(deviceServiceIn.sendChainRack(0).enabled());
}

void XmlSerializationTest::test_toXmlFromXml_chorusEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    // Add a chorus effect to slot 0 of master send rack
    auto chorus = std::make_shared<Chorus>();
    chorus->setRate(0.5f);
    chorus->setDepth(0.6f);
    chorus->setDelay(0.4f);
    chorus->setMix(0.7f);
    chorus->setWidth(0.8f);
    chorus->setLpfCutoff(0.9f);
    chorus->setHpfCutoff(0.1f);
    deviceServiceOut.sendEffectRack().setEffect(0, chorus);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Chorus::typeIdString());
    auto restoredChorus = std::dynamic_pointer_cast<Chorus>(effect);
    QVERIFY(restoredChorus);
    QCOMPARE(restoredChorus->rate(), 0.5f);
    QCOMPARE(restoredChorus->depth(), 0.6f);
    QCOMPARE(restoredChorus->delay(), 0.4f);
    QCOMPARE(restoredChorus->mix(), 0.7f);
    QCOMPARE(restoredChorus->width(), 0.8f);
    QCOMPARE(restoredChorus->lpfCutoff(), 0.9f);
    QCOMPARE(restoredChorus->hpfCutoff(), 0.1f);
}

void XmlSerializationTest::test_toXmlFromXml_endlessReverbEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto endless = std::make_shared<EndlessReverb>();
    if (auto p = endless->parameter(Constants::NahdXml::xmlKeySize().toStdString()); p) {
        p->get().setValue(0.8f);
    }
    if (auto p = endless->parameter(Constants::NahdXml::xmlKeyFreeze().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, endless);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), EndlessReverb::typeIdString());
    const auto restored = std::dynamic_pointer_cast<EndlessReverb>(effect);
    QVERIFY(restored);
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeySize().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.8f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyFreeze().toStdString()); p) {
        QCOMPARE(p->get().value(), 1.0f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_vintagePassiveEqEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto eq = std::make_shared<VintagePassiveEq>();
    const auto setParam = [&eq](const QString & key, float value) {
        if (auto p = eq->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    setParam(Constants::NahdXml::xmlKeyLowFreq(), 3.0f); // 100 Hz
    setParam(Constants::NahdXml::xmlKeyLowBoost(), 0.6f);
    setParam(Constants::NahdXml::xmlKeyLowAtten(), 0.3f);
    setParam(Constants::NahdXml::xmlKeyHighBoostFreq(), 4.0f); // 10 kHz
    setParam(Constants::NahdXml::xmlKeyHighBoost(), 0.7f);
    setParam(Constants::NahdXml::xmlKeyBandwidth(), 0.4f);
    setParam(Constants::NahdXml::xmlKeyHighAttenFreq(), 2.0f); // 20 kHz
    setParam(Constants::NahdXml::xmlKeyHighAtten(), 0.5f);
    deviceServiceOut.sendEffectRack().setEffect(0, eq);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), VintagePassiveEq::typeIdString());
    const auto restored = std::dynamic_pointer_cast<VintagePassiveEq>(effect);
    QVERIFY(restored);
    const auto valueOf = [&restored](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyLowFreq()), 3.0f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyLowBoost()), 0.6f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyLowAtten()), 0.3f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyHighBoostFreq()), 4.0f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyHighBoost()), 0.7f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyBandwidth()), 0.4f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyHighAttenFreq()), 2.0f);
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyHighAtten()), 0.5f);
}

void XmlSerializationTest::test_toXmlFromXml_simpleEqEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto eq = std::make_shared<SimpleEq>();
    if (auto p = eq->parameter(Constants::NahdXml::xmlKeyAmount().toStdString()); p) {
        p->get().setValue(0.65f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, eq);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), SimpleEq::typeIdString());
    const auto restored = std::dynamic_pointer_cast<SimpleEq>(effect);
    QVERIFY(restored);
    if (const auto p = restored->parameter(Constants::NahdXml::xmlKeyAmount().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.65f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_airBandEqEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto eq = std::make_shared<AirBandEq>();
    const auto setParam = [&eq](const QString & key, float value) {
        if (auto p = eq->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    for (size_t i = 0; i < AirBandEq::BandCount; i++) {
        setParam(Constants::NahdXml::xmlKeyBandGain(i), 0.1f * static_cast<float>(i + 1));
    }
    setParam(Constants::NahdXml::xmlKeyAirFreq(), 4.0f); // 20 kHz
    setParam(Constants::NahdXml::xmlKeyAirGain(), 0.65f);
    setParam(Constants::NahdXml::xmlKeyGain(), 0.4f);
    deviceServiceOut.sendEffectRack().setEffect(0, eq);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), AirBandEq::typeIdString());
    const auto restored = std::dynamic_pointer_cast<AirBandEq>(effect);
    QVERIFY(restored);
    const auto valueOf = [&restored](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    for (size_t i = 0; i < AirBandEq::BandCount; i++) {
        QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyBandGain(i)) - 0.1f * static_cast<float>(i + 1)) < 0.001f);
    }
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyAirFreq()), 4.0f);
    QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyAirGain()) - 0.65f) < 0.001f);
    QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyGain()) - 0.4f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_eq32BandGraphicalEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto eq = std::make_shared<Eq32BandGraphical>();
    const auto setParam = [&eq](const QString & key, float value) {
        if (auto p = eq->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    const auto sliderValue = [](size_t band) { return static_cast<float>(band) / static_cast<float>(Eq32BandGraphical::BandCount - 1); };
    for (size_t i = 0; i < Eq32BandGraphical::BandCount; i++) {
        setParam(Constants::NahdXml::xmlKeyBandGain(i), sliderValue(i));
    }
    setParam(Constants::NahdXml::xmlKeyStereoMode(), 2.0f);
    setParam(Constants::NahdXml::xmlKeyGain(), 0.4f);
    deviceServiceOut.insertEffectRack().setEffect(0, eq);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Eq32BandGraphical>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Eq32BandGraphical::typeIdString());
    const auto valueOf = [&restored](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    for (size_t i = 0; i < Eq32BandGraphical::BandCount; i++) {
        QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyBandGain(i)) - sliderValue(i)) < 0.001f);
    }
    QCOMPARE(valueOf(Constants::NahdXml::xmlKeyStereoMode()), 2.0f);
    QVERIFY(std::abs(valueOf(Constants::NahdXml::xmlKeyGain()) - 0.4f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_eqAutoGain_shouldLoadCorrectly()
{
    const std::vector<std::shared_ptr<Effect>> eqs {
        std::make_shared<Eq8BandParametric>(),
        std::make_shared<Eq32BandGraphical>(),
        std::make_shared<AirBandEq>(),
        std::make_shared<VintagePassiveEq>(),
        std::make_shared<SimpleEq>()
    };
    const auto autoGainOf = [](const Effect & effect) {
        const auto p = effect.parameter(Constants::NahdXml::xmlKeyAutoGain().toStdString());
        return p ? std::optional<float> { p->get().value() } : std::nullopt;
    };

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };
    for (size_t i = 0; i < eqs.size(); i++) {
        // Off unless asked for, which is what a project from before the switch loads as
        QCOMPARE(autoGainOf(*eqs.at(i)), std::optional<float> { 0.0f });
        if (auto p = eqs.at(i)->parameter(Constants::NahdXml::xmlKeyAutoGain().toStdString()); p) {
            p->get().setValue(1.0f);
        }
        deviceServiceOut.insertEffectRack().setEffect(i, eqs.at(i));
    }

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    for (size_t i = 0; i < eqs.size(); i++) {
        const auto restored = deviceServiceIn.insertEffectRack().effect(i);
        QVERIFY(restored);
        QCOMPARE(restored->typeId(), eqs.at(i)->typeId());
        QCOMPARE(autoGainOf(*restored), std::optional<float> { 1.0f });
    }
}

void XmlSerializationTest::test_toXmlFromXml_phaseScopeEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto phaseScope = std::make_shared<PhaseScope>();
    const auto setParam = [&phaseScope](const QString & key, float value) {
        if (auto p = phaseScope->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    namespace C = Constants::NahdXml;
    setParam(C::xmlKeyGain(), 0.25f);
    setParam(C::xmlKeyInvertLeft(), 1.0f);
    setParam(C::xmlKeyChannelMode(), 3.0f);
    setParam(C::xmlKeyWidth(), 0.75f);
    setParam(C::xmlKeyMonoBass(), 1.0f);
    setParam(C::xmlKeyMonoBassFrequency(), 0.5f);
    setParam(C::xmlKeyDelayTime(), 0.123f);
    setParam(C::xmlKeyDcBlock(), 1.0f);
    setParam(C::xmlKeySideChainSourceDevice(), 2.0f);
    deviceServiceOut.insertEffectRack().setEffect(0, phaseScope);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<PhaseScope>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    const auto valueOf = [&restored](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -100.0f;
    };
    QVERIFY(std::abs(valueOf(C::xmlKeyGain()) - 0.25f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyInvertLeft()), 1.0f);
    QCOMPARE(valueOf(C::xmlKeyInvertRight()), 0.0f);
    QCOMPARE(valueOf(C::xmlKeyChannelMode()), 3.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyWidth()) - 0.75f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyMonoBass()), 1.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyMonoBassFrequency()) - 0.5f) < 0.005f);
    QVERIFY(std::abs(valueOf(C::xmlKeyDelayTime()) - 0.123f) < 0.0001f);
    QCOMPARE(valueOf(C::xmlKeyDcBlock()), 1.0f);
    QCOMPARE(restored->sidechainSourceDeviceIndex(), std::optional<size_t> { 2 });
}

void XmlSerializationTest::test_toXmlFromXml_dynamicEqEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto dynamicEq = std::make_shared<DynamicEq>();
    const auto setParam = [&dynamicEq](const QString & key, float value) {
        if (auto p = dynamicEq->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    namespace C = Constants::NahdXml;
    setParam(C::xmlKeyFilterType(), 2.0f);
    setParam(C::xmlKeyFrequency(), 0.7f);
    setParam(C::xmlKeyQ(), 0.3f);
    setParam(C::xmlKeyRange(), 0.75f);
    setParam(C::xmlKeyThreshold(), 0.5f);
    setParam(C::xmlKeyRatio(), 0.25f);
    setParam(C::xmlKeyKnee(), 0.5f);
    setParam(C::xmlKeyAttack(), 0.2f);
    setParam(C::xmlKeyRelease(), 0.8f);
    setParam(C::xmlKeyDetectorSource(), 1.0f);
    setParam(C::xmlKeyDetectorFilter(), 1.0f);
    setParam(C::xmlKeySideChainSourceDevice(), 3.0f);
    setParam(C::xmlKeySideChainLpf(), 0.4f);
    setParam(C::xmlKeyListen(), 1.0f);
    setParam(C::xmlKeyStereoMode(), 2.0f);
    setParam(C::xmlKeyGain(), 0.25f);
    deviceServiceOut.insertEffectRack().setEffect(0, dynamicEq);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<DynamicEq>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    const auto valueOf = [&restored](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -100.0f;
    };
    QCOMPARE(valueOf(C::xmlKeyFilterType()), 2.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyFrequency()) - 0.7f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyQ()) - 0.3f) < 0.001f);
    QVERIFY(std::abs(restored->rangeDb() - 12.0) < 0.01);
    QVERIFY(std::abs(valueOf(C::xmlKeyThreshold()) - 0.5f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyRatio()) - 0.25f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyKnee()) - 0.5f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyAttack()) - 0.2f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyRelease()) - 0.8f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyDetectorSource()), 1.0f);
    QCOMPARE(valueOf(C::xmlKeyDetectorFilter()), 1.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeySideChainLpf()) - 0.4f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyListen()), 1.0f);
    QCOMPARE(valueOf(C::xmlKeyStereoMode()), 2.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyGain()) - 0.25f) < 0.001f);
    QCOMPARE(restored->sidechainSourceDeviceIndex(), std::optional<size_t> { 3 });
}

void XmlSerializationTest::test_toXmlFromXml_resonanceTamerEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto tamer = std::make_shared<ResonanceTamer>();
    const auto setParam = [&tamer](const QString & key, float value) {
        if (auto p = tamer->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    namespace C = Constants::NahdXml;
    setParam(C::xmlKeyDepth(), 0.5f);
    setParam(C::xmlKeySelectivity(), 0.25f);
    setParam(C::xmlKeySharpness(), 0.7f);
    setParam(C::xmlKeyAttack(), 0.2f);
    setParam(C::xmlKeyRelease(), 0.8f);
    setParam(C::xmlKeyLowFreq(), 0.3f);
    setParam(C::xmlKeyHighFreq(), 0.9f);
    setParam(C::xmlKeyFocus(), 0.75f);
    setParam(C::xmlKeyBandCount(), 24.0f);
    setParam(C::xmlKeyStereoMode(), 2.0f);
    setParam(C::xmlKeyMix(), 0.6f);
    setParam(C::xmlKeySolo(), 1.0f);
    deviceServiceOut.insertEffectRack().setEffect(0, tamer);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<ResonanceTamer>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    const auto valueOf = [&restored](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -100.0f;
    };
    QVERIFY(std::abs(valueOf(C::xmlKeyDepth()) - 0.5f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeySelectivity()) - 0.25f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeySharpness()) - 0.7f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyAttack()) - 0.2f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyRelease()) - 0.8f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyLowFreq()) - 0.3f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyHighFreq()) - 0.9f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyFocus()) - 0.75f) < 0.01f);
    QCOMPARE(valueOf(C::xmlKeyBandCount()), 24.0f);
    QCOMPARE(valueOf(C::xmlKeyStereoMode()), 2.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyMix()) - 0.6f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeySolo()), 1.0f);
}

void XmlSerializationTest::test_toXmlFromXml_analogBusEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto analogBus = std::make_shared<AnalogBus>();
    const auto setParam = [&analogBus](const QString & key, float value) {
        if (auto p = analogBus->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    namespace C = Constants::NahdXml;
    setParam(C::xmlKeyLowCutMode(), 2.0f);
    setParam(C::xmlKeyRouting(), 4.0f);
    setParam(C::xmlKeyDriveA(), 0.65f);
    setParam(C::xmlKeyDriveN(), 0.45f);
    setParam(C::xmlKeyColorMode(), 3.0f);
    setParam(C::xmlKeyColorDrive(), 0.70f);
    setParam(C::xmlKeyColorMix(), 0.80f);
    setParam(C::xmlKeyEqEnabled(), 0.0f);
    setParam(C::xmlKeyEqPre(), 1.0f);
    setParam(C::xmlKeyLowGain(), 0.75f);
    setParam(C::xmlKeyLowFreq(), 3.0f);
    setParam(C::xmlKeyHighGain(), 0.30f);
    setParam(C::xmlKeyHighFreq(), 1.0f);
    setParam(C::xmlKeyAirGain(), 0.85f);
    setParam(C::xmlKeyVintage(), 1.0f);
    setParam(C::xmlKeyAnalog(), 1.0f);
    setParam(C::xmlKeyAspect(), 0.55f);
    setParam(C::xmlKeyGain(), 0.60f);
    setParam(C::xmlKeyAutoGain(), 1.0f);
    setParam(C::xmlKeyMix(), 0.72f);
    deviceServiceOut.insertEffectRack().setEffect(0, analogBus);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<AnalogBus>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    const auto valueOf = [&restored](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -100.0f;
    };
    QCOMPARE(valueOf(C::xmlKeyLowCutMode()), 2.0f);
    QCOMPARE(valueOf(C::xmlKeyRouting()), 4.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyDriveA()) - 0.65f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyDriveN()) - 0.45f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyColorMode()), 3.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyColorDrive()) - 0.70f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyColorMix()) - 0.80f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyEqEnabled()), 0.0f);
    QCOMPARE(valueOf(C::xmlKeyEqPre()), 1.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyLowGain()) - 0.75f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyLowFreq()), 3.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyHighGain()) - 0.30f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyHighFreq()), 1.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyAirGain()) - 0.85f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyVintage()), 1.0f);
    QCOMPARE(valueOf(C::xmlKeyAnalog()), 1.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyAspect()) - 0.55f) < 0.001f);
    QVERIFY(std::abs(valueOf(C::xmlKeyGain()) - 0.60f) < 0.001f);
    QCOMPARE(valueOf(C::xmlKeyAutoGain()), 1.0f);
    QVERIFY(std::abs(valueOf(C::xmlKeyMix()) - 0.72f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_ambienceEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    const std::vector<std::pair<QString, float>> values {
        { C::xmlKeySize(), 0.61f },
        { C::xmlKeyDecay(), 0.42f },
        { C::xmlKeyPreDelay(), 0.17f },
        { C::xmlKeyDiffusion(), 0.83f },
        { C::xmlKeyShape(), 0.72f },
        { C::xmlKeyEarlyLate(), 0.35f },
        { C::xmlKeyDamping(), 0.27f },
        { C::xmlKeyRate(), 0.55f },
        { C::xmlKeyDepth(), 0.66f },
        { C::xmlKeyHpfCutoff(), 0.38f },
        { C::xmlKeyLpfCutoff(), 0.81f },
        { C::xmlKeyWidth(), 0.7f },
        { C::xmlKeyMix(), 0.44f },
        { C::xmlKeySolo(), 1.0f },
    };
    auto ambience = std::make_shared<Ambience>();
    for (auto && [key, value] : values) {
        if (auto p = ambience->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.insertEffectRack().setEffect(0, ambience);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Ambience>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        // Pre-delay and width are stored in whole milliseconds and percent
        QVERIFY2(std::abs(p->get().value() - value) < 0.006f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_shimmerReverbEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    const std::vector<std::pair<QString, float>> values {
        { C::xmlKeySize(), 0.61f },
        { C::xmlKeyDecay(), 0.42f },
        { C::xmlKeyDamping(), 0.27f },
        { C::xmlKeyShimmer(), 0.83f },
        { C::xmlKeyPreDelay(), 0.2f },
        { C::xmlKeyDepth(), 0.66f },
        { C::xmlKeyRate(), 0.55f },
        { C::xmlKeyWidth(), 0.7f },
        { C::xmlKeyFreeze(), 1.0f },
        { C::xmlKeyLpfCutoff(), 0.73f },
        { C::xmlKeyHpfCutoff(), 0.31f },
        { C::xmlKeyMix(), 0.44f },
        { C::xmlKeySolo(), 1.0f },
    };
    auto shimmerReverb = std::make_shared<ShimmerReverb>();
    for (auto && [key, value] : values) {
        if (auto p = shimmerReverb->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.insertEffectRack().setEffect(0, shimmerReverb);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<ShimmerReverb>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        // Pre-delay and width are stored in whole milliseconds and percent
        QVERIFY2(std::abs(p->get().value() - value) < 0.006f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_roomMicsEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    std::vector<std::pair<QString, float>> values {
        { C::xmlKeyRoomWidth(), 0.61f },
        { C::xmlKeyRoomDepth(), 0.42f },
        { C::xmlKeyRoomHeight(), 0.17f },
        { C::xmlKeyWallMaterial(), 2.0f },
        { C::xmlKeyFloorMaterial(), 6.0f },
        { C::xmlKeyCeilingMaterial(), 8.0f },
        { C::xmlKeySourceX(), 0.33f },
        { C::xmlKeySourceY(), 0.21f },
        { C::xmlKeySpread(), 0.12f },
        { C::xmlKeyHpfCutoff(), 0.27f },
        { C::xmlKeyLpfCutoff(), 0.73f },
        { C::xmlKeyMix(), 0.44f },
        { C::xmlKeySolo(), 1.0f },
    };
    for (size_t g = 0; g < 3; g++) {
        values.emplace_back(C::xmlKeyMicX(g), 0.3f + 0.1f * static_cast<float>(g));
        values.emplace_back(C::xmlKeyMicY(g), 0.6f + 0.1f * static_cast<float>(g));
        values.emplace_back(C::xmlKeyMicPattern(g), static_cast<float>(g));
        values.emplace_back(C::xmlKeyMicLevel(g), 0.2f + 0.2f * static_cast<float>(g));
        if (g > 0) {
            values.emplace_back(C::xmlKeyMicSpacing(g), 0.15f * static_cast<float>(g));
            values.emplace_back(C::xmlKeyMicAngle(g), 0.25f * static_cast<float>(g));
        }
    }
    auto roomMics = std::make_shared<RoomMics>();
    for (auto && [key, value] : values) {
        auto p = roomMics->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        p->get().setValue(value);
    }
    deviceServiceOut.insertEffectRack().setEffect(0, roomMics);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<RoomMics>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        QVERIFY2(std::abs(p->get().value() - value) < 0.001f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_subMixerDevice_shouldLoadCorrectly()
{
    // Unlike effects, devices are rebuilt through DeviceFactory, which this suite does not
    // otherwise need and so never initialises.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto subMixer = std::make_shared<SubMixerDevice>("SubMixer");
    subMixer->setMembers({ 2, 5, 7 });
    subMixer->setVolume(0.8f);
    subMixer->setExpression(0.4f);
    subMixer->setPan(0.3f);
    deviceServiceOut.setDevice(1, subMixer);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<SubMixerDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), SubMixerDevice::typeIdString());

    const auto members = restored->members();
    QCOMPARE(members.size(), size_t { 3 });
    QCOMPARE(members[0], size_t { 2 });
    QCOMPARE(members[1], size_t { 5 });
    QCOMPARE(members[2], size_t { 7 });

    QVERIFY(std::abs(restored->volume() - 0.8f) < 0.001f);
    QVERIFY(std::abs(restored->expression() - 0.4f) < 0.001f);
    QVERIFY(std::abs(restored->pan() - 0.3f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_reverb224Effect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    const std::vector<std::pair<QString, float>> values {
        { C::xmlKeyProgram(), 5.0f },
        { C::xmlKeyPreDelay(), 0.4f },
        { C::xmlKeyBassDecay(), 0.71f },
        { C::xmlKeyMidDecay(), 0.52f },
        { C::xmlKeyCrossoverFreq(0), 0.33f },
        { C::xmlKeyTrebleDecay(), 0.64f },
        { C::xmlKeyDepth(), 0.27f },
        { C::xmlKeyDiffusion(), 0.91f },
        { C::xmlKeyEnhance(), 0.18f },
        { C::xmlKeyConverters(), 0.0f },
        { C::xmlKeyHpfCutoff(), 0.37f },
        { C::xmlKeyMix(), 0.44f },
        { C::xmlKeySolo(), 1.0f },
    };
    auto reverb = std::make_shared<Reverb224>();
    for (auto && [key, value] : values) {
        if (auto p = reverb->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.insertEffectRack().setEffect(0, reverb);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Reverb224>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        // Pre-delay is stored in whole milliseconds
        QVERIFY2(std::abs(p->get().value() - value) < 0.004f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_fmSynthDevice_shouldLoadCorrectly()
{
    // Devices are rebuilt through DeviceFactory, so this also covers the factory registration:
    // without it the device would silently vanish from a reloaded project.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto fmSynth = std::make_shared<FmSynthDevice>("FmSynth");
    fmSynth->setAlgorithm(5);
    fmSynth->setFeedback(0.6f);

    // Every operator gets its own values, so a routing slip between them cannot pass unnoticed.
    for (size_t i = 0; i < FmSynthDevice::OperatorCount; i++) {
        fmSynth->setOperatorWaveform(i, static_cast<FmOperator::Waveform>(i + 1));
        fmSynth->setOperatorRatio(i, static_cast<int>(i) * 3 + 2);
        fmSynth->setOperatorDetune(i, 0.4f + 0.05f * static_cast<float>(i));
        fmSynth->setOperatorLevel(i, 0.2f + 0.1f * static_cast<float>(i));
        fmSynth->setOperatorVelocitySensitivity(i, 0.1f * static_cast<float>(i + 1));
        fmSynth->setOperatorKeyScale(i, 0.15f * static_cast<float>(i + 1));
        fmSynth->setOperatorAttack(i, 0.05f * static_cast<float>(i + 1));
        fmSynth->setOperatorDecay(i, 0.11f * static_cast<float>(i + 1));
        fmSynth->setOperatorSustain(i, 0.9f - 0.1f * static_cast<float>(i));
    }

    fmSynth->setLpfCutoff(0.55f);
    fmSynth->setLpfResonance(0.35f);
    fmSynth->setHpfCutoff(0.15f);
    fmSynth->setAmpVelocitySensitivity(0.65f);
    fmSynth->setModTarget(FmSynthDevice::ModTarget::Feedback);
    fmSynth->setLfoTarget(FmSynthDevice::LfoTarget::ModIndex);
    fmSynth->setLfo2Target(FmSynthDevice::LfoTarget::Pan);
    fmSynth->setVoiceMode(FmSynthDevice::VoiceMode::Drift);
    fmSynth->setVoiceDepth(0.44f);
    fmSynth->setPanSpread(0.66f);
    fmSynth->setPortamento(0.22f);
    fmSynth->setPitchBendRange(7);
    fmSynth->setDelayType(Delay::Type::PingPong);
    fmSynth->setDelayTime(0.3f);
    fmSynth->setDelayFeedback(0.45f);
    fmSynth->setDelayDepth(0.25f);
    fmSynth->setDelayMix(0.5f);
    fmSynth->setDelaySync(true);
    fmSynth->setDelaySyncDivision(0.125f);
    deviceServiceOut.setDevice(1, fmSynth);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<FmSynthDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), FmSynthDevice::typeIdString());

    QCOMPARE(restored->algorithm(), 5);
    QVERIFY(std::abs(restored->feedback() - 0.6f) < 0.001f);

    for (size_t i = 0; i < FmSynthDevice::OperatorCount; i++) {
        QCOMPARE(restored->operatorWaveform(i), static_cast<FmOperator::Waveform>(i + 1));
        QCOMPARE(restored->operatorRatio(i), static_cast<int>(i) * 3 + 2);
        QVERIFY(std::abs(restored->operatorDetune(i) - (0.4f + 0.05f * static_cast<float>(i))) < 0.001f);
        QVERIFY(std::abs(restored->operatorLevel(i) - (0.2f + 0.1f * static_cast<float>(i))) < 0.001f);
        QVERIFY(std::abs(restored->operatorVelocitySensitivity(i) - 0.1f * static_cast<float>(i + 1)) < 0.001f);
        QVERIFY(std::abs(restored->operatorKeyScale(i) - 0.15f * static_cast<float>(i + 1)) < 0.001f);
        QVERIFY(std::abs(restored->operatorAttack(i) - 0.05f * static_cast<float>(i + 1)) < 0.001f);
        QVERIFY(std::abs(restored->operatorDecay(i) - 0.11f * static_cast<float>(i + 1)) < 0.001f);
        QVERIFY(std::abs(restored->operatorSustain(i) - (0.9f - 0.1f * static_cast<float>(i))) < 0.001f);
    }

    QVERIFY(std::abs(restored->lpfCutoff() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->lpfResonance() - 0.35f) < 0.001f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.15f) < 0.001f);
    QVERIFY(std::abs(restored->ampVelocitySensitivity() - 0.65f) < 0.001f);
    QCOMPARE(restored->modTarget(), FmSynthDevice::ModTarget::Feedback);
    QCOMPARE(restored->lfoTarget(), FmSynthDevice::LfoTarget::ModIndex);
    QCOMPARE(restored->lfo2Target(), FmSynthDevice::LfoTarget::Pan);
    QCOMPARE(restored->voiceMode(), FmSynthDevice::VoiceMode::Drift);
    QVERIFY(std::abs(restored->voiceDepth() - 0.44f) < 0.001f);
    QVERIFY(std::abs(restored->panSpread() - 0.66f) < 0.001f);
    QVERIFY(std::abs(restored->portamento() - 0.22f) < 0.001f);
    QCOMPARE(restored->pitchBendRange(), 7);
    QCOMPARE(restored->delayType(), Delay::Type::PingPong);
    QVERIFY(std::abs(restored->delayTime() - 0.3f) < 0.001f);
    QVERIFY(std::abs(restored->delayFeedback() - 0.45f) < 0.001f);
    QVERIFY(std::abs(restored->delayDepth() - 0.25f) < 0.001f);
    QVERIFY(std::abs(restored->delayMix() - 0.5f) < 0.001f);
    QCOMPARE(restored->delaySync(), true);
    QVERIFY(std::abs(restored->delaySyncDivision() - 0.125f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_stringEnsembleDevice_shouldLoadCorrectly()
{
    // Devices are rebuilt through DeviceFactory, so this also covers the factory registration:
    // without it the device would silently vanish from a reloaded project.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto stringEnsemble = std::make_shared<StringEnsembleDevice>("StringEnsemble");
    stringEnsemble->setContrabassEnabled(true);
    stringEnsemble->setViolaEnabled(false);
    stringEnsemble->setTrumpetEnabled(true);
    stringEnsemble->setModulationEnabled(false);
    stringEnsemble->setPhaserEnabled(true);
    stringEnsemble->setVolumeBass(0.42f);
    stringEnsemble->setCrescendo(0.66f);
    stringEnsemble->setSustainLength(0.77f);
    stringEnsemble->setPhaserColor(0.25f);
    stringEnsemble->setPhaserRate(0.8f);
    stringEnsemble->setVelocitySensitivity(0.3f);
    stringEnsemble->setFaderPosition(Device::FaderPosition::PostInserts);
    stringEnsemble->setSendTap(Device::SendTap::PreFader);
    deviceServiceOut.setDevice(1, stringEnsemble);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<StringEnsembleDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), StringEnsembleDevice::typeIdString());

    QCOMPARE(restored->contrabassEnabled(), true);
    QCOMPARE(restored->celloEnabled(), false);
    QCOMPARE(restored->violaEnabled(), false);
    QCOMPARE(restored->violinEnabled(), true);
    QCOMPARE(restored->trumpetEnabled(), true);
    QCOMPARE(restored->modulationEnabled(), false);
    QCOMPARE(restored->phaserEnabled(), true);
    QVERIFY(std::abs(restored->volumeBass() - 0.42f) < 0.001f);
    QVERIFY(std::abs(restored->crescendo() - 0.66f) < 0.001f);
    QVERIFY(std::abs(restored->sustainLength() - 0.77f) < 0.001f);
    QVERIFY(std::abs(restored->phaserColor() - 0.25f) < 0.001f);
    QVERIFY(std::abs(restored->phaserRate() - 0.8f) < 0.001f);
    QVERIFY(std::abs(restored->velocitySensitivity() - 0.3f) < 0.001f);

    // The channel strip settings live on the Device base class, so this covers them for every device.
    QCOMPARE(static_cast<int>(restored->faderPosition()), static_cast<int>(Device::FaderPosition::PostInserts));
    QCOMPARE(static_cast<int>(restored->sendTap()), static_cast<int>(Device::SendTap::PreFader));
}

void XmlSerializationTest::test_toXmlFromXml_speechDevice_shouldLoadCorrectly()
{
    // Devices are rebuilt through DeviceFactory, so this also covers the factory registration:
    // without it the device would silently vanish from a reloaded project.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto speech = std::make_shared<SpeechDevice>("Speech");
    // Punctuation, an escape and an ampersand: the phrase is written as an XML attribute, so it is
    // the one setting on any device that can carry characters the format itself cares about.
    speech->setPhrase("hello, /w er l d/ & goodbye");
    speech->setRate(0.75f);
    speech->setPortamento(0.4f);
    speech->setGlide(0.2f);
    speech->setFormantShift(0.65f);
    speech->setBreathiness(0.3f);
    speech->setConsonantLevel(0.8f);
    speech->setIntonation(0.55f);
    speech->setVibratoRate(0.45f);
    speech->setVibratoDepth(0.25f);
    speech->setTriggerMode(2);
    speech->setSyncMode(2);
    speech->setSyncLength(12);
    speech->setSyncDivision(3);
    speech->setSibilance(0.42f);
    speech->setVoiceType(3);
    speech->setOpenQuotient(0.72f);
    speech->setVoicePerturbation(0.18f);
    speech->setVelocitySensitivity(0.65f);
    speech->setFaderPosition(Device::FaderPosition::PostInserts);
    deviceServiceOut.setDevice(1, speech);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<SpeechDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), SpeechDevice::typeIdString());

    QCOMPARE(restored->phrase(), std::string { "hello, /w er l d/ & goodbye" });
    // The phrase has to be recompiled on load, not merely stored, or the device restores silent.
    QVERIFY(!restored->phrasePhonemes().empty());
    QCOMPARE(restored->phrasePhonemes(), speech->phrasePhonemes());

    QVERIFY(std::abs(restored->rate() - 0.75f) < 0.001f);
    QVERIFY(std::abs(restored->portamento() - 0.4f) < 0.001f);
    QVERIFY(std::abs(restored->glide() - 0.2f) < 0.001f);
    QVERIFY(std::abs(restored->formantShift() - 0.65f) < 0.001f);
    QVERIFY(std::abs(restored->breathiness() - 0.3f) < 0.001f);
    QVERIFY(std::abs(restored->consonantLevel() - 0.8f) < 0.001f);
    QVERIFY(std::abs(restored->intonation() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->vibratoRate() - 0.45f) < 0.001f);
    QVERIFY(std::abs(restored->vibratoDepth() - 0.25f) < 0.001f);
    QCOMPARE(restored->triggerMode(), 2);
    QCOMPARE(restored->syncMode(), 2);
    QCOMPARE(restored->syncLength(), 12);
    QCOMPARE(restored->syncDivision(), 3);
    QVERIFY(std::abs(restored->sibilance() - 0.42f) < 0.001f);
    QCOMPARE(restored->voiceType(), 3);
    QVERIFY(std::abs(restored->openQuotient() - 0.72f) < 0.001f);
    QVERIFY(std::abs(restored->voicePerturbation() - 0.18f) < 0.001f);
    // A project written by this version says which engine it wants, so it keeps the modern one.
    QCOMPARE(restored->voiceEngine(), 1);
    QVERIFY(std::abs(restored->velocitySensitivity() - 0.65f) < 0.001f);

    QCOMPARE(static_cast<int>(restored->faderPosition()), static_cast<int>(Device::FaderPosition::PostInserts));
}

void XmlSerializationTest::test_toXmlFromXml_speechV2Device_shouldLoadCorrectly()
{
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto speech = std::make_shared<SpeechV2Device>("Speech V2");
    speech->setPitchBendRange(7);
    speech->setPhrase("hello, /w er l d/ & goodbye");
    speech->setRate(0.75f);
    speech->setPortamento(0.4f);
    speech->setGlide(0.2f);
    speech->setFormantShift(0.65f);
    speech->setPanSpread(0.62f);
    speech->setBreathiness(0.3f);
    speech->setConsonantLevel(0.8f);
    speech->setIntonation(0.55f);
    speech->setVibratoRate(0.45f);
    speech->setVibratoDepth(0.25f);
    speech->setTriggerMode(2);
    speech->setSyncMode(2);
    speech->setSyncLength(12);
    speech->setSyncDivision(3);
    speech->setSibilance(0.42f);
    speech->setVoiceType(3);
    speech->setOpenQuotient(0.72f);
    speech->setVoicePerturbation(0.18f);
    speech->setVelocitySensitivity(0.65f);
    speech->setFaderPosition(Device::FaderPosition::PostInserts);
    deviceServiceOut.setDevice(1, speech);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<SpeechV2Device>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), SpeechV2Device::typeIdString());

    QCOMPARE(restored->phrase(), std::string { "hello, /w er l d/ & goodbye" });
    QVERIFY(!restored->phrasePhonemes().empty());
    QCOMPARE(restored->phrasePhonemes(), speech->phrasePhonemes());

    QVERIFY(std::abs(restored->rate() - 0.75f) < 0.001f);
    QVERIFY(std::abs(restored->portamento() - 0.4f) < 0.001f);
    QVERIFY(std::abs(restored->glide() - 0.2f) < 0.001f);
    QVERIFY(std::abs(restored->formantShift() - 0.65f) < 0.001f);
    QVERIFY(std::abs(restored->panSpread() - 0.62f) < 0.001f);
    QVERIFY(std::abs(restored->breathiness() - 0.3f) < 0.001f);
    QVERIFY(std::abs(restored->consonantLevel() - 0.8f) < 0.001f);
    QVERIFY(std::abs(restored->intonation() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->vibratoRate() - 0.45f) < 0.001f);
    QVERIFY(std::abs(restored->vibratoDepth() - 0.25f) < 0.001f);
    QCOMPARE(restored->triggerMode(), 2);
    QCOMPARE(restored->syncMode(), 2);
    QCOMPARE(restored->syncLength(), 12);
    QCOMPARE(restored->syncDivision(), 3);
    QVERIFY(std::abs(restored->sibilance() - 0.42f) < 0.001f);
    QCOMPARE(restored->voiceType(), 3);
    QVERIFY(std::abs(restored->openQuotient() - 0.72f) < 0.001f);
    QVERIFY(std::abs(restored->voicePerturbation() - 0.18f) < 0.001f);
    QVERIFY(std::abs(restored->velocitySensitivity() - 0.65f) < 0.001f);
    QCOMPARE(restored->pitchBendRange(), 7);

    QCOMPARE(static_cast<int>(restored->faderPosition()), static_cast<int>(Device::FaderPosition::PostInserts));
}

void XmlSerializationTest::test_fromXml_speechDevice_withoutVoiceEngine_shouldStayOnTheOldVoice()
{
    // The guarantee the glottal source was added under: a song saved before it existed carries no
    // voiceEngine parameter, and has to go on sounding the way it did when it was saved. An absent
    // parameter keeps whatever the container holds, so SpeechDevice forces Legacy before it reads
    // and a file that does carry one overwrites that -- which is what the round trip above checks.
    DeviceFactory::init();

    SpeechDevice speech { "Speech" };
    // A device made now is on the new engine, or nobody would ever hear it.
    QCOMPARE(speech.voiceEngine(), 1);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        speech.serializeToXml(writer);
    }
    // Strip the parameter out, which is exactly what a file written before it existed looks like.
    const auto legacyXml = QString { xml }.remove(QRegularExpression { R"(<Parameter name="voiceEngine"[^/]*/>)" });
    QVERIFY(legacyXml.length() < xml.length());

    NahdXmlReader reader { legacyXml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }

    SpeechDevice restored { "Speech" };
    restored.deserializeFromXml(reader);

    QCOMPARE(restored.voiceEngine(), 0);
}

void XmlSerializationTest::test_fromXml_drumSynthV2_withoutSustain_shouldKeepTheEnvelopeItWasVoicedWith()
{
    // A kit saved before the amp envelope had a sustain carries no sustain attribute, and an absent
    // parameter keeps whatever the container holds -- which is now an envelope that does nothing at
    // all. Such a kit was voiced against one parked just past each voice's tail, so reading it
    // without putting those values back would quietly lengthen every drum in it.
    DeviceFactory::init();

    DrumSynthV2Device device { "Drums" };
    const auto kick = static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
    const std::string sustainKey { Constants::NahdXml::xmlKeyAmpSustain().toStdString() };
    const std::string holdKey { Constants::NahdXml::xmlKeyAmpHold().toStdString() };

    // A device made now has the envelope switched off, or it would be shaping a drum nobody asked
    // it to shape.
    QCOMPARE(device.voiceParameterValue(kick, sustainKey), 1.0f);
    QCOMPARE(device.voiceParameterValue(kick, holdKey), 0.0f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }
    // Exactly what a file written before the stage existed looks like.
    const auto legacyXml = QString { xml }
                             .remove(QRegularExpression { R"(<Parameter name="[^"]*ampSustain"[^/]*/>)" })
                             .remove(QRegularExpression { R"(<Parameter name="[^"]*ampRelease"[^/]*/>)" })
                             .remove(QRegularExpression { R"(<Parameter name="[^"]*ampHold"[^/]*/>)" })
                             .remove(QRegularExpression { R"(<Parameter name="[^"]*ampDecay"[^/]*/>)" });
    QVERIFY(legacyXml.length() < xml.length());

    NahdXmlReader reader { legacyXml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }

    DrumSynthV2Device restored { "Drums" };
    restored.deserializeFromXml(reader);

    // The envelope it was voiced against: no sustain, and the kick's hold back where it shipped.
    QCOMPARE(restored.voiceParameterValue(kick, sustainKey), 0.0f);
    QVERIFY2(std::abs(restored.voiceParameterValue(kick, holdKey) - 0.4661f) < 0.001f,
             qPrintable(QString::number(restored.voiceParameterValue(kick, holdKey))));
}

void XmlSerializationTest::test_fromXml_speechDevice_shouldNotSignalWhileHoldingTheLock()
{
    // deserializeFromXml() holds the device mutex for the whole read and emits dataChanged() once,
    // after letting go of it. That ordering is not a nicety: the signal reaches MidiService, whose
    // handler enumerates the MIDI ports and so goes out to the worker thread, and emitting it from
    // under the lock stopped projects loading at all.
    //
    // Forcing the legacy voice engine on the way in was doing exactly that, by going through
    // setDiscreteParameterValue(), which emits. Counting the signal is what notices if a later
    // change reaches for one of those setters again -- the deadlock itself is a question of thread
    // timing and will not reproduce in a test, but the extra emit that causes it will.
    DeviceFactory::init();

    SpeechDevice speech { "Speech" };
    QString xml;
    {
        NahdXmlWriter writer { xml };
        speech.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }

    SpeechDevice restored { "Speech" };
    QSignalSpy spy { &restored, &Device::dataChanged };
    restored.deserializeFromXml(reader);

    QCOMPARE(spy.count(), 1);
}

void XmlSerializationTest::test_fromXml_drumSynthV2_shouldNotSignalWhileHoldingTheLock()
{
    // The same trap the Speech device's legacy engine fell into, and for the same reason:
    // deserializeFromXml() holds the device mutex for the whole read, and dataChanged() reaches
    // MidiService, whose handler goes out to the worker thread. Putting the legacy amp envelope
    // back was emitting it forty-four times from under that lock, and projects with a V2 in them
    // stopped loading at all.
    //
    // The deadlock itself is a question of thread timing and will not reproduce here. The extra
    // emits that cause it will, which is what this counts.
    DeviceFactory::init();

    DrumSynthV2Device device { "Drums" };
    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
    }

    DrumSynthV2Device restored { "Drums" };
    QSignalSpy spy { &restored, &Device::dataChanged };
    restored.deserializeFromXml(reader);

    QCOMPARE(spy.count(), 1);
}

void XmlSerializationTest::test_toXmlFromXml_pianoSynthV2Device_shouldLoadCorrectly()
{
    // Devices are rebuilt through DeviceFactory, so this also covers the factory registration:
    // without it the device would silently vanish from a reloaded project.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto piano = std::make_shared<PianoSynthV2Device>("PianoSynthV2");
    piano->setBrightness(0.62f);
    piano->setDecay(0.28f);
    piano->setInharmonicity(0.81f);
    piano->setHammerHardness(0.34f);
    piano->setStringDetune(0.19f);
    piano->setStretch(0.55f);
    piano->setRichness(0.88f);
    piano->setDoubleDecay(0.41f);
    piano->setLpfCutoff(0.73f);
    piano->setHpfCutoff(0.12f);
    piano->setReleaseTime(0.26f);
    piano->setStereoWidth(0.37f);
    deviceServiceOut.setDevice(1, piano);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<PianoSynthV2Device>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), PianoSynthV2Device::typeIdString());

    QVERIFY(std::abs(restored->brightness() - 0.62f) < 0.001f);
    QVERIFY(std::abs(restored->decay() - 0.28f) < 0.001f);
    QVERIFY(std::abs(restored->inharmonicity() - 0.81f) < 0.001f);
    QVERIFY(std::abs(restored->hammerHardness() - 0.34f) < 0.001f);
    QVERIFY(std::abs(restored->stringDetune() - 0.19f) < 0.001f);
    QVERIFY(std::abs(restored->stretch() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->richness() - 0.88f) < 0.001f);
    QVERIFY(std::abs(restored->doubleDecay() - 0.41f) < 0.001f);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.73f) < 0.001f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.12f) < 0.001f);
    QVERIFY(std::abs(restored->releaseTime() - 0.26f) < 0.001f);
    QVERIFY(std::abs(restored->stereoWidth() - 0.37f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_pianoSynthV3Device_shouldLoadCorrectly()
{
    // Devices are rebuilt through DeviceFactory, so this also covers the factory registration:
    // without it the device would silently vanish from a reloaded project.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto piano = std::make_shared<PianoSynthV3Device>("PianoSynthV3");
    piano->setBrightness(0.62f);
    piano->setDecay(0.28f);
    piano->setInharmonicity(0.81f);
    piano->setHammerHardness(0.34f);
    piano->setStringDetune(0.19f);
    piano->setStretch(0.55f);
    piano->setRichness(0.88f);
    piano->setDoubleDecay(0.41f);
    piano->setLpfCutoff(0.73f);
    piano->setHpfCutoff(0.12f);
    piano->setReleaseTime(0.26f);
    piano->setStereoWidth(0.37f);
    deviceServiceOut.setDevice(1, piano);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<PianoSynthV3Device>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), PianoSynthV3Device::typeIdString());

    QVERIFY(std::abs(restored->brightness() - 0.62f) < 0.001f);
    QVERIFY(std::abs(restored->decay() - 0.28f) < 0.001f);
    QVERIFY(std::abs(restored->inharmonicity() - 0.81f) < 0.001f);
    QVERIFY(std::abs(restored->hammerHardness() - 0.34f) < 0.001f);
    QVERIFY(std::abs(restored->stringDetune() - 0.19f) < 0.001f);
    QVERIFY(std::abs(restored->stretch() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->richness() - 0.88f) < 0.001f);
    QVERIFY(std::abs(restored->doubleDecay() - 0.41f) < 0.001f);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.73f) < 0.001f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.12f) < 0.001f);
    QVERIFY(std::abs(restored->releaseTime() - 0.26f) < 0.001f);
    QVERIFY(std::abs(restored->stereoWidth() - 0.37f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_noiseFxDevice_shouldLoadCorrectly()
{
    // Devices are rebuilt through DeviceFactory, so this also covers the factory registration:
    // without it the device would silently vanish from a reloaded project.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    using Constants::NahdXml::xmlKeyEnd;
    using Constants::NahdXml::xmlKeyLength;
    using Constants::NahdXml::xmlKeyMode;
    using Constants::NahdXml::xmlKeySync;
    using Constants::NahdXml::xmlKeySyncLength;

    auto noise = std::make_shared<NoiseFxDevice>("NoiseFx");
    noise->setColour(0.21f);
    noise->setSampleHoldRate(0.43f);
    noise->setCrackle(0.17f);
    noise->setNoiseLevel(0.38f);
    noise->setFilterType(NoiseFxDevice::FilterType::BandPass);
    noise->setCutoff(0.66f);
    noise->setResonance(0.72f);
    noise->setDrive(0.35f);
    noise->setKeyTrack(0.5f);
    noise->setLpfCutoff(0.81f);
    noise->setHpfCutoff(0.13f);
    noise->setAmpAttack(0.12f);
    noise->setAmpDecay(0.34f);
    noise->setAmpSustain(0.56f);
    noise->setAmpRelease(0.78f);
    noise->setVelocitySensitivity(0.9f);
    noise->setPlayToEnd(false);
    noise->setChromatic(true);
    noise->setSweepParameterValue(0, xmlKeyEnd(), 0.4f);
    noise->setSweepParameterValue(0, xmlKeySyncLength(), 8.0f);
    noise->setSweepParameterValue(1, xmlKeyMode(), static_cast<float>(SweepEnvelope::Mode::PingPong));
    noise->setSweepParameterValue(1, xmlKeySync(), 0.0f);
    noise->setSweepParameterValue(1, xmlKeyLength(), 0.27f);
    noise->setSweepTarget(1, 1, NoiseFxDevice::Destination::Colour);
    noise->setSweepDepth(1, 1, 0.15f);
    noise->setWidth(0.31f);
    noise->setToneWaveform(PolyBlepOscillator::Waveform::Square);
    noise->setPitch(0.62f);
    noise->setBlend(0.44f);
    noise->setRingMod(0.58f);
    noise->setLfoParameterValue(Constants::NahdXml::xmlKeyWaveform(), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform));
    noise->setLfoParameterValue(Constants::NahdXml::xmlKeySync(), 1.0f);
    noise->setLfoParameterValue(Constants::NahdXml::xmlKeyRate(), 0.83f);
    noise->setLfoTarget(1, NoiseFxDevice::Destination::GateRate);
    noise->setLfoDepth(1, 0.07f);
    noise->setGateParameterValue(Constants::NahdXml::xmlKeyRate(), 5.0f);
    noise->setGateParameterValue(Constants::NahdXml::xmlKeyDepth(), 0.64f);
    noise->setGateParameterValue(Constants::NahdXml::xmlKeyWidth(), 0.29f);
    noise->setGateParameterValue(Constants::NahdXml::xmlKeySmoothing(), 0.13f);
    deviceServiceOut.setDevice(1, noise);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<NoiseFxDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), NoiseFxDevice::typeIdString());

    QVERIFY(std::abs(restored->colour() - 0.21f) < 0.001f);
    QVERIFY(std::abs(restored->sampleHoldRate() - 0.43f) < 0.001f);
    QVERIFY(std::abs(restored->crackle() - 0.17f) < 0.001f);
    QVERIFY(std::abs(restored->noiseLevel() - 0.38f) < 0.001f);
    QCOMPARE(restored->filterType(), NoiseFxDevice::FilterType::BandPass);
    QVERIFY(std::abs(restored->cutoff() - 0.66f) < 0.001f);
    QVERIFY(std::abs(restored->resonance() - 0.72f) < 0.001f);
    QVERIFY(std::abs(restored->drive() - 0.35f) < 0.001f);
    QVERIFY(std::abs(restored->keyTrack() - 0.5f) < 0.001f);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.81f) < 0.001f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.13f) < 0.001f);
    QVERIFY(std::abs(restored->ampAttack() - 0.12f) < 0.001f);
    QVERIFY(std::abs(restored->ampDecay() - 0.34f) < 0.001f);
    QVERIFY(std::abs(restored->ampSustain() - 0.56f) < 0.001f);
    QVERIFY(std::abs(restored->ampRelease() - 0.78f) < 0.001f);
    QVERIFY(std::abs(restored->velocitySensitivity() - 0.9f) < 0.001f);
    QCOMPARE(restored->playToEnd(), false);
    QCOMPARE(restored->chromatic(), true);
    QVERIFY(std::abs(restored->sweepParameterValue(0, xmlKeyEnd()) - 0.4f) < 0.001f);
    QCOMPARE(restored->sweepParameterValue(0, xmlKeySyncLength()), 8.0f);
    QCOMPARE(restored->sweepParameterValue(1, xmlKeyMode()), static_cast<float>(SweepEnvelope::Mode::PingPong));
    QCOMPARE(restored->sweepParameterValue(1, xmlKeySync()), 0.0f);
    QVERIFY(std::abs(restored->sweepParameterValue(1, xmlKeyLength()) - 0.27f) < 0.001f);
    QCOMPARE(restored->sweepTarget(0, 0), NoiseFxDevice::Destination::Cutoff);
    QCOMPARE(restored->sweepTarget(1, 1), NoiseFxDevice::Destination::Colour);
    QVERIFY(std::abs(restored->sweepDepth(1, 1) - 0.15f) < 0.001f);
    QVERIFY(std::abs(restored->width() - 0.31f) < 0.001f);
    QCOMPARE(restored->toneWaveform(), PolyBlepOscillator::Waveform::Square);
    QVERIFY(std::abs(restored->pitch() - 0.62f) < 0.001f);
    QVERIFY(std::abs(restored->blend() - 0.44f) < 0.001f);
    QVERIFY(std::abs(restored->ringMod() - 0.58f) < 0.001f);
    QCOMPARE(restored->lfoParameterValue(Constants::NahdXml::xmlKeyWaveform()), static_cast<float>(NoiseFxDevice::SmoothRandomWaveform));
    QCOMPARE(restored->lfoParameterValue(Constants::NahdXml::xmlKeySync()), 1.0f);
    QVERIFY(std::abs(restored->lfoParameterValue(Constants::NahdXml::xmlKeyRate()) - 0.83f) < 0.001f);
    QCOMPARE(restored->lfoTarget(1), NoiseFxDevice::Destination::GateRate);
    QVERIFY(std::abs(restored->lfoDepth(1) - 0.07f) < 0.001f);
    QCOMPARE(restored->gateParameterValue(Constants::NahdXml::xmlKeyRate()), 5.0f);
    QVERIFY(std::abs(restored->gateParameterValue(Constants::NahdXml::xmlKeyDepth()) - 0.64f) < 0.001f);
    QVERIFY(std::abs(restored->gateParameterValue(Constants::NahdXml::xmlKeyWidth()) - 0.29f) < 0.001f);
    QVERIFY(std::abs(restored->gateParameterValue(Constants::NahdXml::xmlKeySmoothing()) - 0.13f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_spaceFxDevice_shouldLoadCorrectly()
{
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    using Constants::NahdXml::xmlKeyEnd;
    using Constants::NahdXml::xmlKeyLength;
    using Constants::NahdXml::xmlKeyMode;
    using Constants::NahdXml::xmlKeySync;
    using Constants::NahdXml::xmlKeySyncLength;

    auto space = std::make_shared<SpaceFxDevice>("SpaceFx");
    space->setEngine(SpaceFxDevice::Engine::MetalCrash);
    space->setWaveform(PolyBlepOscillator::Waveform::Triangle);
    space->setPitch(0.64f);
    space->setDetune(0.72f);
    space->setModDepth(0.81f);
    space->setAirBlend(0.45f);
    space->setAirColour(0.83f);
    space->setFilterType(SpaceFxDevice::FilterType::Formant);
    space->setCutoff(0.58f);
    space->setResonance(0.76f);
    space->setStereoOffset(0.32f);
    space->setDrive(0.41f);
    space->setLpfCutoff(0.79f);
    space->setHpfCutoff(0.18f);
    space->setKeyTrack(false);
    space->setPlayToEnd(false);
    space->setAmpAttack(0.14f);
    space->setAmpDecay(0.36f);
    space->setAmpSustain(0.62f);
    space->setAmpRelease(0.48f);
    space->setVelocitySensitivity(0.85f);
    space->setModFxMode(SpaceModulator::Mode::FreqShift);
    space->setModFxRate(0.67f);
    space->setModFxDepth(0.54f);
    space->setModFxFeedback(0.28f);
    space->setModFxMix(0.61f);
    space->setDelayDivision(5);
    space->setDelayFeedback(0.55f);
    space->setDelayMix(0.37f);
    space->setReverbSize(0.86f);
    space->setReverbDecay(0.82f);
    space->setReverbDamping(0.29f);
    space->setReverbShimmer(0.74f);
    space->setReverbMix(0.49f);
    space->setSweepParameterValue(0, xmlKeyEnd(), 0.42f);
    space->setSweepParameterValue(0, xmlKeySyncLength(), 8.0f);
    space->setSweepParameterValue(1, xmlKeyMode(), static_cast<float>(SweepEnvelope::Mode::PingPong));
    space->setSweepParameterValue(1, xmlKeySync(), 0.0f);
    space->setSweepParameterValue(1, xmlKeyLength(), 0.31f);
    space->setSweepTarget(1, 1, SpaceFxDevice::Destination::Shimmer);
    space->setSweepDepth(1, 1, 0.22f);
    space->setLfoParameterValue(Constants::NahdXml::xmlKeyWaveform(), static_cast<float>(SpaceFxDevice::SmoothRandomWaveform));
    space->setLfoParameterValue(Constants::NahdXml::xmlKeySync(), 1.0f);
    space->setLfoParameterValue(Constants::NahdXml::xmlKeyRate(), 0.71f);
    space->setLfoTarget(1, SpaceFxDevice::Destination::ModFxDepth);
    space->setLfoDepth(1, 0.19f);
    deviceServiceOut.setDevice(1, space);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<SpaceFxDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), SpaceFxDevice::typeIdString());
    QCOMPARE(restored->engine(), SpaceFxDevice::Engine::MetalCrash);
    QCOMPARE(restored->waveform(), PolyBlepOscillator::Waveform::Triangle);
    QVERIFY(std::abs(restored->pitch() - 0.64f) < 0.001f);
    QVERIFY(std::abs(restored->detune() - 0.72f) < 0.001f);
    QVERIFY(std::abs(restored->modDepth() - 0.81f) < 0.001f);
    QVERIFY(std::abs(restored->airBlend() - 0.45f) < 0.001f);
    QVERIFY(std::abs(restored->airColour() - 0.83f) < 0.001f);
    QCOMPARE(restored->filterType(), SpaceFxDevice::FilterType::Formant);
    QVERIFY(std::abs(restored->cutoff() - 0.58f) < 0.001f);
    QVERIFY(std::abs(restored->resonance() - 0.76f) < 0.001f);
    QVERIFY(std::abs(restored->stereoOffset() - 0.32f) < 0.001f);
    QVERIFY(std::abs(restored->drive() - 0.41f) < 0.001f);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.79f) < 0.001f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.18f) < 0.001f);
    QCOMPARE(restored->keyTrack(), false);
    QCOMPARE(restored->playToEnd(), false);
    QVERIFY(std::abs(restored->ampAttack() - 0.14f) < 0.001f);
    QVERIFY(std::abs(restored->ampDecay() - 0.36f) < 0.001f);
    QVERIFY(std::abs(restored->ampSustain() - 0.62f) < 0.001f);
    QVERIFY(std::abs(restored->ampRelease() - 0.48f) < 0.001f);
    QVERIFY(std::abs(restored->velocitySensitivity() - 0.85f) < 0.001f);
    QCOMPARE(restored->modFxMode(), SpaceModulator::Mode::FreqShift);
    QVERIFY(std::abs(restored->modFxRate() - 0.67f) < 0.001f);
    QVERIFY(std::abs(restored->modFxDepth() - 0.54f) < 0.001f);
    QVERIFY(std::abs(restored->modFxFeedback() - 0.28f) < 0.001f);
    QVERIFY(std::abs(restored->modFxMix() - 0.61f) < 0.001f);
    QCOMPARE(restored->delayDivision(), 5);
    QVERIFY(std::abs(restored->delayFeedback() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->delayMix() - 0.37f) < 0.001f);
    QVERIFY(std::abs(restored->reverbSize() - 0.86f) < 0.001f);
    QVERIFY(std::abs(restored->reverbDecay() - 0.82f) < 0.001f);
    QVERIFY(std::abs(restored->reverbDamping() - 0.29f) < 0.001f);
    QVERIFY(std::abs(restored->reverbShimmer() - 0.74f) < 0.001f);
    QVERIFY(std::abs(restored->reverbMix() - 0.49f) < 0.001f);
    QVERIFY(std::abs(restored->sweepParameterValue(0, xmlKeyEnd()) - 0.42f) < 0.001f);
    QCOMPARE(restored->sweepParameterValue(0, xmlKeySyncLength()), 8.0f);
    QCOMPARE(restored->sweepParameterValue(1, xmlKeyMode()), static_cast<float>(SweepEnvelope::Mode::PingPong));
    QCOMPARE(restored->sweepParameterValue(1, xmlKeySync()), 0.0f);
    QVERIFY(std::abs(restored->sweepParameterValue(1, xmlKeyLength()) - 0.31f) < 0.001f);
    QCOMPARE(restored->sweepTarget(0, 0), SpaceFxDevice::Destination::Cutoff);
    QCOMPARE(restored->sweepTarget(1, 1), SpaceFxDevice::Destination::Shimmer);
    QVERIFY(std::abs(restored->sweepDepth(1, 1) - 0.22f) < 0.001f);
    QCOMPARE(restored->lfoParameterValue(Constants::NahdXml::xmlKeyWaveform()), static_cast<float>(SpaceFxDevice::SmoothRandomWaveform));
    QCOMPARE(restored->lfoParameterValue(Constants::NahdXml::xmlKeySync()), 1.0f);
    QVERIFY(std::abs(restored->lfoParameterValue(Constants::NahdXml::xmlKeyRate()) - 0.71f) < 0.001f);
    QCOMPARE(restored->lfoTarget(1), SpaceFxDevice::Destination::ModFxDepth);
    QVERIFY(std::abs(restored->lfoDepth(1) - 0.19f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_kick808Device_shouldLoadCorrectly()
{
    // Devices are rebuilt through DeviceFactory, so this also covers the factory registration:
    // without it the device would silently vanish from a reloaded project.
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto kick = std::make_shared<Kick808Device>("Kick808");
    kick->setTune(0.62f);
    kick->setTone(0.18f);
    kick->setDecay(0.88f);
    kick->setPitchDepth(0.55f);
    kick->setPitchDecay(0.12f);
    kick->setDrive(0.44f);
    kick->setGlide(0.33f);
    kick->setKeyTrack(false);
    kick->setLpfCutoff(0.65f);
    kick->setHpfCutoff(0.2f);
    kick->setKnob(Constants::NahdXml::xmlKeyAmpAttack(), 0.3f);
    kick->setKnob(Constants::NahdXml::xmlKeyAmpHold(), 0.1f);
    kick->setKnob(Constants::NahdXml::xmlKeyAmpDecay(), 0.4f);
    kick->setKnob(Constants::NahdXml::xmlKeyAmpSustain(), 0.25f);
    kick->setKnob(Constants::NahdXml::xmlKeyAmpRelease(), 0.2f);
    kick->setKnob(Constants::NahdXml::xmlKeyAmpCurve(), 0.5f);
    kick->setFaderPosition(Device::FaderPosition::PostInserts);
    kick->setSendTap(Device::SendTap::PreFader);
    deviceServiceOut.setDevice(1, kick);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Kick808Device>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Kick808Device::typeIdString());

    QVERIFY(std::abs(restored->tune() - 0.62f) < 0.001f);
    QVERIFY(std::abs(restored->tone() - 0.18f) < 0.001f);
    QVERIFY(std::abs(restored->decay() - 0.88f) < 0.001f);
    QVERIFY(std::abs(restored->pitchDepth() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->pitchDecay() - 0.12f) < 0.001f);
    QVERIFY(std::abs(restored->drive() - 0.44f) < 0.001f);
    QVERIFY(std::abs(restored->glide() - 0.33f) < 0.001f);
    QCOMPARE(restored->keyTrack(), false);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.65f) < 0.001f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.2f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Constants::NahdXml::xmlKeyAmpAttack()) - 0.3f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Constants::NahdXml::xmlKeyAmpHold()) - 0.1f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Constants::NahdXml::xmlKeyAmpDecay()) - 0.4f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Constants::NahdXml::xmlKeyAmpSustain()) - 0.25f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Constants::NahdXml::xmlKeyAmpRelease()) - 0.2f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Constants::NahdXml::xmlKeyAmpCurve()) - 0.5f) < 0.001f);
    QVERIFY(restored->ampEnvelopeEnabled());

    QCOMPARE(static_cast<int>(restored->faderPosition()), static_cast<int>(Device::FaderPosition::PostInserts));
    QCOMPARE(static_cast<int>(restored->sendTap()), static_cast<int>(Device::SendTap::PreFader));
}

void XmlSerializationTest::test_toXmlFromXml_kickSynthDevice_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto kick = std::make_shared<KickSynthDevice>("KickSynth");
    kick->setKnob(Xml::xmlKeyTune(), 0.11f);
    kick->setKnob(Xml::xmlKeyDecay(), 0.143f);
    kick->setKnob(Xml::xmlKeyTone(), 0.176f);
    kick->setKnob(Xml::xmlKeyPitchDrop(), 0.209f);
    kick->setKnob(Xml::xmlKeyDamping(), 0.242f);
    kick->setKnob(Xml::xmlKeyRing(), 0.275f);
    kick->setKnob(Xml::xmlKeyRingDecay(), 0.308f);
    kick->setKnob(Xml::xmlKeyHardness(), 0.341f);
    kick->setKnob(Xml::xmlKeyClick(), 0.374f);
    kick->setKnob(Xml::xmlKeyPosition(), 0.407f);
    kick->setKnob(Xml::xmlKeyFrontHead(), 0.44f);
    kick->setKnob(Xml::xmlKeyFrontTune(), 0.473f);
    kick->setKnob(Xml::xmlKeyShell(), 0.506f);
    kick->setKnob(Xml::xmlKeyMicPosition(), 0.539f);
    kick->setKnob(Xml::xmlKeyDrive(), 0.572f);
    kick->setKnob(Xml::xmlKeyAmpAttack(), 0.605f);
    kick->setKnob(Xml::xmlKeyAmpHold(), 0.638f);
    kick->setKnob(Xml::xmlKeyAmpDecay(), 0.671f);
    kick->setKnob(Xml::xmlKeyAmpSustain(), 0.704f);
    kick->setKnob(Xml::xmlKeyAmpRelease(), 0.737f);
    kick->setKnob(Xml::xmlKeyAmpCurve(), 0.77f);
    kick->setKnob(Xml::xmlKeyVelocitySensitivity(), 0.803f);
    kick->setKnob(Xml::xmlKeyLpfCutoff(), 0.836f);
    kick->setKnob(Xml::xmlKeyHpfCutoff(), 0.869f);
    kick->setChromatic(true);
    kick->setVolume(0.77f);
    kick->setPan(0.40f);
    deviceServiceOut.setDevice(1, kick);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<KickSynthDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), KickSynthDevice::typeIdString());
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyTune()) - 0.11f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyDecay()) - 0.143f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyTone()) - 0.176f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyPitchDrop()) - 0.209f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyDamping()) - 0.242f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyRing()) - 0.275f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyRingDecay()) - 0.308f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyHardness()) - 0.341f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyClick()) - 0.374f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyPosition()) - 0.407f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyFrontHead()) - 0.44f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyFrontTune()) - 0.473f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyShell()) - 0.506f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyMicPosition()) - 0.539f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyDrive()) - 0.572f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyAmpAttack()) - 0.605f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyAmpHold()) - 0.638f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyAmpDecay()) - 0.671f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyAmpSustain()) - 0.704f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyAmpRelease()) - 0.737f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyAmpCurve()) - 0.77f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyVelocitySensitivity()) - 0.803f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyLpfCutoff()) - 0.836f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyHpfCutoff()) - 0.869f) < 0.001f);
    QCOMPARE(restored->chromatic(), true);
    QCOMPARE(restored->ampEnvelopeEnabled(), true);
    QVERIFY(std::abs(restored->volume() - 0.77f) < 0.001f);
    QVERIFY(std::abs(restored->pan() - 0.40f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_electricBassDevice_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto bass = std::make_shared<ElectricBassDevice>("ElectricBass");
    bass->setKnob(Xml::xmlKeyPosition(), 0.11f);
    bass->setKnob(Xml::xmlKeyHardness(), 0.193f);
    bass->setKnob(Xml::xmlKeySustain(), 0.276f);
    bass->setKnob(Xml::xmlKeyBrightness(), 0.359f);
    bass->setKnob(Xml::xmlKeyRelease(), 0.442f);
    bass->setKnob(Xml::xmlKeyNeckPickup(), 0.525f);
    bass->setKnob(Xml::xmlKeyBridgePickup(), 0.608f);
    bass->setKnob(Xml::xmlKeyTone(), 0.691f);
    bass->setKnob(Xml::xmlKeyVelocitySensitivity(), 0.774f);
    bass->setPitchBendRange(7);
    bass->setVolume(0.77f);
    bass->setPan(0.40f);
    deviceServiceOut.setDevice(1, bass);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<ElectricBassDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), ElectricBassDevice::typeIdString());
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyPosition()) - 0.11f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyHardness()) - 0.193f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeySustain()) - 0.276f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyBrightness()) - 0.359f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyRelease()) - 0.442f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyNeckPickup()) - 0.525f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyBridgePickup()) - 0.608f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyTone()) - 0.691f) < 0.001f);
    QVERIFY(std::abs(restored->knob(Xml::xmlKeyVelocitySensitivity()) - 0.774f) < 0.001f);
    QCOMPARE(restored->pitchBendRange(), 7);
    QVERIFY(std::abs(restored->volume() - 0.77f) < 0.001f);
    QVERIFY(std::abs(restored->pan() - 0.40f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_pianoSynthAcousticDevice_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    const std::vector<QString> keys { Xml::xmlKeyHardness(), Xml::xmlKeyBody(), Xml::xmlKeyDecay(), Xml::xmlKeyBrightness(), Xml::xmlKeyInharmonicity(), Xml::xmlKeyStringDetune(), Xml::xmlKeyReleaseTime(), Xml::xmlKeyResonance(), Xml::xmlKeyPanSpread(), Xml::xmlKeyStretch(), Xml::xmlKeyVelocitySensitivity(), Xml::xmlKeyLpfCutoff(), Xml::xmlKeyHpfCutoff() };
    auto piano = std::make_shared<PianoSynthAcousticDevice>("PianoSynthAcoustic");
    for (size_t i = 0; i < keys.size(); i++) {
        piano->setKnob(keys.at(i), 0.05f + 0.07f * static_cast<float>(i));
    }
    piano->setVolume(0.77f);
    piano->setPan(0.40f);
    deviceServiceOut.setDevice(1, piano);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<PianoSynthAcousticDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), PianoSynthAcousticDevice::typeIdString());
    for (size_t i = 0; i < keys.size(); i++) {
        QVERIFY2(std::abs(restored->knob(keys.at(i)) - (0.05f + 0.07f * static_cast<float>(i))) < 0.001f, keys.at(i).toStdString().c_str());
    }
    QVERIFY(std::abs(restored->volume() - 0.77f) < 0.001f);
    QVERIFY(std::abs(restored->pan() - 0.40f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_kick909Device_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    const std::vector<QString> knobs { Xml::xmlKeyTune(), Xml::xmlKeyAttack(), Xml::xmlKeyDecay(), Xml::xmlKeyPitch(), Xml::xmlKeyPitchDepth(), Xml::xmlKeyDrive(), Xml::xmlKeyAmpDecay(), Xml::xmlKeyVelocitySensitivity() };
    auto kick = std::make_shared<Kick909Device>("Kick909");
    for (size_t i = 0; i < knobs.size(); i++) {
        kick->setKnob(knobs.at(i), 0.05f + 0.1f * static_cast<float>(i));
    }
    kick->setChromatic(true);
    deviceServiceOut.setDevice(1, kick);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Kick909Device>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Kick909Device::typeIdString());
    for (size_t i = 0; i < knobs.size(); i++) {
        QVERIFY2(std::abs(restored->knob(knobs.at(i)) - (0.05f + 0.1f * static_cast<float>(i))) < 0.001f, knobs.at(i).toStdString().c_str());
    }
    QVERIFY(restored->chromatic());
}

void XmlSerializationTest::test_toXmlFromXml_kickSynthEdmDevice_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    // A knob of each layer and of the device's own, the same key under both layer prefixes
    const std::vector<QString> knobs {
        QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyTune())),
        QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyTune())),
        QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyBeaterLevel())),
        QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyClickTone())),
        Xml::xmlKeyDrive(),
        Xml::xmlKeyLfoIntensity(),
    };
    auto kick = std::make_shared<KickSynthEdmDevice>("KickSynthEdm");
    for (size_t i = 0; i < knobs.size(); i++) {
        kick->setKnob(knobs.at(i), 0.05f + 0.1f * static_cast<float>(i));
    }
    kick->setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyEnabled())), 1.0f);
    kick->setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyBodyEnabled())), 0.0f);
    kick->setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyBeaterEnabled())), 0.0f);
    kick->setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyClickEnabled())), 0.0f);
    kick->setKnob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyPolarity())), 1.0f);
    kick->setDiscrete(Xml::xmlKeyDriveMode(), static_cast<int>(KickSynthEdmDevice::DriveMode::Fold));
    kick->setDiscrete(Xml::xmlKeyLfoTarget(), static_cast<int>(KickSynthEdmDevice::LfoTarget::DecayB));
    deviceServiceOut.setDevice(1, kick);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<KickSynthEdmDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), KickSynthEdmDevice::typeIdString());
    for (size_t i = 0; i < knobs.size(); i++) {
        QVERIFY2(std::abs(restored->knob(knobs.at(i)) - (0.05f + 0.1f * static_cast<float>(i))) < 0.001f, knobs.at(i).toStdString().c_str());
    }
    QCOMPARE(restored->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyEnabled()))), 1.0f);
    QCOMPARE(restored->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyBodyEnabled()))), 0.0f);
    QCOMPARE(restored->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyBeaterEnabled()))), 0.0f);
    QCOMPARE(restored->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyClickEnabled()))), 0.0f);
    QCOMPARE(restored->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(0, Xml::xmlKeyBodyEnabled()))), 1.0f);
    QCOMPARE(restored->knob(QString::fromStdString(KickSynthEdmDevice::layerKey(1, Xml::xmlKeyPolarity()))), 1.0f);
    QCOMPARE(restored->discrete(Xml::xmlKeyDriveMode()), static_cast<int>(KickSynthEdmDevice::DriveMode::Fold));
    QCOMPARE(restored->discrete(Xml::xmlKeyLfoTarget()), static_cast<int>(KickSynthEdmDevice::LfoTarget::DecayB));
}

void XmlSerializationTest::test_toXmlFromXml_kickSynthFmDevice_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    const std::vector<QString> knobs {
        Xml::xmlKeyFrequency(),
        Xml::xmlKeyFeedback(),
        Xml::xmlKeyPitchDepth(),
        Xml::xmlKeyOperatorLevel(1),
        Xml::xmlKeyNoiseModulation(),
        Xml::xmlKeyDrive(),
    };
    auto kick = std::make_shared<KickSynthFmDevice>("KickSynthFm");
    for (size_t i = 0; i < knobs.size(); i++) {
        kick->setKnob(knobs.at(i), 0.1f + 0.12f * static_cast<float>(i));
    }
    kick->setKnob(Xml::xmlKeyOperatorEnabled(2), 0.0f);
    kick->setKnob(Xml::xmlKeyNoiseEnabled(), 0.0f);
    kick->setKnob(Xml::xmlKeyChromaticMode(), 1.0f);
    kick->setDiscrete(Xml::xmlKeyAlgorithm(), 3);
    kick->setDiscrete(Xml::xmlKeyDriveMode(), static_cast<int>(KickSynthFmDevice::DriveMode::Tube));
    deviceServiceOut.setDevice(1, kick);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<KickSynthFmDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), KickSynthFmDevice::typeIdString());
    for (size_t i = 0; i < knobs.size(); i++) {
        QVERIFY2(std::abs(restored->knob(knobs.at(i)) - (0.1f + 0.12f * static_cast<float>(i))) < 0.001f, knobs.at(i).toStdString().c_str());
    }
    QCOMPARE(restored->knob(Xml::xmlKeyOperatorEnabled(2)), 0.0f);
    QCOMPARE(restored->knob(Xml::xmlKeyNoiseEnabled()), 0.0f);
    QCOMPARE(restored->knob(Xml::xmlKeyChromaticMode()), 1.0f);
    QCOMPARE(restored->discrete(Xml::xmlKeyAlgorithm()), 3);
    QCOMPARE(restored->discrete(Xml::xmlKeyDriveMode()), static_cast<int>(KickSynthFmDevice::DriveMode::Tube));
}

void XmlSerializationTest::test_toXmlFromXml_stereoPercussionsDevice_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    const std::vector<std::pair<QString, float>> knobs {
        { Xml::xmlKeyTune(), 0.42f },
        { Xml::xmlKeyColor(), 0.71f },
        { Xml::xmlKeyPitchRandom(), 0.15f },
        { Xml::xmlKeyTimingRandom(), 0.33f },
        { Xml::xmlKeyProbability(), 0.64f },
        { Xml::xmlKeyRatchet(), 0.27f },
        { Xml::xmlKeyAccent(), 0.81f },
        { Xml::xmlKeyWidth(), 0.58f },
    };
    const std::vector<std::pair<QString, int>> choices {
        { Xml::xmlKeyEngine(), static_cast<int>(StereoPercussionsDevice::Engine::Foley) },
        { Xml::xmlKeyMode(), static_cast<int>(StereoPercussionsDevice::Mode::Pattern) },
        { Xml::xmlKeySteps(), 12 },
        { Xml::xmlKeyPulses(), 5 },
        { Xml::xmlKeyRotate(), 3 },
        { Xml::xmlKeyRate(), static_cast<int>(StereoPercussionsDevice::Rate::EighthTriplet) },
    };
    auto percussions = std::make_shared<StereoPercussionsDevice>("StereoPercussions");
    for (auto && [key, value] : knobs) {
        percussions->setKnob(key, value);
    }
    for (auto && [key, value] : choices) {
        percussions->setDiscrete(key, value);
    }
    deviceServiceOut.setDevice(1, percussions);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<StereoPercussionsDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), StereoPercussionsDevice::typeIdString());
    for (auto && [key, value] : knobs) {
        QVERIFY2(std::abs(restored->knob(key) - value) < 0.001f, key.toStdString().c_str());
    }
    for (auto && [key, value] : choices) {
        QCOMPARE(restored->discrete(key), value);
    }

    // Also round-trip ManualPattern mode and the full 32-bit step mask (stepMaskLow + stepMaskHigh)
    auto manualOut = std::make_shared<StereoPercussionsDevice>("StereoPercussionsManual");
    manualOut->setMode(StereoPercussionsDevice::Mode::ManualPattern);
    manualOut->setDiscrete(Xml::xmlKeySteps(), 24);
    manualOut->setDiscrete(Xml::xmlKeyStepMaskLow(), 0x1234);
    manualOut->setDiscrete(Xml::xmlKeyStepMaskHigh(), 0x5678);
    deviceServiceOut.setDevice(2, manualOut);

    const auto manualXml = editorServiceOut.toXml();
    const auto manualEngineIn = std::make_shared<AudioEngine>();
    DeviceService manualServiceIn { manualEngineIn, std::make_shared<DataService>() };
    EditorService manualEditorIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&manualEditorIn, &EditorService::devicesDeserializationRequested, &manualServiceIn, &DeviceService::deserializeFromXml);

    manualEditorIn.fromXml(manualXml);
    const auto restoredManual = std::dynamic_pointer_cast<StereoPercussionsDevice>(manualServiceIn.device(size_t { 2 }));
    QVERIFY(restoredManual);
    QCOMPARE(restoredManual->mode(), StereoPercussionsDevice::Mode::ManualPattern);
    QCOMPARE(restoredManual->discrete(Xml::xmlKeySteps()), 24);
    QCOMPARE(restoredManual->discrete(Xml::xmlKeyStepMaskLow()), 0x1234);
    QCOMPARE(restoredManual->discrete(Xml::xmlKeyStepMaskHigh()), 0x5678);
    QCOMPARE(restoredManual->stepMask(), uint32_t { 0x56781234u });
}

void XmlSerializationTest::test_toXmlFromXml_bassSynthTdDevice_shouldLoadCorrectly()
{
    DeviceFactory::init();

    const auto engineOut { std::make_shared<AudioEngine>() };
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto bassSynth { std::make_shared<BassSynthTdDevice>("BassSynthTd") };
    bassSynth->setWaveform(PolyBlepOscillator::Waveform::Square);
    bassSynth->setTuning(0.62f);
    bassSynth->setSubLevel(0.45f);
    bassSynth->setSubOctave(2);
    bassSynth->setLpfCutoff(0.31f);
    bassSynth->setLpfResonance(0.78f);
    bassSynth->setHpfCutoff(0.18f);
    bassSynth->setEnvMod(0.64f);
    bassSynth->setDecay(0.41f);
    bassSynth->setAccent(0.73f);
    bassSynth->setSlide(0.35f);
    bassSynth->setPitchBendRange(12);
    bassSynth->setDistDrive(0.48f);
    bassSynth->setDistTone(0.33f);
    bassSynth->setDistLevel(0.82f);
    deviceServiceOut.setDevice(1, bassSynth);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml { editorServiceOut.toXml() };

    const auto engineIn { std::make_shared<AudioEngine>() };
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored { std::dynamic_pointer_cast<BassSynthTdDevice>(deviceServiceIn.device(size_t { 1 })) };
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), BassSynthTdDevice::typeIdString());
    QCOMPARE(restored->waveform(), PolyBlepOscillator::Waveform::Square);
    QVERIFY(std::abs(restored->tuning() - 0.62f) < 0.002f);
    QVERIFY(std::abs(restored->subLevel() - 0.45f) < 0.002f);
    QCOMPARE(restored->subOctave(), 2);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.31f) < 0.002f);
    QVERIFY(std::abs(restored->lpfResonance() - 0.78f) < 0.002f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.18f) < 0.002f);
    QVERIFY(std::abs(restored->envMod() - 0.64f) < 0.002f);
    QVERIFY(std::abs(restored->decay() - 0.41f) < 0.002f);
    QVERIFY(std::abs(restored->accent() - 0.73f) < 0.002f);
    QVERIFY(std::abs(restored->slide() - 0.35f) < 0.002f);
    QCOMPARE(restored->pitchBendRange(), 12);
    QVERIFY(std::abs(restored->distDrive() - 0.48f) < 0.002f);
    QVERIFY(std::abs(restored->distTone() - 0.33f) < 0.002f);
    QVERIFY(std::abs(restored->distLevel() - 0.82f) < 0.002f);
}

void XmlSerializationTest::test_toXmlFromXml_bassSynthTdV2Device_shouldLoadCorrectly()
{
    DeviceFactory::init();

    const auto engineOut { std::make_shared<AudioEngine>() };
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto bassSynth { std::make_shared<BassSynthTdV2Device>("BassSynthTdV2") };
    bassSynth->setWaveform(PolyBlepOscillator::Waveform::Square);
    bassSynth->setTuning(0.62f);
    bassSynth->setSubLevel(0.45f);
    bassSynth->setSubOctave(2);
    bassSynth->setLpfCutoff(0.31f);
    bassSynth->setLpfResonance(0.78f);
    bassSynth->setHpfCutoff(0.18f);
    bassSynth->setEnvMod(0.64f);
    bassSynth->setDecay(0.41f);
    bassSynth->setAmpDecay(0.27f);
    bassSynth->setAmpDecayLink(false);
    bassSynth->setAccent(0.73f);
    bassSynth->setSlide(0.35f);
    bassSynth->setPitchBendRange(12);
    bassSynth->setDistDrive(0.48f);
    bassSynth->setDistTone(0.33f);
    bassSynth->setDistLevel(0.82f);
    deviceServiceOut.setDevice(1, bassSynth);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml { editorServiceOut.toXml() };

    const auto engineIn { std::make_shared<AudioEngine>() };
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored { std::dynamic_pointer_cast<BassSynthTdV2Device>(deviceServiceIn.device(size_t { 1 })) };
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), BassSynthTdV2Device::typeIdString());
    QCOMPARE(restored->waveform(), PolyBlepOscillator::Waveform::Square);
    QVERIFY(std::abs(restored->tuning() - 0.62f) < 0.002f);
    QVERIFY(std::abs(restored->subLevel() - 0.45f) < 0.002f);
    QCOMPARE(restored->subOctave(), 2);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.31f) < 0.002f);
    QVERIFY(std::abs(restored->lpfResonance() - 0.78f) < 0.002f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.18f) < 0.002f);
    QVERIFY(std::abs(restored->envMod() - 0.64f) < 0.002f);
    QVERIFY(std::abs(restored->decay() - 0.41f) < 0.002f);
    QVERIFY(std::abs(restored->ampDecay() - 0.27f) < 0.002f);
    QCOMPARE(restored->ampDecayLink(), false);
    QVERIFY(std::abs(restored->accent() - 0.73f) < 0.002f);
    QVERIFY(std::abs(restored->slide() - 0.35f) < 0.002f);
    QCOMPARE(restored->pitchBendRange(), 12);
    QVERIFY(std::abs(restored->distDrive() - 0.48f) < 0.002f);
    QVERIFY(std::abs(restored->distTone() - 0.33f) < 0.002f);
    QVERIFY(std::abs(restored->distLevel() - 0.82f) < 0.002f);
}

void XmlSerializationTest::test_toXmlFromXml_synth5Device_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    const std::vector<std::pair<QString, float>> knobs {
        { Xml::xmlKeyCutoff(), 0.42f },
        { Xml::xmlKeyResonance(), 0.71f },
        { Xml::xmlKeyVintage(), 0.64f },
        { Xml::xmlKeyGlide(), 0.33f },
        { Xml::xmlKeyUnisonDetune(), 0.58f },
        { Xml::xmlKeyModMix(), 0.37f },
        { Xml::xmlKeyModDepth(), 0.48f },
        { Xml::xmlKeyLfoRate(), 0.61f },
        { Xml::xmlKeyVco2FineTune(), 0.78f },
        { Xml::xmlKeyPolyModFilterEnv(), 0.21f },
        { Xml::xmlKeyPolyModOscB(), 0.84f },
    };
    const std::vector<std::pair<QString, int>> choices {
        { Xml::xmlKeyVco1Pitch(), -12 },
        { Xml::xmlKeyVco2CoarseTune(), 7 },
        { Xml::xmlKeyFilterType(), 1 },
        { Xml::xmlKeyNotePriority(), 2 },
        { Xml::xmlKeyPitchBendRange(), 12 },
        { Xml::xmlKeyVco1Sync(), 1 },
        { Xml::xmlKeyVco2SawEnabled(), 1 },
        { Xml::xmlKeyPolyModFreqA(), 1 },
        { Xml::xmlKeyUnison(), 1 },
    };

    auto synth = std::make_shared<Synth5Device>("Synth5");
    for (const auto & [key, value] : knobs) {
        synth->setKnob(key, value);
    }
    for (const auto & [key, value] : choices) {
        synth->setChoice(key, value);
    }
    deviceServiceOut.setDevice(1, synth);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Synth5Device>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Synth5Device::typeIdString());
    for (const auto & [key, value] : knobs) {
        QVERIFY2(std::abs(restored->knob(key) - value) < 0.001f, key.toStdString().c_str());
    }
    for (const auto & [key, value] : choices) {
        QVERIFY2(restored->choice(key) == value, key.toStdString().c_str());
    }
}

void XmlSerializationTest::test_toXmlFromXml_synthDDevice_shouldLoadCorrectly()
{
    namespace Xml = Constants::NahdXml;
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    const std::vector<QString> knobs { Xml::xmlKeyTune(), Xml::xmlKeyGlide(), Xml::xmlKeyModMix(), Xml::xmlKeyModDepth(), Xml::xmlKeyLfoRate(), Xml::xmlKeyVco2Pitch(), Xml::xmlKeyVco3Pitch(), Xml::xmlKeyVco1Level(), Xml::xmlKeyVco2Level(), Xml::xmlKeyVco3Level(), Xml::xmlKeyFeedback(), Xml::xmlKeyNoiseLevel(), Xml::xmlKeyCutoff(), Xml::xmlKeyResonance() };
    // Every switch and selector moved off its default
    const std::vector<std::pair<QString, int>> choices { { Xml::xmlKeyModSource1(), 1 }, { Xml::xmlKeyModSource2(), 1 }, { Xml::xmlKeyOscillatorModulation(), 1 }, { Xml::xmlKeyVco1Range(), 0 }, { Xml::xmlKeyVco3Waveform(), 5 }, { Xml::xmlKeyVco3KeyboardControl(), 0 }, { Xml::xmlKeyFeedbackOn(), 1 }, { Xml::xmlKeyColor(), 1 }, { Xml::xmlKeyFilterType(), 1 }, { Xml::xmlKeyEnv2DecaySwitch(), 1 }, { Xml::xmlKeyNotePriority(), 2 }, { Xml::xmlKeyRetrigger(), 1 } };
    auto synth = std::make_shared<SynthDDevice>("SynthD");
    for (size_t i = 0; i < knobs.size(); i++) {
        synth->setKnob(knobs.at(i), 0.05f + 0.06f * static_cast<float>(i));
    }
    for (auto && [key, value] : choices) {
        synth->setChoice(key, value);
    }
    deviceServiceOut.setDevice(1, synth);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<SynthDDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), SynthDDevice::typeIdString());
    for (size_t i = 0; i < knobs.size(); i++) {
        QVERIFY2(std::abs(restored->knob(knobs.at(i)) - (0.05f + 0.06f * static_cast<float>(i))) < 0.001f, knobs.at(i).toStdString().c_str());
    }
    for (auto && [key, value] : choices) {
        QVERIFY2(restored->choice(key) == value, key.toStdString().c_str());
    }
}

void XmlSerializationTest::test_toXmlFromXml_snareSynthDevice_shouldLoadCorrectly()
{
    DeviceFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto snare = std::make_shared<SnareSynthDevice>("SnareSynth");
    snare->setTune(0.58f);
    snare->setTone(0.35f);
    snare->setDecay(0.72f);
    snare->setHeadTension(0.65f);
    snare->setPitchDepth(0.42f);
    snare->setPitchDecay(0.18f);
    snare->setSnappy(0.85f);
    snare->setSnareDecay(0.40f);
    snare->setSnareTension(0.60f);
    snare->setSnareBuzz(0.75f);
    snare->setClick(0.30f);
    snare->setHardness(0.55f);
    snare->setPosition(0.28f);
    snare->setBody(0.68f);
    snare->setDrive(0.32f);
    snare->setPanSpread(0.45f);
    snare->setCrack(0.62f);
    snare->setPunch(0.37f);
    snare->setWireWidth(0.83f);
    snare->setAmpAttack(0.12f);
    snare->setAmpHold(0.23f);
    snare->setAmpDecay(0.34f);
    snare->setAmpSustain(0.45f);
    snare->setAmpRelease(0.56f);
    snare->setAmpCurve(0.67f);
    snare->setChromatic(true);
    snare->setLpfCutoff(0.88f);
    snare->setHpfCutoff(0.15f);
    snare->setVolume(0.77f);
    snare->setPan(0.40f);
    snare->setFaderPosition(Device::FaderPosition::PostInserts);
    snare->setSendTap(Device::SendTap::PreFader);
    deviceServiceOut.setDevice(1, snare);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<SnareSynthDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), SnareSynthDevice::typeIdString());

    QVERIFY(std::abs(restored->tune() - 0.58f) < 0.001f);
    QVERIFY(std::abs(restored->tone() - 0.35f) < 0.001f);
    QVERIFY(std::abs(restored->decay() - 0.72f) < 0.001f);
    QVERIFY(std::abs(restored->headTension() - 0.65f) < 0.001f);
    QVERIFY(std::abs(restored->pitchDepth() - 0.42f) < 0.001f);
    QVERIFY(std::abs(restored->pitchDecay() - 0.18f) < 0.001f);
    QVERIFY(std::abs(restored->snappy() - 0.85f) < 0.001f);
    QVERIFY(std::abs(restored->snareDecay() - 0.40f) < 0.001f);
    QVERIFY(std::abs(restored->snareTension() - 0.60f) < 0.001f);
    QVERIFY(std::abs(restored->snareBuzz() - 0.75f) < 0.001f);
    QVERIFY(std::abs(restored->click() - 0.30f) < 0.001f);
    QVERIFY(std::abs(restored->hardness() - 0.55f) < 0.001f);
    QVERIFY(std::abs(restored->position() - 0.28f) < 0.001f);
    QVERIFY(std::abs(restored->body() - 0.68f) < 0.001f);
    QVERIFY(std::abs(restored->drive() - 0.32f) < 0.001f);
    QVERIFY(std::abs(restored->panSpread() - 0.45f) < 0.001f);
    QVERIFY(std::abs(restored->crack() - 0.62f) < 0.001f);
    QVERIFY(std::abs(restored->punch() - 0.37f) < 0.001f);
    QVERIFY(std::abs(restored->wireWidth() - 0.83f) < 0.001f);
    QVERIFY(std::abs(restored->ampAttack() - 0.12f) < 0.001f);
    QVERIFY(std::abs(restored->ampHold() - 0.23f) < 0.001f);
    QVERIFY(std::abs(restored->ampDecay() - 0.34f) < 0.001f);
    QVERIFY(std::abs(restored->ampSustain() - 0.45f) < 0.001f);
    QVERIFY(std::abs(restored->ampRelease() - 0.56f) < 0.001f);
    QVERIFY(std::abs(restored->ampCurve() - 0.67f) < 0.001f);
    QCOMPARE(restored->ampEnvelopeEnabled(), true);
    QCOMPARE(restored->chromatic(), true);
    QVERIFY(std::abs(restored->lpfCutoff() - 0.88f) < 0.001f);
    QVERIFY(std::abs(restored->hpfCutoff() - 0.15f) < 0.001f);
    QVERIFY(std::abs(restored->volume() - 0.77f) < 0.001f);
    QVERIFY(std::abs(restored->pan() - 0.40f) < 0.001f);

    QCOMPARE(static_cast<int>(restored->faderPosition()), static_cast<int>(Device::FaderPosition::PostInserts));
    QCOMPARE(static_cast<int>(restored->sendTap()), static_cast<int>(Device::SendTap::PreFader));
}

void XmlSerializationTest::test_toXmlFromXml_tubeStage_shouldLoadCorrectly()
{
    // Effects are rebuilt through EffectFactory, so this also covers the factory registration:
    // without it the effect would silently vanish from a reloaded project.
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto tubeStage = std::make_shared<TubeStage>();
    if (auto p = tubeStage->parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    if (auto p = tubeStage->parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString()); p) {
        p->get().setValue(0.72f);
    }
    if (auto p = tubeStage->parameter(Constants::NahdXml::xmlKeyBias().toStdString()); p) {
        p->get().setValue(0.31f);
    }
    if (auto p = tubeStage->parameter(Constants::NahdXml::xmlKeyTone().toStdString()); p) {
        p->get().setValue(0.64f);
    }
    if (auto p = tubeStage->parameter(Constants::NahdXml::xmlKeyMix().toStdString()); p) {
        p->get().setValue(0.85f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, tubeStage);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<TubeStage>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), TubeStage::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMode()) - 1.0f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDriveDb()) - 0.72f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyBias()) - 0.31f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyTone()) - 0.64f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMix()) - 0.85f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_bassGrinder_shouldLoadCorrectly()
{
    // Effects are rebuilt through EffectFactory, so this also covers the factory registration:
    // without it the effect would silently vanish from a reloaded project.
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto bassGrinder = std::make_shared<BassGrinder>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = bassGrinder->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyDrive(), 0.62f);
    set(Constants::NahdXml::xmlKeyBlend(), 0.44f);
    set(Constants::NahdXml::xmlKeySplitFreq(), 0.71f);
    set(Constants::NahdXml::xmlKeyColor(), 1.0f);
    set(Constants::NahdXml::xmlKeyBassGain(), 0.83f);
    set(Constants::NahdXml::xmlKeyMidGain(), 0.29f);
    set(Constants::NahdXml::xmlKeyMidFreq(), 0.37f);
    set(Constants::NahdXml::xmlKeyHighGain(), 0.66f);
    set(Constants::NahdXml::xmlKeyMix(), 0.91f);
    deviceServiceOut.sendEffectRack().setEffect(0, bassGrinder);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<BassGrinder>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), BassGrinder::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDrive()) - 0.62f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyBlend()) - 0.44f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySplitFreq()) - 0.71f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyColor()) - 1.0f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyBassGain()) - 0.83f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMidGain()) - 0.29f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMidFreq()) - 0.37f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyHighGain()) - 0.66f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMix()) - 0.91f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_stereoExciter_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto exciter = std::make_shared<StereoExciter>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = exciter->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyTune(), 0.72f);
    set(Constants::NahdXml::xmlKeyPeak(), 0.44f);
    set(Constants::NahdXml::xmlKeyZeroFill(), 0.61f);
    set(Constants::NahdXml::xmlKeyTimbre(), 0.28f);
    set(Constants::NahdXml::xmlKeyHarmonics(), 0.83f);
    set(Constants::NahdXml::xmlKeySolo(), 1.0f);
    deviceServiceOut.sendEffectRack().setEffect(0, exciter);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<StereoExciter>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), StereoExciter::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyTune()) - 0.72f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyPeak()) - 0.44f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyZeroFill()) - 0.61f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyTimbre()) - 0.28f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyHarmonics()) - 0.83f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySolo()) - 1.0f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_stereoEnhancer_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto enhancer = std::make_shared<StereoEnhancer>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = enhancer->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyBassGain(), 0.65f);
    set(Constants::NahdXml::xmlKeyBassFreq(), 0.35f);
    set(Constants::NahdXml::xmlKeyMidGain(), 0.42f);
    set(Constants::NahdXml::xmlKeyMidQ(), 0.77f);
    set(Constants::NahdXml::xmlKeyHighGain(), 0.58f);
    set(Constants::NahdXml::xmlKeyHighFreq(), 0.81f);
    set(Constants::NahdXml::xmlKeySpread(), 0.24f);
    set(Constants::NahdXml::xmlKeySolo(), 1.0f);
    deviceServiceOut.sendEffectRack().setEffect(0, enhancer);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<StereoEnhancer>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), StereoEnhancer::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyBassGain()) - 0.65f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyBassFreq()) - 0.35f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMidGain()) - 0.42f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMidQ()) - 0.77f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyHighGain()) - 0.58f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyHighFreq()) - 0.81f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySpread()) - 0.24f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySolo()) - 1.0f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_waveDesigner_shouldLoadCorrectly()
{
    // Effects are rebuilt through EffectFactory, so this also covers the factory registration:
    // without it the effect would silently vanish from a reloaded project.
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto waveDesigner = std::make_shared<WaveDesigner>();
    if (auto p = waveDesigner->parameter(Constants::NahdXml::xmlKeyAttack().toStdString()); p) {
        p->get().setValue(0.83f);
    }
    if (auto p = waveDesigner->parameter(Constants::NahdXml::xmlKeySustain().toStdString()); p) {
        p->get().setValue(0.21f);
    }
    if (auto p = waveDesigner->parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
        p->get().setValue(0.62f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, waveDesigner);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<WaveDesigner>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), WaveDesigner::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyAttack()) - 0.83f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySustain()) - 0.21f) < 0.001f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyGain()) - 0.62f) < 0.001f);
}

void XmlSerializationTest::test_toXmlFromXml_reverbGate_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto reverb = std::make_shared<Reverb>();
    if (auto p = reverb->parameter(Constants::NahdXml::xmlKeyGated().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    if (auto p = reverb->parameter(Constants::NahdXml::xmlKeyHold().toStdString()); p) {
        p->get().setValue(0.4f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, reverb);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<Reverb>(effect);
    QVERIFY(restored);
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyGated().toStdString()); p) {
        QCOMPARE(p->get().value(), 1.0f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyHold().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.4f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_limiterEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto limiter = std::make_shared<Limiter>();
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(0.5f);
    }
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyCeiling().toStdString()); p) {
        p->get().setValue(0.5f);
    }
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyBoost().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, limiter);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Limiter::typeIdString());
    const auto restored = std::dynamic_pointer_cast<Limiter>(effect);
    QVERIFY(restored);
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.5f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyBoost().toStdString()); p) {
        QCOMPARE(p->get().value(), 1.0f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_truePeakLimiterEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto limiter = std::make_shared<TruePeakLimiter>();
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(0.5f);
    }
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyCeiling().toStdString()); p) {
        p->get().setValue(0.75f);
    }
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyBoost().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyAutoRelease().toStdString()); p) {
        p->get().setValue(0.0f);
    }
    if (auto p = limiter->parameter(Constants::NahdXml::xmlKeyTruePeak().toStdString()); p) {
        p->get().setValue(0.0f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, limiter);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), TruePeakLimiter::typeIdString());
    const auto restored = std::dynamic_pointer_cast<TruePeakLimiter>(effect);
    QVERIFY(restored);
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.5f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyCeiling().toStdString()); p) {
        QVERIFY(std::abs(p->get().value() - 0.75f) < 0.01f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyBoost().toStdString()); p) {
        QCOMPARE(p->get().value(), 1.0f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyAutoRelease().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.0f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyTruePeak().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.0f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_magicMasterEffect_shouldLoadCorrectly()
{
    const std::string previousCLocale { std::setlocale(LC_ALL, nullptr) };
    const QLocale previousQLocale;
    const bool hasFinnishCLocale = std::setlocale(LC_ALL, "fi_FI.UTF-8") || std::setlocale(LC_ALL, "fi_FI.utf8");
    Q_UNUSED(hasFinnishCLocale);
    QLocale::setDefault(QLocale { QLocale::Finnish, QLocale::Finland });
    const auto restore = qScopeGuard([&] {
        std::setlocale(LC_ALL, previousCLocale.c_str());
        QLocale::setDefault(previousQLocale);
    });

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto mm = std::make_shared<MagicMaster>();
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(MagicMaster::thresholdPosition(-11.5));
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyCeiling().toStdString()); p) {
        p->get().setValue(MagicMaster::ceilingPosition(-1.5));
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyInputGain().toStdString()); p) {
        p->get().setValue(MagicMaster::inputGainPosition(6.5));
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyEqProfile().toStdString()); p) {
        p->get().setValue(static_cast<float>(MagicMaster::EqProfile::TranceAir));
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyLowGain().toStdString()); p) {
        p->get().setValue(MagicMaster::toneGainPosition(3.5));
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyMidGain().toStdString()); p) {
        p->get().setValue(MagicMaster::toneGainPosition(-2.0));
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyHighGain().toStdString()); p) {
        p->get().setValue(MagicMaster::toneGainPosition(4.0));
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyClipperEnabled().toStdString()); p) {
        p->get().setValue(0.0f);
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyEqGentle().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyResonanceEnabled().toStdString()); p) {
        p->get().setValue(2.0f);
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyStereoEnabled().toStdString()); p) {
        p->get().setValue(0.0f);
    }
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyTruePeak().toStdString()); p) {
        p->get().setValue(0.0f);
    }
    deviceServiceOut.insertEffectRack().setEffect(0, mm);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xmlWithoutCal = editorServiceOut.toXml();
    QVERIFY(!xmlWithoutCal.contains("<MasterCalibration"));

    MasterCalibration cal {};
    cal.valid = true;
    cal.hasMeasuredSpectrum = true;
    cal.measuredBandRelDb = { -5.0, -2.5, 1.0, 0.5, 0.0, -1.5, 1.0 };
    cal.autoEqBandDb = MagicMaster::computeAutoEqGains(cal.measuredBandRelDb, MagicMaster::EqProfile::TranceAir, mm->songContext(), MagicMaster::CalibratedEqSlope, 0.5);
    cal.multibandRefRmsDb = { -16.5, -18.0, -21.25 };
    cal.measuredInputLufs = -13.4;
    cal.peakNotchCount = 2;
    cal.peakNotches[0] = MasterCalibration::PeakNotch { 50.0, -3.5, 4.0 };
    cal.peakNotches[1] = MasterCalibration::PeakNotch { 794.0, -2.2, 4.0 };
    mm->setCalibration(cal);

    const auto xml = editorServiceOut.toXml();
    QVERIFY(xml.contains("<MasterCalibration"));

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.insertEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), MagicMaster::typeIdString());
    const auto restored = std::dynamic_pointer_cast<MagicMaster>(effect);
    QVERIFY(restored);
    QVERIFY(std::abs(restored->thresholdDb() - (-11.5)) < 0.05);
    QVERIFY(std::abs(restored->ceilingDb() - (-1.5)) < 0.05);
    QVERIFY(std::abs(restored->inputGainDb() - 6.5) < 0.05);
    QCOMPARE(restored->eqProfile(), MagicMaster::EqProfile::TranceAir);
    QVERIFY(std::abs(restored->lowGainDb() - 3.5) < 0.05);
    QVERIFY(std::abs(restored->midGainDb() - (-2.0)) < 0.05);
    QVERIFY(std::abs(restored->highGainDb() - 4.0) < 0.05);
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyEqGentle().toStdString()); p) {
        QCOMPARE(p->get().value(), 1.0f);
    } else {
        QFAIL("eqGentle missing");
    }
    QCOMPARE(restored->tameMode(), MagicMaster::TameMode::Highs);
    QVERIFY(restored->resonanceEnabled());
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyResonanceEnabled().toStdString()); p) {
        QCOMPARE(p->get().value(), 2.0f);
    } else {
        QFAIL("resonanceEnabled missing");
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyClipperEnabled().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.0f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyStereoEnabled().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.0f);
    }
    QVERIFY(!restored->truePeakEnabled());
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyTruePeak().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.0f);
    }

    QVERIFY(restored->isCalibrated());
    const auto restoredCal = restored->calibration();
    QVERIFY(restoredCal.valid);
    QVERIFY(restoredCal.hasMeasuredSpectrum);
    QVERIFY(std::abs(restoredCal.measuredInputLufs - (-13.4)) < 1.0e-4);
    const auto expectedAutoEq = MagicMaster::computeAutoEqGains(cal.measuredBandRelDb, MagicMaster::EqProfile::TranceAir, restored->songContext(), MagicMaster::CalibratedEqSlope, restored->eqStrength());
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY(std::abs(restoredCal.measuredBandRelDb[b] - cal.measuredBandRelDb[b]) < 1.0e-4);
        QVERIFY(std::abs(restoredCal.autoEqBandDb[b] - expectedAutoEq[b]) < 1.0e-4);
        QVERIFY(std::abs(restored->autoEqBandDb(static_cast<int>(b)) - static_cast<float>(expectedAutoEq[b])) < 1.0e-4f);
    }
    for (size_t b = 0; b < 3; b++) {
        QVERIFY(std::abs(restoredCal.multibandRefRmsDb[b] - cal.multibandRefRmsDb[b]) < 1.0e-4);
    }
    QCOMPARE(restoredCal.peakNotchCount, size_t { 2 });
    QVERIFY(std::abs(restoredCal.peakNotches[0].frequencyHz - 50.0) < 1.0e-4);
    QVERIFY(std::abs(restoredCal.peakNotches[0].gainDb - (-3.5)) < 1.0e-4);
    QVERIFY(std::abs(restoredCal.peakNotches[0].q - 4.0) < 1.0e-4);
    QVERIFY(std::abs(restoredCal.peakNotches[1].frequencyHz - 794.0) < 1.0e-4);
    QVERIFY(std::abs(restoredCal.peakNotches[1].gainDb - (-2.2)) < 1.0e-4);
    QVERIFY(std::abs(restoredCal.peakNotches[1].q - 4.0) < 1.0e-4);

    // Backward compatibility: legacy boolean resonanceEnabled ("false"/"true") and omitted peakNotches
    QString legacyXml { xml };
    QVERIFY(legacyXml.contains("name=\"resonanceEnabled\" valueType=\"int\" value=\"2\""));
    legacyXml.replace("name=\"resonanceEnabled\" valueType=\"int\" value=\"2\"", "name=\"resonanceEnabled\" valueType=\"bool\" value=\"false\"");
    // eqGentle was a switch before the Wide mode
    QVERIFY(legacyXml.contains("name=\"eqGentle\" valueType=\"int\" value=\"1\""));
    legacyXml.replace("name=\"eqGentle\" valueType=\"int\" value=\"1\"", "name=\"eqGentle\" valueType=\"bool\" value=\"false\"");
    if (const auto attrStart { legacyXml.indexOf(" peakNotches=\"") }; attrStart >= 0) {
        const auto attrEnd { legacyXml.indexOf('"', attrStart + 14) };
        QVERIFY(attrEnd > attrStart);
        legacyXml.remove(attrStart, attrEnd - attrStart + 1);
    }
    const auto engineLegacy = std::make_shared<AudioEngine>();
    DeviceService deviceServiceLegacy { engineLegacy, std::make_shared<DataService>() };
    EditorService editorServiceLegacy { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceLegacy, &EditorService::devicesDeserializationRequested, &deviceServiceLegacy, &DeviceService::deserializeFromXml);
    editorServiceLegacy.fromXml(legacyXml);
    const auto legacyMm = std::dynamic_pointer_cast<MagicMaster>(deviceServiceLegacy.insertEffectRack().effect(0));
    QVERIFY(legacyMm);
    QCOMPARE(legacyMm->tameMode(), MagicMaster::TameMode::Off);
    QCOMPARE(legacyMm->eqMode(), MagicMaster::EqMode::Default);
    QVERIFY(!legacyMm->resonanceEnabled());
    QCOMPARE(legacyMm->calibration().peakNotchCount, size_t { 0 });
    QVERIFY(legacyMm->calibration().valid);

    // Also verify legacy valueType="bool" value="true" maps to TameMode::Full (1)
    legacyXml.replace("name=\"resonanceEnabled\" valueType=\"bool\" value=\"false\"", "name=\"resonanceEnabled\" valueType=\"bool\" value=\"true\"");
    legacyXml.replace("name=\"eqGentle\" valueType=\"bool\" value=\"false\"", "name=\"eqGentle\" valueType=\"bool\" value=\"true\"");
    const auto engineLegacyTrue = std::make_shared<AudioEngine>();
    DeviceService deviceServiceLegacyTrue { engineLegacyTrue, std::make_shared<DataService>() };
    EditorService editorServiceLegacyTrue { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceLegacyTrue, &EditorService::devicesDeserializationRequested, &deviceServiceLegacyTrue, &DeviceService::deserializeFromXml);
    editorServiceLegacyTrue.fromXml(legacyXml);
    const auto legacyMmTrue = std::dynamic_pointer_cast<MagicMaster>(deviceServiceLegacyTrue.insertEffectRack().effect(0));
    QVERIFY(legacyMmTrue);
    QCOMPARE(legacyMmTrue->tameMode(), MagicMaster::TameMode::Full);
    QVERIFY(legacyMmTrue->resonanceEnabled());
    QCOMPARE(legacyMmTrue->eqMode(), MagicMaster::EqMode::Gentle);

    // The Wide mode survives a round trip
    legacyXml.replace("name=\"eqGentle\" valueType=\"bool\" value=\"true\"", "name=\"eqGentle\" valueType=\"int\" value=\"2\"");
    editorServiceLegacyTrue.fromXml(legacyXml);
    const auto wideMm = std::dynamic_pointer_cast<MagicMaster>(deviceServiceLegacyTrue.insertEffectRack().effect(0));
    QVERIFY(wideMm);
    QCOMPARE(wideMm->eqMode(), MagicMaster::EqMode::Wide);
    connect(&editorServiceLegacyTrue, &EditorService::devicesSerializationRequested, &deviceServiceLegacyTrue, &DeviceService::serializeToXml);
    QVERIFY(editorServiceLegacyTrue.toXml().contains("name=\"eqGentle\" valueType=\"int\" value=\"2\""));
}

void XmlSerializationTest::test_toXmlFromXml_magicMasterProfile_shouldLoadCorrectly()
{
    EffectFactory::init();
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto mm = std::make_shared<MagicMaster>();
    if (auto p = mm->parameter(Constants::NahdXml::xmlKeyEqProfile().toStdString()); p) {
        p->get().setValue(static_cast<float>(MagicMaster::EqProfile::Custom));
    }

    MasterProfile profile {};
    profile.valid = true;
    profile.name = "2000s Trance";
    profile.sourceTrackCount = 8;
    profile.contour = { 4.2, 3.8, 1.4, 0.1, 0.3, -0.5, -3.1 };
    profile.mbLowAttackMs = 28.5;
    profile.mbLowRatioScale = 1.05;
    profile.mbLowPushScale = 0.95;
    profile.mbThresholdTrimDb = -0.25;
    profile.stereoMidWidthTrim = 0.04;
    profile.stereoHighWidthTrim = 0.11;
    profile.stereoSheenOffsetDb = 1.8;
    profile.clipCeilingOffsetDb = 1.3;
    profile.clipKneeDb = 2.6;
    profile.targetLufs = -8.9;
    profile.targetLra = 3.4;
    mm->setCustomProfile(profile);
    deviceServiceOut.insertEffectRack().setEffect(0, mm);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();
    QVERIFY(xml.contains("<MasterProfile"));

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<MagicMaster>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    QCOMPARE(restored->eqProfile(), MagicMaster::EqProfile::Custom);

    const auto restoredProfile = restored->customProfile();
    QVERIFY(restoredProfile.valid);
    QCOMPARE(restoredProfile.name, profile.name);
    QCOMPARE(restoredProfile.sourceTrackCount, size_t { 8 });
    for (size_t b = 0; b < MagicMaster::EqBandCount; b++) {
        QVERIFY(std::abs(restoredProfile.contour[b] - profile.contour[b]) < 1.0e-4);
    }
    QVERIFY(std::abs(restoredProfile.mbLowAttackMs - 28.5) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.mbLowRatioScale - 1.05) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.mbLowPushScale - 0.95) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.mbThresholdTrimDb - (-0.25)) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.stereoMidWidthTrim - 0.04) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.stereoHighWidthTrim - 0.11) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.stereoSheenOffsetDb - 1.8) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.clipCeilingOffsetDb - 1.3) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.clipKneeDb - 2.6) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.targetLufs - (-8.9)) < 1.0e-4);
    QVERIFY(std::abs(restoredProfile.targetLra - 3.4) < 1.0e-4);
}

void XmlSerializationTest::test_toXmlFromXml_autoDuckerEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto autoDucker = std::make_shared<AutoDucker>();
    if (auto p = autoDucker->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        p->get().setValue(0.5f);
    }
    if (auto p = autoDucker->parameter(Constants::NahdXml::xmlKeyAmount().toStdString()); p) {
        p->get().setValue(0.75f); // +12 dB, the boosting half of the range
    }
    if (auto p = autoDucker->parameter(Constants::NahdXml::xmlKeyHold().toStdString()); p) {
        p->get().setValue(0.4f);
    }
    if (auto p = autoDucker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
        p->get().setValue(2.0f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, autoDucker);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), AutoDucker::typeIdString());
    const auto restored = std::dynamic_pointer_cast<AutoDucker>(effect);
    QVERIFY(restored);
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyThreshold().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.5f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyAmount().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.75f);
    }
    if (auto p = restored->parameter(Constants::NahdXml::xmlKeyHold().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.4f);
    }
    QCOMPARE(restored->sidechainSourceDeviceIndex(), std::optional<size_t> { 2 });
}

void XmlSerializationTest::test_toXmlFromXml_autoFilterEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto autoFilter = std::make_shared<AutoFilter>();
    // A different value for every parameter, so that two keys pointing at the same entry cannot
    // pass unnoticed. The discrete ones hold their setting itself rather than a position.
    const std::vector<std::pair<QString, float>> values {
        { Constants::NahdXml::xmlKeyFilterType(), 2.0f },
        { Constants::NahdXml::xmlKeyFilterSlope(), 0.0f },
        { Constants::NahdXml::xmlKeyCutoff(), 0.42f },
        { Constants::NahdXml::xmlKeyResonance(), 0.66f },
        { Constants::NahdXml::xmlKeyLfoWaveform(), 3.0f },
        { Constants::NahdXml::xmlKeyLfoMode(), 1.0f },
        { Constants::NahdXml::xmlKeyLfoRate(), 0.25f },
        { Constants::NahdXml::xmlKeyLfoIntensity(), 0.9f },
        { Constants::NahdXml::xmlKeyLfo2Waveform(), 4.0f },
        { Constants::NahdXml::xmlKeyLfo2Mode(), 2.0f },
        { Constants::NahdXml::xmlKeyLfo2Rate(), 0.75f },
        { Constants::NahdXml::xmlKeyLfo2Intensity(), 0.2f },
        { Constants::NahdXml::xmlKeyStereoPhase(), 0.5f },
        { Constants::NahdXml::xmlKeyEnvMod(), 0.8f },
        { Constants::NahdXml::xmlKeyAttack(), 0.35f },
        { Constants::NahdXml::xmlKeyRelease(), 0.45f },
        { Constants::NahdXml::xmlKeyGain(), 0.55f },
        { Constants::NahdXml::xmlKeyMix(), 0.85f },
    };
    for (auto && [key, value] : values) {
        if (auto p = autoFilter->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.sendEffectRack().setEffect(0, autoFilter);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), AutoFilter::typeIdString());
    const auto restored = std::dynamic_pointer_cast<AutoFilter>(effect);
    QVERIFY(restored);

    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - value) < 1.0e-3f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_phaserEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto phaser = std::make_shared<Phaser>();
    const std::vector<std::pair<QString, float>> values {
        { Constants::NahdXml::xmlKeyStages(), 10.0f },
        { Constants::NahdXml::xmlKeyFrequency(), 0.31f },
        { Constants::NahdXml::xmlKeyDepth(), 0.62f },
        { Constants::NahdXml::xmlKeyFeedback(), 0.8f },
        { Constants::NahdXml::xmlKeyLfoWaveform(), 2.0f },
        { Constants::NahdXml::xmlKeyLfoMode(), 1.0f },
        { Constants::NahdXml::xmlKeyLfoRate(), 0.4f },
        { Constants::NahdXml::xmlKeyRateDivider(), 7.0f },
        { Constants::NahdXml::xmlKeyStereoPhase(), 0.25f },
        { Constants::NahdXml::xmlKeyGain(), 0.6f },
        { Constants::NahdXml::xmlKeyMix(), 0.35f },
    };
    for (auto && [key, value] : values) {
        if (auto p = phaser->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.sendEffectRack().setEffect(0, phaser);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Phaser::typeIdString());
    const auto restored = std::dynamic_pointer_cast<Phaser>(effect);
    QVERIFY(restored);

    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - value) < 1.0e-3f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_gateEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto effectOut = std::make_shared<Gate>();
    const std::vector<std::pair<QString, float>> values {
        { Constants::NahdXml::xmlKeyThreshold(), 0.6f },
        { Constants::NahdXml::xmlKeyRatio(), 0.4f },
        { Constants::NahdXml::xmlKeyRange(), 0.3f },
        { Constants::NahdXml::xmlKeyAttack(), 0.15f },
        { Constants::NahdXml::xmlKeyHold(), 0.35f },
        { Constants::NahdXml::xmlKeyRelease(), 0.55f },
    };
    for (auto && [key, value] : values) {
        if (auto p = effectOut->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.sendEffectRack().setEffect(0, effectOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Gate::typeIdString());
    const auto restored = std::dynamic_pointer_cast<Gate>(effect);
    QVERIFY(restored);

    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - value) < 1.0e-3f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_bitCrusherEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto effectOut = std::make_shared<BitCrusher>();
    const std::vector<std::pair<QString, float>> values {
        { Constants::NahdXml::xmlKeyBitDepth(), 6.0f },
        { Constants::NahdXml::xmlKeySampleRate(), 0.42f },
        { Constants::NahdXml::xmlKeyMix(), 0.8f },
    };
    for (auto && [key, value] : values) {
        if (auto p = effectOut->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.sendEffectRack().setEffect(0, effectOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), BitCrusher::typeIdString());
    const auto restored = std::dynamic_pointer_cast<BitCrusher>(effect);
    QVERIFY(restored);

    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - value) < 1.0e-3f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_flangerEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto effectOut = std::make_shared<Flanger>();
    const std::vector<std::pair<QString, float>> values {
        { Constants::NahdXml::xmlKeyLfoRate(), 0.44f },
        { Constants::NahdXml::xmlKeyLfoMode(), 1.0f },
        { Constants::NahdXml::xmlKeyRateDivider(), 12.0f },
        { Constants::NahdXml::xmlKeyDepth(), 0.72f },
        { Constants::NahdXml::xmlKeyDelay(), 0.28f },
        { Constants::NahdXml::xmlKeyFeedback(), 0.18f },
        { Constants::NahdXml::xmlKeyStereoPhase(), 0.75f },
        { Constants::NahdXml::xmlKeyMix(), 0.6f },
    };
    for (auto && [key, value] : values) {
        if (auto p = effectOut->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.sendEffectRack().setEffect(0, effectOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Flanger::typeIdString());
    const auto restored = std::dynamic_pointer_cast<Flanger>(effect);
    QVERIFY(restored);

    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - value) < 1.0e-3f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_tremoloEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto effectOut = std::make_shared<Tremolo>();
    const std::vector<std::pair<QString, float>> values {
        { Constants::NahdXml::xmlKeyWaveform(), 2.0f },
        { Constants::NahdXml::xmlKeyIntensity(), 0.66f },
        { Constants::NahdXml::xmlKeyRate(), 0.33f },
        { Constants::NahdXml::xmlKeySync(), 1.0f },
        { Constants::NahdXml::xmlKeyDelaySyncDivision(), 0.5f },
        { Constants::NahdXml::xmlKeyRateDivider(), 8.0f },
        { Constants::NahdXml::xmlKeyStereoPhase(), 1.0f },
    };
    for (auto && [key, value] : values) {
        if (auto p = effectOut->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.sendEffectRack().setEffect(0, effectOut);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Tremolo::typeIdString());
    const auto restored = std::dynamic_pointer_cast<Tremolo>(effect);
    QVERIFY(restored);

    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - value) < 1.0e-3f);
    }
}

void XmlSerializationTest::test_toXmlFromXml_multibandCompressorEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto multibandCompressor = std::make_shared<MultibandCompressor>();
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyCrossoverFreq(0).toStdString()); p) {
        p->get().setValue(0.25f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyCrossoverFreq(1).toStdString()); p) {
        p->get().setValue(0.8f);
    }
    // One of each per-band parameter, on a different band each time, so a key built with the wrong
    // band index cannot pass unnoticed.
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandThreshold(0).toStdString()); p) {
        p->get().setValue(0.5f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandRatio(1).toStdString()); p) {
        p->get().setValue(0.75f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandKnee(2).toStdString()); p) {
        p->get().setValue(0.4f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandAttack(0).toStdString()); p) {
        p->get().setValue(0.3f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandRelease(1).toStdString()); p) {
        p->get().setValue(0.7f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandMakeup(2).toStdString()); p) {
        p->get().setValue(0.6f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandBypass(1).toStdString()); p) {
        p->get().setValue(1.0f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyBandSolo(2).toStdString()); p) {
        p->get().setValue(1.0f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
        p->get().setValue(1.0f);
    }
    if (auto p = multibandCompressor->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString()); p) {
        p->get().setValue(2.0f);
    }
    deviceServiceOut.sendEffectRack().setEffect(0, multibandCompressor);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), MultibandCompressor::typeIdString());
    const auto restored = std::dynamic_pointer_cast<MultibandCompressor>(effect);
    QVERIFY(restored);

    const auto compareParameter = [&restored](const QString & key, float expected) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - expected) < 1.0e-3f);
    };

    compareParameter(Constants::NahdXml::xmlKeyCrossoverFreq(0), 0.25f);
    compareParameter(Constants::NahdXml::xmlKeyCrossoverFreq(1), 0.8f);
    compareParameter(Constants::NahdXml::xmlKeyBandThreshold(0), 0.5f);
    compareParameter(Constants::NahdXml::xmlKeyBandRatio(1), 0.75f);
    compareParameter(Constants::NahdXml::xmlKeyBandKnee(2), 0.4f);
    compareParameter(Constants::NahdXml::xmlKeyBandAttack(0), 0.3f);
    compareParameter(Constants::NahdXml::xmlKeyBandRelease(1), 0.7f);
    compareParameter(Constants::NahdXml::xmlKeyBandMakeup(2), 0.6f);
    compareParameter(Constants::NahdXml::xmlKeyBandBypass(1), 1.0f);
    compareParameter(Constants::NahdXml::xmlKeyBandSolo(2), 1.0f);

    // The bands that were left alone must come back at their defaults rather than at a neighbour's value.
    compareParameter(Constants::NahdXml::xmlKeyBandBypass(0), 0.0f);
    compareParameter(Constants::NahdXml::xmlKeyBandSolo(0), 0.0f);

    QCOMPARE(restored->sidechainSourceDeviceIndex(), std::optional<size_t> { 2 });
}

void XmlSerializationTest::test_toXmlFromXml_stereoWidenerEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto stereoWidth = std::make_shared<StereoWidener>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = stereoWidth->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyCrossoverFreq(0), 0.3f);
    set(Constants::NahdXml::xmlKeyCrossoverFreq(1), 0.85f);
    set(Constants::NahdXml::xmlKeyBandWidth(0), 0.0f);
    set(Constants::NahdXml::xmlKeyBandWidth(1), 0.55f);
    set(Constants::NahdXml::xmlKeyBandWidth(2), 0.9f);
    set(Constants::NahdXml::xmlKeyBandSolo(1), 1.0f);
    set(Constants::NahdXml::xmlKeyMonoBass(), 1.0f);
    set(Constants::NahdXml::xmlKeyMonoFreq(), 0.42f);
    set(Constants::NahdXml::xmlKeyGain(), 0.7f);
    deviceServiceOut.sendEffectRack().setEffect(0, stereoWidth);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<StereoWidener>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), StereoWidener::typeIdString());

    const auto compareParameter = [&restored](const QString & key, float expected) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY(p.has_value());
        QVERIFY(std::abs(p->get().value() - expected) < 0.01f);
    };

    compareParameter(Constants::NahdXml::xmlKeyCrossoverFreq(0), 0.3f);
    compareParameter(Constants::NahdXml::xmlKeyCrossoverFreq(1), 0.85f);
    compareParameter(Constants::NahdXml::xmlKeyBandWidth(0), 0.0f);
    compareParameter(Constants::NahdXml::xmlKeyBandWidth(1), 0.55f);
    compareParameter(Constants::NahdXml::xmlKeyBandWidth(2), 0.9f);
    compareParameter(Constants::NahdXml::xmlKeyBandSolo(1), 1.0f);
    compareParameter(Constants::NahdXml::xmlKeyMonoBass(), 1.0f);
    compareParameter(Constants::NahdXml::xmlKeyMonoFreq(), 0.42f);
    compareParameter(Constants::NahdXml::xmlKeyGain(), 0.7f);

    // The bands that were left alone must come back at their defaults rather than at a neighbour's value.
    compareParameter(Constants::NahdXml::xmlKeyBandSolo(0), 0.0f);
    compareParameter(Constants::NahdXml::xmlKeyBandSolo(2), 0.0f);
}

void XmlSerializationTest::test_toXmlFromXml_earlyReflectionsEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto reflections = std::make_shared<EarlyReflections>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = reflections->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeySize(), 0.62f);
    set(Constants::NahdXml::xmlKeyPreDelay(), 0.31f);
    set(Constants::NahdXml::xmlKeyDamping(), 0.77f);
    set(Constants::NahdXml::xmlKeyWidth(), 0.9f);
    set(Constants::NahdXml::xmlKeyHpfCutoff(), 0.45f);
    set(Constants::NahdXml::xmlKeyDiffusion(), 0.58f);
    set(Constants::NahdXml::xmlKeyMix(), 0.35f);
    deviceServiceOut.sendEffectRack().setEffect(0, reflections);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<EarlyReflections>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), EarlyReflections::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySize()) - 0.62f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyPreDelay()) - 0.31f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDamping()) - 0.77f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyWidth()) - 0.9f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyHpfCutoff()) - 0.45f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDiffusion()) - 0.58f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMix()) - 0.35f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_analogFuzzEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto analogFuzz = std::make_shared<AnalogFuzz>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = analogFuzz->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyDrive(), 0.72f);
    set(Constants::NahdXml::xmlKeyFuzz(), 0.31f);
    set(Constants::NahdXml::xmlKeyBias(), 0.66f);
    set(Constants::NahdXml::xmlKeyCutoff(), 0.44f);
    set(Constants::NahdXml::xmlKeyResonance(), 0.88f);
    set(Constants::NahdXml::xmlKeyMix(), 0.55f);
    deviceServiceOut.sendEffectRack().setEffect(0, analogFuzz);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<AnalogFuzz>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), AnalogFuzz::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDrive()) - 0.72f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyFuzz()) - 0.31f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyBias()) - 0.66f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyCutoff()) - 0.44f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyResonance()) - 0.88f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMix()) - 0.55f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_gainEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto gain = std::make_shared<Gain>();
    if (auto p = gain->parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
        p->get().setValue(-6.0f / 48.0f + 0.5f);
    }
    deviceServiceOut.insertEffectRack().setEffect(0, gain);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.insertEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<Gain>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Gain::typeIdString());
    QVERIFY(std::abs(restored->gainDb() + 6.0f) < 0.05f);
    QCOMPARE(restored->id(), gain->id());
}

void XmlSerializationTest::test_toXmlFromXml_monitorEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto monitor = std::make_shared<Monitor>();
    if (auto p = monitor->parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
        p->get().setValue(static_cast<float>(Monitor::Mode::Side));
    }
    // The insert rack, because that is the only place a Monitor does anything: a send is parallel,
    // and folding a parallel bus to mono says nothing about the mix.
    deviceServiceOut.insertEffectRack().setEffect(0, monitor);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.insertEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<Monitor>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Monitor::typeIdString());
    // Deserialization syncs the effect, so the mode is in effect and not just stored.
    QCOMPARE(restored->mode(), Monitor::Mode::Side);
}

void XmlSerializationTest::test_toXmlFromXml_dimensionEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto dimension = std::make_shared<Dimension>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = dimension->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyDetune(), 0.44f);
    set(Constants::NahdXml::xmlKeyAmount(), 0.66f);
    set(Constants::NahdXml::xmlKeyHpfCutoff(), 0.81f);
    set(Constants::NahdXml::xmlKeySolo(), 1.0f);
    deviceServiceOut.sendEffectRack().setEffect(0, dimension);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<Dimension>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Dimension::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDetune()) - 0.44f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyAmount()) - 0.66f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyHpfCutoff()) - 0.81f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySolo()) - 1.0f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_doublerEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto doubler = std::make_shared<Doubler>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = doubler->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyMode(), 1.0f);
    set(Constants::NahdXml::xmlKeyDelayTime(), 0.37f);
    set(Constants::NahdXml::xmlKeyDepth(), 0.52f);
    set(Constants::NahdXml::xmlKeyAmount(), 0.66f);
    set(Constants::NahdXml::xmlKeyHpfCutoff(), 0.81f);
    set(Constants::NahdXml::xmlKeySolo(), 1.0f);
    deviceServiceOut.sendEffectRack().setEffect(0, doubler);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<Doubler>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Doubler::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyMode()) - 1.0f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDelayTime()) - 0.37f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDepth()) - 0.52f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyAmount()) - 0.66f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyHpfCutoff()) - 0.81f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySolo()) - 1.0f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_compressor2AEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    const std::vector<std::pair<QString, float>> values {
        { C::xmlKeyPeakReduction(), 0.63f },
        { C::xmlKeyGain(), 0.71f },
        { C::xmlKeyMode(), 1.0f },
        { C::xmlKeyHpfCutoff(), 0.55f },
        { C::xmlKeyStereoLink(), 0.0f },
        { C::xmlKeyMix(), 0.42f },
        { C::xmlKeySolo(), 1.0f },
    };
    auto compressor = std::make_shared<Compressor2A>();
    for (auto && [key, value] : values) {
        if (auto p = compressor->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.insertEffectRack().setEffect(0, compressor);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Compressor2A>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Compressor2A::typeIdString());
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        QVERIFY2(std::abs(p->get().value() - value) < 0.001f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_compressor76Effect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    const std::vector<std::pair<QString, float>> values {
        { C::xmlKeyInputGain(), 0.68f },
        { C::xmlKeyGain(), 0.37f },
        { C::xmlKeyAttack(), 0.29f },
        { C::xmlKeyRelease(), 0.74f },
        { C::xmlKeyRatio(), static_cast<float>(Compressor76::Ratio::All) },
        { C::xmlKeyMode(), static_cast<float>(Compressor76::Character::BlueStripe) },
        { C::xmlKeyHpfCutoff(), 0.55f },
        { C::xmlKeyStereoLink(), 0.0f },
        { C::xmlKeyMix(), 0.42f },
    };
    auto compressor = std::make_shared<Compressor76>();
    for (auto && [key, value] : values) {
        if (auto p = compressor->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.insertEffectRack().setEffect(0, compressor);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<Compressor76>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Compressor76::typeIdString());
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        QVERIFY2(std::abs(p->get().value() - value) < 0.001f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_compressorVcaEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    const std::vector<std::pair<QString, float>> values {
        { C::xmlKeyThreshold(), 0.35f },
        { C::xmlKeyMakeup(), 0.62f },
        { C::xmlKeyRatio(), static_cast<float>(CompressorVca::Ratio::TenToOne) },
        { C::xmlKeyAttack(), static_cast<float>(CompressorVca::Attack::Ms30) },
        { C::xmlKeyRelease(), static_cast<float>(CompressorVca::Release::Ms600) },
        { C::xmlKeyMode(), static_cast<float>(CompressorVca::ReleaseMode::BpmAuto) },
        { C::xmlKeyHpfCutoff(), 0.48f },
        { C::xmlKeyDrive(), 0.75f },
        { C::xmlKeyStereoLink(), 0.0f },
        { C::xmlKeyMix(), 0.55f },
    };
    auto compressor = std::make_shared<CompressorVca>();
    for (auto && [key, value] : values) {
        if (auto p = compressor->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.insertEffectRack().setEffect(0, compressor);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<CompressorVca>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), CompressorVca::typeIdString());
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        QVERIFY2(std::abs(p->get().value() - value) < 0.001f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_deEsserEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    namespace C = Constants::NahdXml;
    const std::vector<std::pair<QString, float>> values {
        { C::xmlKeyFilterType(), static_cast<float>(DeEsser::FilterType::Bell) },
        { C::xmlKeyMode(), static_cast<float>(DeEsser::DetectorMode::Absolute) },
        { C::xmlKeyStereoMode(), static_cast<float>(DeEsser::StereoMode::Mid) },
        { C::xmlKeyListen(), static_cast<float>(DeEsser::ListenMode::Delta) },
        { C::xmlKeyFrequency(), 0.64f },
        { C::xmlKeyQ(), 0.42f },
        { C::xmlKeyThreshold(), 0.55f },
        { C::xmlKeyRange(), 0.45f },
        { C::xmlKeyRatio(), 0.35f },
        { C::xmlKeyAttack(), 0.25f },
        { C::xmlKeyRelease(), 0.50f },
    };
    auto deEsser = std::make_shared<DeEsser>();
    for (auto && [key, value] : values) {
        if (auto p = deEsser->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    }
    deviceServiceOut.insertEffectRack().setEffect(0, deEsser);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto restored = std::dynamic_pointer_cast<DeEsser>(deviceServiceIn.insertEffectRack().effect(0));
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), DeEsser::typeIdString());
    for (auto && [key, value] : values) {
        const auto p = restored->parameter(key.toStdString());
        QVERIFY2(p, qPrintable(key));
        QVERIFY2(std::abs(p->get().value() - value) < 0.001f, qPrintable(key + ": " + QString::number(p->get().value())));
    }
}

void XmlSerializationTest::test_toXmlFromXml_crossfeedEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto crossfeed = std::make_shared<Crossfeed>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = crossfeed->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeyAmount(), 0.42f);
    set(Constants::NahdXml::xmlKeyDelay(), 0.33f);
    set(Constants::NahdXml::xmlKeyCutoff(), 0.77f);
    deviceServiceOut.sendEffectRack().setEffect(0, crossfeed);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<Crossfeed>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Crossfeed::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyAmount()) - 0.42f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDelay()) - 0.33f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyCutoff()) - 0.77f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_referenceEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto reference = std::make_shared<Reference>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = reference->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    // The environment is what a project stores about this effect, so it is the value that matters
    // most here: a number that moved would open a song on the wrong system.
    set(Constants::NahdXml::xmlKeyEnvironment(), 2.0f);
    set(Constants::NahdXml::xmlKeyAmount(), 0.75f);
    set(Constants::NahdXml::xmlKeyRoom(), 0.25f);
    set(Constants::NahdXml::xmlKeyDynamics(), 0.5f);
    deviceServiceOut.sendEffectRack().setEffect(0, reference);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<Reference>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), Reference::typeIdString());
    QCOMPARE(restored->environment().name, referenceEnvironments().at(2).name);

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyAmount()) - 0.75f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyRoom()) - 0.25f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyDynamics()) - 0.5f) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_stereoFieldMeterEffect_shouldLoadCorrectly()
{
    EffectFactory::init();

    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    auto meter = std::make_shared<StereoFieldMeter>();
    const auto set = [&](const QString & key, float value) {
        if (auto p = meter->parameter(key.toStdString()); p) {
            p->get().setValue(value);
        }
    };
    set(Constants::NahdXml::xmlKeySpeed(), 2.0f);
    set(Constants::NahdXml::xmlKeyZoom(), 0.72f);
    set(Constants::NahdXml::xmlKeyShowGuides(), 0.0f);
    deviceServiceOut.sendEffectRack().setEffect(0, meter);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    const auto restored = std::dynamic_pointer_cast<StereoFieldMeter>(effect);
    QVERIFY(restored);
    QCOMPARE(restored->typeId(), StereoFieldMeter::typeIdString());

    const auto value = [&](const QString & key) {
        const auto p = restored->parameter(key.toStdString());
        return p ? p->get().value() : -1.0f;
    };
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeySpeed()) - 2.0f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyZoom()) - 0.72f) < 0.01f);
    QVERIFY(std::abs(value(Constants::NahdXml::xmlKeyShowGuides())) < 0.01f);
}

void XmlSerializationTest::test_toXmlFromXml_lufsMeterEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    deviceServiceOut.sendEffectRack().setEffect(0, std::make_shared<LufsMeter>());

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), LufsMeter::typeIdString());
    QVERIFY(std::dynamic_pointer_cast<LufsMeter>(effect));
}

void XmlSerializationTest::test_toXmlFromXml_dbtpMeterEffect_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    deviceServiceOut.sendEffectRack().setEffect(0, std::make_shared<DbTpMeter>());

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    const auto effect = deviceServiceIn.sendEffectRack().effect(0);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), DbTpMeter::typeIdString());
    QVERIFY(std::dynamic_pointer_cast<DbTpMeter>(effect));
}

void XmlSerializationTest::test_toXmlFromXml_delayEffectRack_shouldLoadCorrectly()
{
    const auto engineOut = std::make_shared<AudioEngine>();
    DeviceService deviceServiceOut { engineOut, std::make_shared<DataService>() };

    // Add a delay effect to slot 1 of master send rack
    auto delay = std::make_shared<Delay>();
    delay->setType(Delay::Type::PingPong);
    delay->setTime(0.5);
    delay->setFeedback(0.7);
    delay->setDepth(0.8);
    delay->setMix(0.4);
    delay->setSync(true);
    delay->setSyncDivision(0.25);
    delay->setFeedbackLpf(0.6);
    delay->setFeedbackHpf(0.1);
    // Important: sync() must be called to update the Parameter values from internal state before serialization
    // OR, we should set the parameter values directly if that's how it's normally done.
    // Actually, in normal usage, the UI sets parameters, which are then synced to internal state.
    // For the test, we can set parameters and then check if they persist.
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelayType().toStdString()); p)
        p->get().setFromXml(2);
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelayTime().toStdString()); p)
        p->get().setValue(0.05f); // 0.5s
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelayFeedback().toStdString()); p)
        p->get().setValue(0.7f);
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelayDepth().toStdString()); p)
        p->get().setValue(0.8f);
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelayMix().toStdString()); p)
        p->get().setValue(0.4f);
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelaySync().toStdString()); p)
        p->get().setValue(1.0f);
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelaySyncDivision().toStdString()); p)
        p->get().setValue(0.25f);
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString()); p)
        p->get().setValue(0.6f);
    if (const auto p = delay->parameter(Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString()); p)
        p->get().setValue(0.1f);

    deviceServiceOut.sendEffectRack().setEffect(1, delay);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    const auto engineIn = std::make_shared<AudioEngine>();
    DeviceService deviceServiceIn { engineIn, std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    auto effect = deviceServiceIn.sendEffectRack().effect(1);
    QVERIFY(effect);
    QCOMPARE(effect->typeId(), Delay::typeIdString());

    // Verify parameter values
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelayType().toStdString()); p)
        QCOMPARE(p->get().xmlValue(), 2);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelayTime().toStdString()); p)
        QCOMPARE(p->get().value(), 0.05f);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelayFeedback().toStdString()); p)
        QCOMPARE(p->get().value(), 0.7f);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelayDepth().toStdString()); p)
        QCOMPARE(p->get().value(), 0.8f);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelayMix().toStdString()); p)
        QCOMPARE(p->get().value(), 0.4f);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelaySync().toStdString()); p)
        QCOMPARE(p->get().value(), 1.0f);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelaySyncDivision().toStdString()); p)
        QCOMPARE(p->get().value(), 0.25f);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelayFeedbackLpf().toStdString()); p)
        QCOMPARE(p->get().value(), 0.6f);
    if (const auto p = effect->parameter(Constants::NahdXml::xmlKeyDelayFeedbackHpf().toStdString()); p)
        QCOMPARE(p->get().value(), 0.1f);
}

void XmlSerializationTest::test_fromXml_samplerDevice_missingId_shouldNotThrow()
{
    const auto xml = QString(R"XML(
<Project applicationName="Noteahead" applicationVersion="2.0.0" fileFormatVersion="1.0">
    <Song beatsPerMinute="120" linesPerBeat="8">
        <Devices>
            <Sampler>
                <Sample note="60" path="test.wav"/>
            </Sampler>
        </Devices>
        <Patterns>
            <Pattern index="0" lineCount="64" name="" trackCount="8">
                <Tracks/>
            </Pattern>
        </Patterns>
    </Song>
</Project>
)XML");

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    auto samplerIn = std::make_shared<SamplerDevice>(Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>());
    deviceServiceIn.setDevice(0, samplerIn);

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);

    // This should not throw anymore
    editorServiceIn.fromXml(xml);

    QCOMPARE(samplerIn->id(), 0); // Default value
}

void XmlSerializationTest::test_toXmlFromXml_audioRecorder_shouldLoadAudioRecorder()
{
    QTemporaryFile tempFile;
    QVERIFY(tempFile.open());
    const auto fileName = tempFile.fileName();
    const quint64 startTick = 480;
    const quint64 endTick = 960;

    auto settingsService = std::make_shared<SettingsService>();
    auto engine = std::make_shared<AudioEngine>();
    auto jackService = std::make_shared<JackService>(settingsService, engine);
    auto audioServiceOut = std::make_shared<DummyAudioService>(settingsService, jackService, engine);
    audioServiceOut->setLatestRecordingInfo(fileName, startTick, endTick);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QObject::connect(&editorServiceOut, &EditorService::audioRecorderSerializationRequested, audioServiceOut.get(), &AudioService::serializeToXml);

    const auto xml = editorServiceOut.toXml();

    auto audioServiceIn = std::make_shared<DummyAudioService>(settingsService, jackService, engine);
    EditorService editorServiceIn { std::make_shared<SelectionService>(), settingsService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    QObject::connect(&editorServiceIn, &EditorService::audioRecorderDeserializationRequested, audioServiceIn.get(), &AudioService::deserializeFromXml);

    editorServiceIn.fromXml(xml);

    QCOMPARE(audioServiceIn->latestRecordingFileName(), fileName);
    QCOMPARE(audioServiceIn->latestRecordingStartTick(), startTick);
    QCOMPARE(audioServiceIn->latestRecordingEndTick(), endTick);
}

void XmlSerializationTest::test_fromXml_missingPatterns_shouldRemoveThemFromPlayOrder()
{
    // Construct XML with PlayOrder pointing to pattern 1, but pattern 1 is missing
    const auto xml = QString(R"XML(
<Project applicationName="Noteahead" applicationVersion="2.0.0" fileFormatVersion="1.0">
    <Song beatsPerMinute="120" linesPerBeat="8">
        <PlayOrder>
            <Position index="0" pattern="0"/>
            <Position index="1" pattern="1"/>
        </PlayOrder>
        <Patterns>
            <Pattern index="0" lineCount="64" name="" trackCount="8">
                <Tracks/>
            </Pattern>
        </Patterns>
    </Song>
</Project>
)XML");

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    // Pattern 1 should be removed from PlayOrder, so length should be 1
    QCOMPARE(editorServiceIn.songLength(), 1);
    QCOMPARE(editorServiceIn.patternAtSongPosition(0), 0);
}

void XmlSerializationTest::test_fromXml_legacyLength_shouldBeSupported()
{
    // Construct XML with legacy 'length' attribute
    const auto xml = QString(R"XML(
<Project applicationName="Noteahead" applicationVersion="2.0.0" fileFormatVersion="1.0">
    <Song beatsPerMinute="120" linesPerBeat="8" length="5">
        <Patterns>
            <Pattern index="0" lineCount="64" name="" trackCount="8">
                <Tracks/>
            </Pattern>
        </Patterns>
    </Song>
</Project>
)XML");

    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    editorServiceIn.fromXml(xml);

    // length="5" should be respected
    QCOMPARE(editorServiceIn.songLength(), 5);
}

void XmlSerializationTest::test_stringVoice_legacyFemale8_shouldLoadAsUpperMale8()
{
    // The Human Voice section follows the hardware's two switches now: Lower carries Male 8' and 4',
    // Upper carries Male 8' and Female 4'. There is no Female 8' on a VC340, so that register
    // became the upper register's Male 8' and a project written before the change has to find its
    // value there.
    StringVoiceDevice device { "Test StringVoice" };

    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "Test StringVoice");
    writer.writeAttribute(Constants::NahdXml::xmlKeyTypeName(), Constants::NahdXml::xmlValueSynths());
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "voiceFemale8");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "70"); // 0.7 internal
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters
    writer.writeEndElement(); // Device

    NahdXmlReader reader { xml };
    while (!reader.atEnd()) {
        if (reader.readNextStartElement() && reader.name() == Constants::NahdXml::xmlKeyDevice()) {
            device.deserializeFromXml(reader);
        }
    }

    QCOMPARE(device.voiceUpperMale8(), 0.7f);
}

void XmlSerializationTest::test_stringVoiceV2_shouldRoundTripThroughTheFactory()
{
    // Covers the factory registration as well as the parameters: a V2 device has to come back as a
    // V2 device and not as the V1 it was copied from.
    StringVoiceV2Device device { "Test StringVoiceV2" };
    device.setStringsUpper(false);
    device.setStringsLower(true);
    device.setStringsTone(0.25f);
    device.setStringsBalance(0.4f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    QVERIFY(reader.readNextStartElement());
    QCOMPARE(reader.name(), Constants::NahdXml::xmlKeyDevice());

    StringVoiceV2Device restored { "Restored" };
    restored.deserializeFromXml(reader);

    QCOMPARE(restored.stringsUpper(), false);
    QCOMPARE(restored.stringsLower(), true);
    QCOMPARE(restored.stringsTone(), 0.25f);
    QCOMPARE(restored.stringsBalance(), 0.4f);
    QCOMPARE(restored.typeId(), StringVoiceV2Device::typeIdString());
    QVERIFY(restored.typeId() != StringVoiceDevice::typeIdString());
}

void XmlSerializationTest::test_stringVoiceV3_shouldRoundTripThroughTheFactory()
{
    // Covers the factory registration as well as the parameters. The type ids matter more here than
    // usual: V3 differs from V2 only in how its sections are routed, so a V3 that came back as a V2
    // would load without complaint and quietly sound wrong.
    StringVoiceV3Device device { "Test StringVoiceV3" };
    device.setStringsUpper(false);
    device.setStringsLower(true);
    device.setStringsTone(0.25f);
    device.setStringsBalance(0.4f);
    device.setEnsembleEnabled(false);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    QVERIFY(reader.readNextStartElement());
    QCOMPARE(reader.name(), Constants::NahdXml::xmlKeyDevice());

    StringVoiceV3Device restored { "Restored" };
    restored.deserializeFromXml(reader);

    QCOMPARE(restored.stringsUpper(), false);
    QCOMPARE(restored.stringsLower(), true);
    QCOMPARE(restored.stringsTone(), 0.25f);
    QCOMPARE(restored.stringsBalance(), 0.4f);
    QCOMPARE(restored.ensembleEnabled(), false);
    QCOMPARE(restored.typeId(), StringVoiceV3Device::typeIdString());
    QVERIFY(restored.typeId() != StringVoiceV2Device::typeIdString());
    QVERIFY(restored.typeId() != StringVoiceDevice::typeIdString());
}

void XmlSerializationTest::test_stringVoiceV3_legacyXml_shouldLoadIdentically()
{
    DeviceFactory::init();

    QString xml;
    {
        NahdXmlWriter writer { xml };
        writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
        writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "Saved V3");
        writer.writeAttribute(Constants::NahdXml::xmlKeyTypeName(), Constants::NahdXml::xmlValueSynths());
        writer.writeAttribute(Constants::NahdXml::xmlKeyTypeId(), "3b6571a4-fe03-4762-94c0-0c98db013ffe");
        writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

        const auto writeParam = [&](const QString & key, const QString & valueType, const QString & val) {
            writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
            writer.writeAttribute(Constants::NahdXml::xmlKeyName(), key);
            writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), valueType);
            writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), val);
            writer.writeEndElement();
        };

        writeParam(Constants::NahdXml::xmlKeyStringsBalance(), Constants::NahdXml::xmlValueFloat(), "42");
        writeParam(Constants::NahdXml::xmlKeyVoiceBalance(), Constants::NahdXml::xmlValueFloat(), "83");
        writeParam(Constants::NahdXml::xmlKeyStringsUpper(), Constants::NahdXml::xmlValueBool(), "0");
        writeParam(Constants::NahdXml::xmlKeyStringsLower(), Constants::NahdXml::xmlValueBool(), "1");
        writeParam(Constants::NahdXml::xmlKeyStringsTone(), Constants::NahdXml::xmlValueFloat(), "37");
        writeParam(Constants::NahdXml::xmlKeyVelocitySensitivity(), Constants::NahdXml::xmlValueFloat(), "65");
        writeParam(Constants::NahdXml::xmlKeyStringsAttack(), Constants::NahdXml::xmlValueFloat(), "15");
        writeParam(Constants::NahdXml::xmlKeyStringsRelease(), Constants::NahdXml::xmlValueFloat(), "55");
        writeParam(Constants::NahdXml::xmlKeyVoiceMale8(), Constants::NahdXml::xmlValueFloat(), "90");
        writeParam(Constants::NahdXml::xmlKeyVoiceMale4(), Constants::NahdXml::xmlValueFloat(), "25");
        writeParam(Constants::NahdXml::xmlKeyVoiceUpperMale8(), Constants::NahdXml::xmlValueFloat(), "72");
        writeParam(Constants::NahdXml::xmlKeyVoiceFemale4(), Constants::NahdXml::xmlValueFloat(), "44");
        writeParam(Constants::NahdXml::xmlKeyVoiceAttack(), Constants::NahdXml::xmlValueFloat(), "30");
        writeParam(Constants::NahdXml::xmlKeyVoiceRelease(), Constants::NahdXml::xmlValueFloat(), "60");
        writeParam(Constants::NahdXml::xmlKeyVibratoRate(), Constants::NahdXml::xmlValueFloat(), "48");
        writeParam(Constants::NahdXml::xmlKeyVibratoDepth(), Constants::NahdXml::xmlValueFloat(), "35");
        writeParam(Constants::NahdXml::xmlKeyVibratoDelay(), Constants::NahdXml::xmlValueFloat(), "20");
        writeParam(Constants::NahdXml::xmlKeyEnsembleEnabled(), Constants::NahdXml::xmlValueBool(), "1");
        writeParam(Constants::NahdXml::xmlKeyEnsembleMode(), Constants::NahdXml::xmlValueInt(), "2");
        writeParam(Constants::NahdXml::xmlKeyVocoderEnabled(), Constants::NahdXml::xmlValueBool(), "0");
        writeParam(Constants::NahdXml::xmlKeyVocoderSidechain(), Constants::NahdXml::xmlValueInt(), "-1");
        writeParam(Constants::NahdXml::xmlKeyLpfCutoff(), Constants::NahdXml::xmlValueFloat(), "7500");
        writeParam(Constants::NahdXml::xmlKeyHpfCutoff(), Constants::NahdXml::xmlValueFloat(), "1200");
        writeParam(Constants::NahdXml::xmlKeyPanSpread(), Constants::NahdXml::xmlValueFloat(), "6400");

        writer.writeEndElement(); // Parameters
        writer.writeEndElement(); // Device
    }

    NahdXmlReader reader { xml };
    QVERIFY(reader.readNextStartElement());
    QCOMPARE(reader.name(), Constants::NahdXml::xmlKeyDevice());

    const auto typeId { reader.attribute(Constants::NahdXml::xmlKeyTypeId()).toString() };
    const auto name { reader.attribute(Constants::NahdXml::xmlKeyName()).toString() };
    auto created { DeviceFactory::createDevice(typeId.toStdString(), name.toStdString()) };
    auto v3 { std::dynamic_pointer_cast<StringVoiceV3Device>(created) };
    QVERIFY(v3 != nullptr);

    v3->deserializeFromXml(reader);

    QCOMPARE(v3->typeId(), StringVoiceV3Device::typeIdString());
    QCOMPARE(v3->stringsBalance(), 0.42f);
    QCOMPARE(v3->voiceBalance(), 0.83f);
    QCOMPARE(v3->stringsUpper(), false);
    QCOMPARE(v3->stringsLower(), true);
    QCOMPARE(v3->stringsTone(), 0.37f);
    QCOMPARE(v3->velocitySensitivity(), 0.65f);
    QCOMPARE(v3->stringsAttack(), 0.15f);
    QCOMPARE(v3->stringsRelease(), 0.55f);
    QCOMPARE(v3->voiceMale8(), 0.90f);
    QCOMPARE(v3->voiceMale4(), 0.25f);
    QCOMPARE(v3->voiceUpperMale8(), 0.72f);
    QCOMPARE(v3->voiceFemale4(), 0.44f);
    QCOMPARE(v3->voiceAttack(), 0.30f);
    QCOMPARE(v3->voiceRelease(), 0.60f);
    QCOMPARE(v3->vibratoRate(), 0.48f);
    QCOMPARE(v3->vibratoDepth(), 0.35f);
    QCOMPARE(v3->vibratoDelay(), 0.20f);
    QCOMPARE(v3->ensembleEnabled(), true);
    QCOMPARE(v3->ensembleMode(), 2);
    QCOMPARE(v3->vocoderEnabled(), false);
    QCOMPARE(v3->vocoderSidechain(), -1);
    QCOMPARE(v3->lpfCutoff(), 0.75f);
    QCOMPARE(v3->hpfCutoff(), 0.12f);
    QCOMPARE(v3->panSpread(), 0.64f);

    // Neutral pitch bend guarantees identical deterministic rendering of saved V3 projects
    v3->setSampleRate(44100);
    v3->resetAudio();
    v3->processMidiNoteOn(48, 100);
    v3->processMidiNoteOn(60, 100);
    constexpr uint32_t frameCount { 4096 };
    std::vector<double> buffer(static_cast<size_t>(frameCount) * 2, 0.0);
    AudioContext ctx { std::span(buffer.data(), buffer.size()), frameCount, 44100 };
    v3->processAudio(ctx);
    bool hasNonZero = false;
    for (double s : buffer) {
        if (std::abs(s) > 1e-4) {
            hasNonZero = true;
            break;
        }
    }
    QVERIFY(hasNonZero);
}

void XmlSerializationTest::test_stringVoiceV4_shouldRoundTripThroughTheFactory()
{
    StringVoiceV4Device device { "Test StringVoiceV4" };
    device.setStringsUpper(false);
    device.setStringsLower(true);
    device.setStringsTone(0.25f);
    device.setStringsBalance(0.4f);
    device.setEnsembleEnabled(false);
    device.setPitchBendRange(7);
    device.setVocoderSibilance(0.6f);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }

    NahdXmlReader reader { xml };
    QVERIFY(reader.readNextStartElement());
    QCOMPARE(reader.name(), Constants::NahdXml::xmlKeyDevice());

    StringVoiceV4Device restored { "Restored" };
    restored.deserializeFromXml(reader);

    QCOMPARE(restored.stringsUpper(), false);
    QCOMPARE(restored.stringsLower(), true);
    QCOMPARE(restored.stringsTone(), 0.25f);
    QCOMPARE(restored.stringsBalance(), 0.4f);
    QCOMPARE(restored.ensembleEnabled(), false);
    QCOMPARE(restored.pitchBendRange(), 7);
    QCOMPARE(restored.vocoderSibilance(), 0.6f);
    QCOMPARE(restored.typeId(), StringVoiceV4Device::typeIdString());
    QVERIFY(restored.typeId() != StringVoiceV3Device::typeIdString());
}

void XmlSerializationTest::test_wavetableSynth_legacyNames_shouldLoadCorrectly()
{
    WavetableSynthDevice synth("TestWavetable");

    // Create legacy XML
    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "TestWavetable");
    writer.writeAttribute(Constants::NahdXml::xmlKeyTypeName(), Constants::NahdXml::xmlValueSynths());

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    // Legacy key: wavetableSynthAmpAttack
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "wavetableSynthAmpAttack");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "5000"); // 0.5 internal
    writer.writeEndElement();

    // Legacy key: wavetableSynthLpfCutoff
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "wavetableSynthLpfCutoff");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "3000"); // 0.3 internal
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters
    writer.writeEndElement(); // Device

    NahdXmlReader reader { xml };
    while (!reader.atEnd()) {
        if (reader.readNextStartElement() && reader.name() == Constants::NahdXml::xmlKeyDevice()) {
            synth.deserializeFromXml(reader);
        }
    }

    QCOMPARE(synth.ampAttack(), 0.5f);
    QCOMPARE(synth.lpfCutoff(), 0.3f);
}

void XmlSerializationTest::test_wavetableSynth_legacyWavetableRange_shouldPreserveSelection()
{
    // A project saved when only two sets existed stores the narrower range alongside the value. The
    // selection is an ordinal into an append-only list, so it has to survive the list growing, and
    // the stored range must not limit what the device can be switched to afterwards.
    WavetableSynthDevice synth("TestWavetable");

    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyDevice());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "TestWavetable");
    writer.writeAttribute(Constants::NahdXml::xmlKeyTypeName(), Constants::NahdXml::xmlValueSynths());
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "wavetableSynthWavetableIndex");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueInt());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "1"); // Spectral Additive
    writer.writeAttribute(Constants::NahdXml::xmlKeyMin(), "0");
    writer.writeAttribute(Constants::NahdXml::xmlKeyMax(), "1"); // The old end of the list
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters
    writer.writeEndElement(); // Device

    NahdXmlReader reader { xml };
    while (!reader.atEnd()) {
        if (reader.readNextStartElement() && reader.name() == Constants::NahdXml::xmlKeyDevice()) {
            synth.deserializeFromXml(reader);
        }
    }

    QCOMPARE(synth.wavetableIndex(), 1);
    QCOMPARE(synth.wavetableNames().at(0), std::string { "Classic Morph" });
    QCOMPARE(synth.wavetableNames().at(1), std::string { "Spectral Additive" });

    // The sets added since must still be reachable on a project saved before they existed.
    synth.setWavetableIndex(static_cast<int>(synth.wavetableNames().size()) - 1);
    QCOMPARE(synth.wavetableIndex(), static_cast<int>(synth.wavetableNames().size()) - 1);
}

void XmlSerializationTest::test_eq8BandParametric_legacyNames_shouldLoadCorrectly()
{
    Eq8BandParametric effect;

    // Create legacy XML
    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    // Legacy key: eq8BandParametricBand1Type
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "eq8BandParametricBand1Type");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueInt());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "2"); // HighPass
    writer.writeEndElement();

    // Legacy key: eq8BandParametricBand2Freq
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "eq8BandParametricBand2Freq");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "10010"); // 0.5 internal (range 20-20000)
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters

    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        effect.deserializeParametersFromXml(reader);
    }

    if (auto p = effect.parameter(Constants::NahdXml::xmlKeyBandType(0).toStdString()); p) {
        QCOMPARE(p->get().xmlValue(), 2);
    }
    if (auto p = effect.parameter(Constants::NahdXml::xmlKeyBandFreq(1).toStdString()); p) {
        QCOMPARE(p->get().value(), 0.5f);
    }
}

namespace {

//! Writes one parameter as an older Noteahead wrote it: the stored value, and the range it was
//! stored against. The range matters -- it is what the loader reconstructs the position from before
//! the legacy converter maps that position into the new range.
QString legacyParameterXml(const QString & name, const QString & value, const QString & min, const QString & max)
{
    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), name);
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), value);
    writer.writeAttribute(Constants::NahdXml::xmlKeyMin(), min);
    writer.writeAttribute(Constants::NahdXml::xmlKeyMax(), max);
    writer.writeEndElement();
    writer.writeEndElement();
    return xml;
}

void loadParameters(Effect & effect, const QString & xml)
{
    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        effect.deserializeParametersFromXml(reader);
    }
}

} // namespace

void XmlSerializationTest::test_drive_legacyDrive_shouldKeepItsGain()
{
    // The control was 1x to 10x, linear in gain, and is now 40 dB linear in dB. A project saved
    // against the old one has to come out at the gain it had, not at the same knob position.
    Drive effect;
    loadParameters(effect, legacyParameterXml(Constants::NahdXml::xmlKeyDrive(), "50", "0", "100"));

    const auto p = effect.parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString());
    QVERIFY(p.has_value());

    // Half travel used to mean 1 + 0.5 * 9 = 5.5x, which is 14.8 dB.
    const double restoredDb = static_cast<double>(p->get().value()) * 40.0;
    QVERIFY(std::abs(restoredDb - 20.0 * std::log10(5.5)) < 0.05);
}

void XmlSerializationTest::test_drumSynthV2_legacyVoiceLevel_shouldKeepItsGain()
{
    // A voice's level was a linear gain under "level", and is now a fader under "fader". A kit saved
    // against the old one has to come out at the gain it had: 80 %, the old default.
    DrumSynthV2Device device { "Drum Synth V2" };
    const auto prefix = DrumSynthV2::voiceId(0) + "_";
    NahdXmlReader reader { legacyParameterXml(QString::fromStdString(prefix) + Constants::NahdXml::xmlKeyLevel(), "8000", "0", "10000") };
    QVERIFY(reader.readNextStartElement());
    device.deserializeParametersFromXml(reader);

    const auto p = device.parameter(prefix + Constants::NahdXml::xmlKeyFader().toStdString());
    QVERIFY(p.has_value());
    QVERIFY(std::abs(ParameterMapper::mapFader(static_cast<double>(p->get().value())) - 0.8) < 1.0e-3);
}

void XmlSerializationTest::test_saturator_legacyDrive_shouldKeepItsGain()
{
    Saturator effect;
    loadParameters(effect, legacyParameterXml(Constants::NahdXml::xmlKeyDrive(), "600", "0", "2400"));

    const auto p = effect.parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString());
    QVERIFY(p.has_value());

    // A quarter of the old 24 dB range is 6 dB, and 6 dB it must stay.
    QVERIFY(std::abs(static_cast<double>(p->get().value()) * 40.0 - 6.0) < 0.01);
}

void XmlSerializationTest::test_tubeStage_legacyDrive_shouldKeepItsGain()
{
    TubeStage effect;
    loadParameters(effect, legacyParameterXml(Constants::NahdXml::xmlKeyDrive(), "900", "0", "3600"));

    const auto p = effect.parameter(Constants::NahdXml::xmlKeyDriveDb().toStdString());
    QVERIFY(p.has_value());

    // A quarter of the old 36 dB range is 9 dB.
    QVERIFY(std::abs(static_cast<double>(p->get().value()) * 48.0 - 9.0) < 0.01);
}

void XmlSerializationTest::test_chorus_legacyNames_shouldLoadCorrectly()
{
    Chorus effect;

    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "chorusRate");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "600"); // 0.6 internal (range 0-1000)
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "chorusMix");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "750"); // 0.75 internal (range 0-1000)
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters

    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        effect.deserializeParametersFromXml(reader);
    }

    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyRate().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.6f);
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMix().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.75f);
    }
}

void XmlSerializationTest::test_clipper_legacyNames_shouldLoadCorrectly()
{
    Clipper effect;

    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "clipperMode");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueInt());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "0"); // Hard
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "clipperGain");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "0"); // 0.5 internal (mid of range -2400..2400)
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters

    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        effect.deserializeParametersFromXml(reader);
    }

    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMode().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.0f);
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyGain().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.5f);
    }
}

void XmlSerializationTest::test_reverb_legacyNames_shouldLoadCorrectly()
{
    Reverb effect;

    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "reverbSize");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "7500"); // 0.75 internal (range 0-10000)
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "reverbMix");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "3000"); // 0.3 internal (range 0-10000)
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters

    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        effect.deserializeParametersFromXml(reader);
    }

    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeySize().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.75f);
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyMix().toStdString()); p) {
        QCOMPARE(p->get().value(), 0.3f);
    }
}

void XmlSerializationTest::test_allPassFilter_legacyNames_shouldLoadCorrectly()
{
    AllPassFilter effect;

    QString xml;
    NahdXmlWriter writer { xml };
    writer.writeStartElement(Constants::NahdXml::xmlKeyParameters());

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "allPassFilterFrequency");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "1000");
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "allPassFilterQ");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueFloat());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "500");
    writer.writeEndElement();

    writer.writeStartElement(Constants::NahdXml::xmlKeyParameter());
    writer.writeAttribute(Constants::NahdXml::xmlKeyName(), "allPassFilterStages");
    writer.writeAttribute(Constants::NahdXml::xmlKeyParameterValueType(), Constants::NahdXml::xmlValueInt());
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), "3");
    writer.writeEndElement();

    writer.writeEndElement(); // Parameters

    NahdXmlReader reader { xml };
    if (reader.readNextStartElement()) {
        effect.deserializeParametersFromXml(reader);
    }

    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyFrequency().toStdString()); p) {
        QCOMPARE(p->get().xmlValue(), 1000);
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyQ().toStdString()); p) {
        QCOMPARE(p->get().xmlValue(), 500);
    }
    if (const auto p = effect.parameter(Constants::NahdXml::xmlKeyStages().toStdString()); p) {
        QCOMPARE(p->get().xmlValue(), 3);
    }
}

void XmlSerializationTest::test_toXmlFromXml_automationService_parameter_device_shouldRoundTrip()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addParameterAutomation({ 0, AutomationLocation { 1, 2, 0 }, { ParameterAutomation::Target::Owner::Device, "device-uuid", "lpfCutoff" }, ParameterAutomation::Mode::Relative, { 0, 8, 0.0, 1.0 }, {}, {}, true });

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    const auto xml = editorService.toXml();
    QVERIFY(xml.contains(R"(owner="device")"));
    editorService.fromXml(xml);

    QCOMPARE(automationServiceIn.parameterAutomations().size(), size_t { 1 });
    QCOMPARE(automationServiceIn.parameterAutomations().at(0), automationServiceOut.parameterAutomations().at(0));
}

void XmlSerializationTest::test_fromXml_automationService_parameter_withoutOwner_shouldAimAtAnEffect()
{
    AutomationService automationServiceOut { std::make_shared<PropertyService>() };
    automationServiceOut.addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "effect-id", "cutoff" }, ParameterAutomation::Mode::Absolute, { 0, 8, 0.0, 1.0 }, {}, {}, true });

    AutomationService automationServiceIn { std::make_shared<PropertyService>() };
    EditorService editorService { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorService, &EditorService::automationSerializationRequested, &automationServiceOut, &AutomationService::serializeToXml);
    connect(&editorService, &EditorService::automationDeserializationRequested, &automationServiceIn, &AutomationService::deserializeFromXml);

    // Written before devices could be targets, when an automation did not say what it was aimed at
    auto xml = editorService.toXml();
    xml.remove(QRegularExpression { R"( owner="[^"]*")" });
    QVERIFY(!xml.contains("owner="));
    editorService.fromXml(xml);

    QCOMPARE(automationServiceIn.parameterAutomations().at(0).target().owner, ParameterAutomation::Target::Owner::Effect);
    QCOMPARE(automationServiceIn.parameterAutomations().at(0).target().ownerId, std::string { "effect-id" });
}

void XmlSerializationTest::test_toXmlFromXml_audioClips_shouldBeCorrect()
{
    const auto makeEditorService = [] {
        return std::make_unique<EditorService>(std::make_shared<SelectionService>(), std::make_shared<SettingsService>(),
                                               std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>());
    };
    const auto editorServiceOut = makeEditorService();
    QVERIFY(!editorServiceOut->toXml().contains(Constants::NahdXml::xmlKeyAudioClips()));
    QVERIFY(!editorServiceOut->toXml().contains(Constants::NahdXml::xmlKeyAudioPortName()));
    editorServiceOut->setInstrumentPortName(2, "USB MIDI 1");
    editorServiceOut->setAudioPortName(2, "Noteahead Internal Device 3");

    AudioClip first;
    first.id = 1;
    first.filePath = "/audio/bass.wav";
    first.name = "Bass & <friends>";
    first.line = 4;
    first.delayTicks = 3;
    first.startFrame = 1234;
    first.frameCount = 56789;
    first.sampleRate = 44100;
    auto second = first;
    second.id = 2;
    second.line = 32;
    second.startFrame = -120;
    second.gainTenths = -35;
    second.fadeInFrames = 480;
    second.fadeOutFrames = 960;
    second.delayTicks = 0;
    editorServiceOut->setAudioClips({ 0, 2, 0 }, { first, second });
    // The attribute is not the element of the same word
    QVERIFY(editorServiceOut->toXml().contains(QString { " line=\"%1\"" }.arg(first.line)));
    QVERIFY(!editorServiceOut->toXml().contains(" Line=\""));

    const auto editorServiceIn = makeEditorService();
    editorServiceIn->fromXml(editorServiceOut->toXml());

    QCOMPARE(editorServiceIn->audioClips({ 0, 2, 0 }), (AudioClipList { first, second }));
    QCOMPARE(editorServiceIn->instrumentPortName(2), QString { "USB MIDI 1" });
    QCOMPARE(editorServiceIn->audioPortName(2), QString { "Noteahead Internal Device 3" });
    QVERIFY(editorServiceIn->audioPortName(1).isEmpty());
    QVERIFY(editorServiceIn->audioClips({ 0, 1, 0 }).empty());
}

void XmlSerializationTest::test_toXmlFromXml_audioTrackDevice_shouldLoadCorrectly()
{
    DeviceFactory::init();
    DeviceService deviceServiceOut { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    const auto audioTrack = std::make_shared<AudioTrackDevice>("Audio Track");
    audioTrack->setPan(0.25f);
    deviceServiceOut.setDevice(1, audioTrack);

    EditorService editorServiceOut { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceOut, &EditorService::devicesSerializationRequested, &deviceServiceOut, &DeviceService::serializeToXml);
    const auto xml = editorServiceOut.toXml();

    DeviceService deviceServiceIn { std::make_shared<AudioEngine>(), std::make_shared<DataService>() };
    EditorService editorServiceIn { std::make_shared<SelectionService>(), std::make_shared<SettingsService>(), std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<DataService>() };
    connect(&editorServiceIn, &EditorService::devicesDeserializationRequested, &deviceServiceIn, &DeviceService::deserializeFromXml);
    editorServiceIn.fromXml(xml);

    const auto loaded = std::dynamic_pointer_cast<AudioTrackDevice>(deviceServiceIn.device(size_t { 1 }));
    QVERIFY(loaded);
    QCOMPARE(loaded->pan(), 0.25f);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(xml_serialization_test, noteahead::XmlSerializationTest)
