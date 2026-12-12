#include "rendering_test.hpp"

#include "../../application/service/device_service.hpp"
#include "../../application/service/mixer_service.hpp"
#include "../../application/service/render_worker.hpp"
#include "../../common/constants.hpp"
#include "../../domain/devices/device_factory.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_factory.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/effects/master_calibration.hpp"
#include "../../domain/midi/pitch_bend_data.hpp"
#include "../../domain/tracker/event.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/parameter_data.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/audio/backend/audio_file_reader.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "../../infra/data_service.hpp"
#include "../../plugins/devices/bass_synth/bass_synth_device.hpp"
#include "../../plugins/devices/drum_synth/drum_synth_constants.hpp"
#include "../../plugins/devices/drum_synth/drum_synth_device.hpp"
#include "../../plugins/devices/drum_synth_808/drum_synth_808_device.hpp"
#include "../../plugins/devices/drum_synth_v2/drum_synth_v2_constants.hpp"
#include "../../plugins/devices/kick_808/kick_808_device.hpp"
#include "../../plugins/devices/piano_synth/piano_synth_device.hpp"
#include "../../plugins/devices/piano_synth_v2/piano_synth_v2_device.hpp"
#include "../../plugins/devices/piano_synth_v3/piano_synth_v3_device.hpp"
#include "../../plugins/devices/sampler/sampler_device.hpp"
#include "../../plugins/devices/speech/speech_device.hpp"
#include "../../plugins/devices/speech_v2/speech_v2_device.hpp"
#include "../../plugins/devices/string_ensemble/string_ensemble_device.hpp"
#include "../../plugins/devices/string_voice/string_voice_device.hpp"
#include "../../plugins/devices/string_voice_v2/string_voice_v2_device.hpp"
#include "../../plugins/devices/sub_mixer/sub_mixer_device.hpp"
#include "../../plugins/devices/synth/synth_device.hpp"
#include "../../plugins/devices/wavetable_synth/wavetable_synth_device.hpp"
#include "../../plugins/effects/analog_bus/analog_bus.hpp"
#include "../../plugins/effects/delay/delay.hpp"
#include "../../plugins/effects/eq_8_band_parametric/eq_8_band_parametric.hpp"
#include "../../plugins/effects/magic_master/magic_master.hpp"

#include "../../application/service/automation_service.hpp"
#include "../../application/service/property_service.hpp"
#include "../../application/service/side_chain_service.hpp"
#include "../../domain/tracker/pattern.hpp"
#include "../../domain/tracker/song.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <functional>
#include <mutex>
#include <span>
#include <vector>

namespace noteahead {

void RenderingTest::initTestCase()
{
    EffectFactory::init();
    DeviceFactory::init();
}

void RenderingTest::cleanupTestCase()
{
    EffectFactory::clear();
    DeviceFactory::clear();
}

class MockRenderIo : public AudioFileReader
{
public:
    struct FileEntry
    {
        std::vector<float> data;
        std::vector<int32_t> pcmData;
        Info info;
        std::map<TagType, std::string> tags;
    };

    using Registry = std::map<std::string, FileEntry>;

    MockRenderIo(Registry * registry = nullptr, std::mutex * registryMutex = nullptr)
      : m_registry { registry }
      , m_registryMutex { registryMutex }
    {
    }

    bool open(const std::string & filePath, Mode mode, Info & info) override
    {
        m_filePath = filePath;
        m_mode = mode;
        m_isOpen = true;
        m_readPos = 0;

        if (m_registry) {
            std::lock_guard<std::mutex> lock(*m_registryMutex);
            auto & entry = (*m_registry)[m_filePath];
            if (mode == Mode::Write) {
                entry.info = info;
            } else {
                info = entry.info;
            }
            m_info = entry.info;
        } else {
            if (mode == Mode::Write) {
                m_info = info;
            } else {
                info.channels = 2;
                info.samplerate = 44100;
                m_info = info;
            }
        }
        return true;
    }

    void close() override
    {
        m_isOpen = false;
    }

    void setTag(TagType type, const std::string & value) override
    {
        if (m_registry) {
            std::lock_guard<std::mutex> lock(*m_registryMutex);
            (*m_registry)[m_filePath].tags[type] = value;
            return;
        }
        m_tags[type] = value;
    }

    int64_t readFloat(std::span<float> data) override
    {
        if (m_registry) {
            std::lock_guard<std::mutex> lock(*m_registryMutex);
            auto & vec = (*m_registry)[m_filePath].data;
            if (m_readPos >= vec.size()) {
                return 0;
            }
            const size_t toRead = std::min(data.size(), vec.size() - m_readPos);
            std::copy(vec.begin() + m_readPos, vec.begin() + m_readPos + toRead, data.begin());
            m_readPos += toRead;
            return static_cast<int64_t>(toRead / 2); // returns frames
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_readPos >= m_data.size()) {
            return 0;
        }
        const size_t toRead = std::min(data.size(), m_data.size() - m_readPos);
        std::copy(m_data.begin() + m_readPos, m_data.begin() + m_readPos + toRead, data.begin());
        m_readPos += toRead;
        return static_cast<int64_t>(toRead / 2); // returns frames
    }

    int64_t readDouble(std::span<double>) override
    {
        return 0;
    }

    int64_t readInt(std::span<int32_t>) override
    {
        return 0;
    }

