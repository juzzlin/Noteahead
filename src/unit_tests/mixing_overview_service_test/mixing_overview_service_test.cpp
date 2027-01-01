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

#include "mixing_overview_service_test.hpp"

#include "../../application/position.hpp"
#include "../../application/service/automation_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/mixer_service.hpp"
#include "../../application/service/mixing_overview_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/render_service.hpp"
#include "../../application/service/render_worker.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/plugin_type_keys.hpp"
#include "../../common/parameter_mapper.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/devices/modulation_source.hpp"
#include "../../domain/dsp/svf_filter.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/midi/midi_mapping.hpp"
#include "../../domain/tracker/event.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/parameter.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../domain/utility/stereo_analyzer.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/ju_synth_08/ju_synth_08_keys.hpp"
#include "../../plugins/devices/sub_mixer/sub_mixer_device.hpp"
#include "../../plugins/effects/analog_bus/analog_bus.hpp"
#include "../../plugins/effects/auto_ducker/auto_ducker.hpp"
#include "../../plugins/effects/compressor/compressor.hpp"
#include "../../plugins/effects/eq_8_band_parametric/eq_8_band_parametric.hpp"
#include "../../plugins/effects/gain/gain.hpp"
#include "../../plugins/effects/magic_master/magic_master.hpp"
#include "../../plugins/effects/reverb/reverb.hpp"
#include "../../plugins/effects/true_peak_limiter/true_peak_limiter.hpp"
#include "../../view/controllers/mixing_overview_controller.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>

namespace noteahead {

namespace {

class StubDevice : public Device
{
public:
    StubDevice(std::string name, std::string typeName)
      : m_name { std::move(name) }
      , m_typeName { std::move(typeName) }
    {
    }

    std::string name() const override
    {
        return m_name;
    }

    std::string category() const override
    {
        return "Test";
    }

    std::string typeName() const override
    {
        return m_typeName;
    }

    std::string typeId() const override
    {
        return "stub-" + m_typeName;
    }

    void processDeviceMidiNoteOn(uint8_t, uint8_t) override
    {
    }

    void processDeviceMidiNoteOff(uint8_t) override
    {
    }

    void processDeviceMidiCc(uint8_t, uint8_t, uint8_t) override
    {
    }

    void processMidiAllNotesOff() override
    {
    }

    void processAudio(AudioContext & context) override
    {
        if (toneAmplitude <= 0.0 || toneFreqHz <= 0.0 || context.sampleRate == 0) {
            return;
        }
        const double inc { 2.0 * std::numbers::pi * toneFreqHz / static_cast<double>(context.sampleRate) };
        for (uint32_t i = 0; i < context.frameCount; i++) {
            const double sample { toneAmplitude * std::sin(phase) };
            context.buffer[i * 2] += sample;
            context.buffer[i * 2 + 1] += rightPhaseSign * sample;
            phase += inc;
        }
    }

    bool hasActiveAudio() const override
    {
        return producesAudioFlag;
    }

    bool producesAudio() const override
    {
        return producesAudioFlag;
    }

    std::vector<MidiCcController> deviceMidiCcControllers() const override
    {
        return ccControllers;
    }

    bool producesAudioFlag { true };
    std::vector<MidiCcController> ccControllers {};
    double toneFreqHz { 0.0 };
    double toneAmplitude { 0.0 };
    double rightPhaseSign { 1.0 };

private:
    std::string m_name;
    std::string m_typeName;
    double phase { 0.0 };
};

class StubModulatorDevice : public StubDevice, public ModulationSource
{
public:
    StubModulatorDevice(std::string name, std::string typeName)
      : StubDevice { std::move(name), std::move(typeName) }
    {
        producesAudioFlag = false;
    }

    void evaluate(uint64_t, uint32_t, double, double, std::vector<Step> &) override
    {
    }

    std::vector<ParameterAutomation::Target> modulationTargets() const override
    {
        return targets;
    }

    std::vector<ParameterAutomation::Target> targets {};
};

struct Fixture
{
    Fixture()
      : engine { std::make_shared<AudioEngine>() }
      , deviceService { std::make_shared<DeviceService>(engine, std::make_shared<DataService>()) }
      , editorService { std::make_shared<EditorService>() }
      , mixerService { std::make_shared<MixerService>() }
      , sideChainService { std::make_shared<SideChainService>() }
      , automationService { std::make_shared<AutomationService>(std::make_shared<PropertyService>()) }
      , service { std::make_shared<MixingOverviewService>(deviceService, editorService, mixerService, sideChainService, automationService) }
    {
        editorService->initialize();
    }

    std::shared_ptr<StubDevice> addStub(int slot, const std::string & name, const QString & typeName)
    {
        auto dev { std::make_shared<StubDevice>(name, typeName.toStdString()) };
        deviceService->setDevice(static_cast<size_t>(slot), dev);
        return dev;
    }

    void bindTrack(size_t trackIndex, const std::string & portName, uint8_t sampleNote = 60)
    {
        const auto song { editorService->song() };
        song->setInstrument(trackIndex, std::make_shared<Instrument>(QString::fromStdString(portName)));
        NoteData nd { trackIndex, 0 };
        nd.setAsNoteOn(sampleNote, 100);
        song->setNoteDataAtPosition(nd, { 0, trackIndex, 0, 0, 0 });
    }

    std::shared_ptr<AudioEngine> engine;
    std::shared_ptr<DeviceService> deviceService;
    std::shared_ptr<EditorService> editorService;
    std::shared_ptr<MixerService> mixerService;
    std::shared_ptr<SideChainService> sideChainService;
    std::shared_ptr<AutomationService> automationService;
    std::shared_ptr<MixingOverviewService> service;
};

void setEq8Band(Effect & eq, size_t band, SvfFilter::Type type, double hz, double db, double q = 1.414)
{
    namespace C = Constants::NahdXml;
    eq.parameter(C::xmlKeyBandType(band).toStdString())->get().setValue(static_cast<float>(static_cast<int>(type)));
    eq.parameter(C::xmlKeyBandFreq(band).toStdString())->get().setValue(static_cast<float>(ParameterMapper::unmapLogFrequency(hz, 20.0, 20000.0)));
    eq.parameter(C::xmlKeyBandGain(band).toStdString())->get().setValue(static_cast<float>((db + 24.0) / 48.0));
    eq.parameter(C::xmlKeyBandQ(band).toStdString())->get().setValue(static_cast<float>(ParameterMapper::unmapExponential(q, 0.1, 10.0)));
}

bool hasRule(const MixingOverviewService::Report & report, const QString & ruleId)
{
    return std::ranges::any_of(report.findings, [&](const auto & f) {
        return f.ruleId == ruleId;
    });
}

const MixingOverviewService::Finding & findRule(const MixingOverviewService::Report & report, const QString & ruleId)
{
    const auto it { std::ranges::find_if(report.findings, [&](const auto & f) { return f.ruleId == ruleId; }) };
    Q_ASSERT(it != report.findings.end());
    return *it;
}

MixAudioScanResult scanWithPeak(int slot, float peakDb)
{
    MixAudioScanResult scan {};
    scan.isValid = true;
    scan.devicePeaks.push_back({ slot, peakDb, peakDb - 8.0f, false });
    return scan;
}

} // namespace

void MixingOverviewServiceTest::test_cleanMix_shouldReportZeroIssuesAndWarnings()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    auto eq { std::make_shared<Eq8BandParametric>() };
    setEq8Band(*eq, 0, SvfFilter::Type::LowCut, 80.0, 0.0);
    synth->insertEffectRack().setEffect(0, eq);
    fx.bindTrack(0, synth->name(), 60);

    auto limiter { std::make_shared<TruePeakLimiter>() };
    fx.deviceService->insertEffectRack().setEffect(0, limiter);

    const auto report { fx.service->analyze() };
    QCOMPARE(report.issueCount, 0);
    QCOMPARE(report.warningCount, 0);
    QCOMPARE(report.tracks.size(), size_t { 1 });
    QVERIFY(std::abs(report.tracks.front().hpfHz - 80.0) < 1.5);
}

void MixingOverviewServiceTest::test_stackedHotFaders_shouldFlagWarning()
{
    Fixture fx;
    const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
    fx.deviceService->setDevice(1, subMixer);
    const auto dev { fx.addStub(0, "Lead 1", Constants::synthDeviceName()) };
    fx.bindTrack(0, dev->name(), 64);
    fx.deviceService->addSubMixerMember(1, 0);

    // Push both member and SubMixer faders above +0.5 dB (default unity is 0.75)
    dev->setVolume(0.85f);
    subMixer->setVolume(0.85f);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "fader_hot"));
    QCOMPARE(findRule(report, "fader_hot").severity, MixingOverviewService::Severity::Warning);
}

void MixingOverviewServiceTest::test_cumulativeLowMidScoop_shouldFlagWarning()
{
    Fixture fx;
    for (int i = 0; i < 3; i++) {
        const auto dev { fx.addStub(i, "Synth " + std::to_string(i + 1), Constants::synthDeviceName()) };
        auto eq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*eq, 0, SvfFilter::Type::Bell, 280.0, -2.5, 1.2);
        dev->insertEffectRack().setEffect(0, eq);
        fx.bindTrack(static_cast<size_t>(i), dev->name(), 60);
    }

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "cumulative_low_mid_scoop"));
    QCOMPARE(findRule(report, "cumulative_low_mid_scoop").severity, MixingOverviewService::Severity::Warning);
}

void MixingOverviewServiceTest::test_stackedLowEndBoost_shouldFlagWarning()
{
    Fixture fx;
    const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
    auto kickEq { std::make_shared<Eq8BandParametric>() };
    setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 55.0, 3.0, 0.9);
    kick->insertEffectRack().setEffect(0, kickEq);
    fx.bindTrack(0, kick->name(), 36);

    const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthTdDeviceName()) };
    auto bassEq { std::make_shared<Eq8BandParametric>() };
    setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 65.0, 3.0, 0.9);
    bass->insertEffectRack().setEffect(0, bassEq);
    fx.bindTrack(1, bass->name(), 36);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "stacked_low_end_boost"));
    QCOMPARE(findRule(report, "stacked_low_end_boost").severity, MixingOverviewService::Severity::Warning);
}

