#include "render_service_test.hpp"

#include "../../application/service/automation_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/mixer_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/render_service.hpp"
#include "../../application/service/render_worker.hpp"
#include "../../application/service/selection_service.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/dsp/audio_context.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/effects/master_calibration.hpp"
#include "../../domain/tracker/audio_clip_layout.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/parameter_automation.hpp"
#include "../../domain/tracker/song.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/audio_track/audio_track_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <numbers>
#include <optional>
#include <sndfile.h>
#include <span>
#include <vector>

namespace noteahead {

//! Blocks until the spy has seen `count` renders finish, however long they take.
//!
//! The worker hands its result back through the event loop, so waiting on the loop rather than on
//! the clock follows the render itself: a CI machine still linking while the tests run has stalled a
//! one-bar render for five seconds, and any timeout short enough to be useful can lose that race. A
//! render that never finishes is left to ctest's own timeout.
static void waitForRenders(const QSignalSpy & spy, qsizetype count)
{
    while (spy.count() < count) {
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents);
    }
}

//! A device that records the note length the render hands it, and nothing else.
//!
//! What it is for: a rendered song has to reach a device with the same note length a played one
//! does. Speech's Line mode fits a spoken line inside the note that speaks it, so a render that
//! dropped the length spoke to a different clock than playback did -- silently, because a device
//! with no length simply falls back to its own setting.
class NoteBeatsProbeDevice : public Device
{
public:
    std::string name() const override
    {
        return "NoteBeatsProbe";
    }

    std::string category() const override
    {
        return "Test";
    }

    std::string typeName() const override
    {
        return "NoteBeatsProbe";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000beef";
    }

    void processDeviceMidiNoteOn(uint8_t, uint8_t) override
    {
        m_received.push_back(noteBeats());
    }

    void processDeviceMidiNoteOff(uint8_t) override
    {
    }

    void processMidiAllNotesOff() override
    {
    }

    void processDeviceMidiCc(uint8_t, uint8_t, uint8_t) override
    {
    }

    void processAudio(AudioContext &) override
    {
    }

    const std::vector<std::optional<double>> & received() const
    {
        return m_received;
    }

private:
    std::vector<std::optional<double>> m_received;
};

//! An effect that remembers the value its one parameter had in every block it was asked to render.
class ParameterProbeEffect : public Effect
{
public:
    ParameterProbeEffect()
    {
        addParameter(Parameter { "probe", 0.5f, 0, 10000, 5000, 100 });
    }

    std::string type() const override
    {
        return "ParameterProbe";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-0000000fade0";
    }

    const std::vector<float> & seen() const
    {
        return m_seen;
    }

protected:
    void processSample(double &, double &) override
    {
    }

    void processBlock(AudioContext & context) override
    {
        if (!context.priming) {
            m_seen.push_back(parameter("probe")->get().value());
        }
    }

private:
    std::vector<float> m_seen;
};

//! An effect that puts a click into the signal at a fixed frame of the render.
class ClickEffect : public Effect
{
public:
    static constexpr uint64_t ClickFrame { 1000 };

    std::string type() const override
    {
        return "Click";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000c11c";
    }

    void reset() override
    {
        m_frame = 0;
    }

protected:
    void processSample(double & left, double & right) override
    {
        if (m_frame++ == ClickFrame) {
            left += 0.5;
            right += 0.5;
        }
    }

private:
    uint64_t m_frame { 0 };
};

//! An effect that does nothing but delay the signal, and says by how much, as a linear-phase
//! filter does.
class LatencyEffect : public Effect
{
public:
    static constexpr size_t Latency { 3000 };

    std::string type() const override
    {
        return "Latency";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-0000000de1a9";
    }

    size_t latencyFrames(double) const override
    {
        return Latency;
    }

    void reset() override
    {
        std::ranges::fill(m_left, 0.0);
        std::ranges::fill(m_right, 0.0);
        m_index = 0;
    }

protected:
    void processSample(double & left, double & right) override
    {
        std::swap(left, m_left[m_index]);
        std::swap(right, m_right[m_index]);
        m_index = (m_index + 1) % Latency;
    }

private:
    std::vector<double> m_left = std::vector<double>(Latency, 0.0);
    std::vector<double> m_right = std::vector<double>(Latency, 0.0);
    size_t m_index { 0 };
};

//! A device that remembers the value its one described parameter had in every block it rendered.
class ParameterProbeDevice : public Device
{
public:
    ParameterProbeDevice()
    {
        addParameter(Parameter { "probe", 0.5f, 0, 10000, 5000, 100 });
        // Described, or a device would not offer it to automation at all
        setParameterDisplay("probe", { .unit = "%", .max = 100.0, .label = "Probe" });
    }

    std::string name() const override
    {
        return "ParameterProbe";
    }

    std::string category() const override
    {
        return "Test";
    }

    std::string typeName() const override
    {
        return "ParameterProbe";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000d0e5";
    }

    void processDeviceMidiNoteOn(uint8_t, uint8_t) override
    {
    }

    void processDeviceMidiNoteOff(uint8_t) override
    {
    }

    void processMidiAllNotesOff() override
    {
    }

    void processDeviceMidiCc(uint8_t, uint8_t, uint8_t) override
    {
    }

    void processAudio(AudioContext & context) override
    {
        if (!context.priming) {
            m_seen.push_back(parameter("probe")->get().value());
        }
    }

    //! Always, so that the engine never skips the silent probe and every block is seen
    bool hasActiveAudio() const override
    {
        return true;
    }

    const std::vector<float> & seen() const
    {
        return m_seen;
    }

private:
    std::vector<float> m_seen;
};

namespace {

class MockEditorService : public EditorService
{
public:
    MockEditorService()
      : EditorService { nullptr, nullptr, nullptr, nullptr }
    {
    }

    TrackIndexList trackIndices() const override
    {
        return m_trackIndices;
    }

    QString instrumentPortName(quint64 trackIndex) const override
    {
        return m_instrumentPorts.at(trackIndex);
    }

    QString trackName(quint64 trackIndex) const override
    {
        return QString("Track%1").arg(trackIndex);
    }

    quint64 beatsPerMinute() const override
    {
        return 120;
    }

    quint64 linesPerBeat() const override
    {
        return 4;
    }

    quint64 ticksPerLine() const override
    {
        // What Song itself uses. The render turns ticks into both seconds and beats with the
        // numbers the editor hands it, so a mock that disagrees with the song it is rendering
        // measures itself rather than the render.
        return 24;
    }

    void setTrackIndices(TrackIndexList indices)
    {
        m_trackIndices = indices;
    }

    void setInstrumentPort(quint64 trackIndex, QString port)
    {
        m_instrumentPorts[trackIndex] = port;
    }

private:
    TrackIndexList m_trackIndices;
    std::map<quint64, QString> m_instrumentPorts;
};

} // namespace