    int64_t writeFloat(std::span<const float> data) override
    {
        if (m_registry) {
            std::lock_guard<std::mutex> lock(*m_registryMutex);
            auto & vec = (*m_registry)[m_filePath].data;
            vec.insert(vec.end(), data.begin(), data.end());
            return static_cast<int64_t>(data.size() / 2);
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_data.insert(m_data.end(), data.begin(), data.end());
        return static_cast<int64_t>(data.size() / 2);
    }

    int64_t writeInt(std::span<const int32_t> data) override
    {
        if (m_registry) {
            std::lock_guard<std::mutex> lock(*m_registryMutex);
            auto & entry = (*m_registry)[m_filePath];
            entry.pcmData.insert(entry.pcmData.end(), data.begin(), data.end());
            for (const int32_t s : data) {
                entry.data.push_back(static_cast<float>(static_cast<double>(s) / 2147483648.0));
            }
            return static_cast<int64_t>(data.size() / 2);
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pcmData.insert(m_pcmData.end(), data.begin(), data.end());
        for (const int32_t s : data) {
            m_data.push_back(static_cast<float>(static_cast<double>(s) / 2147483648.0));
        }
        return static_cast<int64_t>(data.size() / 2);
    }

    bool seek(int64_t frames, int whence) override
    {
        if (m_registry) {
            std::lock_guard<std::mutex> lock(*m_registryMutex);
            auto & vec = (*m_registry)[m_filePath].data;
            size_t targetPos = 0;
            if (whence == 0) { // SEEK_SET
                targetPos = static_cast<size_t>(frames * 2);
            } else if (whence == 1) { // SEEK_CUR
                targetPos = m_readPos + static_cast<size_t>(frames * 2);
            } else if (whence == 2) { // SEEK_END
                targetPos = vec.size() + static_cast<size_t>(frames * 2);
            }
            if (targetPos > vec.size()) {
                return false;
            }
            m_readPos = targetPos;
            return true;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        size_t targetPos = 0;
        if (whence == 0) { // SEEK_SET
            targetPos = static_cast<size_t>(frames * 2);
        } else if (whence == 1) { // SEEK_CUR
            targetPos = m_readPos + static_cast<size_t>(frames * 2);
        } else if (whence == 2) { // SEEK_END
            targetPos = m_data.size() + static_cast<size_t>(frames * 2);
        }
        if (targetPos > m_data.size()) {
            return false;
        }
        m_readPos = targetPos;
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

    const std::vector<float> & data() const
    {
        if (m_registry) {
            std::lock_guard<std::mutex> lock(*m_registryMutex);
            return (*m_registry)[m_filePath].data;
        }
        return m_data;
    }

private:
    bool m_isOpen = false;
    Mode m_mode = Mode::Write;
    Info m_info;
    std::string m_filePath;
    std::vector<float> m_data;
    std::vector<int32_t> m_pcmData;
    std::map<TagType, std::string> m_tags;
    size_t m_readPos = 0;
    std::mutex m_mutex;
    Registry * m_registry = nullptr;
    std::mutex * m_registryMutex = nullptr;
};

void RenderingTest::test_renderSynth_shouldPreserveParameters()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();

    auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
    synth->setLpfCutoff(0.5f);
    synth->setGain(0.75f);
    deviceService->setDevice(0, synth);

    RenderWorker worker(audioEngine, deviceService, mixerService);
    worker.setAudioFileReaderFactory([]() { return std::make_unique<MockRenderIo>(); });

    RenderWorker::EventList events;
    auto instrument = std::make_shared<Instrument>("Noteahead Synth");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.render("dummy.wav", events, timing, 24, 44100);

    QCOMPARE(synth->lpfCutoff(), 0.5f);
    QCOMPARE(synth->gain(), 0.75f);
}

namespace {

//! Renders one note on one device and returns the peak amplitude of the result.
//!
//! Shared by the coverage test below so that adding an instrument to it costs a row rather than
//! fifty lines, which is what the two hand-written copies this replaced had grown into.
float renderSingleNotePeak(std::shared_ptr<Device> device, uint8_t note)
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    deviceService->setDevice(0, std::move(device));

    RenderWorker worker(audioEngine, deviceService, mixerService);

    MockRenderIo * mockIo = nullptr;
    worker.setAudioFileReaderFactory([&]() {
        auto io = std::make_unique<MockRenderIo>();
        mockIo = io.get();
        return io;
    });

    RenderWorker::EventList events;
    auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(note, 100);
    auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.render("dummy.wav", events, timing, 48, 44100);

    if (!mockIo) {
        return 0.0f;
    }

    float peak = 0.0f;
    for (float sample : mockIo->data()) {
        peak = std::max(peak, std::abs(sample));
    }
    return peak;
}

} // namespace

void RenderingTest::test_render_lateNote_shouldStartOnItsOwnTick()
{
    // Event-free ticks are rendered as one block rather than one block each, so the note has to
    // land on the tick it was written on and not on the start of the block that swallowed it.
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    deviceService->setDevice(0, std::make_shared<SynthDevice>("Noteahead Internal Device 1"));

    RenderWorker worker(audioEngine, deviceService, mixerService);
    // The registry outlives the reader, which the recorder owns and destroys inside render().
    MockRenderIo::Registry registry;
    std::mutex registryMutex;
    worker.setAudioFileReaderFactory([&]() { return std::make_unique<MockRenderIo>(&registry, &registryMutex); });

    // Far enough in that the run-up is many blocks long however the ticks are grouped.
    const quint64 noteTick = 300;

    RenderWorker::EventList events;
    auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    auto event = std::make_shared<Event>(noteTick, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    // Real tracker timing: a tick is ~93 frames, so a block spans a couple of dozen of them and
    // a note allowed to drift to a block boundary would land audibly late.
    RenderWorker::Timing timing;
    timing.beatsPerMinute = 148;
    timing.linesPerBeat = 8;
    timing.ticksPerLine = 24;

    const uint32_t sampleRate = 44100;
    worker.render("dummy.wav", events, timing, noteTick + 200, sampleRate);

    const auto & rendered = registry["dummy.wav"].data;
    QVERIFY(!rendered.empty());
    const double samplesPerTick = 60.0 * sampleRate / (timing.beatsPerMinute * timing.linesPerBeat * timing.ticksPerLine);
    const auto expectedFrame = static_cast<size_t>(static_cast<double>(noteTick) * samplesPerTick);

    const auto firstSoundingFrame = [&] {
        for (size_t frame = 0; frame * 2 + 1 < rendered.size(); frame++) {
            if (std::abs(rendered[frame * 2]) > 1.0e-6f || std::abs(rendered[frame * 2 + 1]) > 1.0e-6f) {
                return frame;
            }
        }
        return rendered.size();
    }();

    QVERIFY2(firstSoundingFrame != rendered.size(), "the render was silent");
    // One tick of slack: which side of a tick boundary the fractional sample counter lands on is
    // not the point, being blocks early or late is.
    const auto slack = static_cast<size_t>(samplesPerTick);
    QVERIFY2(firstSoundingFrame + slack >= expectedFrame && firstSoundingFrame <= expectedFrame + slack,
             qPrintable(QString { "note started at frame %1, expected %2" }.arg(firstSoundingFrame).arg(expectedFrame)));
}

void RenderingTest::test_render_everyInstrument_shouldNotBeSilent_data()
{
    QTest::addColumn<QString>("typeId");
    QTest::addColumn<int>("note");

    // Every internal instrument, so that one which renders silent -- or which never reaches the
    // render path at all, having been left out of the device factory -- is caught here rather than
    // in a finished export.
    //
    // Two devices are deliberately absent. The Sampler has nothing to play until a sample is loaded,
    // and the Sub Mixer is not an instrument at all: it sums other devices' outputs and has no voice
    // of its own.
    const auto addInstrument = [](const char * name, const std::string & typeId, int note = 60) {
        QTest::newRow(name) << QString::fromStdString(typeId) << note;
    };

    addInstrument("Synth", SynthDevice::typeIdString());
    addInstrument("Wavetable Synth", WavetableSynthDevice::typeIdString());
    addInstrument("Bass Synth", BassSynthDevice::typeIdString());
    addInstrument("Piano Synth", PianoSynthDevice::typeIdString());
    addInstrument("Piano Synth V2", PianoSynthV2Device::typeIdString());
    addInstrument("Piano Synth V3", PianoSynthV3Device::typeIdString());
    addInstrument("String & Voice", StringVoiceDevice::typeIdString());
    addInstrument("String & Voice V2", StringVoiceV2Device::typeIdString());
    addInstrument("String Ensemble", StringEnsembleDevice::typeIdString());
    addInstrument("Speech", SpeechDevice::typeIdString());
    addInstrument("Speech V2", SpeechV2Device::typeIdString());
    addInstrument("Kick 808", Kick808Device::typeIdString());

    // The drum machine is a kit rather than a keyboard: only the notes its pads are mapped to make
    // any sound, and 60 is not one of them.
    addInstrument("Drum Synth", DrumSynthDevice::typeIdString(), static_cast<int>(DrumSynth::MidiNote::Kick));
}

void RenderingTest::test_render_everyInstrument_shouldNotBeSilent()
{
    QFETCH(QString, typeId);
    QFETCH(int, note);

    DeviceFactory::init();
    const auto device = DeviceFactory::createDevice(typeId.toStdString(), "Noteahead Internal Device 1");
    QVERIFY2(device, qPrintable(typeId));

    const float peak = renderSingleNotePeak(device, static_cast<uint8_t>(note));
    QVERIFY2(peak > 0.001f, qPrintable(QString { "peak %1" }.arg(peak)));
}

void RenderingTest::test_renderSampler_shouldPreserveParameters()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();

    auto sampler = std::make_shared<SamplerDevice>("Noteahead Sampler");
    sampler->setVolume(0.33f);
    sampler->setGain(0.88f);
    deviceService->setDevice(0, sampler);

    RenderWorker worker(audioEngine, deviceService, mixerService);
    worker.setAudioFileReaderFactory([]() { return std::make_unique<MockRenderIo>(); });

    RenderWorker::EventList events;
    auto instrument = std::make_shared<Instrument>("Noteahead Sampler");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.render("dummy.wav", events, timing, 24, 44100);

    QCOMPARE(sampler->volume(), 0.33f);
    QCOMPARE(sampler->gain(), 0.88f);
}

void RenderingTest::test_renderDrumSynth_shouldPreserveParameters()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();

    auto drumSynth = std::make_shared<DrumSynthDevice>("Noteahead DrumSynth");
    drumSynth->setPan(0.25f);
    drumSynth->setGain(0.99f);
    deviceService->setDevice(0, drumSynth);

    RenderWorker worker(audioEngine, deviceService, mixerService);
    worker.setAudioFileReaderFactory([]() { return std::make_unique<MockRenderIo>(); });

    RenderWorker::EventList events;
    auto instrument = std::make_shared<Instrument>("Noteahead DrumSynth");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(36, 100);
    auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.render("dummy.wav", events, timing, 24, 44100);

    QCOMPARE(drumSynth->pan(), 0.25f);
    QCOMPARE(drumSynth->gain(), 0.99f);
}

void RenderingTest::test_render_shouldNotCrashWithNullInstrumentEvents()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();

    RenderWorker worker(audioEngine, deviceService, mixerService);
    worker.setAudioFileReaderFactory([]() { return std::make_unique<MockRenderIo>(); });

    RenderWorker::EventList events;
    // Add an event WITHOUT instrument (e.g. StartOfSong)
    auto event = std::make_shared<Event>(0);
    event->setAsStartOfSong();
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    // This should not crash
    worker.render("dummy.wav", events, timing, 24, 44100);
}

void RenderingTest::test_render_shouldClampSignal()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();

    auto drumSynth = std::make_shared<DrumSynthDevice>("Drums");
    drumSynth->setVolume(1.0f);
    drumSynth->setGain(1.0f); // 0 dB
    deviceService->setDevice(0, drumSynth);

    RenderWorker worker(audioEngine, deviceService, mixerService);
    MockRenderIo * mockIoPtr = nullptr;
    worker.setAudioFileReaderFactory([&]() {
        auto io = std::make_unique<MockRenderIo>();
        mockIoPtr = io.get();
        return io;
    });

    RenderWorker::EventList events;
    auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");

    // Kick (36), Snare (38) and Clap (39) at the same time with full velocity
    for (uint8_t note : { 36, 38, 39 }) {
        NoteData noteData { 0, 0 };
        noteData.setAsNoteOn(note, 127);
        auto event = std::make_shared<Event>(0, noteData);
        event->setInstrument(instrument);
        events.push_back(event);
    }

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.render("dummy.wav", events, timing, 48, 44100);