void MixingOverviewServiceTest::test_stackedLowEndBoost_shouldRespectBellWidthOffBeatAndDucking()
{
    // 1. Separated mild boosts (55 Hz +2.0 dB vs 85 Hz +1.5 dB, Q ~1.02) on same beat -> below 4 dB stack threshold
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 55.0, 2.0, 1.02);
        kick->insertEffectRack().setEffect(0, kickEq);
        fx.bindTrack(0, kick->name(), 36);

        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthTdDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 85.0, 1.5, 1.02);
        bass->insertEffectRack().setEffect(0, bassEq);
        fx.bindTrack(1, bass->name(), 36);

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }

    // 2. Narrow high-Q bells far apart in frequency (50 Hz Q=3.5 vs 95 Hz Q=3.5) -> tails don't overlap >= 1 dB / 4 dB
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 50.0, 3.0, 3.5);
        kick->insertEffectRack().setEffect(0, kickEq);
        fx.bindTrack(0, kick->name(), 36);

        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthTdDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 95.0, 3.0, 3.5);
        bass->insertEffectRack().setEffect(0, bassEq);
        fx.bindTrack(1, bass->name(), 36);

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }

    // 3. Off-beat rhythm: Kick on lines 0, 4, 8, 12; Bass short off-beat hits on lines 2, 6, 10, 14
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 55.0, 3.0, 0.9);
        kick->insertEffectRack().setEffect(0, kickEq);

        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthTdDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 65.0, 3.0, 0.9);
        bass->insertEffectRack().setEffect(0, bassEq);

        const auto song { fx.editorService->song() };
        const size_t lpb { std::max<size_t>(2, song->linesPerBeat()) };
        song->setInstrument(0, std::make_shared<Instrument>(QString::fromStdString(kick->name())));
        song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(bass->name())));
        for (size_t beat = 0; beat < 4; beat++) {
            const size_t kLine { beat * lpb };
            const size_t bLine { kLine + lpb / 2 };
            NoteData kd { 0, 0 };
            kd.setAsNoteOn(36, 100);
            song->setNoteDataAtPosition(kd, { 0, 0, 0, kLine, 0 });

            NoteData bd { 1, 0 };
            bd.setAsNoteOn(36, 100);
            song->setNoteDataAtPosition(bd, { 0, 1, 0, bLine, 0 });
            NoteData bdOff { 1, 0 };
            bdOff.setAsNoteOff();
            song->setNoteDataAtPosition(bdOff, { 0, 1, 0, bLine + 1, 0 });
        }

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }

    // 4. Same-beat overlap with active AutoDucker keyed to Kick -> ducked cleanly, no stacked_low_end_boost
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 55.0, 3.0, 0.9);
        kick->insertEffectRack().setEffect(0, kickEq);
        fx.bindTrack(0, kick->name(), 36);

        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthTdDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 65.0, 3.0, 0.9);
        bass->insertEffectRack().setEffect(0, bassEq);
        auto ducker { std::make_shared<AutoDucker>() };
        ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString())->get().setFromXml(0);
        ducker->parameter(Constants::NahdXml::xmlKeyAmount().toStdString())->get().setFromXml(-3.0);
        bass->insertEffectRack().setEffect(1, ducker);
        fx.bindTrack(1, bass->name(), 36);

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }

    // 5. Same-beat overlapping boosts without ducking -> flagged statically, cleared by healthy audio scan
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 55.0, 3.0, 0.9);
        kick->insertEffectRack().setEffect(0, kickEq);
        fx.bindTrack(0, kick->name(), 36);

        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthTdDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 65.0, 3.0, 0.9);
        bass->insertEffectRack().setEffect(0, bassEq);
        fx.bindTrack(1, bass->name(), 36);

        QVERIFY(hasRule(fx.service->analyze(), "stacked_low_end_boost"));

        MixAudioScanResult healthyScan {};
        healthyScan.isValid = true;
        healthyScan.advice.hasBalance = true;
        QVERIFY(!hasRule(fx.service->analyze(&healthyScan), "stacked_low_end_boost"));
    }
}

void MixingOverviewServiceTest::test_effectAfterLimiter_shouldFlagIssue()
{
    Fixture fx;
    auto limiter { std::make_shared<TruePeakLimiter>() };
    auto gainAfter { std::make_shared<Gain>() };
    fx.deviceService->insertEffectRack().setEffect(0, limiter);
    fx.deviceService->insertEffectRack().setEffect(1, gainAfter);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "effect_after_limiter"));
    QCOMPARE(findRule(report, "effect_after_limiter").severity, MixingOverviewService::Severity::Issue);
}

void MixingOverviewServiceTest::test_doubleLimitingAndBypassedMasterRack_shouldFlagWarnings()
{
    Fixture fx;
    auto mm { std::make_shared<MagicMaster>() };
    MasterCalibration cal {};
    cal.valid = true;
    mm->setCalibration(cal);
    auto tp { std::make_shared<TruePeakLimiter>() };
    fx.deviceService->insertEffectRack().setEffect(0, mm);
    fx.deviceService->insertEffectRack().setEffect(1, tp);
    fx.deviceService->insertEffectRack().setEnabled(false);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "double_limiting"));
    QVERIFY(hasRule(report, "master_rack_bypassed"));
}

void MixingOverviewServiceTest::test_magicMasterUncalibrated_shouldFlagWarning()
{
    Fixture fx;
    auto mm { std::make_shared<MagicMaster>() };
    fx.deviceService->insertEffectRack().setEffect(0, mm);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "magic_master_uncalibrated"));
    QCOMPARE(findRule(report, "magic_master_uncalibrated").severity, MixingOverviewService::Severity::Warning);
}

void MixingOverviewServiceTest::test_vintageOnDrumsSubMixer_shouldFlagWarning()
{
    Fixture fx;
    const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
    fx.deviceService->setDevice(1, subMixer);
    const auto drums { fx.addStub(0, "Drums", Constants::drumSynth909DeviceName()) };
    fx.bindTrack(0, drums->name(), 42);
    fx.deviceService->addSubMixerMember(1, 0);

    auto analogBus { std::make_shared<AnalogBus>() };
    analogBus->parameter(Constants::NahdXml::xmlKeyVintage().toStdString())->get().setValue(1.0f);
    subMixer->insertEffectRack().setEffect(0, analogBus);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "vintage_on_drums"));
    QCOMPARE(findRule(report, "vintage_on_drums").severity, MixingOverviewService::Severity::Warning);
}

void MixingOverviewServiceTest::test_autoGainOnHighPassedEq_shouldFlagInfo()
{
    Fixture fx;
    const auto dev { fx.addStub(0, "Lead 1", Constants::synthDeviceName()) };
    auto eq { std::make_shared<Eq8BandParametric>() };
    setEq8Band(*eq, 0, SvfFilter::Type::LowCut, 250.0, 0.0);
    eq->parameter(Constants::NahdXml::xmlKeyAutoGain().toStdString())->get().setValue(1.0f);
    dev->insertEffectRack().setEffect(0, eq);
    fx.bindTrack(0, dev->name(), 64);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "auto_gain_on_hpf"));
    QCOMPARE(findRule(report, "auto_gain_on_hpf").severity, MixingOverviewService::Severity::Info);
}

void MixingOverviewServiceTest::test_brokenSidechain_shouldFlagIssue()
{
    Fixture fx;
    const auto dev { fx.addStub(0, "Bass 1", Constants::bassSynthDeviceName()) };
    auto ducker { std::make_shared<AutoDucker>() };
    // Point sidechain at empty slot 4
    ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString())->get().setFromXml(4);
    dev->insertEffectRack().setEffect(0, ducker);
    fx.bindTrack(0, dev->name(), 36);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "broken_sidechain"));
    QCOMPARE(findRule(report, "broken_sidechain").severity, MixingOverviewService::Severity::Issue);
}

void MixingOverviewServiceTest::test_soloLeftOn_shouldFlagWarning()
{
    Fixture fx;
    const auto dev { fx.addStub(0, "Pad 1", Constants::synthDeviceName()) };
    auto rev { std::make_shared<Reverb>() };
    rev->parameter(Constants::NahdXml::xmlKeySolo().toStdString())->get().setValue(1.0f);
    fx.deviceService->sendEffectRack().setEffect(0, rev);
    fx.bindTrack(0, dev->name(), 60);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "solo_left_on"));
    QCOMPARE(findRule(report, "solo_left_on").severity, MixingOverviewService::Severity::Warning);
}

void MixingOverviewServiceTest::test_deviceSoloLeftOn_shouldFlagWarningAndMuteNonSoloed()
{
    Fixture fx;
    const auto soloedDev { fx.addStub(0, "Lead 1", Constants::synthDeviceName()) };
    const auto otherDev { fx.addStub(1, "Pad 1", Constants::synthDeviceName()) };
    soloedDev->setSoloed(true);
    fx.bindTrack(0, soloedDev->name(), 60);
    fx.bindTrack(1, otherDev->name(), 64);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "device_solo_active"));
    QCOMPARE(findRule(report, "device_solo_active").severity, MixingOverviewService::Severity::Warning);
    QCOMPARE(findRule(report, "device_solo_active").category, MixingOverviewService::Category::Routing);
    QCOMPARE(findRule(report, "device_solo_active").target.deviceSlot, 0);

    bool soloedMarkedMuted { false };
    bool otherMarkedMuted { false };
    for (const auto & ch : report.tracks) {
        if (ch.slot == 0) {
            soloedMarkedMuted = ch.muted;
        } else if (ch.slot == 1) {
            otherMarkedMuted = ch.muted;
        }
    }
    QVERIFY(!soloedMarkedMuted);
    QVERIFY(otherMarkedMuted);
}

void MixingOverviewServiceTest::test_sendBeforeSubMixerEq_shouldFlagInfo()
{
    Fixture fx;
    const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
    fx.deviceService->setDevice(1, subMixer);
    const auto dev { fx.addStub(0, "Lead 1", Constants::synthDeviceName()) };
    fx.bindTrack(0, dev->name(), 64);
    fx.deviceService->addSubMixerMember(1, 0);

    subMixer->insertEffectRack().setEffect(0, std::make_shared<Eq8BandParametric>());
    dev->setReverbSend(0, 0.3f);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "send_before_submixer_eq"));
    QCOMPARE(findRule(report, "send_before_submixer_eq").severity, MixingOverviewService::Severity::Info);

    // Adding EQ on dev clears the note when the send stays after inserts (PostFader)
    dev->insertEffectRack().setEffect(0, std::make_shared<Eq8BandParametric>());
    QVERIFY(!hasRule(fx.service->analyze(), "send_before_submixer_eq"));

    // A pre-fader send taps after dev's own inserts too, whatever the fader position
    dev->setSendTap(Device::SendTap::PreFader);
    for (const auto position : { Device::FaderPosition::PreInserts, Device::FaderPosition::PostInserts }) {
        dev->setFaderPosition(position);
        QVERIFY(!hasRule(fx.service->analyze(), "send_before_submixer_eq"));
    }
}

void MixingOverviewServiceTest::test_repeatedPitchPileup_shouldFlagInfo()
{
    Fixture fx;
    const auto song { fx.editorService->song() };
    const auto dev1 { fx.addStub(0, "Lead 1", Constants::synthDeviceName()) };
    const auto dev2 { fx.addStub(1, "Strings 1", Constants::synthDeviceName()) };
    song->setInstrument(0, std::make_shared<Instrument>(QString::fromStdString(dev1->name())));
    song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(dev2->name())));

    // 25 hits of G#5 (MIDI 80) on track 0 + 20 hits on track 1 = 45 hits (100% of upper hits)
    for (size_t line = 0; line < 25; line++) {
        NoteData nd { 0, 0 };
        nd.setAsNoteOn(80, 100);
        song->setNoteDataAtPosition(nd, { 0, 0, 0, line, 0 });
    }
    for (size_t line = 0; line < 20; line++) {
        NoteData nd { 1, 0 };
        nd.setAsNoteOn(80, 100);
        song->setNoteDataAtPosition(nd, { 0, 1, 0, line, 0 });
    }

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "pitch_pileup"));
    QCOMPARE(findRule(report, "pitch_pileup").severity, MixingOverviewService::Severity::Info);
}