void RenderServiceTest::test_renderIndividualTracks_shouldSkipNonInternalInstruments()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    auto editorService = std::make_shared<MockEditorService>();
    auto propertyService = std::make_shared<PropertyService>();
    auto automationService = std::make_shared<AutomationService>(propertyService);
    auto sideChainService = std::make_shared<SideChainService>();

    auto song = std::make_shared<Song>();
    editorService->setSong(song);

    // Track 0: Internal
    // Track 1: External
    // Track 2: Internal
    editorService->setTrackIndices({ 0, 1, 2 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    editorService->setInstrumentPort(1, "External MIDI Port");
    editorService->setInstrumentPort(2, Constants::internalDevicePortPrefix() + " 2");

    RenderService renderService(audioEngine, deviceService, mixerService, editorService, automationService, sideChainService);

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QSignalSpy spy(&renderService, &RenderService::renderingFinished);

    renderService.renderIndividualTracks(tempDir.path());

    // Wait for it to finish.
    waitForRenders(spy, 1);

    // Check that it finished successfully
    QCOMPARE(spy.at(0).at(0).toBool(), true);

    // If it skipped Track 1, it should have rendered only 2 files.
    QDir dir(tempDir.path());
    QStringList files = dir.entryList(QDir::Files);
    files.sort();

    // QDir::entryList might contain "." and ".."
    files.removeAll(".");
    files.removeAll("..");

    // Each rendered file is accompanied by its loudness report
    QStringList reports = files.filter(".loudness.txt");
    QCOMPARE(reports.size(), 2);
    for (const auto & report : reports) {
        files.removeAll(report);
    }

    QCOMPARE(files.size(), 2);

    auto containsGlob = [](const QStringList & list, const QString & pattern) {
        QRegularExpression re(QRegularExpression::wildcardToRegularExpression(pattern));
        for (const auto & str : list) {
            if (re.match(str).hasMatch()) {
                return true;
            }
        }
        return false;
    };

    QVERIFY(containsGlob(files, "Track0_*.flac"));
    QVERIFY(containsGlob(files, "Track2_*.flac"));
    QVERIFY(!containsGlob(files, "Track1_*.flac"));

    // The settings a render was made with are carried in its name: sample rate, word length and
    // the oversampling, which changes the master audibly and would otherwise leave two renders of
    // the same song differing only in their timestamp.
    QVERIFY2(containsGlob(files, "Track0_*k_*bit_*x_*.flac"), qPrintable(files.join(", ")));

    // And last, after the date, the build that rendered it
    QVERIFY2(containsGlob(files, "Track0_*_" + Constants::applicationVersionWithCommit() + ".flac"), qPrintable(files.join(", ")));
}

void RenderServiceTest::test_renderIndividualTracks_shouldRestoreMixerState()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    auto editorService = std::make_shared<MockEditorService>();
    auto propertyService = std::make_shared<PropertyService>();
    auto automationService = std::make_shared<AutomationService>(propertyService);
    auto sideChainService = std::make_shared<SideChainService>();

    auto song = std::make_shared<Song>();
    editorService->setSong(song);

    editorService->setTrackIndices({ 0, 1 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    editorService->setInstrumentPort(1, Constants::internalDevicePortPrefix() + " 2");

    // Set some initial mixer state
    mixerService->soloTrack(0, true);
    mixerService->muteTrack(1, true);

    RenderService renderService(audioEngine, deviceService, mixerService, editorService, automationService, sideChainService);

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QSignalSpy spy(&renderService, &RenderService::renderingFinished);

    renderService.renderIndividualTracks(tempDir.path());

    waitForRenders(spy, 1);

    // Mixer state should be restored
    QCOMPARE(mixerService->isTrackSoloed(0), true);
    QCOMPARE(mixerService->isTrackSoloed(1), false);
    QCOMPARE(mixerService->isTrackMuted(1), true);
    QCOMPARE(mixerService->isTrackMuted(0), false);
}

void RenderServiceTest::test_renderMaster_secondRender_shouldStartFromZeroProgress()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    auto editorService = std::make_shared<MockEditorService>();
    auto propertyService = std::make_shared<PropertyService>();
    auto automationService = std::make_shared<AutomationService>(propertyService);
    auto sideChainService = std::make_shared<SideChainService>();

    editorService->setSong(std::make_shared<Song>());

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    // The progress bar appears when isRendering turns true, so what it shows first is whatever
    // progress reads at that moment.
    double progressWhenBarAppears = -1.0;
    QObject::connect(&renderService, &RenderService::isRenderingChanged, &renderService, [&] {
        if (renderService.isRendering()) {
            progressWhenBarAppears = renderService.progress();
        }
    });

    QSignalSpy spy { &renderService, &RenderService::renderingFinished };

    renderService.renderMaster(QDir { tempDir.path() }.filePath("first.flac"));
    waitForRenders(spy, 1);
    QCOMPARE(progressWhenBarAppears, 0.0);

    // The first render left progress where it finished. Starting another one has to clear that, or
    // the bar shows the previous export as complete until the first progress callback lands.
    QVERIFY2(renderService.progress() > 0.0, qPrintable(QString::number(renderService.progress())));

    progressWhenBarAppears = -1.0;
    renderService.renderMaster(QDir { tempDir.path() }.filePath("second.flac"));
    QCOMPARE(progressWhenBarAppears, 0.0);

    waitForRenders(spy, 2);
}

void RenderServiceTest::test_renderMaster_shouldGiveTheDeviceTheNoteLength()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    auto editorService = std::make_shared<MockEditorService>();
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    auto sideChainService = std::make_shared<SideChainService>();

    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));

    // Eight lines at four to the beat is two beats, which is what the device must be told.
    NoteData noteOn;
    noteOn.setAsNoteOn(60, 100);
    song->setNoteDataAtPosition(noteOn, { 0, 0, 0, 0, 0 });
    NoteData noteOff;
    noteOff.setAsNoteOff(60);
    song->setNoteDataAtPosition(noteOff, { 0, 0, 0, 8, 0 });

    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");

    // The port name numbers the slot from one and the rack numbers it from zero, so the device
    // behind "Internal Device 1" sits in slot 0.
    const auto probe = std::make_shared<NoteBeatsProbeDevice>();
    deviceService->setDevice(0, probe);

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QSignalSpy spy { &renderService, &RenderService::renderingFinished };
    renderService.renderMaster(tempDir.filePath("render.flac"));
    waitForRenders(spy, 1);
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));

    QVERIFY2(!probe->received().empty(), "the render never reached the device");
    const auto beats = probe->received().front();
    QVERIFY2(beats.has_value(), "the render gave the device no note length at all");
    QVERIFY2(std::abs(*beats - 2.0) < 1.0e-6, qPrintable(QString::number(*beats)));
}