    QVERIFY(mockIoPtr != nullptr);
    const auto & audioData = mockIoPtr->data();
    QVERIFY(!audioData.empty());

    bool foundLargeSignal = false;
    for (float s : audioData) {
        QVERIFY2(s >= -1.0f && s <= 1.0f, qPrintable(QString("Sample out of range: %1").arg(static_cast<double>(s))));
        if (std::abs(s) > 0.5f) {
            foundLargeSignal = true;
        }
    }
    QVERIFY2(foundLargeSignal, "Should have found large samples from simultaneous drum hits");
}

void RenderingTest::test_render_shouldNotDependOnSessionState()
{
    // A render is a function of the project and nothing else. Whatever the session did first --
    // an automation left mid-sweep, a controller knob moved, a take stopped half way -- the same
    // song has to come out the same. It did not: the devices kept whatever MIDI CC had last put
    // them at, and the export drifted with the session.
    const auto renderWith = [](bool polluteFirst) {
        const auto audioEngine = std::make_shared<AudioEngine>();
        const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
        const auto mixerService = std::make_shared<MixerService>();

        const auto synth = std::make_shared<SynthDevice>("Lead");
        synth->setVco1Sync(true); // Phase randomisation off, so two renders are comparable at all
        synth->setLpfCutoff(0.6f);
        synth->setMixVco1(1.0f);
        synth->setVolume(1.0f);
        synth->setGain(0.5f);
        deviceService->setDevice(0, synth);

        // The lead is summed through a SubMixer. A SubMixer plays no notes, so no instrument points
        // at it and it never receives the reset that goes out with a track's settings: whatever
        // automation last left on its fader is still there when the render starts. That is the hole
        // this test is about, and a device the song plays through directly would not show it.
        const auto subMixer = std::make_shared<SubMixerDevice>("Bus");
        deviceService->setDevice(1, subMixer);
        const bool routed = deviceService->addSubMixerMember(1, 0);
        Q_ASSERT(routed);
        Q_UNUSED(routed);

        if (polluteFirst) {
            // What an earlier playback would have left behind: the bus faded out and never restored.
            subMixer->processMidiCc(7, 0, 0);
        }

        RenderWorker worker { audioEngine, deviceService, mixerService };
        MockRenderIo::Registry registry;
        std::mutex registryMutex;
        worker.setAudioFileReaderFactory([&]() { return std::make_unique<MockRenderIo>(&registry, &registryMutex); });

        RenderWorker::EventList events;
        const auto instrument = std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1");
        NoteData noteData { 0, 0 };
        noteData.setAsNoteOn(60, 100);
        const auto event = std::make_shared<Event>(0, noteData);
        event->setInstrument(instrument);
        events.push_back(event);

        RenderWorker::Timing timing;
        timing.beatsPerMinute = 120;
        timing.linesPerBeat = 4;
        timing.ticksPerLine = 6;

        worker.render("dummy.wav", events, timing, 24, 48000);
        return registry["dummy.wav"].data;
    };

    const auto clean = renderWith(false);
    const auto afterAutomation = renderWith(true);

    QVERIFY(!clean.empty());
    QCOMPARE(afterAutomation.size(), clean.size());

    double difference = 0.0;
    for (size_t i = 0; i < clean.size(); i++) {
        difference = std::max(difference, std::abs(static_cast<double>(clean.at(i) - afterAutomation.at(i))));
    }
    QVERIFY2(difference < 1.0e-6, QString("Renders differed by %1").arg(difference).toUtf8().constData());
}

void RenderingTest::test_render_shouldApplyTrackInstrumentSettings()
{
    // A render used to start from whatever the session had left the devices holding: the track's
    // own MIDI CC settings, which playback applies on every rewind, never reached it. An export
    // could then differ from what had just been heard.
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();
    const auto propertyService = std::make_shared<PropertyService>();
    const auto automationService = std::make_shared<AutomationService>(propertyService);
    const auto sideChainService = std::make_shared<SideChainService>();

    const auto synth = std::make_shared<SynthDevice>("Rendered Synth");
    synth->setLpfCutoff(0.25f);
    deviceService->setDevice(0, synth);

    auto song = std::make_shared<Song>();
    song->initialize();

    const auto instrument = std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1");
    InstrumentSettings settings;
    settings.midiCcSettings.push_back({ true, 74, 127 }); // Cutoff wide open
    instrument->setSettings(settings);
    song->setInstrument(0, instrument);

    NoteData note { 0, 0 };
    note.setAsNoteOn(60, 100);
    song->pattern(song->patternAtSongPosition(0))->setNoteDataAtPosition(note, { 0, 0, 0, 0, 0 });

    const auto events = song->renderToEvents(automationService, sideChainService, 0);

    RenderWorker worker(audioEngine, deviceService, mixerService);
    worker.setAudioFileReaderFactory([]() { return std::make_unique<MockRenderIo>(); });

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    QSignalSpy parameterSpy { synth.get(), &Device::parametersChanged };

    worker.render("dummy.wav", events, timing, 1, 44100);

    // The settings reached the device...
    QVERIFY(parameterSpy.count() > 0);

    // ...and the render handed the patch back on the way out, as it does for automation.
    QCOMPARE(synth->lpfCutoff(), 0.25f);
}

void RenderingTest::test_render_midiSideChain_shouldProcessEventWhenSourceTrackIsMuted()
{
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    auto propertyService = std::make_shared<PropertyService>();
    auto automationService = std::make_shared<AutomationService>(propertyService);
    auto sideChainService = std::make_shared<SideChainService>();

    auto song = std::make_shared<Song>();
    song->initialize();
    song->addTrackToRightOf(0); // Track 0 and Track 1

    auto instrument0 = std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 1");
    song->setInstrument(0, instrument0);

    auto instrument1 = std::make_shared<Instrument>(Constants::internalDevicePortPrefix() + " 2");
    song->setInstrument(1, instrument1);

    auto synth1 = std::make_shared<SynthDevice>("Target Synth");
    synth1->setLpfCutoff(0.5f);
    deviceService->setDevice(1, synth1);

    SideChainSettings settings;
    settings.enabled = true;
    settings.sourceTrackIndex = 0;
    settings.sourceColumnIndex = 0;
    settings.lookahead = std::chrono::milliseconds { 0 };
    settings.release = std::chrono::milliseconds { 100 };
    settings.targets.push_back({ true, 74, 127, 0 }); // CC 74 (Cutoff) -> 127
    sideChainService->setSettings(1, settings);

    // Add a NoteOn on Track 0 at tick 0 to trigger the side-chain
    NoteData triggerNote { 0, 0 };
    triggerNote.setAsNoteOn(60, 100);
    const auto patternIndex = song->patternAtSongPosition(0);
    song->pattern(patternIndex)->setNoteDataAtPosition(triggerNote, { 0, 0, 0, 0, 0 });

    // Solo Track 1, so Track 0 is muted
    mixerService->soloTrack(1, true);

    QVERIFY(mixerService->shouldTrackPlay(1));
    QVERIFY(!mixerService->shouldTrackPlay(0));

    // Render to events
    const auto events = song->renderToEvents(automationService, sideChainService, 0);

    // Verify CC event exists
    bool foundCcEvent = false;
    for (const auto & event : events) {
        if (event->type() == Event::Type::MidiCcData) {
            if (auto data = event->midiCcData(); data && data->track() == 1 && data->controller() == 74) {
                foundCcEvent = true;
                break;
            }
        }
    }
    QVERIFY(foundCcEvent);

    // Process events through RenderWorker
    RenderWorker worker(audioEngine, deviceService, mixerService);
    worker.setAudioFileReaderFactory([]() { return std::make_unique<MockRenderIo>(); });

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    // Nothing else in this render moves a parameter, so an emission proves the CC arrived
    QSignalSpy parameterSpy { synth1.get(), &Device::parametersChanged };

    // Process only first tick where CC is expected
    worker.render("dummy.wav", events, timing, 1, 44100);

    // The CC reached the device and drove its cutoff
    QVERIFY(parameterSpy.count() > 0);

    // ...and the render handed the patch back on the way out. Automation writes only the live layer,
    // so exporting a song can never leave the automated value behind as the one that gets saved.
    QCOMPARE(synth1->lpfCutoff(), 0.5f);
}

void RenderingTest::test_render_pitchBend_shouldProcessEvent()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto portName = Constants::internalDevicePortPrefix() + " 1";
    const auto synth = std::make_shared<SynthDevice>("Test Synth");
    synth->setPitchBendRange(12);
    deviceService->setDevice(0, synth);

    const auto instrument = std::make_shared<Instrument>(portName);
    RenderWorker::EventList events;

    // Pitch bend to maximum (16383)
    const PitchBendData pbData { 0, 0, static_cast<uint16_t>(16383) };
    const auto event = std::make_shared<Event>(0, pbData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker worker { audioEngine, deviceService, mixerService };
    worker.setAudioFileReaderFactory([]() { return std::make_unique<MockRenderIo>(); });

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.render("dummy.wav", events, timing, 1, 44100);

    // With range 12, max pitch bend should be approximately +12.0f
    // We use a small delta to account for MIDI resolution (14-bit) and float precision
    const float offset = synth->currentPitchBendOffset();
    QVERIFY2(std::abs(offset - 12.0f) < 0.01f, qPrintable(QString { "Pitch bend offset %1 is not close to 12.0" }.arg(static_cast<double>(offset))));
}