void MixingOverviewServiceTest::test_ditherOff16Bit_shouldFlagInfo()
{
    Fixture fx;
    const auto song { fx.editorService->song() };
    auto & rs { song->metadata().renderSettings() };
    rs.setBitDepth(0); // BitDepth::PCM_16
    rs.setDitherMode(0); // DitherMode::Off

    const auto report { fx.service->analyze() };
    QCOMPARE(report.master.bitDepth, 16);
    QVERIFY(report.master.ditherOffOn16Bit);
    QVERIFY(hasRule(report, "dither_off_16bit"));
    QCOMPARE(findRule(report, "dither_off_16bit").severity, MixingOverviewService::Severity::Info);
}

void MixingOverviewServiceTest::test_gainStageAlone_shouldNotFlagGainStacked()
{
    {
        Fixture fx;
        const auto synth { fx.addStub(0, "Lead", Constants::juSynth08DeviceName()) };
        fx.bindTrack(0, synth->name(), 64);
        // +13.9 dB Gain Stage trim alone (0 dB insert makeup, no SubMixer boost) must NOT warn
        synth->setGain(static_cast<float>(13.9 / 60.0 + 0.5));
        QVERIFY(!hasRule(fx.service->analyze(), "gain_stacked"));

        // +13.9 dB Gain Stage trim routed through a SubMixer with +3.0 dB Gain (downstream +3.0 dB <= 6 dB) must NOT warn
        const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
        subMixer->setGain(static_cast<float>(3.0 / 60.0 + 0.5));
        fx.deviceService->setDevice(1, subMixer);
        fx.deviceService->addSubMixerMember(1, 0);
        QVERIFY(!hasRule(fx.service->analyze(), "gain_stacked"));
    }

    Fixture fx;
    const auto synth { fx.addStub(0, "Lead", Constants::juSynth08DeviceName()) };
    fx.bindTrack(0, synth->name(), 64);

    // +7.0 dB downstream insert makeup alone (> 6 dB) DOES warn without scan or when scan peak is hot
    synth->setGain(0.5f);
    auto insertGain { std::make_shared<Gain>() };
    insertGain->parameter(Constants::NahdXml::xmlKeyGain().toStdString())->get().setFromXml(700);
    synth->insertEffectRack().setEffect(0, insertGain);
    QVERIFY(hasRule(fx.service->analyze(), "gain_stacked"));

    // Healthy measured peak (-10.0 dBFS, not clipped) suppresses static gain_stacked
    MixAudioScanResult healthyScan {};
    healthyScan.isValid = true;
    healthyScan.sampleRate = 48000;
    healthyScan.durationSeconds = 4.0;
    healthyScan.loudness.integratedLoudness = -14.0f;
    healthyScan.loudness.truePeak = -2.0f;
    healthyScan.devicePeaks.push_back({ 0, -10.0f, -18.0f, false });
    QVERIFY(!hasRule(fx.service->analyze(&healthyScan), "gain_stacked"));

    // Hot measured peak (-1.0 dBFS) still flags gain_stacked
    MixAudioScanResult hotScan { healthyScan };
    hotScan.devicePeaks[0].peakDb = -1.0f;
    QVERIFY(hasRule(fx.service->analyze(&hotScan), "gain_stacked"));
}

void MixingOverviewServiceTest::test_cumulativeLowMidScoop_shouldIgnoreDrumCutsAndHealthyScan()
{
    // 1. Kick (-1.5 dB), Snare (-3.0 dB), Synth (-2.5 dB), Bass (-3.0 dB): only 2 non-drum >= 2 dB cuts -> no warning
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 220.0, -1.5, 1.2);
        kick->insertEffectRack().setEffect(0, kickEq);
        fx.bindTrack(0, kick->name(), 36);

        const auto snare { fx.addStub(1, "Snare", Constants::snareSynthDeviceName()) };
        auto snareEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*snareEq, 0, SvfFilter::Type::Bell, 350.0, -3.0, 1.2);
        snare->insertEffectRack().setEffect(0, snareEq);
        fx.bindTrack(1, snare->name(), 38);

        const auto synth { fx.addStub(2, "Synth", Constants::synthDeviceName()) };
        auto synthEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*synthEq, 0, SvfFilter::Type::Bell, 320.0, -2.5, 1.2);
        synth->insertEffectRack().setEffect(0, synthEq);
        fx.bindTrack(2, synth->name(), 60);

        const auto bass { fx.addStub(3, "Bass", Constants::bassSynthDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 300.0, -3.0, 1.2);
        bass->insertEffectRack().setEffect(0, bassEq);
        fx.bindTrack(3, bass->name(), 36);

        QVERIFY(!hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }

    // 2. Three non-drum >= 2 dB cuts warn statically, but clear when measured audio confirms low-mids are healthy
    {
        Fixture fx;
        for (int i = 0; i < 3; i++) {
            const auto dev { fx.addStub(i, "Synth " + std::to_string(i + 1), Constants::synthDeviceName()) };
            auto eq { std::make_shared<Eq8BandParametric>() };
            setEq8Band(*eq, 0, SvfFilter::Type::Bell, 280.0, -2.5, 1.2);
            dev->insertEffectRack().setEffect(0, eq);
            fx.bindTrack(static_cast<size_t>(i), dev->name(), 60);
        }
        QVERIFY(hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));

        MixAudioScanResult healthyScan {};
        healthyScan.isValid = true;
        healthyScan.loudness.integratedLoudness = -10.0f;
        healthyScan.loudness.truePeak = -1.2f;
        healthyScan.advice.hasBalance = true;
        QVERIFY(!hasRule(fx.service->analyze(&healthyScan), "cumulative_low_mid_scoop"));
    }
}

void MixingOverviewServiceTest::test_cumulativeLowMidScoop_shouldRequireSimultaneousPlayback()
{
    const auto addScoopedSynth = [](Fixture & fx, int slot, const std::string & name) {
        const auto dev { fx.addStub(slot, name, Constants::synthDeviceName()) };
        auto eq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*eq, 0, SvfFilter::Type::Bell, 280.0, -2.5, 1.2);
        dev->insertEffectRack().setEffect(0, eq);
        return dev;
    };

    // 1. 3 Synths on disjoint patterns (0, 1, 2) -> never simultaneous -> no warning
    {
        Fixture fx;
        const auto song { fx.editorService->song() };
        song->createPattern(1);
        song->createPattern(2);
        song->setLength(3);
        song->setPatternAtSongPosition(1, 1);
        song->setPatternAtSongPosition(2, 2);

        for (size_t i = 0; i < 3; i++) {
            const auto dev { addScoopedSynth(fx, static_cast<int>(i), "Synth " + std::to_string(i + 1)) };
            song->setInstrument(i, std::make_shared<Instrument>(QString::fromStdString(dev->name())));
            NoteData nd { i, 0 };
            nd.setAsNoteOn(60, 100);
            song->setNoteDataAtPosition(nd, { i, i, 0, 0, 0 });
        }

        QVERIFY(!hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }

    // 2. 3 Synths on disjoint line ranges within Pattern 0 (0..16, 16..32, 32..48) -> no warning
    {
        Fixture fx;
        const auto song { fx.editorService->song() };
        for (size_t i = 0; i < 3; i++) {
            const auto dev { addScoopedSynth(fx, static_cast<int>(i), "Synth " + std::to_string(i + 1)) };
            song->setInstrument(i, std::make_shared<Instrument>(QString::fromStdString(dev->name())));
            NoteData ndOn { i, 0 };
            ndOn.setAsNoteOn(60, 100);
            song->setNoteDataAtPosition(ndOn, { 0, i, 0, i * 16, 0 });
            NoteData ndOff { i, 0 };
            ndOff.setAsNoteOff();
            song->setNoteDataAtPosition(ndOff, { 0, i, 0, (i + 1) * 16, 0 });
        }

        QVERIFY(!hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }

    // 3. 2 Synths on disjoint patterns (0 and 1) + Master scoop -> max simultaneous is 2 -> no warning
    {
        Fixture fx;
        const auto song { fx.editorService->song() };
        song->createPattern(1);
        song->setLength(2);
        song->setPatternAtSongPosition(1, 1);

        for (size_t i = 0; i < 2; i++) {
            const auto dev { addScoopedSynth(fx, static_cast<int>(i), "Synth " + std::to_string(i + 1)) };
            song->setInstrument(i, std::make_shared<Instrument>(QString::fromStdString(dev->name())));
            NoteData nd { i, 0 };
            nd.setAsNoteOn(60, 100);
            song->setNoteDataAtPosition(nd, { i, i, 0, 0, 0 });
        }

        auto masterEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*masterEq, 0, SvfFilter::Type::Bell, 280.0, -2.5, 1.2);
        fx.deviceService->insertEffectRack().setEffect(0, masterEq);

        QVERIFY(!hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }

    // 4. 2 simultaneous Synths on Pattern 0 + 1 silent Synth (no notes) -> no warning
    {
        Fixture fx;
        for (int i = 0; i < 2; i++) {
            const auto dev { addScoopedSynth(fx, i, "Synth " + std::to_string(i + 1)) };
            fx.bindTrack(static_cast<size_t>(i), dev->name(), 60);
        }
        const auto silentDev { addScoopedSynth(fx, 2, "Silent Synth") };
        fx.editorService->song()->setInstrument(2, std::make_shared<Instrument>(QString::fromStdString(silentDev->name())));

        QVERIFY(!hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }

    // 5. 2 simultaneous Synths where one plays a 3-note chord across columns -> still only 2 devices -> no warning
    {
        Fixture fx;
        const auto song { fx.editorService->song() };
        const auto dev0 { addScoopedSynth(fx, 0, "Synth 1") };
        fx.bindTrack(0, dev0->name(), 60);

        const auto dev1 { addScoopedSynth(fx, 1, "Chord Synth") };
        song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(dev1->name())));
        song->addColumn(1);
        song->addColumn(1);
        for (size_t col = 0; col < 3; col++) {
            NoteData nd { 1, col };
            nd.setAsNoteOn(static_cast<uint8_t>(60 + col * 4), 100);
            song->setNoteDataAtPosition(nd, { 0, 1, col, 0, 0 });
        }

        QVERIFY(!hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }

    // 6. 2 simultaneous Synths on Pattern 0 + Master scoop -> simultaneous count is 3 -> flags warning
    {
        Fixture fx;
        for (int i = 0; i < 2; i++) {
            const auto dev { addScoopedSynth(fx, i, "Synth " + std::to_string(i + 1)) };
            fx.bindTrack(static_cast<size_t>(i), dev->name(), 60);
        }
        auto masterEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*masterEq, 0, SvfFilter::Type::Bell, 280.0, -2.5, 1.2);
        fx.deviceService->insertEffectRack().setEffect(0, masterEq);

        QVERIFY(hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }

    // 7. SubMixer with scoop owning Synth 1 (Pattern 0) + Synth 2 with scoop (Pattern 1) + Master scoop
    //    -> max simultaneous is 2 (no warning); moving Synth 2 to Pattern 0 -> simultaneous count is 3 (flags warning)
    {
        Fixture fx;
        const auto song { fx.editorService->song() };
        song->createPattern(1);
        song->setLength(2);
        song->setPatternAtSongPosition(1, 1);

        const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
        fx.deviceService->setDevice(2, subMixer);
        auto subEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*subEq, 0, SvfFilter::Type::Bell, 280.0, -2.5, 1.2);
        subMixer->insertEffectRack().setEffect(0, subEq);

        const auto synth1 { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
        fx.bindTrack(0, synth1->name(), 60);
        fx.deviceService->addSubMixerMember(2, 0);

        const auto synth2 { addScoopedSynth(fx, 1, "Synth 2") };
        song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(synth2->name())));
        NoteData nd2 { 1, 0 };
        nd2.setAsNoteOn(64, 100);
        song->setNoteDataAtPosition(nd2, { 1, 1, 0, 0, 0 });

        auto masterEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*masterEq, 0, SvfFilter::Type::Bell, 280.0, -2.5, 1.2);
        fx.deviceService->insertEffectRack().setEffect(0, masterEq);

        QVERIFY(!hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));

        // Move Synth 2 into Pattern 0 so SubMixer (via Synth 1), Synth 2, and Master coincide
        song->setNoteDataAtPosition(nd2, { 0, 1, 0, 0, 0 });
        QVERIFY(hasRule(fx.service->analyze(), "cumulative_low_mid_scoop"));
    }
}