void RenderServiceTest::test_renderMaster_parameterAutomation_shouldSweepTheEffect()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    auto editorService = std::make_shared<MockEditorService>();
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    auto sideChainService = std::make_shared<SideChainService>();
    automationService->setTargetResolver([deviceService](const ParameterAutomation::Target & target) -> std::shared_ptr<ParameterAutomationTarget> {
        if (target.owner == ParameterAutomation::Target::Owner::Device) {
            return deviceService->findDevice(target.ownerId);
        }
        return deviceService->findEffect(target.ownerId);
    });

    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");

    // On the master inserts, so that the automation is seen to need no device of its own.
    const auto probe = std::make_shared<ParameterProbeEffect>();
    deviceService->insertEffectRack().setEffect(0, probe);

    // Lines 0 to 16, all the way up.
    automationService->addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Effect, probe->id(), "probe" }, ParameterAutomation::Mode::Absolute, { 0, 16, 0.0, 1.0 }, {}, {}, true });

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QSignalSpy spy { &renderService, &RenderService::renderingFinished };
    renderService.renderMaster(tempDir.filePath("render.flac"));
    waitForRenders(spy, 1);
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));

    const auto & seen = probe->seen();
    QVERIFY(!seen.empty());
    QCOMPARE(seen.front(), 0.0f);
    QVERIFY(std::ranges::find(seen, 1.0f) != seen.end());
    // Rising the whole way, and through far more values than the sixteen lines it spans: the sweep
    // is rendered tick by tick rather than stepped once a line.
    QVERIFY(std::ranges::is_sorted(seen.begin(), std::ranges::find(seen, 1.0f)));
    std::vector<float> distinct = seen;
    std::ranges::sort(distinct);
    distinct.erase(std::unique(distinct.begin(), distinct.end()), distinct.end());
    QVERIFY2(distinct.size() > 100, qPrintable(QString::number(distinct.size())));

    // And the render leaves the knob as the user set it
    QCOMPARE(probe->parameter("probe")->get().value(), 0.5f);
}

void RenderServiceTest::test_renderMaster_parameterAutomation_shouldSweepTheDevice()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    auto editorService = std::make_shared<MockEditorService>();
    auto automationService = std::make_shared<AutomationService>(std::make_shared<PropertyService>());
    auto sideChainService = std::make_shared<SideChainService>();
    automationService->setTargetResolver([deviceService](const ParameterAutomation::Target & target) -> std::shared_ptr<ParameterAutomationTarget> {
        if (target.owner == ParameterAutomation::Target::Owner::Device) {
            return deviceService->findDevice(target.ownerId);
        }
        return deviceService->findEffect(target.ownerId);
    });

    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");

    const auto probe = std::make_shared<ParameterProbeDevice>();
    deviceService->setDevice(0, probe);
    probe->parameter("probe")->get().setValue(0.8f);

    // Relative, from nothing up to the knob over lines 0 to 16
    automationService->addParameterAutomation({ 0, AutomationLocation { 0, 0, 0 }, { ParameterAutomation::Target::Owner::Device, probe->uuid(), "probe" }, ParameterAutomation::Mode::Relative, { 0, 16, 0.0, 1.0 }, {}, {}, true });

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QSignalSpy spy { &renderService, &RenderService::renderingFinished };
    renderService.renderMaster(tempDir.filePath("render.flac"));
    waitForRenders(spy, 1);
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));

    const auto & seen = probe->seen();
    QVERIFY(!seen.empty());
    QCOMPARE(seen.front(), 0.0f);
    // Up to the knob and no further: relative never passes the setting it scales
    const auto top = std::ranges::max(seen);
    QVERIFY(std::abs(top - 0.8f) < 1.0e-6f);
    QVERIFY(std::ranges::is_sorted(seen.begin(), std::ranges::find_if(seen, [](float value) { return std::abs(value - 0.8f) < 1.0e-6f; })));
    std::vector<float> distinct = seen;
    std::ranges::sort(distinct);
    distinct.erase(std::unique(distinct.begin(), distinct.end()), distinct.end());
    QVERIFY2(distinct.size() > 100, qPrintable(QString::number(distinct.size())));

    // And the render leaves the knob as the user set it
    QCOMPARE(probe->parameter("probe")->get().value(), 0.8f);
}

void RenderServiceTest::test_renderMaster_shouldTagTheBuild()
{
    // The project only knows the build that last saved it, so the file says which build rendered it
    for (const auto format : { AudioFormat::Wav, AudioFormat::Flac }) {
        auto audioEngine = std::make_shared<AudioEngine>();
        auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
        auto editorService = std::make_shared<MockEditorService>();
        auto song = std::make_shared<Song>();
        song->metadata().renderSettings().setFormat(static_cast<int>(format));
        song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
        editorService->setSong(song);
        editorService->setTrackIndices({ 0 });
        editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");

        RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
        QTemporaryDir tempDir;
        const auto path = tempDir.filePath(format == AudioFormat::Flac ? "render.flac" : "render.wav");
        QSignalSpy spy { &renderService, &RenderService::renderingFinished };
        renderService.renderMaster(path);
        waitForRenders(spy, 1);
        QVERIFY(spy.at(0).at(0).toBool());

        SF_INFO info {};
        const auto file = sf_open(path.toStdString().c_str(), SFM_READ, &info);
        QVERIFY(file);
        const auto software = sf_get_string(file, SF_STR_SOFTWARE);
        const QString tag = software ? software : "";
        sf_close(file);
        // libsndfile adds its own name to a WAV's: "Noteahead 13.0.0-e39e56a2 (libsndfile-1.2.2)"
        QVERIFY2(tag.startsWith(Constants::applicationName() + " " + Constants::applicationVersionWithCommit()), qPrintable(tag));
    }
}

namespace {

//! Renders an empty song through @p masterInserts and returns the left channel of the file.
std::vector<float> renderThrough(const std::vector<std::shared_ptr<Effect>> & masterInserts, const std::function<void(RenderSettings &)> & configure = {})
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto editorService = std::make_shared<MockEditorService>();
    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    if (configure) {
        configure(song->metadata().renderSettings());
    }
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    for (size_t i = 0; i < masterInserts.size(); i++) {
        deviceService->insertEffectRack().setEffect(i, masterInserts.at(i));
    }

    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QTemporaryDir tempDir;
    const auto path = tempDir.filePath("render.wav");
    QSignalSpy spy { &renderService, &RenderService::renderingFinished };
    renderService.renderMaster(path);
    waitForRenders(spy, 1);
    if (!spy.at(0).at(0).toBool()) {
        return {};
    }

    SndFileReader reader;
    AudioFileReader::Info info {};
    if (!reader.open(path.toStdString(), AudioFileReader::Mode::Read, info)) {
        return {};
    }
    std::vector<float> interleaved(static_cast<size_t>(info.frames * info.channels));
    reader.readFloat(std::span<float> { interleaved });
    reader.close();
    std::vector<float> left;
    for (size_t i = 0; i < interleaved.size(); i += static_cast<size_t>(info.channels)) {
        left.push_back(interleaved.at(i));
    }
    return left;
}