void RenderingTest::test_render_shouldTrimAudio()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
    synth->setLpfCutoff(1.0f);
    synth->setGain(0.5f);
    synth->setVolume(1.0f);
    deviceService->setDevice(0, synth);

    RenderWorker worker { audioEngine, deviceService, mixerService };

    MockRenderIo * mockIoPtr = nullptr;
    worker.setAudioFileReaderFactory([&]() {
        auto io = std::make_unique<MockRenderIo>();
        mockIoPtr = io.get();
        return io;
    });

    RenderWorker::EventList events;
    const auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    const auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    // Render with trim: trim to 2 seconds
    RenderOptions options;
    options.trim = true;
    options.trimSeconds = 2;
    worker.render("dummy.wav", events, timing, 1000, 44100, options);

    QVERIFY(mockIoPtr != nullptr);
    const auto & audioData = mockIoPtr->data();
    QVERIFY(!audioData.empty());

    // 2 seconds of stereo audio at 44100Hz should have exactly 2 * 44100 * 2 = 176400 samples
    const size_t expectedSamples = 2 * 44100 * 2;
    QCOMPARE(audioData.size(), expectedSamples);
}

namespace {

//! What the fade and silence tests all need: one held note through a synth, differing only in the
//! options. Returns the stereo samples that reached the file.
std::vector<float> renderHeldNote(const RenderOptions & options, quint64 maxTick, quint32 sampleRate)
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
    synth->setLpfCutoff(1.0f);
    synth->setGain(0.5f);
    synth->setVolume(1.0f);
    deviceService->setDevice(0, synth);

    RenderWorker worker { audioEngine, deviceService, mixerService };

    // The registry outlives the reader the recorder owns, unlike a bare pointer to it.
    MockRenderIo::Registry registry;
    std::mutex registryMutex;
    worker.setAudioFileReaderFactory([&]() {
        return std::make_unique<MockRenderIo>(&registry, &registryMutex);
    });

    RenderWorker::EventList events;
    const auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    const auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.render("dummy.wav", events, timing, maxTick, sampleRate, options);

    return registry["dummy.wav"].data;
}

//! Largest absolute sample over a frame range, both channels.
float peakOverFrames(const std::vector<float> & data, size_t firstFrame, size_t lastFrame)
{
    float peak = 0.0f;
    for (size_t i = firstFrame * 2; i < lastFrame * 2 && i < data.size(); i++) {
        peak = std::max(peak, std::abs(data[i]));
    }
    return peak;
}

} // namespace

void RenderingTest::test_render_silence_shouldFitInsideTrim()
{
    // Trimming fixes the length of the file, so the tail silence is carved out of its end rather
    // than added to it.
    const quint32 sampleRate = 44100;
    RenderOptions options;
    options.trim = true;
    options.trimSeconds = 2;
    options.silence = true;
    options.silenceTenths = 5; // 0.5 s

    const auto audioData = renderHeldNote(options, 1000, sampleRate);

    QCOMPARE(audioData.size(), size_t { 2 * 44100 * 2 });

    const size_t silenceFrames = sampleRate / 2;
    const size_t totalFrames = audioData.size() / 2;
    QCOMPARE(peakOverFrames(audioData, totalFrames - silenceFrames, totalFrames), 0.0f);
    QVERIFY(peakOverFrames(audioData, 0, totalFrames - silenceFrames) > 0.0f);
}

void RenderingTest::test_render_silence_withoutTrim_shouldExtendFile()
{
    // Without a trim there is nothing to fit inside, so the silence follows the song end.
    const quint32 sampleRate = 44100;
    const quint64 maxTick = 48;
    RenderOptions options;
    options.silence = true;
    options.silenceTenths = 5; // 0.5 s

    const auto audioData = renderHeldNote(options, maxTick, sampleRate);

    const double samplesPerTick = 60.0 * sampleRate / (120.0 * 4.0 * 6.0);
    const auto songFrames = static_cast<size_t>(std::llround(static_cast<double>(maxTick + 1) * samplesPerTick));
    const size_t silenceFrames = sampleRate / 2;
    QCOMPARE(audioData.size(), (songFrames + silenceFrames) * 2);

    const size_t totalFrames = audioData.size() / 2;
    QCOMPARE(peakOverFrames(audioData, songFrames, totalFrames), 0.0f);
    QVERIFY(peakOverFrames(audioData, 0, songFrames) > 0.0f);
}

void RenderingTest::test_render_leadIn_withoutTrim_shouldPrependSilence()
{
    // Without a trim the lead-in simply comes before the song, which starts right after it.
    const quint32 sampleRate = 44100;
    const quint64 maxTick = 48;
    RenderOptions options;
    const auto withoutLeadIn = renderHeldNote(options, maxTick, sampleRate);

    options.leadIn = true;
    options.leadInTenths = 5; // 0.5 s
    const auto withLeadIn = renderHeldNote(options, maxTick, sampleRate);

    const size_t leadInFrames = sampleRate / 2;
    QCOMPARE(withLeadIn.size(), withoutLeadIn.size() + leadInFrames * 2);
    QCOMPARE(peakOverFrames(withLeadIn, 0, leadInFrames), 0.0f);
    // The song itself is untouched, only later
    QVERIFY(std::equal(withoutLeadIn.begin(), withoutLeadIn.end(), withLeadIn.begin() + static_cast<std::ptrdiff_t>(leadInFrames * 2)));
}

void RenderingTest::test_render_leadIn_withTrim_shouldFitInsideTrim()
{
    // Trimming fixes the length of the file, so the lead-in is carved out of it like the tail
    // silence is.
    const quint32 sampleRate = 44100;
    RenderOptions options;
    options.trim = true;
    options.trimSeconds = 2;
    options.leadIn = true;
    options.leadInTenths = 5; // 0.5 s
    options.silence = true;
    options.silenceTenths = 5; // 0.5 s

    const auto audioData = renderHeldNote(options, 1000, sampleRate);

    QCOMPARE(audioData.size(), size_t { 2 * 44100 * 2 });

    const size_t leadInFrames = sampleRate / 2;
    const size_t silenceFrames = sampleRate / 2;
    const size_t totalFrames = audioData.size() / 2;
    QCOMPARE(peakOverFrames(audioData, 0, leadInFrames), 0.0f);
    QVERIFY(peakOverFrames(audioData, leadInFrames, totalFrames - silenceFrames) > 0.0f);
    QCOMPARE(peakOverFrames(audioData, totalFrames - silenceFrames, totalFrames), 0.0f);
}

void RenderingTest::test_render_leadIn_longerThanTrim_shouldRenderSilence()
{
    // A trim too short for the lead-in still gives a file of exactly the trimmed length.
    const quint32 sampleRate = 44100;
    RenderOptions options;
    options.trim = true;
    options.trimSeconds = 1;
    options.leadIn = true;
    options.leadInSeconds = 2;

    const auto audioData = renderHeldNote(options, 1000, sampleRate);

    QCOMPARE(audioData.size(), size_t { 44100 * 2 });
    QCOMPARE(peakOverFrames(audioData, 0, sampleRate), 0.0f);
}

void RenderingTest::test_render_fadeIn_shouldRampUpFromZero()
{
    // Compared against the very same render without the fade, so that the synth's own attack
    // cannot make this pass.
    const quint32 sampleRate = 44100;
    RenderOptions options;
    options.trim = true;
    options.trimSeconds = 2;
    options.leadIn = true;
    options.leadInTenths = 2;

    const auto withoutFade = renderHeldNote(options, 1000, sampleRate);

    options.fadeIn = true;
    options.fadeInSeconds = 1;
    const auto withFade = renderHeldNote(options, 1000, sampleRate);

    QCOMPARE(withFade.size(), withoutFade.size());

    const size_t leadInFrames = sampleRate / 5;
    const size_t fadeEnd = leadInFrames + sampleRate;
    const size_t totalFrames = withFade.size() / 2;

    // Still silent through the lead-in, and the first frame of the song is the fade's zero
    QCOMPARE(peakOverFrames(withFade, 0, leadInFrames + 1), 0.0f);

    // The first tenth of the fade is where the cosine has barely left zero
    const size_t headEnd = leadInFrames + sampleRate / 10;
    const auto originalHeadPeak = peakOverFrames(withoutFade, leadInFrames, headEnd);
    QVERIFY(originalHeadPeak > 0.0f);
    QVERIFY(peakOverFrames(withFade, leadInFrames, headEnd) < originalHeadPeak * 0.1f);

    // Untouched after the fade ends
    QCOMPARE(peakOverFrames(withFade, fadeEnd, totalFrames), peakOverFrames(withoutFade, fadeEnd, totalFrames));
}