void MixingOverviewServiceTest::test_stackedLowEndBoost_shouldIgnoreSilentAndNonOverlappingInstruments()
{
    // 1. Silent Kick (+3.0 dB @ 60 Hz) + Master (+2.5 dB @ 60 Hz) -> no warning
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 60.0, 3.0, 0.9);
        kick->insertEffectRack().setEffect(0, kickEq);

        auto masterEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*masterEq, 0, SvfFilter::Type::Bell, 60.0, 2.5, 0.9);
        fx.deviceService->insertEffectRack().setEffect(0, masterEq);

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }

    // 2. Silent SubMixer (+3.0 dB @ 60 Hz, owning a Kick with no notes) + Master (+2.5 dB @ 60 Hz) -> no warning,
    //    then once Kick has an active note in Pattern 0 -> flags stacked_low_end_boost
    {
        Fixture fx;
        const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
        fx.deviceService->setDevice(1, subMixer);
        auto subEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*subEq, 0, SvfFilter::Type::Bell, 60.0, 3.0, 0.9);
        subMixer->insertEffectRack().setEffect(0, subEq);

        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        fx.deviceService->addSubMixerMember(1, 0);

        auto masterEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*masterEq, 0, SvfFilter::Type::Bell, 60.0, 2.5, 0.9);
        fx.deviceService->insertEffectRack().setEffect(0, masterEq);

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));

        fx.bindTrack(0, kick->name(), 36);
        QVERIFY(hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }

    // 3. Two Bass devices (+3.0 dB @ 60 Hz each) on sequential non-overlapping lines in Pattern 0 (0..16, 16..32) -> no warning
    {
        Fixture fx;
        const auto song { fx.editorService->song() };

        const auto bass1 { fx.addStub(0, "Bass 1", Constants::bassSynthTdDeviceName()) };
        auto eq1 { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*eq1, 0, SvfFilter::Type::Bell, 60.0, 3.0, 0.9);
        bass1->insertEffectRack().setEffect(0, eq1);
        song->setInstrument(0, std::make_shared<Instrument>(QString::fromStdString(bass1->name())));
        NoteData b1On { 0, 0 };
        b1On.setAsNoteOn(36, 100);
        song->setNoteDataAtPosition(b1On, { 0, 0, 0, 0, 0 });
        NoteData b1Off { 0, 0 };
        b1Off.setAsNoteOff();
        song->setNoteDataAtPosition(b1Off, { 0, 0, 0, 16, 0 });

        const auto bass2 { fx.addStub(1, "Bass 2", Constants::bassSynthDeviceName()) };
        auto eq2 { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*eq2, 0, SvfFilter::Type::Bell, 60.0, 3.0, 0.9);
        bass2->insertEffectRack().setEffect(0, eq2);
        song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(bass2->name())));
        NoteData b2On { 1, 0 };
        b2On.setAsNoteOn(36, 100);
        song->setNoteDataAtPosition(b2On, { 0, 1, 0, 16, 0 });
        NoteData b2Off { 1, 0 };
        b2Off.setAsNoteOff();
        song->setNoteDataAtPosition(b2Off, { 0, 1, 0, 32, 0 });

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }

    // 4. SubMixer (+3.0 dB @ 60 Hz owning active Kick in Pattern 0) + Bass (+3.0 dB @ 60 Hz active in Pattern 1) -> no warning
    {
        Fixture fx;
        const auto song { fx.editorService->song() };
        song->createPattern(1);
        song->setLength(2);
        song->setPatternAtSongPosition(1, 1);

        const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
        fx.deviceService->setDevice(2, subMixer);
        auto subEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*subEq, 0, SvfFilter::Type::Bell, 60.0, 3.0, 0.9);
        subMixer->insertEffectRack().setEffect(0, subEq);

        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        fx.bindTrack(0, kick->name(), 36);
        fx.deviceService->addSubMixerMember(2, 0);

        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 60.0, 3.0, 0.9);
        bass->insertEffectRack().setEffect(0, bassEq);
        song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(bass->name())));
        NoteData bassNd { 1, 0 };
        bassNd.setAsNoteOn(36, 100);
        song->setNoteDataAtPosition(bassNd, { 1, 1, 0, 0, 0 });

        QVERIFY(!hasRule(fx.service->analyze(), "stacked_low_end_boost"));
    }
}

void MixingOverviewServiceTest::test_kickBassDucking_shouldRequireTimeAndOctaveOverlap()
{
    // 1. Kick on pattern 0 and Bass on pattern 1 (disjoint song sections) -> no ducking or stacked low-boost warning
    {
        Fixture fx;
        const auto song { fx.editorService->song() };
        song->createPattern(1);
        song->setLength(2);
        song->setPatternAtSongPosition(1, 1);

        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        auto kickEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*kickEq, 0, SvfFilter::Type::Bell, 55.0, 2.0, 1.2);
        kick->insertEffectRack().setEffect(0, kickEq);
        song->setInstrument(0, std::make_shared<Instrument>(QString::fromStdString(kick->name())));
        NoteData kickNd { 0, 0 };
        kickNd.setAsNoteOn(36, 100);
        song->setNoteDataAtPosition(kickNd, { 0, 0, 0, 0, 0 });

        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthDeviceName()) };
        auto bassEq { std::make_shared<Eq8BandParametric>() };
        setEq8Band(*bassEq, 0, SvfFilter::Type::Bell, 80.0, 2.0, 1.2);
        bass->insertEffectRack().setEffect(0, bassEq);
        song->setInstrument(1, std::make_shared<Instrument>(QString::fromStdString(bass->name())));
        NoteData bassNd { 1, 0 };
        bassNd.setAsNoteOn(36, 100);
        song->setNoteDataAtPosition(bassNd, { 1, 1, 0, 0, 0 });

        const auto report { fx.service->analyze() };
        QVERIFY(!hasRule(report, "kick_bass_no_ducking"));
        QVERIFY(!hasRule(report, "stacked_low_end_boost"));
    }

    // 2. Same pattern/time, but Bass plays upper register (E4 = MIDI 64) -> no low-end overlap warning
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        fx.bindTrack(0, kick->name(), 36);
        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthDeviceName()) };
        fx.bindTrack(1, bass->name(), 64);

        QVERIFY(!hasRule(fx.service->analyze(), "kick_bass_no_ducking"));
    }

    // 3. Same pattern/time with written MIDI 36, but Device::setOctave(+2) shifts it out of bass register (MIDI 60)
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        fx.bindTrack(0, kick->name(), 36);
        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthDeviceName()) };
        bass->setOctave(2);
        fx.bindTrack(1, bass->name(), 36);

        QVERIFY(!hasRule(fx.service->analyze(), "kick_bass_no_ducking"));
    }

    // 4. Same pattern/time in bass register (MIDI 36, octave 0) without ducking -> flags kick_bass_no_ducking
    {
        Fixture fx;
        const auto kick { fx.addStub(0, "Kick 1", Constants::kickSynthEdmDeviceName()) };
        fx.bindTrack(0, kick->name(), 36);
        const auto bass { fx.addStub(1, "Bass 1", Constants::bassSynthDeviceName()) };
        fx.bindTrack(1, bass->name(), 36);

        QVERIFY(hasRule(fx.service->analyze(), "kick_bass_no_ducking"));
    }
}

void MixingOverviewServiceTest::test_stereoAnalyzer_shouldDistinguishMonoWideAndOutOfPhaseBass()
{
    constexpr double sampleRate { 48000.0 };
    constexpr size_t frames { 48000 };

    // 1. Pure mono 200 Hz signal -> correlation ~1.0, S/M ~0.0
    {
        StereoAnalyzer monoAnalyzer { sampleRate };
        std::vector<float> buf(frames * 2);
        for (size_t i = 0; i < frames; i++) {
            const float s { static_cast<float>(0.4 * std::sin(2.0 * std::numbers::pi * 200.0 * static_cast<double>(i) / sampleRate)) };
            buf[i * 2] = s;
            buf[i * 2 + 1] = s;
        }
        monoAnalyzer.process(buf.data(), buf.size());
        const auto res { monoAnalyzer.calculate() };
        QVERIFY(res.isValid);
        QVERIFY(res.overall.correlation > 0.99);
        QVERIFY(res.overall.sideToMidRatio < 0.01);
    }

    // 2. Inverted-polarity 60 Hz sub + wide 4 kHz stereo quadrature pair
    {
        StereoAnalyzer wideAnalyzer { sampleRate };
        std::vector<float> buf(frames * 2);
        for (size_t i = 0; i < frames; i++) {
            const double t { static_cast<double>(i) / sampleRate };
            const double sub { 0.35 * std::sin(2.0 * std::numbers::pi * 60.0 * t) };
            const double hiL { 0.25 * std::sin(2.0 * std::numbers::pi * 4000.0 * t) };
            const double hiR { 0.25 * std::cos(2.0 * std::numbers::pi * 4000.0 * t) };
            buf[i * 2] = static_cast<float>(sub + hiL);
            buf[i * 2 + 1] = static_cast<float>(-sub + hiR);
        }
        wideAnalyzer.process(buf.data(), buf.size());
        const auto res { wideAnalyzer.calculate() };
        QVERIFY(res.isValid);
        QVERIFY(res.bass.hasEnergy);
        QVERIFY(res.bass.correlation < -0.9);
        QVERIFY(res.high.hasEnergy);
        QVERIFY(res.high.sideToMidRatio > 0.5);
    }
}