size_t loudestFrame(const std::vector<float> & samples)
{
    return static_cast<size_t>(std::distance(samples.begin(), std::ranges::max_element(samples, {}, [](float sample) { return std::abs(sample); })));
}

} // namespace

void RenderServiceTest::test_renderMaster_masterLatency_shouldBeTakenOut()
{
    // A linear-phase master is late by its latency. The render drops that many frames from the start
    // and renders that many more at the end, so the file is the song, in time and at its length.
    const auto plain = renderThrough({ std::make_shared<ClickEffect>() });
    const auto late = renderThrough({ std::make_shared<ClickEffect>(), std::make_shared<LatencyEffect>() });
    QVERIFY(!plain.empty());
    QCOMPARE(late.size(), plain.size());
    QCOMPARE(loudestFrame(plain), size_t { ClickEffect::ClickFrame });
    QCOMPARE(loudestFrame(late), size_t { ClickEffect::ClickFrame });
    QVERIFY(std::abs(late.at(ClickEffect::ClickFrame) - 0.5f) < 1.0e-3f);
}

void RenderServiceTest::test_renderMaster_masterLatency_withLeadIn_shouldStartAtLeadIn()
{
    // The lead-in is silence written past the master, so it must not pay off the master's latency:
    // the song still starts exactly where the lead-in ends.
    const auto plain = renderThrough({ std::make_shared<ClickEffect>(), std::make_shared<LatencyEffect>() });
    const auto leadIn = renderThrough({ std::make_shared<ClickEffect>(), std::make_shared<LatencyEffect>() }, [](RenderSettings & settings) {
        settings.setLeadInEnabled(true);
        settings.setLeadInTenths(1);
    });
    const size_t leadInFrames = static_cast<size_t>(RenderSettings {}.sampleRate()) / 10;
    QVERIFY(!plain.empty());
    QCOMPARE(leadIn.size(), plain.size() + leadInFrames);
    QCOMPARE(loudestFrame(leadIn), size_t { ClickEffect::ClickFrame } + leadInFrames);
}

void RenderServiceTest::test_renderMaster_disabledLatency_shouldNotBeTakenOut()
{
    // Only what is actually in the path counts
    auto latency = std::make_shared<LatencyEffect>();
    latency->setEnabled(false);
    const auto render = renderThrough({ std::make_shared<ClickEffect>(), latency });
    QVERIFY(!render.empty());
    QCOMPARE(loudestFrame(render), size_t { ClickEffect::ClickFrame });
}

namespace {

class ToneDevice : public Device
{
public:
    explicit ToneDevice(std::string devName = Constants::internalDevicePortPrefix().toStdString() + " 1")
      : m_name { std::move(devName) }
    {
    }

    std::string name() const override
    {
        return m_name;
    }

private:
    std::string m_name;
    bool m_active_pad_dummy { false };

public:
    std::string category() const override
    {
        return "Test";
    }

    std::string typeName() const override
    {
        return "Tone";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000c001";
    }

    void processDeviceMidiNoteOn(uint8_t, uint8_t) override
    {
        m_active = true;
    }

    void processDeviceMidiNoteOff(uint8_t) override
    {
        m_active = false;
    }

    void processDeviceMidiCc(uint8_t, uint8_t, uint8_t) override
    {
    }

    void processMidiAllNotesOff() override
    {
        m_active = false;
    }

    void processAudio(AudioContext & ctx) override
    {
        m_maxOversampleFactor = std::max(m_maxOversampleFactor, ctx.oversampleFactor);
        for (uint32_t i = 0; i < ctx.frameCount; i++) {
            const double s { 0.18 * std::sin(2.0 * std::numbers::pi * 110.0 * static_cast<double>(m_phase) / 48000.0) };
            ctx.buffer[i * 2] += s;
            ctx.buffer[i * 2 + 1] += s;
            m_phase++;
        }
    }

    uint8_t maxOversampleFactor() const
    {
        return m_maxOversampleFactor;
    }

    bool hasActiveAudio() const override
    {
        return true;
    }

    void reset() override
    {
        m_phase = 0;
        m_active = false;
    }

private:
    size_t m_phase { 0 };
    bool m_active { false };
    uint8_t m_maxOversampleFactor { 0 };
};

class CountingPassThroughEffect : public Effect
{
public:
    std::string type() const override
    {
        return "CountingPassThrough";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000c003";
    }

    void processSample(double &, double &) override
    {
        m_processCount++;
    }

    size_t processCount() const
    {
        return m_processCount;
    }

private:
    size_t m_processCount { 0 };
};

class CalibrationProbeEffect : public Effect, public MasterCalibrationConsumer
{
public:
    std::string type() const override
    {
        return "CalibrationProbe";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000c002";
    }

    void processSample(double &, double &) override
    {
    }

    void setCalibration(const MasterCalibration & calibration) override
    {
        m_calibration = calibration;
        m_calibrationCount++;
    }

    void clearCalibration() override
    {
        m_calibration = {};
    }

    MasterCalibration calibration() const override
    {
        return m_calibration;
    }

    void setCalibrationBypass(bool bypass) override
    {
        m_bypass = bypass;
    }

    double thresholdDb() const override
    {
        return -6.0;
    }

    double ceilingDb() const override
    {
        return -1.2;
    }

    MasterCalibration calibrateFromStereo(std::span<const float> interleavedStereo, uint32_t) const override
    {
        MasterCalibration cal {};
        if (!m_simulateSilent && !interleavedStereo.empty()) {
            cal.valid = true;
            cal.autoEqBandDb = { 1.0, 0.5, -1.5, 0.0, 0.5, -0.5, 0.25 };
        }
        return cal;
    }

    void setSimulateSilent(bool silent)
    {
        m_simulateSilent = silent;
    }

    int calibrationCount() const
    {
        return m_calibrationCount;
    }

    bool isBypassed() const
    {
        return m_bypass;
    }

private:
    MasterCalibration m_calibration {};
    int m_calibrationCount { 0 };
    bool m_bypass { false };
    bool m_simulateSilent { false };
};

} // namespace

void RenderServiceTest::test_calibrateMasterEffects_shouldCalibrateWithoutEmittingRenderingFinished()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    deviceService->setDevice(0, std::make_shared<ToneDevice>());
    auto probe = std::make_shared<CalibrationProbeEffect>();
    deviceService->insertEffectRack().setEffect(0, probe);

    auto editorService = std::make_shared<MockEditorService>();
    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");

    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QSignalSpy finishSpy { &renderService, &RenderService::renderingFinished };
    QSignalSpy calSpy { &renderService, &RenderService::calibrationFinished };

    editorService->setIsModified(false);
    QVERIFY(!editorService->isModified());

    renderService.calibrateMasterEffects();
    waitForRenders(calSpy, 1);

    QCOMPARE(finishSpy.count(), 0);
    QVERIFY(calSpy.at(0).at(0).toBool());
    QCOMPARE(probe->calibrationCount(), 1);
    QVERIFY(probe->calibration().valid);
    QVERIFY(!probe->isBypassed());
    QVERIFY(editorService->isModified());
}