void RenderingTest::test_render_fadeOut_shouldRampDownToZero()
{
    // Compared against the very same render without the fade, so that a synth decaying on its own
    // cannot make this pass.
    const quint32 sampleRate = 44100;
    RenderOptions options;
    options.trim = true;
    options.trimSeconds = 2;

    const auto withoutFade = renderHeldNote(options, 1000, sampleRate);

    options.fadeOut = true;
    options.fadeOutSeconds = 1;
    const auto withFade = renderHeldNote(options, 1000, sampleRate);

    QCOMPARE(withFade.size(), withoutFade.size());

    const size_t totalFrames = withFade.size() / 2;
    const size_t fadeStart = totalFrames - sampleRate; // The fade covers the last second
    const size_t tailStart = totalFrames - sampleRate / 10;

    // Untouched before the fade begins
    QCOMPARE(peakOverFrames(withFade, 0, fadeStart), peakOverFrames(withoutFade, 0, fadeStart));

    // The last tenth of the fade is where the cosine has all but landed on zero
    const auto fadedTailPeak = peakOverFrames(withFade, tailStart, totalFrames);
    const auto originalTailPeak = peakOverFrames(withoutFade, tailStart, totalFrames);
    QVERIFY(originalTailPeak > 0.0f);
    QVERIFY(fadedTailPeak < originalTailPeak * 0.1f);

    // And the very last frame is silent
    QVERIFY(std::abs(withFade[withFade.size() - 1]) < 1e-6f);
}

void RenderingTest::test_render_shouldNormalizeAudio()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
    synth->setLpfCutoff(1.0f);
    synth->setGain(0.2f); // Make it quiet (peak well below 1.0)
    synth->setVolume(1.0f);
    deviceService->setDevice(0, synth);

    RenderWorker worker { audioEngine, deviceService, mixerService };

    MockRenderIo::Registry registry;
    std::mutex registryMutex;
    worker.setAudioFileReaderFactory([&]() {
        return std::make_unique<MockRenderIo>(&registry, &registryMutex);
    });

    RenderWorker::EventList events;
    const auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    const auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    // Render with normalization: normalize to -6.0 dB (approx 0.5 amplitude)
    const double targetDb = -6.0;
    RenderOptions options;
    options.normalize = true;
    options.normalizeTargetDb = targetDb;
    worker.render("dummy.wav", events, timing, 48, 44100, options);

    // The normalized audio will be written to "dummy.wav" (the final path)
    QVERIFY(registry.find("dummy.wav") != registry.end());
    const auto & audioData = registry["dummy.wav"].data;
    QVERIFY(!audioData.empty());

    float maxAmp = 0.0f;
    for (float s : audioData) {
        maxAmp = std::max(maxAmp, std::abs(s));
    }

    // Peak amplitude should be close to 0.5 (linear for -6 dB is 10^(-6/20) ≈ 0.501)
    const float expectedPeak = std::pow(10.0f, targetDb / 20.0f);
    QVERIFY(maxAmp > expectedPeak - 0.05f);
    QVERIFY(maxAmp < expectedPeak + 0.05f);
}

namespace {

//! Renders one note to the given path, with the loudness analysis on or off.
void renderWithAnalysis(const QString & path, bool analyze)
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
    synth->setLpfCutoff(1.0f);
    synth->setGain(0.5f);
    synth->setVolume(1.0f);
    deviceService->setDevice(0, synth);

    RenderWorker worker { audioEngine, deviceService, mixerService };

    MockRenderIo::Registry registry;
    std::mutex registryMutex;
    worker.setAudioFileReaderFactory([&]() {
        return std::make_unique<MockRenderIo>(&registry, &registryMutex);
    });

    RenderWorker::EventList events;
    const auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    const auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    RenderOptions options;
    options.analyze = analyze;
    worker.render(path, events, timing, 48, 44100, options);
}

} // namespace

void RenderingTest::test_render_analysis_shouldWriteReportBesideTheRenderedFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("song.flac");

    renderWithAnalysis(path, true);

    // The whole rendered name plus the suffix, so a WAV and a FLAC of the same song keep their own
    const QFile report { path + ".loudness.txt" };
    QVERIFY(QFileInfo::exists(report.fileName()));

    QFile openedReport { report.fileName() };
    QVERIFY(openedReport.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto text = QString::fromUtf8(openedReport.readAll());

    QVERIFY(text.contains("song.flac"));
    QVERIFY(text.contains("Integrated loudness:"));
    QVERIFY(text.contains("True peak:"));
    QVERIFY(text.contains("Loudness range (LRA):"));
    QVERIFY(text.contains("Threshold:"));
    QVERIFY(text.contains("LUFS"));
    QVERIFY(text.contains("dBTP"));

    // The balance half of the report, measured in the same pass over the finished file.
    QVERIFY(text.contains("Balance"));
    QVERIFY(text.contains("Presence 0.8-1.6 kHz:"));
    QVERIFY(text.contains("Presence - highs:"));
    QVERIFY(text.contains("Third-octave average"));
}

void RenderingTest::test_render_analyzeWithoutNormalize_shouldWriteTheFinalFileInOnePass()
{
    // Normalizing is what needs a scratch file: the gain is not known until the whole song has been
    // scanned. Analyzing reads the finished file instead, so an analyze-only render has to go
    // straight to it -- and still carry the tags the second pass used to write.
    auto audioEngine = std::make_shared<AudioEngine>();
    auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    auto mixerService = std::make_shared<MixerService>();
    deviceService->setDevice(0, std::make_shared<SynthDevice>("Noteahead Internal Device 1"));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("song.flac");

    RenderWorker worker(audioEngine, deviceService, mixerService);
    MockRenderIo::Registry registry;
    std::mutex registryMutex;
    worker.setAudioFileReaderFactory([&]() { return std::make_unique<MockRenderIo>(&registry, &registryMutex); });

    RenderWorker::EventList events;
    auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    RenderOptions options;
    options.analyze = true;
    options.normalize = false;

    const std::map<AudioFileReader::TagType, std::string> tags {
        { AudioFileReader::TagType::Title, "A song" },
        { AudioFileReader::TagType::Artist, "An artist" }
    };

    worker.render(path, events, timing, 48, 44100, options, tags);

    // One pass: the only file written is the one asked for, with no scratch WAV beside it.
    QCOMPARE(registry.size(), size_t { 1 });
    QVERIFY(registry.contains(path.toStdString()));
    QVERIFY(registry.begin()->first.find("noteahead_temp_render") == std::string::npos);

    const auto & written = registry[path.toStdString()];
    QVERIFY(!written.data.empty());
    QCOMPARE(written.tags.at(AudioFileReader::TagType::Title), std::string { "A song" });
    QCOMPARE(written.tags.at(AudioFileReader::TagType::Artist), std::string { "An artist" });
}

void RenderingTest::test_render_analysisDisabled_shouldWriteNoReport()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("song.flac");

    // Without an analysis there is nothing to report, so nothing may be left beside the audio
    renderWithAnalysis(path, false);

    QVERIFY(!QFileInfo::exists(path + ".loudness.txt"));
}

void RenderingTest::test_render_masterCalibrationReuse_shouldMatchTwoPassBitForBit()
{
    auto renderWithMaster = [](quint64 maxTick, bool forceTwoPass) {
        const auto audioEngine = std::make_shared<AudioEngine>();
        const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
        const auto mixerService = std::make_shared<MixerService>();

        const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
        synth->setLpfCutoff(0.9f);
        synth->setGain(0.6f);
        synth->setVolume(1.0f);
        deviceService->setDevice(0, synth);

        const auto analogBus = std::make_shared<AnalogBus>();
        if (const auto mixParam = analogBus->parameter(Constants::NahdXml::xmlKeyMix().toStdString()); mixParam) {
            mixParam->get().update(0.75f);
            analogBus->sync();
        }
        const auto magicMaster = std::make_shared<MagicMaster>();

        auto & masterRack = deviceService->insertEffectRack();
        masterRack.setEffect(0, analogBus);
        masterRack.setEffect(1, magicMaster);
        masterRack.setEnabled(true);

        RenderWorker worker { audioEngine, deviceService, mixerService };
        MockRenderIo::Registry registry;
        std::mutex registryMutex;
        worker.setAudioFileReaderFactory([&]() {
            return std::make_unique<MockRenderIo>(&registry, &registryMutex);
        });

        RenderWorker::EventList events;
        const auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
        NoteData noteData { 0, 0 };
        noteData.setAsNoteOn(48, 110);
        const auto noteEvent = std::make_shared<Event>(0, noteData);
        noteEvent->setInstrument(instrument);
        events.push_back(noteEvent);

        if (forceTwoPass) {
            // Non-existent parameter key on MagicMaster leaves DSP state untouched while marking
            // post-consumer automation so RenderWorker takes the full two-pass path.
            const ParameterData noOpParam { 0, 0, magicMaster, std::string {}, ParameterAutomation::Mode::Absolute, 0.0 };
            events.push_back(std::make_shared<Event>(0, noOpParam));
        }

        RenderWorker::Timing timing;
        timing.beatsPerMinute = 120;
        timing.linesPerBeat = 4;
        timing.ticksPerLine = 6;

        RenderOptions options;
        options.bitDepth = BitDepth::Float_32;
        options.calibrateMaster = true;
        options.oversampleFactor = 4;
        options.trim = true;
        options.trimSeconds = 2;
        options.fadeOut = true;
        options.fadeOutTenths = 2;
        options.silence = true;
        options.silenceTenths = 1;

        worker.render("master_reuse.wav", events, timing, maxTick, 48000, options);
        return registry["master_reuse.wav"].data;
    };

    for (const quint64 maxTick : { quint64 { 30 }, quint64 { 120 } }) {
        const auto reused = renderWithMaster(maxTick, false);
        const auto twoPass = renderWithMaster(maxTick, true);

        QCOMPARE(reused.size(), twoPass.size());
        QVERIFY(!reused.empty());

        float peak = 0.0f;
        float maxDiff = 0.0f;
        for (size_t i = 0; i < reused.size(); i++) {
            peak = std::max(peak, std::abs(twoPass[i]));
            maxDiff = std::max(maxDiff, std::abs(reused[i] - twoPass[i]));
        }
        QVERIFY(peak > 0.01f);
        QCOMPARE(maxDiff, 0.0f);
    }
}