void MixingOverviewServiceTest::test_stereoAnalyzer_shouldMeasureOverallAndSectionLrBalance()
{
    constexpr double sampleRate { 48000.0 };
    constexpr size_t framesPerSec { 48000 };

    // 1. Left-heavy (+6 dB) 3-second signal
    {
        StereoAnalyzer leftHeavy { sampleRate };
        std::vector<float> buf(framesPerSec * 3 * 2);
        for (size_t i = 0; i < framesPerSec * 3; i++) {
            const double s { std::sin(2.0 * std::numbers::pi * 440.0 * static_cast<double>(i) / sampleRate) };
            buf[i * 2] = static_cast<float>(0.4 * s);
            buf[i * 2 + 1] = static_cast<float>(0.2 * s);
        }
        leftHeavy.process(buf.data(), buf.size());
        const auto res { leftHeavy.calculate() };
        QVERIFY(res.isValid);
        QVERIFY(std::abs(res.overall.balanceDb - 6.02) < 0.2);
        QVERIFY(res.hasSectionBalance);
        QVERIFY(std::abs(res.worstWindowBalanceDb - 6.02) < 0.2);
    }

    // 2. Opposing 4 s Left-heavy (+6 dB) followed by 4 s Right-heavy (-6 dB): overall ~0 dB, section skew ~6 dB & swing ~12 dB
    {
        StereoAnalyzer swingAnalyzer { sampleRate };
        std::vector<float> buf(framesPerSec * 8 * 2);
        for (size_t i = 0; i < framesPerSec * 8; i++) {
            const double s { std::sin(2.0 * std::numbers::pi * 440.0 * static_cast<double>(i) / sampleRate) };
            const bool firstHalf { i < framesPerSec * 4 };
            buf[i * 2] = static_cast<float>((firstHalf ? 0.4 : 0.2) * s);
            buf[i * 2 + 1] = static_cast<float>((firstHalf ? 0.2 : 0.4) * s);
        }
        swingAnalyzer.process(buf.data(), buf.size());
        const auto res { swingAnalyzer.calculate() };
        QVERIFY(res.isValid);
        QVERIFY(std::abs(res.overall.balanceDb) < 0.2);
        QVERIFY(res.hasSectionBalance);
        QVERIFY(std::abs(res.worstWindowBalanceDb) > 5.5);
        QVERIFY(res.maxBalanceSwingDb > 11.0);
    }
}