void RenderServiceTest::test_calibrateMasterEffects_silentSong_shouldNotMarkModified()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    deviceService->setDevice(0, std::make_shared<ToneDevice>());
    auto probe = std::make_shared<CalibrationProbeEffect>();
    probe->setSimulateSilent(true);
    deviceService->insertEffectRack().setEffect(0, probe);

    auto editorService = std::make_shared<MockEditorService>();
    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    editorService->setIsModified(false);

    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QSignalSpy calSpy { &renderService, &RenderService::calibrationFinished };

    renderService.calibrateMasterEffects();
    waitForRenders(calSpy, 1);

    QVERIFY(calSpy.at(0).at(0).toBool());
    QCOMPARE(probe->calibrationCount(), 0);
    QVERIFY(!probe->calibration().valid);
    QVERIFY(!editorService->isModified());
}

void RenderServiceTest::test_calibrateMasterEffects_shouldStopBeforeConsumerSlotAndUse1xOversampling()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto toneDevice = std::make_shared<ToneDevice>();
    deviceService->setDevice(0, toneDevice);

    auto preEffect = std::make_shared<CountingPassThroughEffect>();
    auto probe = std::make_shared<CalibrationProbeEffect>();
    auto postEffect = std::make_shared<CountingPassThroughEffect>();
    deviceService->insertEffectRack().setEffect(0, preEffect);
    deviceService->insertEffectRack().setEffect(1, probe);
    deviceService->insertEffectRack().setEffect(2, postEffect);

    auto editorService = std::make_shared<MockEditorService>();
    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    song->metadata().renderSettings().setOversampleFactor(4);
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");

    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QSignalSpy calSpy { &renderService, &RenderService::calibrationFinished };

    renderService.calibrateMasterEffects();
    waitForRenders(calSpy, 1);

    QVERIFY(calSpy.at(0).at(0).toBool());
    QCOMPARE(probe->calibrationCount(), 1);
    QVERIFY(probe->calibration().valid);
    QVERIFY(preEffect->processCount() > 0);
    QCOMPARE(postEffect->processCount(), size_t { 0 });
    QCOMPARE(toneDevice->maxOversampleFactor(), uint8_t { 1 });
}

//! Remembers the loudest sample the master hands it.
class PeakProbeEffect : public Effect
{
public:
    std::string type() const override
    {
        return "PeakProbe";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000feed";
    }

    void processSample(double & left, double & right) override
    {
        m_peak = std::max({ m_peak.load(), std::abs(left), std::abs(right) });
    }

    double takePeak()
    {
        return m_peak.exchange(0.0);
    }

private:
    std::atomic<double> m_peak { 0.0 };
};

void RenderServiceTest::test_render_mutedDevice_shouldBeSilentExceptInStems()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto device = std::make_shared<ToneDevice>();
    device->setMuted(true);
    deviceService->setDevice(0, device);
    const auto probe = std::make_shared<PeakProbeEffect>();
    deviceService->insertEffectRack().setEffect(0, probe);

    auto editorService = std::make_shared<MockEditorService>();
    auto song = std::make_shared<Song>();
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    editorService->setIsModified(false);

    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QSignalSpy spy { &renderService, &RenderService::renderingFinished };

    // An export is what is heard
    renderService.renderMaster(tempDir.filePath("muted.wav"));
    waitForRenders(spy, 1);
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));
    QCOMPARE(probe->takePeak(), 0.0);

    // A stem plays its track whatever the mixer says, as it does for a muted track
    renderService.renderIndividualTracks(tempDir.path());
    waitForRenders(spy, 2);
    QVERIFY2(spy.at(1).at(0).toBool(), qPrintable(spy.at(1).at(1).toString()));
    QVERIFY(probe->takePeak() > 0.1);

    // And leaves the mute as it found it, without touching the project
    QVERIFY(device->muted());
    QVERIFY(!editorService->isModified());
    renderService.renderMaster(tempDir.filePath("muted_again.wav"));
    waitForRenders(spy, 3);
    QCOMPARE(probe->takePeak(), 0.0);
}

void RenderServiceTest::test_render_soloedDevice_shouldSilenceOthersExceptInStems()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto unsoloed = std::make_shared<ToneDevice>(Constants::internalDevicePortPrefix().toStdString() + " 1");
    const auto soloedMuted = std::make_shared<ToneDevice>(Constants::internalDevicePortPrefix().toStdString() + " 2");
    soloedMuted->setSoloed(true);
    soloedMuted->setMuted(true);
    deviceService->setDevice(0, unsoloed);
    deviceService->setDevice(1, soloedMuted);
    const auto probe = std::make_shared<PeakProbeEffect>();
    deviceService->insertEffectRack().setEffect(0, probe);

    auto editorService = std::make_shared<MockEditorService>();
    auto song = std::make_shared<Song>();
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    editorService->setIsModified(false);

    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QSignalSpy spy { &renderService, &RenderService::renderingFinished };

    // Master export honours Mixer solo: slot 0 is silenced, slot 1 is muted -> 0.0 peak
    renderService.renderMaster(tempDir.filePath("solo_master.wav"));
    waitForRenders(spy, 1);
    QVERIFY2(spy.at(0).at(0).toBool(), qPrintable(spy.at(0).at(1).toString()));
    QCOMPARE(probe->takePeak(), 0.0);

    // Stem export bypasses both Mixer mute and solo so Track 0 renders its sound
    renderService.renderIndividualTracks(tempDir.path());
    waitForRenders(spy, 2);
    QVERIFY2(spy.at(1).at(0).toBool(), qPrintable(spy.at(1).at(1).toString()));
    QVERIFY(probe->takePeak() > 0.1);

    // Solo/mute states and modified flag remain intact
    QVERIFY(!unsoloed->soloed());
    QVERIFY(soloedMuted->soloed());
    QVERIFY(soloedMuted->muted());
    QVERIFY(!editorService->isModified());

    renderService.renderMaster(tempDir.filePath("solo_master_again.wav"));
    waitForRenders(spy, 3);
    QCOMPARE(probe->takePeak(), 0.0);
}