void RenderingTest::test_render_drumPadWithVoiceEqAndCalibration_shouldMatchSecondRenderBitForBit()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto drum808 = std::make_shared<DrumSynth808Device>("Noteahead DrumSynth808");
    const auto voiceEq = std::make_shared<Eq8BandParametric>();
    if (const auto typeParam = voiceEq->parameter(Constants::NahdXml::xmlKeyBandType(0).toStdString()); typeParam) {
        typeParam->get().update(static_cast<float>(SvfFilter::Type::Bell));
    }
    if (const auto gainParam = voiceEq->parameter(Constants::NahdXml::xmlKeyBandGain(0).toStdString()); gainParam) {
        gainParam->get().update(0.85f);
    }
    if (const auto autoGainParam = voiceEq->parameter(Constants::NahdXml::xmlKeyAutoGain().toStdString()); autoGainParam) {
        autoGainParam->get().update(1.0f);
    }
    voiceEq->sync();

    auto & voiceRack = drum808->voiceEffectRack(static_cast<int>(DrumSynthV2::VoiceIndex::Rim));
    voiceRack.setEffect(0, voiceEq);
    voiceRack.setEnabled(true);
    deviceService->setDevice(0, drum808);

    const auto magicMaster = std::make_shared<MagicMaster>();
    auto & masterRack = deviceService->insertEffectRack();
    masterRack.setEffect(0, magicMaster);
    masterRack.setEnabled(true);

    RenderWorker worker { audioEngine, deviceService, mixerService };
    MockRenderIo::Registry registry;
    std::mutex registryMutex;
    worker.setAudioFileReaderFactory([&]() {
        return std::make_unique<MockRenderIo>(&registry, &registryMutex);
    });

    RenderWorker::EventList events;
    const auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData rimNote { 0, 0 };
    rimNote.setAsNoteOn(static_cast<uint8_t>(DrumSynthV2::MidiNote::Rim), 115);
    const auto noteEvent = std::make_shared<Event>(24, rimNote);
    noteEvent->setInstrument(instrument);
    events.push_back(noteEvent);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 150;
    timing.linesPerBeat = 8;
    timing.ticksPerLine = 24;

    RenderOptions options;
    options.bitDepth = BitDepth::Float_32;
    options.calibrateMaster = true;
    options.oversampleFactor = 4;

    worker.render("run1.wav", events, timing, 200, 48000, options);
    worker.render("run2.wav", events, timing, 200, 48000, options);

    const auto & firstRender = registry["run1.wav"].data;
    const auto & secondRender = registry["run2.wav"].data;
    QCOMPARE(firstRender.size(), secondRender.size());
    QVERIFY(!firstRender.empty());

    float peak = 0.0f;
    float maxDiff = 0.0f;
    for (size_t i = 0; i < firstRender.size(); i++) {
        peak = std::max(peak, std::abs(firstRender[i]));
        maxDiff = std::max(maxDiff, std::abs(firstRender[i] - secondRender[i]));
    }
    QVERIFY(peak > 0.001f);
    QCOMPARE(maxDiff, 0.0f);
}

namespace {

class CancelTestDevice : public Device
{
public:
    std::string name() const override
    {
        return "CancelTestDevice";
    }

    std::string category() const override
    {
        return "Test";
    }

    std::string typeName() const override
    {
        return "CancelTestDevice";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000c101";
    }

    void processDeviceMidiNoteOn(uint8_t, uint8_t) override
    {
    }

    void processDeviceMidiNoteOff(uint8_t) override
    {
    }

    void processMidiAllNotesOff() override
    {
        m_allNotesOffCount++;
    }

    void processDeviceMidiCc(uint8_t, uint8_t, uint8_t) override
    {
    }

    void processAudio(AudioContext & context) override
    {
        m_blockCount++;
        for (uint32_t i = 0; i < context.frameCount; i++) {
            context.buffer[i * 2] += 0.2;
            context.buffer[i * 2 + 1] += 0.2;
        }
        if (m_onBlock) {
            m_onBlock(m_blockCount);
        }
    }

    void setOnBlock(std::function<void(int)> callback)
    {
        m_onBlock = std::move(callback);
    }

    int allNotesOffCount() const
    {
        return m_allNotesOffCount;
    }

    int resetCount() const
    {
        return m_resetCount;
    }

protected:
    void resetDeviceAudio() override
    {
        m_resetCount++;
    }

private:
    std::function<void(int)> m_onBlock;
    int m_blockCount { 0 };
    int m_allNotesOffCount { 0 };
    int m_resetCount { 0 };
};

class CancelTestCalibrationEffect : public Effect, public MasterCalibrationConsumer
{
public:
    std::string type() const override
    {
        return "CancelTestCalibration";
    }

    std::string typeId() const override
    {
        return "00000000-0000-4000-8000-00000000c102";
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
        if (!interleavedStereo.empty()) {
            cal.valid = true;
            cal.autoEqBandDb = { 2.0, 1.0, -1.0, 0.5, 0.0, -0.5, 1.5 };
        }
        return cal;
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
};

class DelegatingSndFileReader : public AudioFileReader
{
public:
    using OpenCallback = std::function<void(const std::string &, Mode)>;
    using ReadCallback = std::function<void(const std::string &)>;

    DelegatingSndFileReader(OpenCallback onOpen, ReadCallback onRead)
      : m_onOpen { std::move(onOpen) }
      , m_onRead { std::move(onRead) }
    {
    }

    bool open(const std::string & filePath, Mode mode, Info & info) override
    {
        m_filePath = filePath;
        if (m_onOpen) {
            m_onOpen(filePath, mode);
        }
        return m_inner.open(filePath, mode, info);
    }

    void close() override
    {
        m_inner.close();
    }

    void setTag(TagType type, const std::string & value) override
    {
        m_inner.setTag(type, value);
    }

    int64_t readFloat(std::span<float> data) override
    {
        if (m_onRead) {
            m_onRead(m_filePath);
        }
        return m_inner.readFloat(data);
    }

    int64_t readDouble(std::span<double> data) override
    {
        return m_inner.readDouble(data);
    }

    int64_t readInt(std::span<int32_t> data) override
    {
        return m_inner.readInt(data);
    }

    int64_t writeFloat(std::span<const float> data) override
    {
        return m_inner.writeFloat(data);
    }

    int64_t writeInt(std::span<const int32_t> data) override
    {
        return m_inner.writeInt(data);
    }

    bool seek(int64_t frames, int whence) override
    {
        return m_inner.seek(frames, whence);
    }

    bool isOpen() const override
    {
        return m_inner.isOpen();
    }

    Info info() const override
    {
        return m_inner.info();
    }

private:
    SndFileReader m_inner;
    std::string m_filePath;
    OpenCallback m_onOpen;
    ReadCallback m_onRead;
};

} // namespace

void RenderingTest::test_render_preCanceled_shouldEmitCanceledWithoutCreatingFile()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("precanceled.wav");

    RenderWorker worker { audioEngine, deviceService, mixerService };
    QSignalSpy canceledSpy { &worker, &RenderWorker::canceled };
    QSignalSpy finishedSpy { &worker, &RenderWorker::finished };

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    worker.cancel();
    worker.render(path, {}, timing, 24, 44100, {});

    QCOMPARE(canceledSpy.count(), 1);
    QCOMPARE(finishedSpy.count(), 0);
    QVERIFY(!QFileInfo::exists(path));
    QVERIFY(!audioEngine->isExclusive());
    QVERIFY(!audioEngine->fastRender());
}