void MixingOverviewServiceTest::test_synthDPanSpread_shouldFlagAsymmetricOscillatorsAndIgnoreBalanced()
{
    namespace C = Constants::NahdXml;
    const auto addSynthDParams = [](StubDevice & dev, float panSpread, bool vco1On, float vco1Level, bool vco2On, float vco2Level, std::optional<int> panSpreadMode = std::nullopt) {
        dev.addParameter(Parameter { C::xmlKeyPanSpread().toStdString(), panSpread, 0, 10000, 0, 100, Parameter::Type::Continuous });
        if (panSpreadMode.has_value()) {
            dev.addParameter(Parameter { C::xmlKeyPanSpreadMode().toStdString(), static_cast<float>(*panSpreadMode), 0, 1, 0, 1, Parameter::Type::Discrete });
        }
        dev.addParameter(Parameter { C::xmlKeyVco1On().toStdString(), vco1On ? 1.0f : 0.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
        dev.addParameter(Parameter { C::xmlKeyVco1Level().toStdString(), vco1Level, 0, 10000, 10000, 100, Parameter::Type::Continuous });
        dev.addParameter(Parameter { C::xmlKeyVco2On().toStdString(), vco2On ? 1.0f : 0.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
        dev.addParameter(Parameter { C::xmlKeyVco2Level().toStdString(), vco2Level, 0, 10000, 10000, 100, Parameter::Type::Continuous });
        dev.addParameter(Parameter { C::xmlKeyVco3On().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
        dev.addParameter(Parameter { C::xmlKeyVco3Level().toStdString(), 0.0f, 0, 10000, 0, 100, Parameter::Type::Continuous });
        dev.addParameter(Parameter { C::xmlKeyNoiseOn().toStdString(), 0.0f, 0, 1, 0, 1, Parameter::Type::Boolean });
        dev.addParameter(Parameter { C::xmlKeyNoiseLevel().toStdString(), 0.0f, 0, 10000, 0, 100, Parameter::Type::Continuous });
    };

    // Asymmetric VCO1 (0.5) vs VCO2 (0.2) with Pan Spread = 0.7 -> ~6.3 dB Left issue
    {
        Fixture fx;
        const auto lead { fx.addStub(0, "Intro Lead", Constants::synthDDeviceName()) };
        addSynthDParams(*lead, 0.7f, true, 0.5f, true, 0.2f);
        fx.bindTrack(0, lead->name(), 72);

        const auto report { fx.service->analyze() };
        QVERIFY(hasRule(report, "osc_pan_spread_imbalance"));
        const auto finding { findRule(report, "osc_pan_spread_imbalance") };
        QCOMPARE(finding.severity, MixingOverviewService::Severity::Issue);
        QVERIFY(finding.title.contains("Left"));
    }

    // Equal VCO1 == VCO2 with Pan Spread = 0.7 -> balanced (no finding)
    {
        Fixture fx;
        const auto lead { fx.addStub(0, "Balanced Lead", Constants::synthDDeviceName()) };
        addSynthDParams(*lead, 0.7f, true, 0.5f, true, 0.5f);
        fx.bindTrack(0, lead->name(), 72);

        const auto report { fx.service->analyze() };
        QVERIFY(!hasRule(report, "osc_pan_spread_imbalance"));
    }

    // Asymmetric VCO1/VCO2 with Pan Spread = 0 -> mono (no finding)
    {
        Fixture fx;
        const auto lead { fx.addStub(0, "Mono Lead", Constants::synthDDeviceName()) };
        addSynthDParams(*lead, 0.0f, true, 0.5f, true, 0.2f);
        fx.bindTrack(0, lead->name(), 72);

        const auto report { fx.service->analyze() };
        QVERIFY(!hasRule(report, "osc_pan_spread_imbalance"));
    }

    // Asymmetric VCO1/VCO2 with Pan Spread = 0.7 and Alternating mode -> no finding
    {
        Fixture fx;
        const auto lead { fx.addStub(0, "Alternating Lead", Constants::synthDDeviceName()) };
        addSynthDParams(*lead, 0.7f, true, 0.5f, true, 0.2f, 1);
        fx.bindTrack(0, lead->name(), 72);

        const auto report { fx.service->analyze() };
        QVERIFY(!hasRule(report, "osc_pan_spread_imbalance"));
    }

    // Asymmetric VCO1/VCO2 with Pan Spread = 0.7 and explicit Oscillators mode -> Issue
    {
        Fixture fx;
        const auto lead { fx.addStub(0, "Split Osc Lead", Constants::synthDDeviceName()) };
        addSynthDParams(*lead, 0.7f, true, 0.5f, true, 0.2f, 0);
        fx.bindTrack(0, lead->name(), 72);

        const auto report { fx.service->analyze() };
        QVERIFY(hasRule(report, "osc_pan_spread_imbalance"));
    }
}

void MixingOverviewServiceTest::test_pianoKeyPanSpread_shouldFlagStackedRightOrLeftSkew()
{
    namespace C = Constants::NahdXml;

    // High Pan Spread (0.7) + high-register note (MIDI 84) + right channel pan (0.7) -> Warning
    {
        Fixture fx;
        const auto piano { fx.addStub(0, "Piano", Constants::pianoSynthAcousticDeviceName()) };
        piano->addParameter(Parameter { C::xmlKeyPanSpread().toStdString(), 0.7f, 0, 10000, 6000, 100, Parameter::Type::Continuous });
        piano->setPan(0.7f);
        fx.bindTrack(0, piano->name(), 84);

        const auto report { fx.service->analyze() };
        QVERIFY(hasRule(report, "key_pan_spread_skew"));
        QCOMPARE(findRule(report, "key_pan_spread_skew").severity, MixingOverviewService::Severity::Warning);
    }

    // Centered channel pan with same Pan Spread -> no stacked-skew warning
    {
        Fixture fx;
        const auto piano { fx.addStub(0, "Piano", Constants::pianoSynthAcousticDeviceName()) };
        piano->addParameter(Parameter { C::xmlKeyPanSpread().toStdString(), 0.7f, 0, 10000, 6000, 100, Parameter::Type::Continuous });
        piano->setPan(0.5f);
        fx.bindTrack(0, piano->name(), 84);

        const auto report { fx.service->analyze() };
        QVERIFY(!hasRule(report, "key_pan_spread_skew"));
    }
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldFlagClippedDeviceWideBassAndSpectralAdvice()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    fx.bindTrack(0, synth->name(), 60);

    MixAudioScanResult scan {};
    scan.isValid = true;
    scan.sampleRate = 48000;
    scan.durationSeconds = 4.0;
    scan.loudness.integratedLoudness = -10.0f;
    scan.loudness.loudnessRange = 2.1f;
    scan.loudness.truePeak = -0.3f;
    scan.stereo.isValid = true;
    scan.stereo.overall = { 0.75, 0.35, true };
    scan.stereo.bass = { 0.40, 0.60, true };
    scan.advice.hasBalance = true;
    scan.advice.tiltDbPerOctave = -4.2f;
    scan.advice.findings.push_back({ MixAdvisor::Topic::LowMid, MixAdvisor::Severity::Caution, MixAdvisor::Direction::Below, -3.4f, 0.0 });
    scan.devicePeaks.push_back({ 0, 0.5f, -6.0f, true });

    const auto report { fx.service->analyze(&scan) };
    QVERIFY(report.audioScan.isValid);
    QVERIFY(hasRule(report, "device_clipped"));
    QCOMPARE(findRule(report, "device_clipped").severity, MixingOverviewService::Severity::Issue);
    QVERIFY(findRule(report, "device_clipped").measured);

    QVERIFY(hasRule(report, "bass_stereo_phase"));
    QCOMPARE(findRule(report, "bass_stereo_phase").severity, MixingOverviewService::Severity::Warning);
    QVERIFY(findRule(report, "bass_stereo_phase").measured);

    QVERIFY(hasRule(report, "lra_overcompressed"));
    QVERIFY(findRule(report, "lra_overcompressed").measured);

    const QString lowMidRule { QString { "measured_spectral_%1" }.arg(static_cast<int>(MixAdvisor::Topic::LowMid)) };
    QVERIFY(hasRule(report, lowMidRule));
    QVERIFY(findRule(report, lowMidRule).measured);

    QCOMPARE(report.tracks.size(), size_t { 1 });
    QVERIFY(report.tracks.front().hasMeasuredPeak);
    QVERIFY(report.tracks.front().clipped);
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldFlagOverallAndSectionLrImbalance()
{
    namespace C = Constants::NahdXml;
    Fixture fx;
    const auto lead { fx.addStub(0, "Intro Lead", Constants::synthDDeviceName()) };
    lead->addParameter(Parameter { C::xmlKeyPanSpread().toStdString(), 0.7f, 0, 10000, 0, 100, Parameter::Type::Continuous });
    lead->addParameter(Parameter { C::xmlKeyVco1On().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    lead->addParameter(Parameter { C::xmlKeyVco1Level().toStdString(), 0.5f, 0, 10000, 10000, 100, Parameter::Type::Continuous });
    lead->addParameter(Parameter { C::xmlKeyVco2On().toStdString(), 1.0f, 0, 1, 1, 1, Parameter::Type::Boolean });
    lead->addParameter(Parameter { C::xmlKeyVco2Level().toStdString(), 0.2f, 0, 10000, 10000, 100, Parameter::Type::Continuous });
    fx.bindTrack(0, lead->name(), 72);

    MixAudioScanResult scan {};
    scan.isValid = true;
    scan.sampleRate = 48000;
    scan.durationSeconds = 120.0;
    scan.loudness.integratedLoudness = -10.0f;
    scan.loudness.truePeak = -1.2f;
    scan.stereo.isValid = true;
    scan.stereo.overall = { 0.65, 0.45, true, 2.1 };
    scan.stereo.bass = { 1.0, 0.0, true, 0.0 };
    scan.stereo.hasSectionBalance = true;
    scan.stereo.worstWindowBalanceDb = -3.8;
    scan.stereo.worstWindowTimeSeconds = 112.0;
    scan.stereo.maxBalanceSwingDb = 5.9;
    scan.advice.hasBalance = true;
    scan.advice.findings.push_back({ MixAdvisor::Topic::StereoBalance, MixAdvisor::Severity::Note, MixAdvisor::Direction::Above, 2.1f, 0.0, 0.0 });
    scan.advice.findings.push_back({ MixAdvisor::Topic::SectionStereoBalance, MixAdvisor::Severity::Note, MixAdvisor::Direction::Below, -3.8f, 0.0, 112.0 });

    const auto report { fx.service->analyze(&scan) };
    QVERIFY(hasRule(report, "lr_balance_overall"));
    QCOMPARE(findRule(report, "lr_balance_overall").severity, MixingOverviewService::Severity::Warning);
    QVERIFY(findRule(report, "lr_balance_overall").detail.contains(Constants::synthDDeviceName()));

    QVERIFY(hasRule(report, "lr_balance_section"));
    QCOMPARE(findRule(report, "lr_balance_section").severity, MixingOverviewService::Severity::Warning);
    QVERIFY(findRule(report, "lr_balance_section").title.contains("1:52"));

    // Should not duplicate MixAdvisor StereoBalance / SectionStereoBalance as measured_spectral_*
    const QString dupOverall { QString { "measured_spectral_%1" }.arg(static_cast<int>(MixAdvisor::Topic::StereoBalance)) };
    const QString dupSection { QString { "measured_spectral_%1" }.arg(static_cast<int>(MixAdvisor::Topic::SectionStereoBalance)) };
    QVERIFY(!hasRule(report, dupOverall));
    QVERIFY(!hasRule(report, dupSection));
}

void MixingOverviewServiceTest::test_renderWorkerScanMixOverview_shouldMeasureRenderedSong()
{
    qRegisterMetaType<noteahead::MixAudioScanResult>("noteahead::MixAudioScanResult");

    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    synth->toneFreqHz = 220.0;
    synth->toneAmplitude = 0.5;
    fx.bindTrack(0, synth->name(), 57);

    const auto clipper { fx.addStub(1, "Hot", Constants::synthDeviceName()) };
    clipper->toneFreqHz = 330.0;
    clipper->toneAmplitude = 1.2;
    fx.bindTrack(1, clipper->name(), 60);

    RenderWorker worker { fx.engine, fx.deviceService, fx.mixerService };
    int calls { 0 };
    bool ok { false };
    QString msg;
    MixAudioScanResult result {};
    QObject::connect(&worker, &RenderWorker::mixOverviewScanFinished, &worker, [&](bool s, const QString & m, const MixAudioScanResult & r) {
        calls++;
        ok = s;
        msg = m;
        result = r;
    });

    RenderWorker::EventList events;
    const auto inst { std::make_shared<Instrument>(QString::fromStdString(synth->name())) };
    NoteData nd { 0, 0 };
    nd.setAsNoteOn(57, 100);
    auto ev { std::make_shared<Event>(0, nd) };
    ev->setInstrument(inst);
    events.push_back(ev);

    RenderWorker::Timing timing { 120, 4, 6 };
    worker.scanMixOverview(events, timing, 48, 48000);

    QCOMPARE(calls, 1);
    QVERIFY2(ok, qPrintable(msg));
    QVERIFY(result.isValid);
    QVERIFY(result.durationSeconds > 0.5);
    QCOMPARE(result.devicePeaks.size(), size_t { 2 });
    const auto findPeak = [&](int slot) {
        return std::ranges::find_if(result.devicePeaks, [&](const auto & dp) { return dp.slot == slot; });
    };
    const auto p0 { findPeak(0) };
    const auto p1 { findPeak(1) };
    QVERIFY(p0 != result.devicePeaks.end());
    QVERIFY(p1 != result.devicePeaks.end());
    // Default fader (1.0 -> +10 dB or unity): regardless, offline peak must be real (not -120 dBFS) and hot slot clipped
    QVERIFY(p0->peakDb > -20.0f);
    QVERIFY(p1->clipped);
    QVERIFY(p1->peakDb >= 0.0f);
    QVERIFY(result.stereo.isValid);
    QVERIFY(result.stereo.overall.correlation > 0.99);
}

void MixingOverviewServiceTest::test_controller_filteringAndNavigation_shouldWork()
{
    Fixture fx;
    const auto dev { fx.addStub(0, "Bass 1", Constants::bassSynthDeviceName()) };
    auto ducker { std::make_shared<AutoDucker>() };
    ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString())->get().setFromXml(5);
    dev->insertEffectRack().setEffect(0, ducker);
    fx.bindTrack(0, dev->name(), 36);

    auto gainAfter { std::make_shared<Gain>() };
    fx.deviceService->insertEffectRack().setEffect(0, std::make_shared<TruePeakLimiter>());
    fx.deviceService->insertEffectRack().setEffect(1, gainAfter);

    MixingOverviewController controller { fx.service };
    controller.refresh();
    QVERIFY(controller.issueCount() >= 2);

    // Filter to MasterChain (category 3)
    controller.setCategoryFilter(static_cast<int>(MixingOverviewService::Category::MasterChain));
    const auto masterFindings { controller.findings() };
    QVERIFY(!masterFindings.isEmpty());

    QSignalSpy masterSpy { &controller, &MixingOverviewController::masterEffectsOpenRequested };
    controller.openFindingTarget(0);
    QCOMPARE(masterSpy.count(), 1);

    // Filter to Dynamics (category 2) -> broken_sidechain targets device 0
    controller.setCategoryFilter(static_cast<int>(MixingOverviewService::Category::Dynamics));
    QSignalSpy deviceSpy { &controller, &MixingOverviewController::deviceOpenRequested };
    controller.openFindingTarget(0);
    QCOMPARE(deviceSpy.count(), 1);
    QCOMPARE(deviceSpy.at(0).at(0).toInt(), 0);
}

void MixingOverviewServiceTest::test_controller_scanAudio_shouldRunQueuedWorkerAndUpdateReport()
{
    qRegisterMetaType<noteahead::MixAudioScanResult>("noteahead::MixAudioScanResult");

    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    synth->toneFreqHz = 220.0;
    synth->toneAmplitude = 0.4;
    fx.bindTrack(0, synth->name(), 57);

    const auto automationService { std::make_shared<AutomationService>(std::make_shared<PropertyService>()) };
    const auto renderService { std::make_shared<RenderService>(fx.engine, fx.deviceService, fx.mixerService, fx.editorService, automationService, fx.sideChainService) };

    MixingOverviewController controller { fx.service };
    controller.setRenderService(renderService);
    QVERIFY(!controller.hasAudioScan());

    controller.scanAudio();
    QVERIFY(controller.isScanning());
    while (controller.isScanning()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents);
    }

    QVERIFY2(controller.hasAudioScan(), qPrintable(controller.scanStatus()));
    const auto summary { controller.audioSummary() };
    QVERIFY(!summary.value("lufsText").toString().isEmpty());
    QVERIFY(!summary.value("corrAllText").toString().isEmpty());

    controller.clearAudioScan();
    QVERIFY(!controller.hasAudioScan());
}

void MixingOverviewServiceTest::test_parameterAutomation_missingTarget_shouldWarnAndSkipValidOrDisabled()
{
    Fixture fx;
    const auto dev { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    dev->addParameter(Parameter { "cutoff", 0.5f, 0, 1000, 500, 10 });
    const auto gainEffect { std::make_shared<Gain>() };
    dev->insertEffectRack().setEffect(0, gainEffect);
    fx.bindTrack(0, dev->name(), 60);

    // Valid device & effect automations must NOT warn
    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Device, dev->uuid(), "cutoff" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, true });
    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, gainEffect->id(), "gain" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, true });

    // Disabled orphaned automation must NOT warn
    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Device, "disabled-gone-uuid", "cutoff" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, false });

    // 1. Removed device UUID (grouped: two lanes targeting the same missing UUID + parameter -> 1 card)
    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Device, "removed-device-uuid", "resonance" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, true });
    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 1, 0, 0 }, { ParameterAutomation::Target::Owner::Device, "removed-device-uuid", "resonance" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, true });

    // 2. Removed effect ID
    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, "removed-effect-id", "mix" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, true });

    // 3. Valid device UUID but parameter key missing on swapped device
    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Device, dev->uuid(), "nonexistent_param" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, true });

    const auto report { fx.service->analyze() };
    std::vector<MixingOverviewService::Finding> paramFindings;
    std::ranges::copy_if(report.findings, std::back_inserter(paramFindings), [](const auto & f) {
        return f.ruleId == "parameter_automation_missing_target";
    });
    QCOMPARE(paramFindings.size(), size_t { 3 });
    for (const auto & f : paramFindings) {
        QCOMPARE(f.severity, MixingOverviewService::Severity::Warning);
        QCOMPARE(f.category, MixingOverviewService::Category::Routing);
        QCOMPARE(f.target.kind, MixingOverviewService::TargetKind::ParameterAutomations);
    }
    const auto groupedIt { std::ranges::find_if(paramFindings, [](const auto & f) {
        return f.title.contains("resonance");
    }) };
    QVERIFY(groupedIt != paramFindings.end());
    QVERIFY(groupedIt->detail.contains("2 enabled parameter automations"));
}