void RenderServiceTest::test_renderMaster_andIndividualTracks_shouldNotAutoCalibrate()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    deviceService->setDevice(0, std::make_shared<ToneDevice>());
    auto probe = std::make_shared<CalibrationProbeEffect>();
    MasterCalibration priorCalibration {};
    priorCalibration.valid = true;
    priorCalibration.autoEqBandDb = { -1.5, 0.5, 1.0, 0.0, -0.5, 1.5, 0.5 };
    probe->setCalibration(priorCalibration);
    const int initialCount { probe->calibrationCount() };
    deviceService->insertEffectRack().setEffect(0, probe);

    auto editorService = std::make_shared<MockEditorService>();
    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");

    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService, std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QTemporaryDir tempDir;
    QSignalSpy renderSpy { &renderService, &RenderService::renderingFinished };

    // Individual track export should NOT calibrate master effects
    renderService.renderIndividualTracks(tempDir.path());
    waitForRenders(renderSpy, 1);
    QCOMPARE(probe->calibrationCount(), initialCount);
    QCOMPARE(probe->calibration().autoEqBandDb, priorCalibration.autoEqBandDb);

    // Master mix render should NOT auto-calibrate either; calibration is strictly manual
    renderService.renderMaster(tempDir.filePath("master.wav"));
    waitForRenders(renderSpy, 2);
    QCOMPARE(probe->calibrationCount(), initialCount);
    QCOMPARE(probe->calibration().autoEqBandDb, priorCalibration.autoEqBandDb);
}

namespace {

class BlockingCancelProbeDevice : public Device
{
public:
    std::string name() const override
    {
        return Constants::internalDevicePortPrefix().toStdString() + " 1";
    }

    std::string category() const override
    {
        return "Test";
    }

    std::string typeName() const override
    {
        return "BlockingCancelProbe";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000c201";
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

    void processAudio(AudioContext & ctx) override
    {
        for (uint32_t i = 0; i < ctx.frameCount; i++) {
            ctx.buffer[i * 2] += 0.1;
            ctx.buffer[i * 2 + 1] += 0.1;
        }

        std::unique_lock<std::mutex> lock { m_mutex };
        const int targetReset { m_targetResetCount };
        if (targetReset > 0 && m_resetCount == targetReset && !m_released) {
            m_paused = true;
            m_cv.wait_for(lock, std::chrono::seconds { 10 }, [this]() {
                return m_released;
            });
        }
    }

    bool hasActiveAudio() const override
    {
        return true;
    }

    void armBlockOnResetCount(int resetCount)
    {
        std::lock_guard<std::mutex> lock { m_mutex };
        m_targetResetCount = resetCount;
        m_paused = false;
        m_released = false;
    }

    void disarm()
    {
        std::lock_guard<std::mutex> lock { m_mutex };
        m_targetResetCount = 0;
        m_released = true;
        m_cv.notify_all();
    }

    bool isPaused() const
    {
        std::lock_guard<std::mutex> lock { m_mutex };
        return m_paused;
    }

    void release()
    {
        std::lock_guard<std::mutex> lock { m_mutex };
        m_released = true;
        m_cv.notify_all();
    }

protected:
    void resetDeviceAudio() override
    {
        std::lock_guard<std::mutex> lock { m_mutex };
        m_resetCount++;
    }

private:
    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    int m_resetCount { 0 };
    int m_targetResetCount { 0 };
    bool m_paused { false };
    bool m_released { false };
};

template<typename Predicate>
bool waitUntil(Predicate && pred, int timeoutMs = 10000)
{
    QElapsedTimer timer;
    timer.start();
    while (!pred()) {
        if (timer.elapsed() >= timeoutMs) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

struct ProbeReleaseGuard
{
    std::shared_ptr<BlockingCancelProbeDevice> dev;

    ~ProbeReleaseGuard()
    {
        if (dev) {
            dev->release();
        }
    }
};

} // namespace

void RenderServiceTest::test_cancelRender_whenIdle_shouldBeNoOp()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();
    const auto editorService = std::make_shared<MockEditorService>();
    const auto propertyService = std::make_shared<PropertyService>();
    const auto automationService = std::make_shared<AutomationService>(propertyService);
    const auto sideChainService = std::make_shared<SideChainService>();

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };

    QSignalSpy cancelingSpy { &renderService, &RenderService::isCancelingChanged };
    QSignalSpy cancelSpy { &renderService, &RenderService::renderingCanceled };
    QSignalSpy finishSpy { &renderService, &RenderService::renderingFinished };

    renderService.cancelRender();
    QCoreApplication::processEvents();

    QVERIFY(!renderService.isRendering());
    QVERIFY(!renderService.isCanceling());
    QCOMPARE(cancelingSpy.count(), 0);
    QCOMPARE(cancelSpy.count(), 0);
    QCOMPARE(finishSpy.count(), 0);
}

void RenderServiceTest::test_cancelRender_duringRenderMaster_shouldCancelCleanlyAndAllowRetry()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto probe = std::make_shared<BlockingCancelProbeDevice>();
    deviceService->setDevice(0, probe);

    const auto mixerService = std::make_shared<MixerService>();
    mixerService->soloTrack(0, true);

    const auto editorService = std::make_shared<MockEditorService>();
    editorService->setSong(std::make_shared<Song>());

    const auto propertyService = std::make_shared<PropertyService>();
    const auto automationService = std::make_shared<AutomationService>(propertyService);
    const auto sideChainService = std::make_shared<SideChainService>();

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };

    ProbeReleaseGuard releaseGuard { probe };

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const auto path1 = tempDir.filePath("canceled_master.flac");
    const auto path2 = tempDir.filePath("retry_master.flac");

    QSignalSpy cancelSpy { &renderService, &RenderService::renderingCanceled };
    QSignalSpy finishSpy { &renderService, &RenderService::renderingFinished };

    probe->armBlockOnResetCount(1);
    renderService.renderMaster(path1);
    QVERIFY(renderService.isRendering());

    QVERIFY(waitUntil([&probe]() { return probe->isPaused(); }));

    renderService.cancelRender();
    QVERIFY(renderService.isCanceling());
    QVERIFY(renderService.isRendering());

    probe->release();
    waitForRenders(cancelSpy, 1);

    QCOMPARE(cancelSpy.count(), 1);
    QCOMPARE(finishSpy.count(), 0);
    QVERIFY(!renderService.isRendering());
    QVERIFY(!renderService.isCanceling());
    QVERIFY(!QFileInfo::exists(path1));
    QVERIFY(!audioEngine->isExclusive());
    QVERIFY(mixerService->isTrackSoloed(0));

    // A subsequent render should work cleanly
    probe->disarm();
    renderService.renderMaster(path2);
    waitForRenders(finishSpy, 1);

    QCOMPARE(cancelSpy.count(), 1);
    QCOMPARE(finishSpy.count(), 1);
    QCOMPARE(finishSpy.at(0).at(0).toBool(), true);
    QVERIFY(QFileInfo::exists(path2));
}