void RenderingTest::test_render_canceledMidRender_shouldRemovePartialFileAndRestoreEngine()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto probe = std::make_shared<CancelTestDevice>();
    deviceService->setDevice(0, probe);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("mid_cancel.wav");

    RenderWorker worker { audioEngine, deviceService, mixerService };
    QSignalSpy canceledSpy { &worker, &RenderWorker::canceled };
    QSignalSpy finishedSpy { &worker, &RenderWorker::finished };

    probe->setOnBlock([&worker](int blockCount) {
        if (blockCount == 2) {
            worker.cancel();
        }
    });

    RenderWorker::EventList events;
    const auto instrument = std::make_shared<Instrument>("Noteahead Internal Device 1");
    NoteData noteData { 0, 0 };
    noteData.setAsNoteOn(60, 100);
    const auto event = std::make_shared<Event>(0, noteData);
    event->setInstrument(instrument);
    events.push_back(event);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    RenderOptions options;
    options.fastRender = true;

    worker.render(path, events, timing, 200, 44100, options);

    QCOMPARE(canceledSpy.count(), 1);
    QCOMPARE(finishedSpy.count(), 0);
    QVERIFY(!QFileInfo::exists(path));
    QVERIFY(!audioEngine->isExclusive());
    QVERIFY(!audioEngine->fastRender());
    QVERIFY(probe->allNotesOffCount() > 0);
    QVERIFY(probe->resetCount() > 0);

    // Subsequent render after resetCancel() should succeed cleanly
    probe->setOnBlock({});
    worker.resetCancel();
    worker.render(path, events, timing, 48, 44100, {});

    QCOMPARE(canceledSpy.count(), 1);
    QCOMPARE(finishedSpy.count(), 1);
    QVERIFY(finishedSpy.at(0).at(0).toBool());
    QVERIFY(QFileInfo::exists(path));
}

void RenderingTest::test_render_canceledDuringNormalization_shouldRemoveTempAndOutputFiles()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();
    deviceService->setDevice(0, std::make_shared<CancelTestDevice>());

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto finalPath = directory.filePath("normalized_cancel.wav");

    RenderWorker worker { audioEngine, deviceService, mixerService };
    QSignalSpy canceledSpy { &worker, &RenderWorker::canceled };
    QSignalSpy finishedSpy { &worker, &RenderWorker::finished };

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    RenderOptions options;
    options.normalize = true;

    // 1. Cancel during runNormalizationScan()
    {
        QString recordedTempPath;
        worker.setAudioFileReaderFactory([&]() {
            return std::make_unique<DelegatingSndFileReader>(
              [&](const std::string & path, AudioFileReader::Mode mode) {
                  if (mode == AudioFileReader::Mode::Write && path.find("noteahead_temp_render") != std::string::npos) {
                      recordedTempPath = QString::fromStdString(path);
                  }
              },
              [&](const std::string & path) {
                  if (path.find("noteahead_temp_render") != std::string::npos) {
                      worker.cancel();
                  }
              });
        });

        worker.render(finalPath, {}, timing, 48, 44100, options);

        QCOMPARE(canceledSpy.count(), 1);
        QCOMPARE(finishedSpy.count(), 0);
        QVERIFY(!recordedTempPath.isEmpty());
        QVERIFY(!QFileInfo::exists(recordedTempPath));
        QVERIFY(!QFileInfo::exists(finalPath));
    }

    // 2. Cancel during writeFinalFile()
    {
        worker.resetCancel();
        QString recordedTempPath;
        int tempReadOpens { 0 };
        worker.setAudioFileReaderFactory([&]() {
            return std::make_unique<DelegatingSndFileReader>(
              [&](const std::string & path, AudioFileReader::Mode mode) {
                  if (path.find("noteahead_temp_render") != std::string::npos) {
                      if (mode == AudioFileReader::Mode::Write) {
                          recordedTempPath = QString::fromStdString(path);
                      } else if (mode == AudioFileReader::Mode::Read) {
                          tempReadOpens++;
                      }
                  }
              },
              [&](const std::string & path) {
                  if (tempReadOpens >= 2 && path.find("noteahead_temp_render") != std::string::npos) {
                      worker.cancel();
                  }
              });
        });

        worker.render(finalPath, {}, timing, 48, 44100, options);

        QCOMPARE(canceledSpy.count(), 2);
        QCOMPARE(finishedSpy.count(), 0);
        QVERIFY(!recordedTempPath.isEmpty());
        QVERIFY(!QFileInfo::exists(recordedTempPath));
        QVERIFY(!QFileInfo::exists(finalPath));
    }
}

void RenderingTest::test_render_canceledDuringAnalysis_shouldWriteNoReportAndRemoveFile()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();
    deviceService->setDevice(0, std::make_shared<CancelTestDevice>());

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("analysis_cancel.wav");

    RenderWorker worker { audioEngine, deviceService, mixerService };
    QSignalSpy canceledSpy { &worker, &RenderWorker::canceled };
    QSignalSpy finishedSpy { &worker, &RenderWorker::finished };

    worker.setAudioFileReaderFactory([&]() {
        return std::make_unique<DelegatingSndFileReader>(
          DelegatingSndFileReader::OpenCallback {},
          [&](const std::string &) {
              worker.cancel();
          });
    });

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    RenderOptions options;
    options.analyze = true;
    options.normalize = false;

    worker.render(path, {}, timing, 48, 44100, options);

    QCOMPARE(canceledSpy.count(), 1);
    QCOMPARE(finishedSpy.count(), 0);
    QVERIFY(!QFileInfo::exists(path));
    QVERIFY(!QFileInfo::exists(path + ".loudness.txt"));
}

void RenderingTest::test_render_canceledDuringMasterCalibration_shouldRestoreBypassAndKeepPriorCalibration()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto probeDevice = std::make_shared<CancelTestDevice>();
    deviceService->setDevice(0, probeDevice);

    const auto probeEffect = std::make_shared<CancelTestCalibrationEffect>();
    MasterCalibration priorCalibration {};
    priorCalibration.valid = true;
    priorCalibration.autoEqBandDb = { -3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0 };
    probeEffect->setCalibration(priorCalibration);
    const int priorCount { probeEffect->calibrationCount() };

    auto & masterRack = deviceService->insertEffectRack();
    masterRack.setEffect(0, probeEffect);
    masterRack.setEnabled(true);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = directory.filePath("calibration_cancel.wav");

    RenderWorker worker { audioEngine, deviceService, mixerService };
    QSignalSpy canceledSpy { &worker, &RenderWorker::canceled };
    QSignalSpy finishedSpy { &worker, &RenderWorker::finished };

    probeDevice->setOnBlock([&worker](int blockCount) {
        if (blockCount == 2) {
            worker.cancel();
        }
    });

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    RenderOptions options;
    options.calibrateMaster = true;

    worker.render(path, {}, timing, 200, 44100, options);

    QCOMPARE(canceledSpy.count(), 1);
    QCOMPARE(finishedSpy.count(), 0);
    QVERIFY(!probeEffect->isBypassed());
    QCOMPARE(probeEffect->calibrationCount(), priorCount);
    QCOMPARE(probeEffect->calibration().autoEqBandDb, priorCalibration.autoEqBandDb);
    QVERIFY(!QFileInfo::exists(path));
    QVERIFY(!audioEngine->isExclusive());
    QVERIFY(!audioEngine->fastRender());
}

void RenderingTest::test_render_dither_shouldQuantizeDeterministicallyAndDifferFromOff()
{
    const auto renderOnce = [](DitherMode ditherMode, BitDepth bitDepth, AudioFormat format, const QString & name) {
        const auto audioEngine = std::make_shared<AudioEngine>();
        const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
        const auto mixerService = std::make_shared<MixerService>();

        const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
        deviceService->setDevice(0, synth);

        RenderWorker worker { audioEngine, deviceService, mixerService };
        MockRenderIo::Registry registry;
        std::mutex registryMutex;
        worker.setAudioFileReaderFactory([&]() {
            return std::make_unique<MockRenderIo>(&registry, &registryMutex);
        });

        RenderWorker::EventList events;
        const auto instrument = std::make_shared<Instrument>("Noteahead Synth");
        NoteData noteOn { 0, 0 };
        noteOn.setAsNoteOn(60, 12);
        const auto onEvent = std::make_shared<Event>(0, noteOn);
        onEvent->setInstrument(instrument);
        events.push_back(onEvent);

        RenderWorker::Timing timing;
        timing.beatsPerMinute = 120;
        timing.linesPerBeat = 4;
        timing.ticksPerLine = 6;

        RenderOptions options;
        options.bitDepth = bitDepth;
        options.format = format;
        options.ditherMode = ditherMode;
        options.fadeOut = true;
        options.fadeOutSeconds = 0;
        options.fadeOutTenths = 3;

        worker.render(name, events, timing, 24, 44100, options);
        return registry[name.toStdString()];
    };

    const auto offEntry = renderOnce(DitherMode::Off, BitDepth::PCM_16, AudioFormat::Wav, "off.wav");
    const auto tpdfEntry1 = renderOnce(DitherMode::Tpdf, BitDepth::PCM_16, AudioFormat::Wav, "tpdf1.wav");
    const auto tpdfEntry2 = renderOnce(DitherMode::Tpdf, BitDepth::PCM_16, AudioFormat::Wav, "tpdf2.wav");
    const auto shapedEntry = renderOnce(DitherMode::NoiseShaped, BitDepth::PCM_16, AudioFormat::Flac, "shaped.flac");

    QVERIFY(offEntry.pcmData.empty());
    QVERIFY(!offEntry.data.empty());
    QVERIFY(!tpdfEntry1.pcmData.empty());
    QCOMPARE(tpdfEntry1.pcmData, tpdfEntry2.pcmData);
    QVERIFY(!shapedEntry.pcmData.empty());

    size_t diffFromOff = 0;
    for (size_t i = 0; i < tpdfEntry1.pcmData.size(); i++) {
        QCOMPARE(tpdfEntry1.pcmData[i] & 0xFFFF, int32_t { 0 });
        if (i < offEntry.data.size() && std::abs(tpdfEntry1.data[i] - offEntry.data[i]) > 1.0e-7f) {
            diffFromOff++;
        }
    }
    QVERIFY(diffFromOff > 100);

    for (const int32_t s : shapedEntry.pcmData) {
        QCOMPARE(s & 0xFFFF, int32_t { 0 });
    }

    // Float_32 WAV must ignore dither and stay on float write path
    const auto floatEntry = renderOnce(DitherMode::NoiseShaped, BitDepth::Float_32, AudioFormat::Wav, "float.wav");
    QVERIFY(floatEntry.pcmData.empty());
    QVERIFY(!floatEntry.data.empty());
}