void MixingOverviewServiceTest::test_midiCcAndPitchBend_missingTarget_shouldWarnAndRespectMappingsAndExternalPorts()
{
    Fixture fx;
    const auto dev { fx.addStub(0, "Noteahead Internal Device 1", Constants::synthDeviceName()) };
    dev->ccControllers = { { 74, "Cutoff" } };
    dev->setMidiMappings({ MidiMapping { MidiMapping::Kind::Cc, 75, "cutoff" } });

    const auto song { fx.editorService->song() };
    // Track 0: internal device at slot 0; Track 1: missing internal slot; Track 2: no port; Track 3: external MIDI port
    song->setInstrument(0, std::make_shared<Instrument>(QString::fromStdString(dev->name())));
    song->setInstrument(1, std::make_shared<Instrument>("Noteahead Internal Device 9"));
    song->setInstrument(3, std::make_shared<Instrument>("ALSA MIDI Out"));

    // Valid CC 74 (built-in), CC 75 (custom mapping), CC 121 (channel mode), external port CC 20, disabled CC 99 -> must NOT warn
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 0, 0 }, 74, {}, {}, true });
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 0, 0 }, 75, {}, {}, true });
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 0, 0 }, 121, {}, {}, true });
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 3, 0 }, 20, {}, {}, true });
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 2, 0 }, 99, {}, {}, false });

    // Orphaned / unsupported CC automations: unsupported CC 71 on internal device, empty slot on Track 1, unassigned port on Track 2
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 0, 0 }, 71, {}, {}, true });
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 1, 0 }, 74, {}, {}, true });
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 2, 0 }, 74, {}, {}, true });

    // Pitch bend: valid on Track 0 and Track 3; orphaned on Track 1 (empty internal slot) and Track 2 (no port); disabled on Track 2 ignored
    fx.automationService->addPitchBendAutomation(PitchBendAutomation { 0, { 0, 0, 0 }, {}, {}, true });
    fx.automationService->addPitchBendAutomation(PitchBendAutomation { 0, { 0, 3, 0 }, {}, {}, true });
    fx.automationService->addPitchBendAutomation(PitchBendAutomation { 0, { 0, 1, 0 }, {}, {}, true });
    fx.automationService->addPitchBendAutomation(PitchBendAutomation { 0, { 0, 2, 0 }, {}, {}, true });
    fx.automationService->addPitchBendAutomation(PitchBendAutomation { 0, { 0, 2, 0 }, {}, {}, false });

    const auto report { fx.service->analyze() };
    const auto countRule = [&](const QString & ruleId) {
        return static_cast<int>(std::ranges::count_if(report.findings, [&](const auto & f) {
            return f.ruleId == ruleId && f.severity == MixingOverviewService::Severity::Warning && f.category == MixingOverviewService::Category::Routing;
        }));
    };
    QCOMPARE(countRule("midi_cc_automation_missing_target"), 3);
    QCOMPARE(countRule("pitch_bend_automation_missing_target"), 2);

    const auto ccFinding = findRule(report, "midi_cc_automation_missing_target");
    QCOMPARE(ccFinding.target.kind, MixingOverviewService::TargetKind::MidiCcAutomations);
    const auto pbFinding = findRule(report, "pitch_bend_automation_missing_target");
    QCOMPARE(pbFinding.target.kind, MixingOverviewService::TargetKind::PitchBendAutomations);
}

void MixingOverviewServiceTest::test_modulationSource_missingTarget_shouldWarnWithDeviceTarget()
{
    Fixture fx;
    const auto targetDev { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    targetDev->addParameter(Parameter { "cutoff", 0.5f, 0, 1000, 500, 10 });

    const auto modDev { std::make_shared<StubModulatorDevice>("LFO 1", Constants::lfoDeviceName().toStdString()) };
    modDev->targets = {
        { ParameterAutomation::Target::Owner::Device, targetDev->uuid(), "cutoff" }, // valid
        { ParameterAutomation::Target::Owner::Device, "missing-uuid", "shape" }, // broken
        { ParameterAutomation::Target::Owner::Device, "", "" }, // unassigned
    };
    fx.deviceService->setDevice(2, modDev);

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "modulation_source_missing_target"));
    const auto f = findRule(report, "modulation_source_missing_target");
    QCOMPARE(f.severity, MixingOverviewService::Severity::Warning);
    QCOMPARE(f.category, MixingOverviewService::Category::Routing);
    QCOMPARE(f.target.kind, MixingOverviewService::TargetKind::Device);
    QCOMPARE(f.target.deviceSlot, 2);
}

void MixingOverviewServiceTest::test_controller_openFindingTarget_shouldEmitAutomationDialogSignals()
{
    Fixture fx;
    const auto dev { fx.addStub(0, "Noteahead Internal Device 1", Constants::synthDeviceName()) };
    fx.editorService->song()->setInstrument(0, std::make_shared<Instrument>(QString::fromStdString(dev->name())));

    fx.automationService->addParameterAutomation(ParameterAutomation {
      0, { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Device, "missing-uuid", "cutoff" }, ParameterAutomation::Mode::Absolute, {}, {}, {}, true });
    fx.automationService->addMidiCcAutomation(MidiCcAutomation { 0, { 0, 0, 0 }, 71, {}, {}, true });
    fx.automationService->addPitchBendAutomation(PitchBendAutomation { 0, { 0, 1, 0 }, {}, {}, true });

    MixingOverviewController controller { fx.service };
    controller.refresh();

    QSignalSpy paramSpy { &controller, &MixingOverviewController::parameterAutomationsOpenRequested };
    QSignalSpy ccSpy { &controller, &MixingOverviewController::midiCcAutomationsOpenRequested };
    QSignalSpy pbSpy { &controller, &MixingOverviewController::pitchBendAutomationsOpenRequested };

    const auto findings = controller.findings();
    for (int i { 0 }; i < findings.size(); i++) {
        controller.openFindingTarget(i);
    }
    QCOMPARE(paramSpy.count(), 1);
    QCOMPARE(ccSpy.count(), 1);
    QCOMPARE(pbSpy.count(), 1);
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldWarnOnBoxyMidAndStrongResonance()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Boxy Synth", Constants::synthDeviceName()) };
    fx.bindTrack(0, synth->name(), 60);

    SpectrumAnalyzer::Result spectrum {};
    for (const double center : SpectrumAnalyzer::bandCenters()) {
        spectrum.bands.push_back(SpectrumAnalyzer::Band { center, 0.0f });
    }
    for (auto & band : spectrum.bands) {
        if (band.centerHz >= 125.0 && band.centerHz < 390.0) {
            band.levelDb = -2.8f;
        } else if (band.centerHz >= 390.0 && band.centerHz < 1250.0) {
            band.levelDb = 2.2f;
        } else if (band.centerHz >= 48.0 && band.centerHz < 52.0) {
            band.levelDb = 7.0f;
        }
    }
    spectrum.isValid = true;

    MixAudioScanResult scan {};
    scan.isValid = true;
    scan.sampleRate = 48000;
    scan.durationSeconds = 10.0;
    scan.loudness.integratedLoudness = -10.0f;
    scan.loudness.truePeak = -1.2f;
    scan.loudness.loudnessRange = 5.0f;
    scan.stereo.isValid = true;
    scan.stereo.overall = { 0.85, 0.30, true, 0.0 };
    scan.stereo.bass = { 1.0, 0.0, true, 0.0 };
    scan.advice = MixAdvisor::advise(spectrum, scan.loudness, scan.stereo);

    const auto report { fx.service->analyze(&scan) };
    const QString midRule { QString { "measured_spectral_%1" }.arg(static_cast<int>(MixAdvisor::Topic::Mid)) };
    const QString lowMidRule { QString { "measured_spectral_%1" }.arg(static_cast<int>(MixAdvisor::Topic::LowMid)) };
    const QString resRule { QString { "measured_spectral_%1" }.arg(static_cast<int>(MixAdvisor::Topic::Resonance)) };

    QVERIFY(hasRule(report, midRule));
    QCOMPARE(findRule(report, midRule).severity, MixingOverviewService::Severity::Warning);
    QVERIFY(findRule(report, midRule).measured);
    QVERIFY(findRule(report, midRule).suggestion.contains("400-1000 Hz"));

    QVERIFY(hasRule(report, lowMidRule));
    QCOMPARE(findRule(report, lowMidRule).severity, MixingOverviewService::Severity::Warning);
    QVERIFY(findRule(report, lowMidRule).measured);
    QVERIFY(findRule(report, lowMidRule).suggestion.contains("150-400 Hz"));

    QVERIFY(hasRule(report, resRule));
    QCOMPARE(findRule(report, resRule).severity, MixingOverviewService::Severity::Warning);
    QVERIFY(findRule(report, resRule).measured);
    QVERIFY(findRule(report, resRule).suggestion.contains("50 Hz"));
}

void MixingOverviewServiceTest::test_gainCutBoostFight_shouldFlagInfo()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    fx.bindTrack(0, synth->name());
    auto gain { std::make_shared<Gain>() };
    gain->parameter(Constants::NahdXml::xmlKeyGain().toStdString())->get().setValue(1.0f);
    synth->insertEffectRack().setEffect(0, gain);

    // A healthy level rules out gain_stacked, which has priority
    const auto scan { scanWithPeak(0, -12.0f) };
    QVERIFY(!hasRule(fx.service->analyze(&scan), "gain_cut_boost_fight"));

    synth->setGain(0.01f);
    const auto report { fx.service->analyze(&scan) };
    QVERIFY(hasRule(report, "gain_cut_boost_fight"));
    QCOMPARE(findRule(report, "gain_cut_boost_fight").severity, MixingOverviewService::Severity::Info);
    QCOMPARE(findRule(report, "gain_cut_boost_fight").target.deviceSlot, 0);
}

void MixingOverviewServiceTest::test_subMixerHot_shouldRequireTwoMembersAndNoLimiter()
{
    Fixture fx;
    const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
    fx.deviceService->setDevice(2, subMixer);
    subMixer->setVolume(1.0f);
    fx.addStub(0, "Lead 1", Constants::synthDeviceName());
    fx.addStub(1, "Lead 2", Constants::synthDeviceName());

    fx.deviceService->addSubMixerMember(2, 0);
    QVERIFY(!hasRule(fx.service->analyze(), "submixer_hot"));

    fx.deviceService->addSubMixerMember(2, 1);
    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "submixer_hot"));
    QCOMPARE(findRule(report, "submixer_hot").severity, MixingOverviewService::Severity::Warning);
    QCOMPARE(findRule(report, "submixer_hot").target.kind, MixingOverviewService::TargetKind::SubMixer);
    QCOMPARE(findRule(report, "submixer_hot").target.deviceSlot, 2);

    subMixer->insertEffectRack().setEffect(0, std::make_shared<TruePeakLimiter>());
    QVERIFY(!hasRule(fx.service->analyze(), "submixer_hot"));
}

void MixingOverviewServiceTest::test_missingHpf_shouldScaleSeverityWithTrackCount()
{
    Fixture fx;
    const auto addSynth = [&fx](int slot) {
        const auto synth { fx.addStub(slot, "Synth " + std::to_string(slot), Constants::synthDeviceName()) };
        fx.bindTrack(static_cast<size_t>(slot), synth->name());
        return synth;
    };

    const auto first { addSynth(0) };
    QVERIFY(!hasRule(fx.service->analyze(), "missing_hpf"));

    addSynth(1);
    const auto infoReport { fx.service->analyze() };
    QVERIFY(hasRule(infoReport, "missing_hpf"));
    QCOMPARE(findRule(infoReport, "missing_hpf").severity, MixingOverviewService::Severity::Info);
    QCOMPARE(findRule(infoReport, "missing_hpf").target.deviceSlot, 0);

    addSynth(2);
    addSynth(3);
    QCOMPARE(findRule(fx.service->analyze(), "missing_hpf").severity, MixingOverviewService::Severity::Warning);

    auto eq { std::make_shared<Eq8BandParametric>() };
    setEq8Band(*eq, 0, SvfFilter::Type::LowCut, 100.0, 0.0);
    first->insertEffectRack().setEffect(0, eq);
    const auto filteredReport { fx.service->analyze() };
    QCOMPARE(findRule(filteredReport, "missing_hpf").severity, MixingOverviewService::Severity::Info);
    QCOMPARE(findRule(filteredReport, "missing_hpf").target.deviceSlot, 1);
}