void RenderServiceTest::test_cancelRender_duringRenderIndividualTracks_shouldAbortRemainingTracksAndRestoreMixer()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto probe = std::make_shared<BlockingCancelProbeDevice>();
    deviceService->setDevice(0, probe);

    const auto mixerService = std::make_shared<MixerService>();
    mixerService->soloTrack(0, true);
    mixerService->muteTrack(1, true);

    const auto editorService = std::make_shared<MockEditorService>();
    editorService->setSong(std::make_shared<Song>());
    editorService->setTrackIndices({ 0, 1, 2 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    editorService->setInstrumentPort(1, Constants::internalDevicePortPrefix() + " 2");
    editorService->setInstrumentPort(2, Constants::internalDevicePortPrefix() + " 3");

    const auto propertyService = std::make_shared<PropertyService>();
    const auto automationService = std::make_shared<AutomationService>(propertyService);
    const auto sideChainService = std::make_shared<SideChainService>();

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };

    ProbeReleaseGuard releaseGuard { probe };

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QSignalSpy cancelSpy { &renderService, &RenderService::renderingCanceled };
    QSignalSpy finishSpy { &renderService, &RenderService::renderingFinished };

    // Reset 1 = Track 0 render start, Reset 2 = Track 0 cleanup, Reset 3 = Track 1 render start.
    probe->armBlockOnResetCount(3);
    renderService.renderIndividualTracks(tempDir.path());
    QVERIFY(renderService.isRendering());

    QVERIFY(waitUntil([&probe]() { return probe->isPaused(); }));

    renderService.cancelRender();
    QVERIFY(renderService.isCanceling());

    probe->release();
    waitForRenders(cancelSpy, 1);

    QCOMPARE(cancelSpy.count(), 1);
    QCOMPARE(finishSpy.count(), 0);
    QVERIFY(!renderService.isRendering());
    QVERIFY(!renderService.isCanceling());
    QVERIFY(!audioEngine->isExclusive());

    // Mixer state should be restored
    QCOMPARE(mixerService->isTrackSoloed(0), true);
    QCOMPARE(mixerService->isTrackSoloed(1), false);
    QCOMPARE(mixerService->isTrackSoloed(2), false);
    QCOMPARE(mixerService->isTrackMuted(0), false);
    QCOMPARE(mixerService->isTrackMuted(1), true);
    QCOMPARE(mixerService->isTrackMuted(2), false);

    // Only Track 0 should remain; Track 1's partial file should be cleaned up and Track 2 skipped
    const QDir dir { tempDir.path() };
    QStringList files = dir.entryList(QDir::Files);
    files.removeAll(".");
    files.removeAll("..");

    const QStringList reports = files.filter(".loudness.txt");
    QCOMPARE(reports.size(), 1);
    for (const auto & report : reports) {
        files.removeAll(report);
    }

    QCOMPARE(files.size(), 1);
    QVERIFY2(files.first().startsWith("Track0_"), qPrintable(files.first()));
}

void RenderServiceTest::test_renderMaster_elapsedSeconds_shouldAdvanceAndResetOnNextRender()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto probe = std::make_shared<BlockingCancelProbeDevice>();
    deviceService->setDevice(0, probe);

    const auto mixerService = std::make_shared<MixerService>();
    const auto editorService = std::make_shared<MockEditorService>();
    editorService->setSong(std::make_shared<Song>());

    const auto propertyService = std::make_shared<PropertyService>();
    const auto automationService = std::make_shared<AutomationService>(propertyService);
    const auto sideChainService = std::make_shared<SideChainService>();

    RenderService renderService { audioEngine, deviceService, mixerService, editorService, automationService, sideChainService };
    ProbeReleaseGuard releaseGuard { probe };

    QCOMPARE(renderService.elapsedSeconds(), 0);

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const auto path1 = tempDir.filePath("elapsed1.flac");
    const auto path2 = tempDir.filePath("elapsed2.flac");

    QSignalSpy finishSpy { &renderService, &RenderService::renderingFinished };
    QSignalSpy elapsedSpy { &renderService, &RenderService::elapsedSecondsChanged };

    probe->armBlockOnResetCount(1);
    renderService.renderMaster(path1);
    QVERIFY(waitUntil([&probe]() { return probe->isPaused(); }));

    QVERIFY(waitUntil([&renderService]() { return renderService.elapsedSeconds() >= 1; }, 5000));
    QVERIFY(elapsedSpy.count() >= 1);

    probe->release();
    waitForRenders(finishSpy, 1);

    int elapsedWhenSecondRenderStarts = -1;
    QObject::connect(&renderService, &RenderService::isRenderingChanged, &renderService, [&]() {
        if (renderService.isRendering()) {
            elapsedWhenSecondRenderStarts = renderService.elapsedSeconds();
        }
    });

    probe->disarm();
    renderService.renderMaster(path2);
    QCOMPARE(elapsedWhenSecondRenderStarts, 0);
    waitForRenders(finishSpy, 2);
}

namespace {

struct AudioClipRender
{
    std::vector<float> samples;
    size_t channels { 1 };
    int sampleRate { 0 };

    float at(double seconds) const
    {
        const auto index = static_cast<size_t>(std::llround(seconds * sampleRate)) * channels;
        return index < samples.size() ? samples[index] : 0.0f;
    }
};

//! Two patterns of a second each at 120 BPM, played by an Audio Track device.
std::shared_ptr<Song> createAudioClipSong(size_t firstPatternLines)
{
    auto song = std::make_shared<Song>();
    song->setBeatsPerMinute(120);
    song->setLinesPerBeat(4);
    song->createPattern(1);
    song->setLineCount(0, firstPatternLines);
    song->setLineCount(1, 8);
    song->setLength(2);
    song->setPatternAtSongPosition(1, 1);
    song->setInstrument(0, std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1"));
    return song;
}

std::string writeSine(const QString & filePath, int sampleRate, double seconds)
{
    std::vector<float> samples;
    for (int i = 0; i < static_cast<int>(seconds * sampleRate); i++) {
        samples.push_back(static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * 110.0 * i / sampleRate)));
    }
    SndFileReader writer;
    AudioFileReader::Info info {};
    info.samplerate = sampleRate;
    info.channels = 1;
    info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
    writer.open(filePath.toStdString(), AudioFileReader::Mode::Write, info);
    writer.writeFloat(samples);
    writer.close();
    return filePath.toStdString();
}

AudioClipRender renderAudioClipSong(const std::shared_ptr<Song> & song, const QString & filePath)
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    deviceService->setDevice(0, std::make_shared<AudioTrackDevice>("Audio Track"));
    auto editorService = std::make_shared<MockEditorService>();
    editorService->setSong(song);
    editorService->setTrackIndices({ 0 });
    editorService->setInstrumentPort(0, Constants::internalDevicePortPrefix() + " 1");
    RenderService renderService { audioEngine, deviceService, std::make_shared<MixerService>(), editorService,
                                  std::make_shared<AutomationService>(std::make_shared<PropertyService>()), std::make_shared<SideChainService>() };
    QSignalSpy spy { &renderService, &RenderService::renderingFinished };
    renderService.renderMaster(filePath);
    waitForRenders(spy, 1);

    SndFileReader reader;
    AudioFileReader::Info info {};
    AudioClipRender result;
    if (reader.open(filePath.toStdString(), AudioFileReader::Mode::Read, info)) {
        result.channels = static_cast<size_t>(info.channels);
        result.sampleRate = info.samplerate;
        result.samples.resize(static_cast<size_t>(info.frames * info.channels));
        reader.readFloat(result.samples);
    }
    return result;
}