void RenderingTest::test_render_ditherWithNormalize_shouldDitherOnlyFinalPass()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
    const auto mixerService = std::make_shared<MixerService>();

    const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
    deviceService->setDevice(0, synth);

    RenderWorker worker { audioEngine, deviceService, mixerService };
    MockRenderIo::Registry registry;
    std::mutex registryMutex;
    worker.setAudioFileReaderFactory([&]() {
        return std::make_unique<MockRenderIo>(&registry, &registryMutex);
    });

    RenderWorker::EventList events;
    const auto instrument = std::make_shared<Instrument>("Noteahead Synth");
    NoteData noteOn { 0, 0 };
    noteOn.setAsNoteOn(60, 20);
    const auto onEvent = std::make_shared<Event>(0, noteOn);
    onEvent->setInstrument(instrument);
    events.push_back(onEvent);

    RenderWorker::Timing timing;
    timing.beatsPerMinute = 120;
    timing.linesPerBeat = 4;
    timing.ticksPerLine = 6;

    RenderOptions options;
    options.bitDepth = BitDepth::PCM_16;
    options.format = AudioFormat::Wav;
    options.normalize = true;
    options.normalizeTargetDb = -1.0;
    options.ditherMode = DitherMode::NoiseShaped;

    worker.render("norm_dither.wav", events, timing, 24, 44100, options);

    std::string tempKey;
    for (const auto & [path, entry] : registry) {
        if (path != "norm_dither.wav") {
            tempKey = path;
        }
    }
    QVERIFY(!tempKey.empty());
    QVERIFY(registry[tempKey].pcmData.empty());
    QVERIFY(!registry["norm_dither.wav"].pcmData.empty());
    for (const int32_t s : registry["norm_dither.wav"].pcmData) {
        QCOMPARE(s & 0xFFFF, int32_t { 0 });
    }
}

void RenderingTest::test_render_ditherRealDiskWavAndFlac_shouldRoundTripBitExactPcm16()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    const auto renderToDisk = [&](AudioFormat format, const QString & fileName, std::vector<int32_t> & samples) {
        const auto audioEngine = std::make_shared<AudioEngine>();
        const auto deviceService = std::make_shared<DeviceService>(audioEngine, std::make_shared<DataService>());
        const auto mixerService = std::make_shared<MixerService>();

        const auto synth = std::make_shared<SynthDevice>("Noteahead Synth");
        deviceService->setDevice(0, synth);

        RenderWorker worker { audioEngine, deviceService, mixerService };

        RenderWorker::EventList events;
        const auto instrument = std::make_shared<Instrument>("Noteahead Synth");
        NoteData noteOn { 0, 0 };
        noteOn.setAsNoteOn(60, 16);
        const auto onEvent = std::make_shared<Event>(0, noteOn);
        onEvent->setInstrument(instrument);
        events.push_back(onEvent);

        RenderWorker::Timing timing;
        timing.beatsPerMinute = 120;
        timing.linesPerBeat = 4;
        timing.ticksPerLine = 6;

        RenderOptions options;
        options.bitDepth = BitDepth::PCM_16;
        options.format = format;
        options.ditherMode = DitherMode::Tpdf;

        const QString path = directory.filePath(fileName);
        worker.render(path, events, timing, 24, 44100, options);

        SndFileReader reader;
        AudioFileReader::Info info {};
        QVERIFY(reader.open(path.toStdString(), AudioFileReader::Mode::Read, info));
        QCOMPARE(info.channels, 2);
        QCOMPARE(info.samplerate, 44100);
        QVERIFY(info.frames > 0);
        samples.resize(static_cast<size_t>(info.frames) * 2);
        const int64_t readFrames = reader.readInt(samples);
        QCOMPARE(readFrames, info.frames);
        reader.close();
    };

    std::vector<int32_t> wavSamples1;
    std::vector<int32_t> wavSamples2;
    std::vector<int32_t> flacSamples;
    renderToDisk(AudioFormat::Wav, "dither1.wav", wavSamples1);
    renderToDisk(AudioFormat::Wav, "dither2.wav", wavSamples2);
    renderToDisk(AudioFormat::Flac, "dither.flac", flacSamples);

    QVERIFY(!wavSamples1.empty());
    QCOMPARE(wavSamples1, wavSamples2);
    QCOMPARE(wavSamples1, flacSamples);
    for (const int32_t s : wavSamples1) {
        QCOMPARE(s & 0xFFFF, int32_t { 0 });
    }
}

namespace {

class MasterRackCountingEffect : public Effect
{
public:
    std::string type() const override
    {
        return "TestCounting";
    }

    std::string typeId() const override
    {
        return "00000000-0000-0000-0000-000000000001";
    }

    void processSample(double &, double &) override
    {
    }

    void processBlock(AudioContext &) override
    {
        calls++;
    }

    size_t calls { 0 };
};

} // namespace

void RenderingTest::test_masterInsertRack_idleSilence_shouldSkipSettledEffectsAndWakeOnSignal()
{
    const auto audioEngine = std::make_shared<AudioEngine>();
    const auto delay = std::make_shared<Delay>();
    if (const auto p { delay->parameter(Constants::NahdXml::xmlKeyDelayTime().toStdString()) }; p) {
        p->get().setValue(0.004f); // 40 ms -> 1920 frames at 48 kHz
    }
    if (const auto p { delay->parameter(Constants::NahdXml::xmlKeyDelayMix().toStdString()) }; p) {
        p->get().setValue(0.5f);
    }
    const auto counter = std::make_shared<MasterRackCountingEffect>();

    audioEngine->insertEffectRack().setEffect(0, delay);
    audioEngine->insertEffectRack().setEffect(1, counter);

    constexpr uint32_t blockFrames { 512 };
    std::vector<double> buffer(blockFrames * 2, 0.0);

    // 1. After rack update, first idle block runs once, subsequent silent blocks skip both settled effects
    for (int i = 0; i < 6; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext ctx { std::span<double> { buffer }, blockFrames, 48000 };
        audioEngine->process(ctx);
    }
    QCOMPARE(counter->calls, size_t { 1 });

    // 2. Impulse wakes Delay & counter immediately
    std::fill(buffer.begin(), buffer.end(), 0.0);
    buffer[0] = 0.5;
    buffer[1] = 0.5;
    AudioContext impulseCtx { std::span<double> { buffer }, blockFrames, 48000 };
    audioEngine->process(impulseCtx);
    QCOMPARE(counter->calls, size_t { 2 });

    // 3. Subsequent silent blocks must let Delay stay awake for its 40 ms echo and wake counter on the echo block
    double echoPeak { 0.0 };
    for (int i = 0; i < 6; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext ctx { std::span<double> { buffer }, blockFrames, 48000 };
        audioEngine->process(ctx);
        for (const double s : buffer) {
            echoPeak = std::max(echoPeak, std::abs(s));
        }
    }
    QVERIFY(echoPeak > 0.05);
    QVERIFY(counter->calls >= size_t { 4 });

    // 4. After Delay tail completely settles, further silent blocks skip counter again
    for (int i = 0; i < 200; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext ctx { std::span<double> { buffer }, blockFrames, 48000 };
        audioEngine->process(ctx);
    }
    const size_t callsBeforeIdle { counter->calls };
    for (int i = 0; i < 10; i++) {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        AudioContext ctx { std::span<double> { buffer }, blockFrames, 48000 };
        audioEngine->process(ctx);
    }
    QCOMPARE(counter->calls, callsBeforeIdle);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(rendering_test, noteahead::RenderingTest)