void MixingOverviewServiceTest::test_heavyMidDucking_shouldRequireHighPassAndOverlappingTrigger()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    fx.bindTrack(0, synth->name());
    auto ducker { std::make_shared<AutoDucker>() };
    synth->insertEffectRack().setEffect(1, ducker);
    QVERIFY(!hasRule(fx.service->analyze(), "heavy_mid_ducking"));

    auto eq { std::make_shared<Eq8BandParametric>() };
    setEq8Band(*eq, 0, SvfFilter::Type::LowCut, 150.0, 0.0);
    synth->insertEffectRack().setEffect(0, eq);
    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "heavy_mid_ducking"));
    QCOMPARE(findRule(report, "heavy_mid_ducking").severity, MixingOverviewService::Severity::Info);

    // The trigger plays nothing, so nothing is ducked
    fx.addStub(1, "Kick", Constants::kickSynthEdmDeviceName());
    ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString())->get().setFromXml(1);
    QVERIFY(!hasRule(fx.service->analyze(), "heavy_mid_ducking"));
}

void MixingOverviewServiceTest::test_bypassedInsertRack_shouldRequireEnabledEffect()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    synth->insertEffectRack().setEnabled(false);
    QVERIFY(!hasRule(fx.service->analyze(), "bypassed_insert_rack"));

    synth->insertEffectRack().setEffect(0, std::make_shared<Gain>());
    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "bypassed_insert_rack"));
    QCOMPARE(findRule(report, "bypassed_insert_rack").severity, MixingOverviewService::Severity::Info);

    synth->insertEffectRack().setEnabled(true);
    QVERIFY(!hasRule(fx.service->analyze(), "bypassed_insert_rack"));
}

void MixingOverviewServiceTest::test_compressorStacking_shouldCountTrackGroupAndMaster()
{
    Fixture fx;
    const auto subMixer { std::make_shared<SubMixerDevice>("SubMixer 1") };
    fx.deviceService->setDevice(1, subMixer);
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    fx.deviceService->addSubMixerMember(1, 0);

    synth->insertEffectRack().setEffect(0, std::make_shared<Compressor>());
    subMixer->insertEffectRack().setEffect(0, std::make_shared<Compressor>());
    QVERIFY(!hasRule(fx.service->analyze(), "compressor_stacking"));

    fx.deviceService->insertEffectRack().setEffect(0, std::make_shared<Compressor>());
    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "compressor_stacking"));
    QCOMPARE(findRule(report, "compressor_stacking").target.deviceSlot, 0);
    QVERIFY(findRule(report, "compressor_stacking").detail.contains("Track (1) + Group (1) + Master (1)"));
}

void MixingOverviewServiceTest::test_unusedActiveDevice_shouldIgnoreMutedAndSidechainSources()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    fx.bindTrack(0, synth->name());
    const auto unused { fx.addStub(1, "Synth 2", Constants::synthDeviceName()) };

    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "unused_active_device"));
    QCOMPARE(findRule(report, "unused_active_device").target.deviceSlot, 1);

    unused->setMuted(true);
    QVERIFY(!hasRule(fx.service->analyze(), "unused_active_device"));
    unused->setMuted(false);

    auto ducker { std::make_shared<AutoDucker>() };
    ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString())->get().setFromXml(1);
    synth->insertEffectRack().setEffect(0, ducker);
    QVERIFY(!hasRule(fx.service->analyze(), "unused_active_device"));
}

void MixingOverviewServiceTest::test_noMasterLimiter_shouldRequireNotes()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    QVERIFY(!hasRule(fx.service->analyze(), "no_master_limiter"));

    fx.bindTrack(0, synth->name());
    const auto report { fx.service->analyze() };
    QVERIFY(hasRule(report, "no_master_limiter"));
    QVERIFY(!report.master.hasLimiter);

    fx.deviceService->insertEffectRack().setEffect(0, std::make_shared<TruePeakLimiter>());
    const auto limitedReport { fx.service->analyze() };
    QVERIFY(!hasRule(limitedReport, "no_master_limiter"));
    QVERIFY(limitedReport.master.hasLimiter);
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldFlagHotAndClippedDevicePeaks()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };

    const auto safeScan { scanWithPeak(0, -3.0f) };
    const auto safeReport { fx.service->analyze(&safeScan) };
    QVERIFY(!hasRule(safeReport, "device_peak_hot"));
    QVERIFY(safeReport.tracks.front().hasMeasuredPeak);

    const auto hotScan { scanWithPeak(0, -1.0f) };
    const auto hotReport { fx.service->analyze(&hotScan) };
    QVERIFY(hasRule(hotReport, "device_peak_hot"));
    QVERIFY(findRule(hotReport, "device_peak_hot").measured);
    QVERIFY(!hasRule(hotReport, "device_clipped"));

    const auto clippedScan { scanWithPeak(0, 0.0f) };
    const auto clippedReport { fx.service->analyze(&clippedScan) };
    QVERIFY(hasRule(clippedReport, "device_clipped"));
    QVERIFY(!hasRule(clippedReport, "device_peak_hot"));
    QVERIFY(clippedReport.tracks.front().clipped);

    synth->setMuted(true);
    QVERIFY(!hasRule(fx.service->analyze(&clippedScan), "device_clipped"));
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldFlagTruePeakBySeverity()
{
    Fixture fx;
    const auto analyzeTruePeak = [&fx](float valueDb) {
        MixAudioScanResult scan {};
        scan.isValid = true;
        MixAdvisor::Finding finding {};
        finding.topic = MixAdvisor::Topic::TruePeak;
        finding.valueDb = valueDb;
        scan.advice.findings.push_back(finding);
        return fx.service->analyze(&scan);
    };

    const auto report { analyzeTruePeak(-0.5f) };
    QVERIFY(hasRule(report, "measured_true_peak"));
    QCOMPARE(findRule(report, "measured_true_peak").severity, MixingOverviewService::Severity::Warning);
    QCOMPARE(findRule(analyzeTruePeak(0.3f), "measured_true_peak").severity, MixingOverviewService::Severity::Issue);
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldFlagLoudnessOutsideTargets()
{
    Fixture fx;
    const auto analyzeLoudness = [&fx](float integratedLoudness) {
        MixAudioScanResult scan {};
        scan.isValid = true;
        scan.loudness.integratedLoudness = integratedLoudness;
        return fx.service->analyze(&scan);
    };

    const auto loudReport { analyzeLoudness(-6.0f) };
    QVERIFY(hasRule(loudReport, "lufs_very_loud"));
    QVERIFY(!hasRule(loudReport, "lufs_very_quiet"));

    const auto normalReport { analyzeLoudness(-12.0f) };
    QVERIFY(!hasRule(normalReport, "lufs_very_loud"));
    QVERIFY(!hasRule(normalReport, "lufs_very_quiet"));

    QVERIFY(hasRule(analyzeLoudness(-30.0f), "lufs_very_quiet"));
    // Silence is not a quiet mix
    QVERIFY(!hasRule(analyzeLoudness(-70.0f), "lufs_very_quiet"));
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldFlagPhaseAndNarrowStereo()
{
    Fixture fx;
    const auto analyzeStereo = [&fx](double correlation, double sideToMidRatio) {
        MixAudioScanResult scan {};
        scan.isValid = true;
        scan.stereo.overall.hasEnergy = true;
        scan.stereo.overall.correlation = correlation;
        scan.stereo.overall.sideToMidRatio = sideToMidRatio;
        return fx.service->analyze(&scan);
    };

    const auto antiPhaseReport { analyzeStereo(-0.3, 1.5) };
    QVERIFY(hasRule(antiPhaseReport, "overall_phase_issue"));
    QCOMPARE(findRule(antiPhaseReport, "overall_phase_issue").severity, MixingOverviewService::Severity::Issue);
    QCOMPARE(findRule(analyzeStereo(0.1, 0.9), "overall_phase_issue").severity, MixingOverviewService::Severity::Warning);

    const auto narrowReport { analyzeStereo(0.99, 0.05) };
    QVERIFY(hasRule(narrowReport, "narrow_stereo_mix"));
    QVERIFY(!hasRule(narrowReport, "overall_phase_issue"));

    const auto healthyReport { analyzeStereo(0.7, 0.3) };
    QVERIFY(!hasRule(healthyReport, "narrow_stereo_mix"));
    QVERIFY(!hasRule(healthyReport, "overall_phase_issue"));
}

void MixingOverviewServiceTest::test_audioScanMerge_shouldIgnoreInvalidScan()
{
    Fixture fx;
    fx.addStub(0, "Synth 1", Constants::synthDeviceName());
    auto scan { scanWithPeak(0, 0.0f) };
    scan.loudness.integratedLoudness = -6.0f;
    scan.isValid = false;

    const auto report { fx.service->analyze(&scan) };
    QVERIFY(!report.audioScan.isValid);
    QVERIFY(!report.tracks.front().hasMeasuredPeak);
    QVERIFY(std::ranges::none_of(report.findings, [](const auto & f) { return f.measured; }));
}

void MixingOverviewServiceTest::test_report_shouldSortAndCountFindings()
{
    Fixture fx;
    const auto synth { fx.addStub(0, "Synth 1", Constants::synthDeviceName()) };
    fx.bindTrack(0, synth->name());
    fx.addStub(1, "Synth 2", Constants::synthDeviceName()); // Info: unused
    auto soloed { std::make_shared<Reverb>() };
    soloed->parameter(Constants::NahdXml::xmlKeySolo().toStdString())->get().setValue(1.0f); // Warning
    synth->insertEffectRack().setEffect(0, soloed);
    auto ducker { std::make_shared<AutoDucker>() };
    ducker->parameter(Constants::NahdXml::xmlKeySideChainSourceDevice().toStdString())->get().setFromXml(5); // Issue: empty slot
    synth->insertEffectRack().setEffect(1, ducker);

    const auto report { fx.service->analyze() };
    QVERIFY(report.issueCount > 0);
    QVERIFY(report.warningCount > 0);
    QVERIFY(report.infoCount > 0);
    QCOMPARE(report.issueCount + report.warningCount + report.infoCount, static_cast<int>(report.findings.size()));
    QVERIFY(std::ranges::is_sorted(report.findings, std::ranges::greater {}, &MixingOverviewService::Finding::severity));

    const auto & row { report.tracks.front() };
    QCOMPARE(row.slot, 0);
    QCOMPARE(row.worstSeverity, MixingOverviewService::Severity::Issue);
    QCOMPARE(row.enabledInsertCount, 2);
    QCOMPARE(row.findingCount, static_cast<int>(std::ranges::count_if(report.findings, [](const auto & f) { return f.target.deviceSlot == 0; })));
}

void MixingOverviewServiceTest::test_analyze_shouldReturnEmptyReportWithoutDeviceService()
{
    const MixingOverviewService service { {}, {}, {}, {} };
    const auto report { service.analyze() };
    QVERIFY(report.findings.empty());
    QVERIFY(report.tracks.empty());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(mixing_overview_service_test, noteahead::MixingOverviewServiceTest)