AudioClip sineClip(const std::string & filePath, uint64_t id, int64_t startFrame, uint64_t frameCount)
{
    AudioClip clip;
    clip.id = id;
    clip.filePath = filePath;
    clip.startFrame = startFrame;
    clip.frameCount = frameCount;
    clip.sampleRate = 48000;
    return clip;
}

} // namespace

void RenderServiceTest::test_renderMaster_audioClips_takeOverPatternBoundary_shouldPlayWithoutASeam()
{
    QTemporaryDir tempDir;
    const auto filePath = writeSine(tempDir.filePath("take.wav"), 48000, 2.0);
    const auto song = createAudioClipSong(8);
    song->setAudioClips(0, 0, 0, { sineClip(filePath, 1, 0, 48000) });
    song->setAudioClips(1, 0, 0, { sineClip(filePath, 2, 48000, 48000) });

    const auto render = renderAudioClipSong(song, tempDir.filePath("render.wav"));
    QVERIFY(render.sampleRate > 0);
    double worst = 0.0;
    for (double seconds = 0.9; seconds < 1.1; seconds += 0.0001) {
        const auto rounded = std::llround(seconds * render.sampleRate) / static_cast<double>(render.sampleRate);
        worst = std::max(worst, std::abs(render.at(seconds) - 0.5 * std::sin(2.0 * std::numbers::pi * 110.0 * rounded)));
    }
    QVERIFY2(worst < 0.002, qPrintable(QString::number(worst)));
}

void RenderServiceTest::test_renderMaster_audioClips_externalInstrument_shouldPlayThroughTheAudioPort()
{
    QTemporaryDir tempDir;
    const auto filePath = writeSine(tempDir.filePath("take.wav"), 48000, 2.0);
    const auto song = createAudioClipSong(8);
    song->setInstrument(0, std::make_shared<Instrument>("USB MIDI 1"));
    song->setAudioPortName(0, Constants::internalDevicePortPrefix() + " 1");
    song->setAudioClips(0, 0, 0, { sineClip(filePath, 1, 0, 48000) });

    const auto render = renderAudioClipSong(song, tempDir.filePath("render.wav"));
    QVERIFY(render.sampleRate > 0);
    float peak = 0.0f;
    for (double seconds = 0.4; seconds < 0.5; seconds += 0.0001) {
        peak = std::max(peak, std::abs(render.at(seconds)));
    }
    QVERIFY2(peak > 0.45f, qPrintable(QString::number(static_cast<double>(peak))));
}

void RenderServiceTest::test_renderMaster_audioClips_stereoFileOverPatterns_shouldComeOutUnchanged()
{
    QTemporaryDir tempDir;
    const auto filePath = tempDir.filePath("mix.wav").toStdString();
    // Two seconds with nothing in common between the channels
    std::vector<float> samples;
    for (int i = 0; i < 96000; i++) {
        samples.push_back(static_cast<float>(0.8 * std::sin(0.013 * i)));
        samples.push_back(static_cast<float>(0.6 * std::sin(0.171 * i)));
    }
    SndFileReader writer;
    AudioFileReader::Info info {};
    info.samplerate = 48000;
    info.channels = 2;
    info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
    writer.open(filePath, AudioFileReader::Mode::Write, info);
    writer.writeFloat(samples);
    writer.close();
    const auto song = createAudioClipSong(8);
    for (auto && [pattern, clip] : spreadAudioClip(sineClip(filePath, 1, 0, 96000), { { 0, 8 }, { 1, 8 } }, { 120.0, 4, song->ticksPerLine() })) {
        song->setAudioClips(pattern, 0, 0, { clip });
    }

    const auto render = renderAudioClipSong(song, tempDir.filePath("render.wav"));

    QCOMPARE(render.sampleRate, 48000);
    QCOMPARE(render.channels, size_t { 2 });
    QVERIFY(render.samples.size() >= samples.size());
    float worst = 0.0f;
    for (size_t i = 0; i < samples.size(); i++) {
        worst = std::max(worst, std::abs(render.samples[i] - samples[i]));
    }
    QVERIFY2(worst < 1e-6f, qPrintable(QString::number(static_cast<double>(worst))));
}

void RenderServiceTest::test_renderMaster_audioClips_gainAndFade_shouldBeHeard()
{
    QTemporaryDir tempDir;
    const auto filePath = writeSine(tempDir.filePath("take.wav"), 48000, 2.0);
    const auto song = createAudioClipSong(8);
    // A take over two patterns, the first part 6 dB down and the second fading out
    auto first = sineClip(filePath, 1, 0, 48000);
    first.gainTenths = -60;
    auto second = sineClip(filePath, 2, 48000, 48000);
    second.fadeOutFrames = 24000;
    song->setAudioClips(0, 0, 0, { first });
    song->setAudioClips(1, 0, 0, { second });

    const auto render = renderAudioClipSong(song, tempDir.filePath("render.wav"));
    const auto peak = [&render](double from) {
        float peak = 0.0f;
        for (double seconds = from; seconds < from + 0.01; seconds += 0.0001) {
            peak = std::max(peak, std::abs(render.at(seconds)));
        }
        return peak;
    };
    QVERIFY(std::abs(peak(0.5) - 0.2506f) < 0.005f);
    QVERIFY(std::abs(peak(1.2) - 0.5f) < 0.005f);
    QVERIFY(std::abs(peak(1.745) - 0.25f) < 0.01f);
}

void RenderServiceTest::test_renderMaster_audioClips_shortenedPattern_shouldCutTheClip()
{
    QTemporaryDir tempDir;
    const auto filePath = writeSine(tempDir.filePath("take.wav"), 48000, 2.0);
    const auto song = createAudioClipSong(4);
    song->setAudioClips(0, 0, 0, { sineClip(filePath, 1, 0, 96000) });

    const auto render = renderAudioClipSong(song, tempDir.filePath("render.wav"));
    const auto peak = [&render](double from, double to) {
        float peak = 0.0f;
        for (double seconds = from; seconds < to; seconds += 0.0005) {
            peak = std::max(peak, std::abs(render.at(seconds)));
        }
        return peak;
    };
    QVERIFY(peak(0.4, 0.49) > 0.4f);
    QVERIFY(peak(0.51, 1.0) < 0.001f);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(render_service_test, noteahead::RenderServiceTest)
