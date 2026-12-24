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

#include "sampler_test.hpp"
#include "../../../../../common/constants/audio_keys.hpp"
#include "../../../../../common/constants/parameter_keys.hpp"
#include "../../../../../common/constants/plugin_type_keys.hpp"
#include "../../../../../common/constants/project_keys.hpp"
#include "../../../../../domain/effects/effect_factory.hpp"
#include "../../../../../domain/effects/effect_rack.hpp"
#include "../../../../../infra/audio/backend/audio_file_reader.hpp"
#include "../../../../../infra/midi/midi_cc_mapping.hpp"
#include "../../../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../../../infra/xml/nahd_xml_writer.hpp"
#include "../../../../effects/dynamic_eq/dynamic_eq.hpp"
#include "../../../../effects/dynamic_eq/dynamic_eq_keys.hpp"
#include "../../../../effects/reverb/reverb.hpp"
#include "../../sampler_device.hpp"
#include "../../sampler_keys.hpp"

#include "../../../../../infra/audio/backend/sndfile_reader.hpp"
#include "unit_tests/runner/test_runner.hpp"
#include <QTemporaryDir>
#include <QTest>
#include <sndfile.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <ranges>

namespace noteahead {

namespace {

class MockAudioFileReader : public AudioFileReader
{
public:
    bool open(const std::string & path, Mode, Info & info) override
    {
        if (!m_unreadablePathFragment.empty() && path.find(m_unreadablePathFragment) != std::string::npos) {
            return false;
        }
        info = this->info();
        return true;
    }

    void close() override
    {
    }

    void setTag(TagType type, const std::string & value) override
    {
        (void)type;
        (void)value;
    }

    int64_t readFloat(std::span<float> data) override
    {
        if (m_step >= 0) {
            for (size_t i = 0; i < data.size(); i++) {
                data[i] = static_cast<int64_t>(i) < m_step ? 0.0f : 1000.0f;
            }
        } else if (m_ramp) {
            // A constant sample reads the same in both directions, so the tests that care which way
            // playback runs need something that does not.
            for (size_t i = 0; i < data.size(); i++) {
                data[i] = static_cast<float>(i);
            }
        } else {
            std::fill(data.begin(), data.end(), m_amplitude);
            // A loud head over a quiet body, for the tests that care which part of the sample a
            // measurement was taken over.
            for (size_t i = 0; i < data.size() && static_cast<int64_t>(i) < m_loudHead; i++) {
                data[i] = 1.0f;
            }
        }
        return data.size();
    }

    int64_t readDouble(std::span<double> data) override
    {
        return data.size();
    }

    int64_t readInt(std::span<int32_t> data) override
    {
        return data.size();
    }

    int64_t writeFloat(std::span<const float> data) override
    {
        return data.size();
    }

    int64_t writeInt(std::span<const int32_t> data) override
    {
        return data.size();
    }

    bool seek(int64_t, int) override
    {
        return true;
    }

    bool isOpen() const override
    {
        return true;
    }

    Info info() const override
    {
        return { m_frames, static_cast<int>(Constants::defaultSampleRate()), m_channels, 0 };
    }

    void setForceChannels(int channels)
    {
        m_channels = channels;
    }

    //! Lets a test hand out a shorter file on the next open, which is the only way to tell a
    //! replacement sample apart from the one it replaces.
    void setFrames(int64_t frames)
    {
        m_frames = frames;
    }

    //! Fills the sample with its own frame index instead of a constant, so a test can tell which frame
    //! the device is reading.
    void setRamp(bool ramp)
    {
        m_ramp = ramp;
    }

    //! Silence up to the given frame and a loud constant from there on. A loop ending at that frame
    //! plays pure silence, so anything the device reads past the loop end is impossible to miss.
    void setStepAt(int64_t frame)
    {
        m_step = frame;
    }

    //! What the flat part of the sample reads, so a test can ask for a pad quieter than full scale.
    void setAmplitude(float amplitude)
    {
        m_amplitude = amplitude;
    }

    //! Full scale for this many frames at the head, whatever the amplitude is.
    void setLoudHead(int64_t frames)
    {
        m_loudHead = frames;
    }

    //! Makes open() fail for any path holding this substring, which is how a sample that has been
    //! moved or deleted since the project was saved looks to the device.
    void setUnreadablePathFragment(const std::string & fragment)
    {
        m_unreadablePathFragment = fragment;
    }

private:
    int m_channels = 2;
    int64_t m_frames = 1024;
    bool m_ramp = false;
    float m_amplitude = 1.0f;
    int64_t m_loudHead = 0;
    int64_t m_step = -1;
    std::string m_unreadablePathFragment;
};

} // namespace

namespace {

//! A mono sampler holding one second of the given content on note 60, which is long enough for the
//! trimming and envelope tests to run past the times they set without running out of sample.
std::unique_ptr<SamplerDevice> makeMonoSampler(bool ramp = false)
{
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setRamp(ramp);
    auto sampler = std::make_unique<SamplerDevice>(Constants::samplerDeviceName().toStdString(), std::move(reader));
    sampler->loadSample(60, "test.wav");
    return sampler;
}

//! Runs frameCount frames through the device and hands back the interleaved output.
std::vector<double> render(SamplerDevice & sampler, uint32_t frameCount)
{
    std::vector<double> buffer(frameCount * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    return buffer;
}

//! Renders with a pair of send buses attached, and hands back what landed in bus @p busIndex.
std::vector<double> renderWithSends(SamplerDevice & sampler, uint32_t frameCount, size_t busIndex, size_t busCount = 2)
{
    std::vector<double> buffer(frameCount * 2, 0.0);
    std::vector<std::vector<double>> buses(busCount, std::vector<double>(frameCount * 2, 0.0));
    std::vector<std::span<double>> busSpans;
    for (auto & bus : buses) {
        busSpans.emplace_back(bus.data(), bus.size());
    }

    AudioContext context { std::span(buffer.data(), buffer.size()), frameCount, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    context.sendBuses = std::span<const std::span<double>>(busSpans);
    sampler.processAudio(context);
    return buses.at(busIndex);
}

double peak(const std::vector<double> & samples)
{
    double result = 0.0;
    for (const double sample : samples) {
        result = std::max(result, std::abs(sample));
    }
    return result;
}

//! A sampler whose pad reads at @p amplitude, with an optional full-scale head.
std::unique_ptr<SamplerDevice> makeQuietSampler(float amplitude, int64_t loudHead = 0)
{
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setAmplitude(amplitude);
    reader->setLoudHead(loudHead);
    auto sampler = std::make_unique<SamplerDevice>(Constants::samplerDeviceName().toStdString(), std::move(reader));
    sampler->loadSample(60, "test.wav");
    return sampler;
}

} // namespace

void SamplerTest::test_normalize_off_shouldLeaveThePadAsItWas()
{
    // The default, and what every project saved before the setting existed reads back as. A quiet
    // pad stays quiet: normalising is something you ask for.
    auto sampler = makeQuietSampler(0.25f);
    QVERIFY(!sampler->sampleNormalize(60));
    sampler->processMidiNoteOn(60, 127);
    const auto asIs = peak(render(*sampler, 256));

    auto normalized = makeQuietSampler(0.25f);
    normalized->setSampleNormalize(60, true);
    normalized->processMidiNoteOn(60, 127);
    const auto lifted = peak(render(*normalized, 256));

    // A quarter-scale pad taken to -6 dBFS is a gain of 0.5012 / 0.25, which is two.
    QVERIFY2(lifted > asIs * 1.8 && lifted < asIs * 2.2,
             qPrintable(QString { "a quarter-scale pad went from %1 to %2" }.arg(asIs).arg(lifted)));
}

void SamplerTest::test_normalize_shouldNotTouchTheFile()
{
    // The whole reason it is a gain: a pad usually points at something in the user's own sample
    // library, and normalising by rewriting that would be editing their library from inside a
    // tracker. Turning it off has to put the pad back exactly where it was.
    auto sampler = makeQuietSampler(0.25f);
    sampler->processMidiNoteOn(60, 127);
    const auto before = peak(render(*sampler, 256));

    sampler->setSampleNormalize(60, true);
    sampler->setSampleNormalize(60, false);
    sampler->processMidiAllNotesOff();
    sampler->processMidiNoteOn(60, 127);
    const auto after = peak(render(*sampler, 256));

    QVERIFY2(std::abs(after - before) < 1.0e-9,
             qPrintable(QString { "the pad came back at %1 rather than %2" }.arg(after).arg(before)));
}

//! Loudest frame from @p fromFrame on, so a measurement can skip a deliberate spike at the head.
double peakFrom(const std::vector<double> & samples, size_t fromFrame)
{
    double result = 0.0;
    for (size_t i = fromFrame * 2; i < samples.size(); i++) {
        result = std::max(result, std::abs(samples.at(i)));
    }
    return result;
}

void SamplerTest::test_normalize_shouldMeasureOnlyWhatIsHeard()
{
    // Measured over the trimmed range rather than the whole file. Trimming a loud click off the
    // front should make the rest louder -- with a whole-file peak it would leave the pad quiet and
    // the box still ticked, which is the sort of thing that reads as a bug.
    // Both end up peaking at full scale -- that is what normalising means -- so what separates them
    // is how loud the quiet body comes out, not the peak.
    const int64_t head = 128;
    auto sampler = makeQuietSampler(0.25f, head);
    sampler->setSampleNormalize(60, true);
    sampler->processMidiNoteOn(60, 127);
    const auto bodyWithTheClick = peakFrom(render(*sampler, 512), static_cast<size_t>(head) * 2);

    auto trimmed = makeQuietSampler(0.25f, head);
    trimmed->setSampleNormalize(60, true);
    // Past the loud head, so what is left is the quiet body alone.
    trimmed->setSampleStartOffset(60, static_cast<double>(head * 2) / Constants::defaultSampleRate());
    trimmed->processMidiNoteOn(60, 127);
    const auto bodyAlone = peakFrom(render(*trimmed, 512), static_cast<size_t>(head) * 2);

    QVERIFY2(bodyAlone > bodyWithTheClick * 2.0,
             qPrintable(QString { "trimming the click away left the body at %1 against %2" }.arg(bodyAlone).arg(bodyWithTheClick)));
}

void SamplerTest::test_normalize_silentPad_shouldNotGetAnInfiniteGain()
{
    auto sampler = makeQuietSampler(0.0f);
    sampler->setSampleNormalize(60, true);
    sampler->processMidiNoteOn(60, 127);
    const auto rendered = render(*sampler, 256);
    for (const auto sample : rendered) {
        QVERIFY(std::isfinite(sample));
    }
    QCOMPARE(peak(rendered), 0.0);
}

namespace {

} // namespace

void SamplerTest::test_normalize_shouldSurviveARoundTrip()
{
    auto sampler = makeQuietSampler(0.25f);
    sampler->setSampleNormalize(60, true);

    QString xml;
    {
        NahdXmlWriter writer { xml };
        sampler->serializeToXml(writer);
    }
    // Nothing else in the project should have grown a normalise flag it did not ask for.
    QVERIFY(xml.contains(Constants::NahdXml::xmlKeyNormalize()));

    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setAmplitude(0.25f);
    SamplerDevice restored { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    NahdXmlReader xmlReader { xml };
    while (!xmlReader.atEnd() && !xmlReader.isStartElement()) {
        xmlReader.readNext();
    }
    restored.deserializeFromXml(xmlReader);

    QVERIFY(restored.sampleNormalize(60));
    restored.processMidiNoteOn(60, 127);
    const auto lifted = peak(render(restored, 256));

    auto plain = makeQuietSampler(0.25f);
    plain->processMidiNoteOn(60, 127);
    const auto asIs = peak(render(*plain, 256));
    QVERIFY2(lifted > asIs * 1.8, qPrintable(QString { "the restored pad plays at %1 against %2" }.arg(lifted).arg(asIs)));
}

void SamplerTest::test_autoTrim_shouldMoveTheTrimsPastTheSilence()
{
    // Silence at the head, sound after it: the markers should end up just in front of the sound,
    // and the pad should still be able to be dragged back out to the whole file.
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    // Silent until a tenth of a second in, loud from there.
    reader->setStepAt(static_cast<int64_t>(Constants::defaultSampleRate() / 10));
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, "test.wav");

    QCOMPARE(sampler.sampleStartOffset(60), 0.0);
    QVERIFY(sampler.autoTrimSample(60));

    // Just in front of the sound rather than exactly on it: the lead-in is what stops the trim
    // shaving the leading edge off a transient.
    const auto start = sampler.sampleStartOffset(60);
    QVERIFY2(start > 0.09 && start < 0.1,
             qPrintable(QString { "the start trim landed at %1 s, not just short of 0.1" }.arg(start)));
    // Nothing to take off the end: it is loud all the way to the last frame.
    QVERIFY(sampler.sampleEndOffset(60) < 0.001);
}

void SamplerTest::test_autoTrim_silence_shouldLeaveThePadAlone()
{
    // Nothing above the floor anywhere. Trimming a silent pad to nothing helps no one.
    auto sampler = makeQuietSampler(0.0f);
    QVERIFY(!sampler->autoTrimSample(60));
    QCOMPARE(sampler->sampleStartOffset(60), 0.0);
    QCOMPARE(sampler->sampleEndOffset(60), 0.0);
}

void SamplerTest::test_cropToTrim_shouldWriteANewFileAndNotTouchTheOriginal()
{
    // Destructive to the pad, never to what the pad points at: that is usually something in the
    // user's own sample library, and cropping is not a reason to rewrite what is in it.
    QTemporaryDir source;
    QVERIFY(source.isValid());
    const auto original = QDir { source.path() }.absoluteFilePath("loop.wav");
    QFile file { original };
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("not really a wav, but it must survive untouched");
    file.close();
    const auto originalSize = QFileInfo { original }.size();

    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, original.toStdString());
    sampler.setSampleStartOffset(60, 0.25);
    sampler.setSampleEndOffset(60, 0.25);

    QTemporaryDir target;
    QVERIFY(target.isValid());
    QVERIFY(sampler.cropSampleToTrim(60, target.path()));

    // The original is exactly as it was.
    QCOMPARE(QFileInfo { original }.size(), originalSize);
    // The pad plays something else now, and starts again with no trims, because they are in the
    // file.
    const auto now = QString::fromStdString(sampler.sample(60)->filePath);
    QVERIFY2(now != original, qPrintable(QString { "the pad still points at %1" }.arg(now)));
    QVERIFY2(now.startsWith(target.path()), qPrintable(QString { "the crop went to %1" }.arg(now)));
    QCOMPARE(sampler.sampleStartOffset(60), 0.0);
    QCOMPARE(sampler.sampleEndOffset(60), 0.0);
}

void SamplerTest::test_cropToTrim_shouldReallyWriteTheTrimmedAudio()
{
    // The one that goes through a real file rather than the mock: crop is the destructive operation
    // here, so it is worth knowing that what comes out is a playable file of the right length and
    // not merely that the pad's path changed.
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto original = QDir { directory.path() }.absoluteFilePath("tone.wav");

    constexpr int rate = 48000;
    constexpr int frames = rate; // one second
    {
        AudioFileReader::Info info {};
        info.channels = 1;
        info.samplerate = rate;
        info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;
        SndFileReader writer;
        QVERIFY(writer.open(original.toStdString(), AudioFileReader::Mode::Write, info));
        std::vector<float> tone(frames);
        for (int i = 0; i < frames; i++) {
            tone[static_cast<size_t>(i)] = 0.5f * std::sin(2.0 * M_PI * 440.0 * i / rate);
        }
        writer.writeFloat(std::span<const float> { tone });
        writer.close();
    }

    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<SndFileReader>() };
    sampler.loadSample(60, original.toStdString());
    // A quarter off each end leaves half a second.
    sampler.setSampleStartOffset(60, 0.25);
    sampler.setSampleEndOffset(60, 0.25);
    QVERIFY(sampler.cropSampleToTrim(60, directory.path()));

    const auto cropped = QString::fromStdString(sampler.sample(60)->filePath);
    QVERIFY2(QFile::exists(cropped), qPrintable(QString { "nothing was written to %1" }.arg(cropped)));

    AudioFileReader::Info info {};
    SndFileReader check;
    QVERIFY(check.open(cropped.toStdString(), AudioFileReader::Mode::Read, info));
    QCOMPARE(info.samplerate, rate);
    QCOMPARE(info.channels, 1);
    // Half a second of it, give or take the frame the range rounds to.
    QVERIFY2(std::abs(info.frames - rate / 2) < 4,
             qPrintable(QString { "the crop is %1 frames, not half a second" }.arg(info.frames)));

    // And it is the middle of the tone, not silence.
    std::vector<float> data(static_cast<size_t>(info.frames));
    check.readFloat(std::span<float> { data });
    check.close();
    float peak = 0.0f;
    for (const auto value : data) {
        peak = std::max(peak, std::abs(value));
    }
    QVERIFY2(peak > 0.4f, qPrintable(QString { "the cropped file peaks at %1" }.arg(peak)));
}

void SamplerTest::test_materializeEphemeralSamples_shouldWriteOutWhatWouldBeLost()
{
    // What stands between a recording made before the project was saved and the project being
    // written out pointing at a directory that stops existing when the application does. The pad
    // is left pointing at the file it wrote, and is no longer ephemeral.
    QTemporaryDir source;
    QVERIFY(source.isValid());
    const auto recording = QDir { source.path() }.absoluteFilePath("take1.wav");
    QFile file { recording };
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("dummy-wav-data");
    file.close();

    auto sampler = makeQuietSampler(0.25f);
    sampler->loadSample(60, recording.toStdString());
    sampler->markSampleEphemeral(60);

    QTemporaryDir project;
    QVERIFY(project.isValid());
    const auto target = QDir { project.path() }.absoluteFilePath("samples");
    QCOMPARE(sampler->materializeEphemeralSamples(target), 1);

    const auto written = QDir { target }.absoluteFilePath("take1.wav");
    QVERIFY2(QFile::exists(written), qPrintable(QString { "nothing at %1" }.arg(written)));
    QCOMPARE(QString::fromStdString(sampler->sample(60)->filePath), written);

    // Once written out there is nothing ephemeral left about it, so a second save does not copy again.
    QCOMPARE(sampler->materializeEphemeralSamples(target), 0);
}

void SamplerTest::test_materializeEphemeralSamples_shouldLeaveOrdinarySamplesAlone()
{
    // A pad pointing into the user's own sample library is not ours to copy anywhere.
    auto sampler = makeQuietSampler(0.25f);
    QTemporaryDir project;
    QVERIFY(project.isValid());
    QCOMPARE(sampler->materializeEphemeralSamples(QDir { project.path() }.absoluteFilePath("samples")), 0);
}

void SamplerTest::test_padSend_shouldReachTheBusOnItsOwn()
{
    // The case that was impossible before: one pad in the reverb while the device sends nothing.
    auto sampler = makeMonoSampler();
    sampler->setSendSourceLevel(60, 0, 1.0f);
    sampler->processMidiNoteOn(60, 127);

    const auto bus = renderWithSends(*sampler, 256, 0);

    QCOMPARE(sampler->reverbSend(0), 0.0f);
    QVERIFY2(peak(bus) > 0.01, qPrintable(QString { "the bus got %1" }.arg(peak(bus))));
}

void SamplerTest::test_padSend_otherPads_shouldStayOutOfIt()
{
    // A send belongs to the pad that was given it, not to the device: a pad with none must not be
    // carried into the bus by a neighbour that has one.
    auto sampler = makeMonoSampler();
    sampler->loadSample(62, "other.wav");
    sampler->setSendSourceLevel(60, 0, 1.0f);

    sampler->processMidiNoteOn(62, 127);
    const auto busFromOtherPad = renderWithSends(*sampler, 256, 0);
    QVERIFY2(peak(busFromOtherPad) < 1.0e-9, qPrintable(QString { "the bus got %1" }.arg(peak(busFromOtherPad))));

    // And bus 1, which nothing was routed to, stays empty whichever pad plays.
    sampler->processMidiNoteOn(60, 127);
    const auto unusedBus = renderWithSends(*sampler, 256, 1);
    QVERIFY2(peak(unusedBus) < 1.0e-9, qPrintable(QString { "the unused bus got %1" }.arg(peak(unusedBus))));
}

void SamplerTest::test_padSend_postFader_shouldFollowTheFader()
{
    // The device's Send Tap governs a pad's send as it governs the device's own: post-fader means
    // riding the fader down takes the send with it.
    auto preFader = makeMonoSampler();
    preFader->setSendTap(Device::SendTap::PreFader);
    preFader->setSendSourceLevel(60, 0, 1.0f);
    preFader->setVolume(0.2f);
    preFader->processMidiNoteOn(60, 127);
    const auto preFaderBus = renderWithSends(*preFader, 256, 0);

    auto postFader = makeMonoSampler();
    postFader->setSendTap(Device::SendTap::PostFader);
    postFader->setSendSourceLevel(60, 0, 1.0f);
    postFader->setVolume(0.2f);
    postFader->processMidiNoteOn(60, 127);
    const auto postFaderBus = renderWithSends(*postFader, 256, 0);

    QVERIFY2(peak(postFaderBus) < peak(preFaderBus) * 0.9,
             qPrintable(QString { "post-fader sent %1 against pre-fader's %2" }.arg(peak(postFaderBus)).arg(peak(preFaderBus))));
}

void SamplerTest::test_lpfSlope_shouldDefaultToTheSlopeItAlwaysHad()
{
    // 12 dB/oct is what the sampler's filters have always been, so that is where a device starts and
    // where every project that never touches the setting stays.
    const auto sampler = makeMonoSampler();
    QCOMPARE(sampler->lpfSlope(), 0);
    QCOMPARE(sampler->hpfSlope(), 0);
}

void SamplerTest::test_hpfSlope_steep_shouldCutFurther()
{
    // A second stage of the same filter, so the stop band falls twice as fast. Measured on the high
    // pass because the test sample is a ramp: nearly all of its energy is at the bottom, which is
    // exactly what a high pass takes away and what a low pass would hand back untouched.
    const auto level = [](int slope) {
        auto sampler = makeMonoSampler(true);
        sampler->setHpfSlope(slope);
        sampler->setSampleHpfCutoff(60, 0.6f);
        sampler->processMidiNoteOn(60, 100);
        const auto rendered = render(*sampler, 4096);
        double sum = 0.0;
        for (auto && sample : rendered) {
            sum += sample * sample;
        }
        return std::sqrt(sum / static_cast<double>(std::max<size_t>(1, rendered.size())));
    };

    const double shallow = level(0);
    const double steep = level(1);
    QVERIFY2(steep < shallow * 0.9, qPrintable(QString("shallow %1, steep %2").arg(shallow).arg(steep)));
}

void SamplerTest::test_lpfSlope_shallow_shouldRenderAsBefore()
{
    // The second stage is parked where it passes the signal through rather than taken out of the
    // chain, so this is what says that parking it really is transparent -- and so that no existing
    // project changed by the setting being added.
    auto plain = makeMonoSampler(true);
    plain->setSampleHpfCutoff(60, 0.6f);
    plain->processMidiNoteOn(60, 100);

    auto explicitlyShallow = makeMonoSampler(true);
    explicitlyShallow->setLpfSlope(0);
    explicitlyShallow->setHpfSlope(0);
    explicitlyShallow->setSampleHpfCutoff(60, 0.6f);
    explicitlyShallow->processMidiNoteOn(60, 100);

    QCOMPARE(render(*explicitlyShallow, 4096), render(*plain, 4096));
}

void SamplerTest::test_filteredPeaks_neutralFilters_shouldBeTheFilesOwnPeaks()
{
    // A ramp of its own frame index: the loudest frame of each share is its last
    const auto sampler = makeMonoSampler(true);
    const auto peaks = sampler->sampleFilteredPeaks(60, 100);
    const size_t framesPerPoint = static_cast<size_t>(Constants::defaultSampleRate()) / 100;
    QCOMPARE(peaks.size(), size_t { 100 });
    for (size_t point = 0; point < peaks.size(); point++) {
        QCOMPARE(peaks.at(point), static_cast<double>((point + 1) * framesPerPoint - 1));
    }
}

void SamplerTest::test_filteredPeaks_hpf_shouldTakeAwayWhatThePadDoes()
{
    // A constant is all low end: the high pass lets through the first instant of it and nothing after
    const auto sampler = makeMonoSampler();
    QCOMPARE(sampler->sampleFilteredPeaks(60, 100).back(), 1.0);

    sampler->setSampleHpfCutoff(60, 0.6f);
    const auto peaks = sampler->sampleFilteredPeaks(60, 100);
    QVERIFY(peaks.front() > 0.5);
    QVERIFY2(peaks.back() < 0.001, qPrintable(QString::number(peaks.back())));
}

void SamplerTest::test_filteredPeaks_reversedPad_shouldBeFilteredAsItPlays()
{
    // Silence then a constant. Played forwards the high pass rings where the constant starts, half way,
    // and has settled by the end; played backwards the end of the file is where the sound starts.
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setStepAt(static_cast<int64_t>(Constants::defaultSampleRate() / 2));
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, "test.wav");
    sampler.setSampleHpfCutoff(60, 0.6f);

    const auto forwards = sampler.sampleFilteredPeaks(60, 100);
    QVERIFY(forwards.at(50) > 100.0);
    QVERIFY(forwards.back() < 1.0);

    sampler.setSampleReverse(60, true);
    const auto backwards = sampler.sampleFilteredPeaks(60, 100);
    QVERIFY(backwards.back() > 100.0);
    QVERIFY(backwards.at(60) < 1.0);
}

void SamplerTest::test_filteredPeaks_emptyPad_shouldBeEmpty()
{
    const auto sampler = makeMonoSampler();
    QVERIFY(sampler->sampleFilteredPeaks(61, 100).empty());
    QVERIFY(sampler->sampleFilteredPeaks(60, 0).empty());
}

void SamplerTest::initTestCase()
{
    EffectFactory::init(); // Cloning a pad's insert rack builds the effects through the factory
}

void SamplerTest::cleanupTestCase()
{
    EffectFactory::clear();
}

void SamplerTest::test_initialState_shouldBeCorrect()
{
    const auto samplerName = Constants::samplerDeviceName().toStdString();
    SamplerDevice sampler { samplerName, std::make_unique<MockAudioFileReader>() };
    QCOMPARE(sampler.name(), samplerName);
    QCOMPARE(sampler.gain(), 0.5f);
}

void SamplerTest::test_loadAndClearSample_shouldUpdateModel()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    QVERIFY(sampler.sample(60));
    sampler.clearSample(60);
    QVERIFY(!sampler.sample(60));
}

void SamplerTest::test_loadSample_ontoLoadedPad_shouldKeepItsSettingsAndEffects()
{
    // Changing the file on a pad is a substitution, not a fresh start: the rack and everything the
    // pad was dialled in with belong to the pad rather than to the file that was on it.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "first.wav");
    sampler.setSamplePan(60, 0.25f);
    sampler.setSampleVolume(60, 0.75f);
    sampler.setSampleCutoff(60, 0.4f);
    sampler.setSampleHpfCutoff(60, 0.1f);
    const auto reverb = std::make_shared<Reverb>();
    reverb->setSize(0.8f);
    sampler.sampleEffectRack(60).setEffect(0, reverb);

    sampler.loadSample(60, "second.wav");

    QVERIFY(sampler.sample(60));
    QVERIFY(sampler.sample(60)->filePath.find("second.wav") != std::string::npos);
    QCOMPARE(sampler.samplePan(60), 0.25f);
    QCOMPARE(sampler.sampleVolume(60), 0.75f);
    QCOMPARE(sampler.sampleCutoff(60), 0.4f);
    QCOMPARE(sampler.sampleHpfCutoff(60), 0.1f);
    const auto kept = std::dynamic_pointer_cast<Reverb>(sampler.sampleEffectRack(60).effect(0));
    QVERIFY(kept != nullptr);
    QCOMPARE(kept->size(), 0.8f);
}

void SamplerTest::test_loadSample_ontoEmptyPad_shouldStartFromTheDefaults()
{
    // Nothing to carry over, so a fresh pad must not inherit whatever a neighbour was set to.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "first.wav");
    sampler.setSamplePan(60, 0.25f);

    sampler.loadSample(62, "second.wav");

    QCOMPARE(sampler.samplePan(62), 0.5f);
}

void SamplerTest::test_loadSample_shorterFile_shouldPullTheStartOffsetInside()
{
    // The start offset is the one setting that is about the file. Carrying it past the end of a
    // shorter replacement would leave the pad silent with no visible reason why.
    auto reader = std::make_unique<MockAudioFileReader>();
    auto * mock = reader.get();
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, "long.wav");
    const auto duration = sampler.sampleDuration(60);
    QVERIFY(duration > 0.0);
    sampler.setSampleStartOffset(60, duration);
    QVERIFY(std::abs(sampler.sampleStartOffset(60) - duration) < 1e-6);

    mock->setFrames(256);
    sampler.loadSample(60, "short.wav");

    const auto shorterDuration = sampler.sampleDuration(60);
    QVERIFY2(shorterDuration < duration, "the replacement was not actually shorter");
    QVERIFY2(sampler.sampleStartOffset(60) <= shorterDuration + 1e-6,
             qPrintable(QString { "offset %1 is past the end of a %2 s sample" }.arg(sampler.sampleStartOffset(60)).arg(shorterDuration)));
}

void SamplerTest::test_copySample_shouldCopySampleAndSettings()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSamplePan(60, 0.25f);
    sampler.setSampleVolume(60, 0.75f);
    sampler.setSampleCutoff(60, 0.4f);
    sampler.setSampleHpfCutoff(60, 0.1f);
    sampler.setSampleStartOffset(60, 0.01); // Inside the sample: an offset past its end is clamped away

    sampler.copySample(60, 62);

    QVERIFY(sampler.sample(62));
    QCOMPARE(sampler.sample(62)->filePath, sampler.sample(60)->filePath);
    // The sample data is immutable, so the copy shares the buffer instead of re-reading the file
    QCOMPARE(sampler.sample(62)->data, sampler.sample(60)->data);
    QCOMPARE(sampler.samplePan(62), 0.25f);
    QCOMPARE(sampler.sampleVolume(62), 0.75f);
    QCOMPARE(sampler.sampleCutoff(62), 0.4f);
    QCOMPARE(sampler.sampleHpfCutoff(62), 0.1f);
    // The offset is stored as a float parameter, hence the tolerance
    QVERIFY(std::abs(sampler.sampleStartOffset(62) - 0.01) < 1e-6);
    // The source is left untouched
    QCOMPARE(sampler.samplePan(60), 0.25f);
}

void SamplerTest::test_copySample_shouldGiveTargetIndependentEffectRack()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    const auto reverb = std::make_shared<Reverb>();
    reverb->setSize(0.8f);
    sampler.sampleEffectRack(60).setEffect(0, reverb);

    sampler.copySample(60, 62);

    auto & targetRack = sampler.sampleEffectRack(62);
    QVERIFY(&targetRack != &sampler.sampleEffectRack(60));
    const auto copy = std::dynamic_pointer_cast<Reverb>(targetRack.effect(0));
    QVERIFY(copy != nullptr);
    QCOMPARE(copy->size(), 0.8f);
    // Editing the copied rack must not reach back into the source pad
    copy->setSize(0.2f);
    QCOMPARE(reverb->size(), 0.8f);
}

void SamplerTest::test_copySample_emptySource_shouldNotTouchTarget()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(62, "test.wav");

    sampler.copySample(60, 62); // Pad 60 is empty

    QVERIFY(sampler.sample(62));
}

void SamplerTest::test_copySample_sameNote_shouldDoNothing()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    const auto data = sampler.sample(60)->data;

    sampler.copySample(60, 60);

    QCOMPARE(sampler.sample(60)->data, data);
}

void SamplerTest::test_restoreState_shouldRestorePerPadEffects()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    const auto reverb = std::make_shared<Reverb>();
    reverb->setSize(0.8f);
    sampler.sampleEffectRack(60).setEffect(0, reverb);

    sampler.saveState();

    // Everything the dialog can do to a pad's insert rack: re-tune an effect, and add another one
    reverb->setSize(0.1f);
    sampler.sampleEffectRack(60).setEffect(1, std::make_shared<Reverb>());

    sampler.restoreState();

    auto & restoredRack = sampler.sampleEffectRack(60);
    const auto restored = std::dynamic_pointer_cast<Reverb>(restoredRack.effect(0));
    QVERIFY(restored != nullptr);
    QCOMPARE(restored->size(), 0.8f);
    QVERIFY(!restoredRack.effect(1));
}

void SamplerTest::test_midiNoteOn_shouldPlaySample()
{
    auto mockReader = std::make_unique<MockAudioFileReader>();
    mockReader->setForceChannels(1);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
    sampler.loadSample(60, "test.wav");
    sampler.processMidiNoteOn(60, 127);
    std::vector<double> buffer(4, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 2, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    QVERIFY(buffer[0] > 0);
}

void SamplerTest::test_processAudio_reusesBuffersWithoutLeaking()
{
    auto mockReader = std::make_unique<MockAudioFileReader>();
    mockReader->setForceChannels(1);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
    sampler.loadSample(60, "test.wav");
    sampler.processMidiNoteOn(60, 127);

    const auto sampleRate = static_cast<uint32_t>(Constants::defaultSampleRate());

    // First callback: the note is playing, so the output is non-silent.
    std::vector<double> buffer1(8, 0.0);
    AudioContext context1 { std::span(buffer1.data(), buffer1.size()), 4, sampleRate };
    sampler.processAudio(context1);
    QVERIFY(buffer1[0] > 0.0);

    // Stop all voices, then process again. processAudio() reuses a member mix buffer across callbacks;
    // it must be cleared each time, so with no active voice the sampler must add pure silence — any
    // stale data from the previous callback would leak through here.
    sampler.processMidiAllNotesOff();
    std::vector<double> buffer2(8, 0.0);
    AudioContext context2 { std::span(buffer2.data(), buffer2.size()), 4, sampleRate };
    sampler.processAudio(context2);
    for (const double sample : buffer2) {
        QCOMPARE(sample, 0.0);
    }
}

void SamplerTest::test_midiAllNotesOff_shouldStopAllVoices()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.processMidiNoteOn(60, 127);
    sampler.processMidiAllNotesOff();
    std::vector<double> buffer(4, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 2, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    QCOMPARE(buffer[0], 0.0f);
}

void SamplerTest::test_pan_shouldAdjustPanning()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSamplePan(60, 0.75f);
    QVERIFY(qFuzzyCompare(sampler.samplePan(60), 0.75f));
}

void SamplerTest::test_volume_shouldAdjustVolume()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSampleVolume(60, 0.5f);
    QCOMPARE(sampler.sampleVolume(60), 0.5f);

    sampler.setVolume(0.7f);
    QCOMPARE(sampler.volume(), 0.7f);

    sampler.setGain(0.8f);
    QCOMPARE(sampler.gain(), 0.8f);
}

void SamplerTest::test_cutoff_shouldAdjustCutoff()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSampleCutoff(60, 0.5f);
    QCOMPARE(sampler.sampleCutoff(60), 0.5f);
    sampler.setSampleHpfCutoff(60, 0.5f);
    QCOMPARE(sampler.sampleHpfCutoff(60), 0.5f);
}

void SamplerTest::test_channelMode_shouldToggleCorrectMode()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChannelMode(true);
    QCOMPARE(sampler.channelMode(), true);
}

void SamplerTest::test_restoreState_whilePlaying_shouldNotLeaveVoicesOnFreedSamples()
{
    // Cancelling the Sampler dialog restores the samples it saved on opening, which destroys the
    // ones playing. A voice holds a raw pointer to its sample, so any voice still running through
    // one of them is left pointing at freed memory and the next audio callback reads it. Chromatic
    // mode makes it near certain, since every note plays through the same sample.
    auto mockReader = std::make_unique<MockAudioFileReader>();
    mockReader->setForceChannels(1);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
    sampler.setChromaticMode(true);
    sampler.loadSample(60, "test.wav");

    // What the dialog does when it opens.
    sampler.saveState();

    sampler.processMidiNoteOn(67, 127);
    std::vector<double> buffer(64, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 32, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    QVERIFY2(sampler.hasActiveAudio(), "The note did not start, so the test would prove nothing");

    // What Cancel does.
    sampler.restoreState();

    QVERIFY2(!sampler.hasActiveAudio(),
             "A voice outlived the sample it was playing, and the next callback would read freed memory");

    // Which the next callback must survive.
    std::fill(buffer.begin(), buffer.end(), 0.0);
    sampler.processAudio(context);
}

void SamplerTest::test_loadSample_whilePlaying_shouldNotLeaveVoicesOnFreedSamples()
{
    auto mockReader = std::make_unique<MockAudioFileReader>();
    mockReader->setForceChannels(1);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
    sampler.loadSample(60, "test.wav");
    sampler.processMidiNoteOn(60, 127);

    std::vector<double> buffer(64, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 32, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    QVERIFY(sampler.hasActiveAudio());

    // Loading over a pad that is sounding destroys the sample the voice is reading.
    sampler.loadSample(60, "other.wav");

    QVERIFY2(!sampler.hasActiveAudio(), "A voice outlived the sample it was playing");

    std::fill(buffer.begin(), buffer.end(), 0.0);
    sampler.processAudio(context);
}

void SamplerTest::test_clearSample_whilePlaying_shouldNotLeaveVoicesOnFreedSamples()
{
    auto mockReader = std::make_unique<MockAudioFileReader>();
    mockReader->setForceChannels(1);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
    sampler.loadSample(60, "test.wav");
    sampler.processMidiNoteOn(60, 127);

    std::vector<double> buffer(64, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 32, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    QVERIFY(sampler.hasActiveAudio());

    sampler.clearSample(60);

    QVERIFY2(!sampler.hasActiveAudio(), "A voice outlived the sample it was playing");

    std::fill(buffer.begin(), buffer.end(), 0.0);
    sampler.processAudio(context);
}

void SamplerTest::test_chromaticMode_shouldToggleCorrectMode()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    QCOMPARE(sampler.chromaticMode(), false);
    sampler.setChromaticMode(true);
    QCOMPARE(sampler.chromaticMode(), true);
}

void SamplerTest::test_chromaticMode_singleSample_shouldCoverWholeRange()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(0, "test.wav"); // Octave 0 root (C0)

    // A single sample covers the entire range: every note resolves to it, pitched from the C0 root.
    uint8_t root = 255;
    QVERIFY(sampler.coveringSample(0, root));
    QCOMPARE(root, static_cast<uint8_t>(0));
    QVERIFY(sampler.coveringSample(60, root));
    QCOMPARE(root, static_cast<uint8_t>(0));
    QVERIFY(sampler.coveringSample(127, root));
    QCOMPARE(root, static_cast<uint8_t>(0));

    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(0), 1.0));
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(12), 2.0)); // One octave up
}

void SamplerTest::test_chromaticMode_multipleSamples_shouldSelectCoveringSample()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(0, "low.wav"); // C0
    sampler.loadSample(36, "high.wav"); // C3

    // Notes below C3 resolve to the C0 sample, notes at/above C3 to the C3 sample.
    uint8_t root = 255;
    sampler.coveringSample(12, root);
    QCOMPARE(root, static_cast<uint8_t>(0));
    sampler.coveringSample(35, root);
    QCOMPARE(root, static_cast<uint8_t>(0));
    sampler.coveringSample(36, root);
    QCOMPARE(root, static_cast<uint8_t>(36));
    sampler.coveringSample(60, root);
    QCOMPARE(root, static_cast<uint8_t>(36));
}

void SamplerTest::test_chromaticMode_pitch_shouldMatchSemitoneRatio()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(12, "test.wav"); // C1 root

    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(12), 1.0)); // At the root
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(24), 2.0)); // One octave above
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(0), 0.5)); // One octave below (lowest root extends down)
}

namespace {

//! A project's worth of sampler XML holding one readable pad and one whose file has gone missing.
QByteArray samplerXmlWithTwoPads()
{
    QByteArray data;
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    // These cases are about pads that reference a file rather than carry it
    sampler.setEmbedWaveData(false);
    sampler.loadSample(36, "/samples/Kick.wav");
    sampler.loadSample(38, "/samples/Snare.wav");
    NahdXmlWriter writer { data };
    sampler.serializeToXml(writer);
    return data;
}

void readToFirstStartElement(ProjectReader & reader)
{
    while (!reader.atEnd() && !reader.isStartElement()) {
        reader.readNext();
    }
}

} // namespace

void SamplerTest::test_deserialize_missingSample_shouldKeepTheRestOfTheDevice()
{
    const auto data = samplerXmlWithTwoPads();

    auto audioFileReader = std::make_unique<MockAudioFileReader>();
    audioFileReader->setUnreadablePathFragment("Snare");
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(audioFileReader) };

    NahdXmlReader reader { data };
    readToFirstStartElement(reader);
    // A pad whose file cannot be read used to throw out of here, and the project load above caught
    // it by discarding the whole song
    sampler.deserializeFromXml(reader);

    // The readable pad loaded and kept its audio, so the failure next to it cost only its own pad
    QVERIFY(sampler.sampleDuration(36) > 0.0);
    // The pad that failed is kept, but empty: it has a path and no audio
    QCOMPARE(sampler.sampleDuration(38), 0.0);
}

void SamplerTest::test_deserialize_missingSample_shouldReportWhatWasMissing()
{
    const auto data = samplerXmlWithTwoPads();

    auto audioFileReader = std::make_unique<MockAudioFileReader>();
    audioFileReader->setUnreadablePathFragment("Snare");
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(audioFileReader) };

    NahdXmlReader reader { data };
    readToFirstStartElement(reader);
    sampler.deserializeFromXml(reader);

    QCOMPARE(sampler.missingSamplePaths().size(), static_cast<size_t>(1));
    QVERIFY(QString::fromStdString(sampler.missingSamplePaths().at(0)).contains("Snare"));
}

void SamplerTest::test_deserialize_missingSample_shouldKeepThePadForTheNextSave()
{
    const auto data = samplerXmlWithTwoPads();

    auto audioFileReader = std::make_unique<MockAudioFileReader>();
    audioFileReader->setUnreadablePathFragment("Snare");
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(audioFileReader) };

    NahdXmlReader reader { data };
    readToFirstStartElement(reader);
    sampler.deserializeFromXml(reader);

    QByteArray resaved;
    {
        NahdXmlWriter writer { resaved };
        sampler.serializeToXml(writer);
    }

    // Opening a project while a sample is misplaced and saving it again must not be what finally
    // loses the pad: the path survives, so putting the file back is all it takes
    QVERIFY(QString::fromUtf8(resaved).contains("Snare.wav"));
    QVERIFY(QString::fromUtf8(resaved).contains("Kick.wav"));
}

void SamplerTest::test_deserialize_missingSample_reloaded_shouldForgetTheOldFailure()
{
    const auto data = samplerXmlWithTwoPads();

    auto audioFileReader = std::make_unique<MockAudioFileReader>();
    audioFileReader->setUnreadablePathFragment("Snare");
    auto * rawReader = audioFileReader.get();
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(audioFileReader) };

    {
        NahdXmlReader reader { data };
        readToFirstStartElement(reader);
        sampler.deserializeFromXml(reader);
    }
    QCOMPARE(sampler.missingSamplePaths().size(), static_cast<size_t>(1));

    rawReader->setUnreadablePathFragment("");
    {
        NahdXmlReader reader { data };
        readToFirstStartElement(reader);
        sampler.deserializeFromXml(reader);
    }
    QVERIFY(sampler.missingSamplePaths().empty());
}

void SamplerTest::test_embedWaveData_shouldBeOnByDefault()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    // A project that carries its samples cannot be broken by moving it, and nothing about saving
    // one suggests that it would not
    QVERIFY(sampler.embedWaveData());

    sampler.loadSample(36, "/samples/Kick.wav");
    QByteArray data;
    {
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }
    // Named after the file it came from, but suffixed with the format it is embedded in.
    QVERIFY(QString::fromUtf8(data).contains("nahd://Kick.flac"));
}

void SamplerTest::test_embedWaveData_fromAnOlderProject_shouldMoveThePadAndItsDataTogether()
{
    // A project saved before embedded audio was FLAC carries its pads as WAV, so the pad points at
    // nahd://Kick.wav and resolves through the file extracted under that name. Re-saving re-encodes
    // it, and the pad and the data it points at have to arrive at the same new name: one derives it
    // from the extracted file, the other from the path the pad holds, and a project written with
    // those two disagreeing points at data it does not carry.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    const QString extractedPath { "/tmp/noteahead_extracted/Kick.wav" };
    const QString oldNahdPath { "nahd://Kick.wav" };
    sampler.setPathResolver([&](const QString & path) {
        return path == oldNahdPath ? extractedPath : path;
    });
    sampler.loadSample(36, oldNahdPath.toStdString());

    QByteArray data;
    {
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }

    const auto filesToEmbed = sampler.getFilesToEmbed();
    QCOMPARE(filesToEmbed.size(), static_cast<size_t>(1));
    QCOMPARE(filesToEmbed.begin()->first, QString { "nahd://Kick.flac" });
    QCOMPARE(filesToEmbed.begin()->second, extractedPath);
    QVERIFY(QString::fromUtf8(data).contains(R"(path="nahd://Kick.flac")"));
}

void SamplerTest::test_serialize_sampleOutsideTheProject_shouldStoreItRelativeToTheProject()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    // A project nested deeply under a tree the samples sit near the top of, which is what an album
    // of songs sharing one sample library looks like
    sampler.setEmbedWaveData(false);
    sampler.setProjectPath("/music/Artists/Band/2026/TheEp/Songs/TheSong");
    sampler.loadSample(36, "/music/Samples/Drums/Kick.wav");

    QByteArray data;
    {
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }

    // Exactly as many levels up as the project is deep below the common root, and no restating of
    // the path from the root afterwards. A path that climbs the wrong number of levels resolves
    // somewhere that does not exist, and the pad is lost the moment the project is reopened.
    QVERIFY(QString::fromUtf8(data).contains("../../../../../../Samples/Drums/Kick.wav"));
}

void SamplerTest::test_serialize_sampleOutsideTheProject_shouldSurviveAReload()
{
    QByteArray data;
    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        sampler.setEmbedWaveData(false);
        sampler.setProjectPath("/music/Artists/Band/2026/TheEp/Songs/TheSong");
        sampler.loadSample(36, "/music/Samples/Drums/Kick.wav");
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }

    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setProjectPath("/music/Artists/Band/2026/TheEp/Songs/TheSong");
    NahdXmlReader reader { data };
    readToFirstStartElement(reader);
    sampler.deserializeFromXml(reader);

    // The pad found its file again, so nothing was reported missing
    QVERIFY(sampler.missingSamplePaths().empty());
    QVERIFY(sampler.sampleDuration(36) > 0.0);
}

void SamplerTest::test_chromaticMode_shouldRoundTripThroughXml()
{
    QByteArray data;
    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        sampler.setChromaticMode(true);
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }

    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        NahdXmlReader reader { data };
        while (!reader.atEnd() && !reader.isStartElement()) {
            reader.readNext();
        }
        sampler.deserializeFromXml(reader);
        QCOMPARE(sampler.chromaticMode(), true);
    }
}

//! A stereo sampler whose two channels differ, which is what tells a folded pad from an unfolded one.
//! The ramp mock writes the interleaved index into every sample, so left and right never match.
std::unique_ptr<SamplerDevice> makeStereoRampSampler()
{
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setRamp(true);
    auto sampler = std::make_unique<SamplerDevice>(Constants::samplerDeviceName().toStdString(), std::move(reader));
    sampler->loadSample(60, "stereo.wav");
    return sampler;
}

void SamplerTest::test_sampleMono_stereoPad_shouldFoldTheChannelsTogether()
{
    auto sampler = makeStereoRampSampler();
    QVERIFY(!sampler->sampleMono(60)); // off unless asked for, so an existing pad is untouched
    sampler->setSampleMono(60, true);
    QVERIFY(sampler->sampleMono(60));

    sampler->processMidiNoteOn(60, 127);
    const auto rendered = render(*sampler, 64);

    // Centre panned, so folding leaves the two sides carrying the same signal.
    bool heardSomething = false;
    for (size_t frame = 0; frame < rendered.size() / 2; frame++) {
        const auto left = rendered.at(frame * 2);
        const auto right = rendered.at(frame * 2 + 1);
        heardSomething = heardSomething || std::abs(left) > 0.0;
        QVERIFY2(std::abs(left - right) < 1e-9, qPrintable(QString::number(frame)));
    }
    QVERIFY(heardSomething);
}

void SamplerTest::test_sampleMono_off_shouldLeaveAStereoPadAlone()
{
    // The other half of the same measurement: without it the test above would pass on a pad that was
    // never stereo to begin with.
    auto sampler = makeStereoRampSampler();
    sampler->processMidiNoteOn(60, 127);
    const auto rendered = render(*sampler, 64);

    bool sidesDiffer = false;
    for (size_t frame = 0; frame < rendered.size() / 2 && !sidesDiffer; frame++) {
        sidesDiffer = std::abs(rendered.at(frame * 2) - rendered.at(frame * 2 + 1)) > 1e-9;
    }
    QVERIFY(sidesDiffer);
}

void SamplerTest::test_setPadNote_shouldMoveThePadAndPitchFromItsNewNote()
{
    // The case this exists for: an open bass E recorded onto a pad. The pad is moved to E-2, and from
    // then on E-2 is where it plays at the rate it was recorded at.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(24, "bass_e.wav"); // pad 2, C-2

    QVERIFY(sampler.setPadNote(2, 28)); // E-2
    QCOMPARE(sampler.noteForPad(2), 28);

    // The audio went with the pad rather than being left behind on the old note.
    QVERIFY(sampler.sample(28));
    QVERIFY(!sampler.sample(24));

    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(28), 1.0));
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(40), 2.0)); // an octave above the E
    uint8_t root = 255;
    QVERIFY(sampler.coveringSample(30, root));
    QCOMPARE(root, static_cast<uint8_t>(28));
}

void SamplerTest::test_setPadNote_bassStrings_shouldCoverUpToTheNextPad()
{
    // Four pads a fourth apart, which is what the octave-per-pad layout could not express. Each one
    // is the base of its range up to the next, the lowest extends down and the highest extends up.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    const std::array<std::pair<int, int>, 4> strings { { { 0, 28 }, { 1, 33 }, { 2, 38 }, { 3, 43 } } }; // E-2 A-2 D-3 G-3
    for (const auto & [pad, note] : strings) {
        sampler.loadSample(static_cast<uint8_t>(sampler.noteForPad(pad)), "string.wav");
        QVERIFY(sampler.setPadNote(pad, note));
    }

    const auto rootOf = [&sampler](uint8_t note) {
        uint8_t root = 255;
        return sampler.coveringSample(note, root) ? root : static_cast<uint8_t>(255);
    };

    QCOMPARE(rootOf(28), static_cast<uint8_t>(28)); // on the E
    QCOMPARE(rootOf(32), static_cast<uint8_t>(28)); // still the E, just under the A
    QCOMPARE(rootOf(33), static_cast<uint8_t>(33)); // the A takes over on its own note
    QCOMPARE(rootOf(42), static_cast<uint8_t>(38)); // the D, just under the G
    QCOMPARE(rootOf(43), static_cast<uint8_t>(43)); // the G
    QCOMPARE(rootOf(100), static_cast<uint8_t>(43)); // the highest extends up
    QCOMPARE(rootOf(10), static_cast<uint8_t>(28)); // and the lowest extends down

    // Each string plays at the rate it was recorded at on its own note, and is stretched only as far
    // as the next string. The old layout pitched all of this from the C below instead.
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(28), 1.0));
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(33), 1.0));
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(32), std::pow(2.0, 4.0 / 12.0))); // four up from the E
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(47), std::pow(2.0, 4.0 / 12.0))); // and from the G
}

void SamplerTest::test_setPadNote_occupiedNote_shouldRefuseAndKeepBothPads()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(24, "one.wav"); // pad 2
    sampler.loadSample(36, "two.wav"); // pad 3

    // Moving pad 2 on top of pad 3 would leave one of them unreachable, so it is refused outright
    // rather than overwriting audio.
    QVERIFY(!sampler.setPadNote(2, 36));

    QCOMPARE(sampler.noteForPad(2), 24);
    QVERIFY(sampler.sample(24));
    QVERIFY(sampler.sample(36));
}

void SamplerTest::test_serialize_defaultPadNotes_shouldWriteNoPadsElement()
{
    // The whole of backwards compatibility in one assertion: pads still an octave apart write no
    // placement at all, so an existing project re-saves as the project it was.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(24, "test.wav");

    QByteArray data;
    {
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }
    QVERIFY2(!QString::fromUtf8(data).contains("<" + Constants::NahdXml::xmlKeyPads()), data.constData());
}

void SamplerTest::test_deserialize_ontoADeviceWithMovedPads_shouldResetThePadNotes()
{
    // Importing settings is a load, not a merge. A file whose pads are all at the octave layout says
    // nothing about pads at all, and used to leave whatever placement the device already had: the
    // imported Sampler came up with the previous one's pads.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(24, "old.wav");
    QVERIFY(sampler.setPadNote(2, 28));
    QCOMPARE(sampler.noteForPad(2), 28);

    // A device saved with its pads left alone, so it carries no <Pads> element.
    QByteArray data;
    {
        SamplerDevice source { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        source.setChromaticMode(true);
        source.loadSample(24, "new.wav");
        NahdXmlWriter writer { data };
        source.serializeToXml(writer);
    }
    QVERIFY(!QString::fromUtf8(data).contains(Constants::NahdXml::xmlKeyPads()));

    {
        NahdXmlReader reader { data };
        readToFirstStartElement(reader);
        sampler.deserializeFromXml(reader);
    }

    QCOMPARE(sampler.noteForPad(2), 24);
    QVERIFY(sampler.sample(24));
    QVERIFY(!sampler.sample(28));
}

void SamplerTest::test_deserialize_ontoADeviceWithPads_shouldNotKeepThePadsTheFileDoesNotMention()
{
    // The same staleness one level down: a device holding a full kit, loaded from a file holding one
    // pad, used to come up with the other fifteen still on it.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    for (uint8_t pad = 0; pad < 4; pad++) {
        sampler.loadSample(static_cast<uint8_t>(36 + pad), "old.wav");
    }
    QVERIFY(sampler.sample(39));

    QByteArray data;
    {
        SamplerDevice source { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        source.loadSample(36, "new.wav");
        NahdXmlWriter writer { data };
        source.serializeToXml(writer);
    }

    {
        NahdXmlReader reader { data };
        readToFirstStartElement(reader);
        sampler.deserializeFromXml(reader);
    }

    QVERIFY(sampler.sample(36));
    QVERIFY(!sampler.sample(37));
    QVERIFY(!sampler.sample(38));
    QVERIFY(!sampler.sample(39));
}

void SamplerTest::test_serialize_movedPads_shouldRoundTripThroughXml()
{
    QByteArray data;
    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        sampler.setChromaticMode(true);
        sampler.loadSample(24, "bass_e.wav");
        QVERIFY(sampler.setPadNote(2, 28));
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }
    QVERIFY(QString::fromUtf8(data).contains(Constants::NahdXml::xmlKeyPads()));

    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        NahdXmlReader reader { data };
        readToFirstStartElement(reader);
        sampler.deserializeFromXml(reader);

        QCOMPARE(sampler.noteForPad(2), 28);
        QVERIFY(sampler.sample(28));
        // The pads nobody moved are still an octave apart.
        QCOMPARE(sampler.noteForPad(3), 36);
        QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(28), 1.0));
    }
}

void SamplerTest::test_deserialize_projectWithoutPads_shouldBehaveExactlyAsBefore()
{
    // A Sampler exactly as a build without placeable pads wrote it, written out here by hand rather
    // than produced by the current code, so that this keeps testing the old shape whatever the writer
    // does next. It has to load, lay its pads out by the octave and pitch as it always did.
    const QString oldFormat = R"(<Device typeId="sampler" typeName="Sampler" name="Sampler" port="Sampler">
  <Samples>
    <Sample note="24" path="samples/low.wav"/>
    <Sample note="36" path="samples/high.wav"/>
  </Samples>
</Device>)";

    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    {
        NahdXmlReader reader { oldFormat };
        readToFirstStartElement(reader);
        sampler.deserializeFromXml(reader);
    }
    sampler.setChromaticMode(true);

    QCOMPARE(sampler.noteForPad(2), 24);
    QCOMPARE(sampler.noteForPad(3), 36);
    QVERIFY(sampler.sample(24));
    QVERIFY(sampler.sample(36));

    // The ratios a pad laid out on a C has always had.
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(24), 1.0));
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(36), 1.0));
    QVERIFY(qFuzzyCompare(sampler.chromaticPitchRatio(35), std::pow(2.0, 11.0 / 12.0)));

    QByteArray resaved;
    {
        NahdXmlWriter writer { resaved };
        sampler.serializeToXml(writer);
    }
    QVERIFY2(!QString::fromUtf8(resaved).contains("<" + Constants::NahdXml::xmlKeyPads()), resaved.constData());
}

//! A chromatic sampler with one octave-root sample, long enough that a note pitched up an octave
//! still has sample left after the frames the tests render.
std::unique_ptr<SamplerDevice> makeChromaticSampler()
{
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    auto sampler = std::make_unique<SamplerDevice>(Constants::samplerDeviceName().toStdString(), std::move(reader));
    sampler->setChromaticMode(true);
    sampler->loadSample(36, "test.wav"); // C3 root, covering the whole octave above it
    return sampler;
}

void SamplerTest::test_chromaticMode_playbackPosition_shouldFollowAPitchedNote()
{
    // The pad is addressed by the root of its octave, but its voice carries the note actually played.
    // Reading the position by note would find nothing here, which is what left the waveform view's
    // playhead standing still in chromatic mode.
    const auto sampler = makeChromaticSampler();
    sampler->processMidiNoteOn(40, 100); // E3, pitched up from the C3 root
    render(*sampler, 128);

    QVERIFY(sampler->playbackPosition(36) > 0.0);
}

void SamplerTest::test_chromaticMode_isFinished_shouldFollowAPitchedNote()
{
    const auto sampler = makeChromaticSampler();
    QVERIFY(sampler->isFinished(36));

    sampler->processMidiNoteOn(40, 100);
    QVERIFY(!sampler->isFinished(36));

    sampler->processMidiAllNotesOff();
    QVERIFY(sampler->isFinished(36));
}

void SamplerTest::test_chromaticMode_setSampleVolume_shouldReachAPitchedNote()
{
    // The pad is set by its root, but its voices play other notes, so a live tweak must find them by
    // the sample they play
    const auto sampler = makeChromaticSampler();
    sampler->processMidiNoteOn(40, 100);
    const auto before = peak(render(*sampler, 256));
    QVERIFY(before > 0.0);

    sampler->setSampleVolume(36, 0.0f);
    QVERIFY(peakFrom(render(*sampler, 4096), 2048) < before * 0.1);
}

void SamplerTest::test_midiCcReset_shouldResetInternalValues()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSamplePan(60, 0.75f);
    sampler.setChannelMode(true);
    sampler.processMidiCc(10, 0, 24);
    sampler.processMidiCc(121, 127, 24);
    QVERIFY(qFuzzyCompare(sampler.samplePan(60), 0.75f));
}

void SamplerTest::test_availableMidiCcControllers_shouldListGlobalsAndAllPads()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };

    const auto controllers = sampler.availableMidiCcControllers();

    // Fader + Pan + LPF + HPF + Mod Wheel + Expression + (16 pads * 4 CCs per pad)
    QCOMPARE(controllers.size(), size_t { 6 + SamplerDevice::padCount * 4 });

    // An unknown number yields a default-constructed entry, which fails the comparisons below
    const auto byNumber = [&controllers](int number) -> MidiCcController {
        const auto it = std::ranges::find(controllers, static_cast<uint8_t>(number), &MidiCcController::number);
        return it != controllers.end() ? *it : MidiCcController {};
    };

    QCOMPARE(byNumber(SamplerDevice::padPanCcStart).name, std::string { "Pad 1 Pan" });
    QCOMPARE(byNumber(SamplerDevice::padCutoffCcStart + 15).name, std::string { "Pad 16 LPF" });
    QCOMPARE(byNumber(SamplerDevice::padHpfCutoffCcStart + 15).name, std::string { "Pad 16 HPF" });

    // The pad fader reaches past unity, so it must advertise the extended range and not MIDI 1.0's
    const auto padVolume = byNumber(SamplerDevice::padVolumeCcStart);
    QCOMPARE(padVolume.name, std::string { "Pad 1 Volume" });
    QCOMPARE(padVolume.maxValue, Constants::faderMaxMidiCcValue());

    // The note rides along for the presentation layer to name; device-wide CCs drive no single note
    QCOMPARE(byNumber(SamplerDevice::padPanCcStart).note, std::optional<uint8_t> { SamplerDevice::padStartNote });
    QCOMPARE(byNumber(SamplerDevice::padPanCcStart + 15).note, std::optional<uint8_t> { SamplerDevice::padStartNote + 15 });
    QCOMPARE(byNumber(static_cast<int>(MidiCcMapping::Controller::PanMSB)).note, std::optional<uint8_t> {});
}

void SamplerTest::test_availableMidiCcControllers_chromaticMode_shouldFollowTheOctaveRoots()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);

    const auto controllers = sampler.availableMidiCcControllers();
    const auto byNumber = [&controllers](int number) -> MidiCcController {
        const auto it = std::ranges::find(controllers, static_cast<uint8_t>(number), &MidiCcController::number);
        return it != controllers.end() ? *it : MidiCcController {};
    };

    QCOMPARE(byNumber(SamplerDevice::padPanCcStart).note, std::optional<uint8_t> { 0 });
    QCOMPARE(byNumber(SamplerDevice::padPanCcStart + 2).note, std::optional<uint8_t> { 24 });
    // Pad 12 would be note 132: past the end of the keyboard, so it has no note to name
    QCOMPARE(byNumber(SamplerDevice::padPanCcStart + 11).note, std::optional<uint8_t> {});
}

void SamplerTest::test_processMidiCc_padPan_shouldAffectOnlyThatPad()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(SamplerDevice::padStartNote, "pad1.wav");
    sampler.loadSample(SamplerDevice::padStartNote + 1, "pad2.wav");

    sampler.processMidiCc(SamplerDevice::padPanCcStart, 0, 0);

    QVERIFY(qFuzzyIsNull(sampler.samplePan(SamplerDevice::padStartNote)));
    QVERIFY(qFuzzyCompare(sampler.samplePan(SamplerDevice::padStartNote + 1), 0.5f));

    sampler.processMidiCc(SamplerDevice::padPanCcStart + 1, 127, 0);

    QVERIFY(qFuzzyIsNull(sampler.samplePan(SamplerDevice::padStartNote)));
    QVERIFY(qFuzzyCompare(sampler.samplePan(SamplerDevice::padStartNote + 1), 1.0f));
}

void SamplerTest::test_processMidiCc_padVolume_shouldUseFaderRange()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(SamplerDevice::padStartNote, "test.wav");

    // 127 still means unity, exactly as it did before the fader gained its boost range
    sampler.processMidiCc(SamplerDevice::padVolumeCcStart, 127, 0);
    QCOMPARE(sampler.sampleVolume(SamplerDevice::padStartNote), Constants::faderUnityPosition());

    // Only the values above it reach into the boost range
    sampler.processMidiCc(SamplerDevice::padVolumeCcStart, static_cast<uint8_t>(Constants::faderMaxMidiCcValue()), 0);
    QCOMPARE(sampler.sampleVolume(SamplerDevice::padStartNote), 1.0f);
}

void SamplerTest::test_processMidiCc_padCutoffAndHpfCutoff_shouldReachThePad()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(SamplerDevice::padStartNote + 2, "test.wav");

    sampler.processMidiCc(SamplerDevice::padCutoffCcStart + 2, 0, 0);
    sampler.processMidiCc(SamplerDevice::padHpfCutoffCcStart + 2, 127, 0);

    QVERIFY(qFuzzyIsNull(sampler.sampleCutoff(SamplerDevice::padStartNote + 2)));
    QVERIFY(qFuzzyCompare(sampler.sampleHpfCutoff(SamplerDevice::padStartNote + 2), 1.0f));
}

void SamplerTest::test_processMidiCc_padPan_shouldUpdateActiveVoice()
{
    // Pad values ride the voices already playing, which is the whole point of automating them: a pad
    // holding a long sample has to follow the CC instead of waiting for the next note.
    auto mockReader = std::make_unique<MockAudioFileReader>();
    mockReader->setForceChannels(1);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
    sampler.loadSample(SamplerDevice::padStartNote, "test.wav");
    sampler.processMidiNoteOn(SamplerDevice::padStartNote, 127);

    std::vector<double> buffer(4, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 2, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    QVERIFY(std::abs(buffer[0] - buffer[1]) < 1e-10); // Centred to begin with

    sampler.processMidiCc(SamplerDevice::padPanCcStart, 0, 0); // Hard left

    std::ranges::fill(buffer, 0.0);
    sampler.processAudio(context);
    QVERIFY(buffer[0] > buffer[1]);
    QVERIFY(std::abs(buffer[1]) < 1e-10);
}

void SamplerTest::test_processMidiCc_padCc_channelModeEnabled_shouldStillApply()
{
    // The per-pad CCs are disjoint from the controllers channel mode reads, so they address the pad
    // by CC number no matter which channel they arrive on.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChannelMode(true);
    sampler.loadSample(SamplerDevice::padStartNote, "pad1.wav");
    sampler.loadSample(SamplerDevice::padStartNote + 5, "pad6.wav");

    sampler.processMidiCc(SamplerDevice::padPanCcStart, 0, 5);

    QVERIFY(qFuzzyIsNull(sampler.samplePan(SamplerDevice::padStartNote)));
    QVERIFY(qFuzzyCompare(sampler.samplePan(SamplerDevice::padStartNote + 5), 0.5f));
}

void SamplerTest::test_processMidiCc_padCc_chromaticMode_shouldTargetOctaveRoot()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(24, "test.wav"); // C2, the root of pad 3

    sampler.processMidiCc(SamplerDevice::padPanCcStart + 2, 0, 0);

    QVERIFY(qFuzzyIsNull(sampler.samplePan(24)));
}

void SamplerTest::test_processMidiCc_padCc_chromaticModeOutOfRange_shouldBeIgnored()
{
    // The chromatic layout runs off the end of the sample array on the topmost pads: pad 12 would be
    // note 132. Those CCs have nothing to address and must not touch anything.
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.setChromaticMode(true);
    sampler.loadSample(0, "test.wav");

    sampler.processMidiCc(SamplerDevice::padPanCcStart + 11, 0, 0);

    QVERIFY(qFuzzyCompare(sampler.samplePan(0), 0.5f));
}

void SamplerTest::test_processMidiCc_padPan_shouldNotDisturbDeviceWidePan()
{
    // A pad's pan is combined with the device-wide pan, so automating the pad must leave the device
    // one alone: setting a pad's pan over MIDI has to sound exactly like setting it from the dialog.
    const auto render = [](bool overMidi) {
        auto mockReader = std::make_unique<MockAudioFileReader>();
        mockReader->setForceChannels(1);
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
        sampler.loadSample(SamplerDevice::padStartNote, "test.wav");
        sampler.setPan(0.75f);
        sampler.processMidiNoteOn(SamplerDevice::padStartNote, 127);

        if (overMidi) {
            sampler.processMidiCc(SamplerDevice::padPanCcStart, 32, 0);
        } else {
            sampler.setSamplePan(SamplerDevice::padStartNote, 32.0f / 127.0f);
        }

        std::vector<double> buffer(4, 0.0);
        AudioContext context { std::span(buffer.data(), buffer.size()), 2, static_cast<uint32_t>(Constants::defaultSampleRate()) };
        sampler.processAudio(context);
        return buffer;
    };

    const auto viaMidi = render(true);
    const auto viaSetter = render(false);

    QCOMPARE(viaMidi.size(), viaSetter.size());
    for (size_t i = 0; i < viaMidi.size(); i++) {
        QVERIFY(std::abs(viaMidi.at(i) - viaSetter.at(i)) < 1e-10);
    }
}

void SamplerTest::test_midiCcReset_padCc_shouldRestoreManualValues()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(SamplerDevice::padStartNote, "test.wav");
    sampler.setSamplePan(SamplerDevice::padStartNote, 0.25f);
    sampler.setSampleCutoff(SamplerDevice::padStartNote, 0.4f);

    sampler.processMidiCc(SamplerDevice::padPanCcStart, 127, 0);
    sampler.processMidiCc(SamplerDevice::padCutoffCcStart, 0, 0);
    QVERIFY(qFuzzyCompare(sampler.samplePan(SamplerDevice::padStartNote), 1.0f));

    sampler.processMidiCc(121, 127, 0); // Reset All Controllers

    QVERIFY(qFuzzyCompare(sampler.samplePan(SamplerDevice::padStartNote), 0.25f));
    QVERIFY(qFuzzyCompare(sampler.sampleCutoff(SamplerDevice::padStartNote), 0.4f));
}

void SamplerTest::test_startOffset_shouldShiftPlaybackStart()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSampleStartOffset(60, 0.01);
    QVERIFY(std::abs(sampler.sampleStartOffset(60) - 0.01) < 0.0001);
}

void SamplerTest::test_endOffset_zero_shouldPlayToTheEndOfTheSample()
{
    // Zero is no trim at all, which is both the default and the only way to clear the setting.
    const auto sampler = makeMonoSampler();
    QCOMPARE(sampler->sampleEndOffset(60), 0.0);

    sampler->processMidiNoteOn(60, 127);
    // Half a second in, a sample a second long is still going.
    render(*sampler, static_cast<uint32_t>(Constants::defaultSampleRate()) / 2);
    QVERIFY(!sampler->isFinished(60));
}

void SamplerTest::test_offsets_pastTheEndOfTheSample_shouldBeClamped()
{
    // Neither trim can take off more than the sample holds. Left unchecked they park at a value the pad
    // can never reach, which reads as a pad that has silently stopped working.
    const auto sampler = makeMonoSampler();
    const auto duration = sampler->sampleDuration(60);

    sampler->setSampleStartOffset(60, duration * 10.0);
    QVERIFY(sampler->sampleStartOffset(60) <= duration + 1e-6);

    sampler->setSampleEndOffset(60, duration * 10.0);
    QVERIFY(sampler->sampleEndOffset(60) <= duration + 1e-6);

    // And neither goes negative.
    sampler->setSampleEndOffset(60, -1.0);
    QCOMPARE(sampler->sampleEndOffset(60), 0.0);
}

void SamplerTest::test_endOffset_shouldTrimThatMuchOffTheEnd()
{
    // The offset counts back from the end, so 0.9 s off a one second pad leaves a tenth of a second.
    const auto sampler = makeMonoSampler();
    sampler->setSampleEndOffset(60, 0.9);
    QVERIFY(std::abs(sampler->sampleEndOffset(60) - 0.9) < 0.001);

    sampler->processMidiNoteOn(60, 127);
    // Just short of what is left, the voice is still sounding...
    render(*sampler, static_cast<uint32_t>(Constants::defaultSampleRate() * 0.09));
    QVERIFY(!sampler->isFinished(60));
    // ...and past it, it is gone, well before the end of the second the sample actually holds.
    render(*sampler, static_cast<uint32_t>(Constants::defaultSampleRate() * 0.02));
    QVERIFY(sampler->isFinished(60));
}

void SamplerTest::test_endOffset_beforeStartOffset_shouldPlayNothing()
{
    const auto sampler = makeMonoSampler();
    sampler->setSampleStartOffset(60, 0.5);
    sampler->setSampleEndOffset(60, 0.6); // The two trims overlap, leaving nothing between them

    sampler->processMidiNoteOn(60, 127);
    QVERIFY(sampler->isFinished(60));

    const auto buffer = render(*sampler, 16);
    QVERIFY(std::all_of(buffer.begin(), buffer.end(), [](double v) { return v == 0.0; }));
}

void SamplerTest::test_loadSample_shorterFile_shouldPullTheEndOffsetInside()
{
    // Same reasoning as the start offset: an end left past the end of a shorter replacement would trim
    // nothing, silently changing what the pad does when the file behind it is swapped.
    auto reader = std::make_unique<MockAudioFileReader>();
    auto * mock = reader.get();
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    mock->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    sampler.loadSample(60, "long.wav");
    const auto duration = sampler.sampleDuration(60);
    sampler.setSampleEndOffset(60, duration);

    mock->setFrames(256);
    sampler.loadSample(60, "short.wav");

    const auto shorterDuration = sampler.sampleDuration(60);
    QVERIFY2(shorterDuration < duration, "the replacement was not actually shorter");
    QVERIFY2(sampler.sampleEndOffset(60) <= shorterDuration + 1e-6,
             qPrintable(QString { "a %1 s trim is more than the %2 s sample holds" }.arg(sampler.sampleEndOffset(60)).arg(shorterDuration)));
}

void SamplerTest::test_tune_coarse_shouldSnapToWholeSemitones()
{
    const auto sampler = makeMonoSampler();
    QCOMPARE(SamplerDevice::tuneSemitones(sampler->sampleTune(60)), 0);

    // A position three and a bit semitones up is three semitones up, and reads back as exactly that
    // rather than as the place the knob was let go of.
    sampler->setSampleTune(60, 0.5f + 3.4f / 48.0f);
    QCOMPARE(SamplerDevice::tuneSemitones(sampler->sampleTune(60)), 3);
    QVERIFY(std::abs(sampler->sampleTune(60) - (0.5f + 3.0f / 48.0f)) < 1e-4f);

    // The ends of the travel are the full two octaves either way.
    sampler->setSampleTune(60, 0.0f);
    QCOMPARE(SamplerDevice::tuneSemitones(sampler->sampleTune(60)), -24);
    sampler->setSampleTune(60, 1.0f);
    QCOMPARE(SamplerDevice::tuneSemitones(sampler->sampleTune(60)), 24);
}

void SamplerTest::test_tune_octaveUp_shouldDoublePlaybackRate()
{
    const auto untuned = makeMonoSampler();
    untuned->processMidiNoteOn(60, 127);
    render(*untuned, 512);
    const auto plainPosition = untuned->playbackPosition(60);
    QVERIFY(plainPosition > 0.0);

    const auto tuned = makeMonoSampler();
    tuned->setSampleTune(60, 0.75f); // +12 semitones, so twice the rate
    QCOMPARE(SamplerDevice::tuneSemitones(tuned->sampleTune(60)), 12);
    tuned->processMidiNoteOn(60, 127);
    render(*tuned, 512);

    QVERIFY2(std::abs(tuned->playbackPosition(60) - plainPosition * 2.0) < plainPosition * 0.01,
             qPrintable(QString { "expected %1, got %2" }.arg(plainPosition * 2.0).arg(tuned->playbackPosition(60))));
}

void SamplerTest::test_tune_fine_shouldDetuneWithinASemitone()
{
    const auto sampler = makeMonoSampler();
    QCOMPARE(SamplerDevice::detuneCents(sampler->sampleDetune(60)), 0.0);

    sampler->setSampleDetune(60, 1.0f);
    QVERIFY(std::abs(SamplerDevice::detuneCents(sampler->sampleDetune(60)) - 100.0) < 0.5);

    // A hundred cents up is a semitone up, whichever control it was dialled in on.
    const auto semitone = std::pow(2.0, 1.0 / 12.0);
    QVERIFY(std::abs(SamplerDevice::tuneRatio(*sampler->sample(60)) - semitone) < 1e-3);
}

void SamplerTest::test_reverse_shouldPlayFromTheEndOfTheRange()
{
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleReverse(60, true);
    QVERIFY(sampler->sampleReverse(60));

    sampler->processMidiNoteOn(60, 127);
    const auto buffer = render(*sampler, 16);

    // The ramp counts up with the frame index, so playing backwards starts near the top of it and the
    // output falls away from there.
    QVERIFY2(buffer[0] > buffer[2], "the output is not running backwards through the sample");
    QVERIFY(buffer[0] > static_cast<double>(Constants::defaultSampleRate()) * 0.5);
    // And the position walks back towards the start rather than away from it.
    QVERIFY(sampler->playbackPosition(60) < 1.0);
    QVERIFY(sampler->playbackPosition(60) > 0.9);
}

void SamplerTest::test_reverse_startOffset_shouldTrimWhatIsHeardFirst()
{
    // The offsets are read against the waveform as it sounds, which for a reversed pad is the file back
    // to front. Trimming the start therefore cuts into the tail of the file.
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleReverse(60, true);
    sampler->setSampleStartOffset(60, 0.25);

    sampler->processMidiNoteOn(60, 127);
    render(*sampler, 16);

    // A quarter of a second in from the end of a one second sample, not from its beginning.
    QVERIFY2(std::abs(sampler->playbackPosition(60) - 0.75) < 0.01,
             qPrintable(QString { "started at %1" }.arg(sampler->playbackPosition(60))));
}

void SamplerTest::test_reverse_endOffset_shouldTrimWhatIsHeardLast()
{
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleReverse(60, true);
    sampler->setSampleEndOffset(60, 0.25);

    sampler->processMidiNoteOn(60, 127);
    render(*sampler, 16);

    // Playing back to front still begins at the end of the file: the end offset trims the far end,
    // which here is the head of the file.
    QVERIFY2(sampler->playbackPosition(60) > 0.99,
             qPrintable(QString { "started at %1" }.arg(sampler->playbackPosition(60))));

    // Three quarters of a second of material rather than the whole second.
    render(*sampler, static_cast<uint32_t>(Constants::defaultSampleRate() * 0.7));
    QVERIFY(!sampler->isFinished(60));
    render(*sampler, static_cast<uint32_t>(Constants::defaultSampleRate() * 0.1));
    QVERIFY(sampler->isFinished(60));
}

void SamplerTest::test_ampEnvelope_defaults_shouldNotAttenuateTheSample()
{
    // The envelope defaults have to leave the pads exactly as they were, so a project made before it
    // existed plays back unchanged rather than merely close.
    const auto sampler = makeMonoSampler();
    sampler->processMidiNoteOn(60, 127);
    const auto buffer = render(*sampler, 64);

    const auto expected = std::cos(std::numbers::pi * 0.25);
    for (size_t i = 0; i < buffer.size(); i++) {
        QVERIFY2(std::abs(buffer[i] - expected) < 1e-10,
                 qPrintable(QString { "frame %1 is %2, not %3" }.arg(i).arg(buffer[i]).arg(expected)));
    }
}

void SamplerTest::test_ampEnvelope_curve_shouldBendTheDecay()
{
    // A straight decay is still half way up half way through, where a plucked or struck sound is
    // long gone. The curve is what buys that shape, so what it has to do is get the level down
    // earlier without moving either end of the segment.
    const auto levelPartWayIntoTheDecay = [](float curve) {
        const auto sampler = makeMonoSampler();
        sampler->setSampleAttack(60, 0.0f);
        sampler->setSampleDecay(60, 0.5f);
        sampler->setSampleSustain(60, 0.0f);
        sampler->setSampleCurve(60, curve);
        sampler->processMidiNoteOn(60, 127);
        const auto buffer = render(*sampler, 4096);
        return std::abs(buffer[buffer.size() - 2]);
    };

    const auto straight = levelPartWayIntoTheDecay(0.0f);
    const auto bent = levelPartWayIntoTheDecay(1.0f);

    QVERIFY2(straight > 0.0, "the straight decay had already finished, so there is nothing to compare");
    QVERIFY2(bent < straight * 0.5,
             qPrintable(QString { "the curve did not bend the decay: %1 vs %2" }.arg(bent).arg(straight)));
}

void SamplerTest::test_ampEnvelope_zeroSustain_shouldDropTheVoiceWithoutANoteOff()
{
    // A percussive envelope parks at its zero sustain rather than going idle. A voice that waited for a
    // note-off would render silence at full cost for the rest of the pattern.
    const auto sampler = makeMonoSampler();
    sampler->setSampleSustain(60, 0.0f);
    sampler->processMidiNoteOn(60, 127);
    QVERIFY(!sampler->isFinished(60));

    render(*sampler, 4096);
    QVERIFY(sampler->isFinished(60));
}

void SamplerTest::test_ampEnvelope_noteOff_shouldReleaseRatherThanCutOff()
{
    const auto sampler = makeMonoSampler();
    sampler->setSampleRelease(60, 0.5f); // Well over a second, so the release is still running at the end
    sampler->processMidiNoteOn(60, 127);
    render(*sampler, 64);
    sampler->processMidiNoteOff(60);

    const auto buffer = render(*sampler, 64);
    QVERIFY2(!sampler->isFinished(60), "the voice was cut off instead of released");
    // Still sounding, and on its way down rather than held.
    QVERIFY(std::abs(buffer[0]) > 0.0);
    QVERIFY2(std::abs(buffer[buffer.size() - 2]) < std::abs(buffer[0]), "the release is not falling");
}

void SamplerTest::test_ampEnvelope_attack_shouldRampTheSampleIn()
{
    const auto sampler = makeMonoSampler();
    sampler->setSampleAttack(60, 1.0f); // The top of the travel, ten seconds
    sampler->processMidiNoteOn(60, 127);

    const auto buffer = render(*sampler, 64);
    const auto expected = std::cos(std::numbers::pi * 0.25);
    // A ten second attack has barely started after a millisecond and a half.
    QVERIFY2(buffer[0] < expected * 0.01, "the attack did not ramp the sample in");
    QVERIFY2(buffer[buffer.size() - 2] > buffer[0], "the attack is not rising");
}

void SamplerTest::test_loop_shouldWrapWithinTheRange()
{
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleEndOffset(60, 0.9); // leaves 4410 frames of the 44100 the pad holds
    sampler->setSampleLoop(60, true);
    sampler->processMidiNoteOn(60, 127);

    // Nearly twice around the loop. Without wrapping the voice would have run out long ago.
    render(*sampler, 8000);

    QVERIFY2(!sampler->isFinished(60), "the looping voice ended at the end of its range");
    const auto frame = sampler->playbackPosition(60) * Constants::defaultSampleRate();
    QVERIFY2(frame >= 0.0 && frame <= 4410.0,
             qPrintable(QString { "position %1 is outside the loop" }.arg(frame)));
}

void SamplerTest::test_loop_shouldNotInterpolateAcrossTheSeam()
{
    // The frame after the loop end is not the frame the loop wraps to, and interpolating towards it
    // drags material from outside the loop into every wrap -- a buzz at the loop's own rate.
    //
    // The sample is silent up to frame 441 and very loud from there on, and the loop ends exactly at
    // 441. Everything the loop plays is therefore silence, and reading one frame too far is not a
    // subtle error but a full-scale spike.
    constexpr int64_t stepFrame = 441;
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setStepAt(stepFrame);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, "step.wav");

    // Trimmed back to the step, so everything the loop plays is the silence in front of it.
    sampler.setSampleEndOffset(60, (Constants::defaultSampleRate() - static_cast<double>(stepFrame)) / Constants::defaultSampleRate());
    sampler.setSampleLoop(60, true);
    // Detuned so the read position lands between frames; on whole frames the seam never shows.
    sampler.setSampleDetune(60, 0.75f);

    sampler.processMidiNoteOn(60, 127);
    const auto buffer = render(sampler, 4410); // Ten times round the loop

    double peak = 0.0;
    for (const double v : buffer) {
        peak = std::max(peak, std::abs(v));
    }
    QVERIFY2(peak < 1.0, qPrintable(QString { "peak %1 -- the loop read past its own end" }.arg(peak)));
}

void SamplerTest::test_loop_disabled_shouldStopAtTheEndOfTheRange()
{
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleEndOffset(60, 0.9);
    sampler->processMidiNoteOn(60, 127);

    render(*sampler, 8000);

    QVERIFY(sampler->isFinished(60));
}

void SamplerTest::test_loop_reverse_shouldWrapBackToTheEnd()
{
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleEndOffset(60, 0.9);
    sampler->setSampleLoop(60, true);
    sampler->setSampleReverse(60, true);
    sampler->processMidiNoteOn(60, 127);

    // Reversed, the loop is the last 4410 frames of the file. It starts at the very end and walks back
    // past the loop start, so it has to have come round to the top again.
    render(*sampler, 8000);

    QVERIFY(!sampler->isFinished(60));
    const auto frame = sampler->playbackPosition(60) * Constants::defaultSampleRate();
    const auto loopStart = Constants::defaultSampleRate() - 1.0 - 4410.0;
    QVERIFY2(frame >= loopStart && frame <= Constants::defaultSampleRate(),
             qPrintable(QString { "position %1 is outside the loop" }.arg(frame)));
}

void SamplerTest::test_loop_loopStart_shouldWrapToTheLoopPoint()
{
    // The loop point moves the near end of the loop without moving the range: the pad plays its head
    // once and then repeats only what follows the point.
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleEndOffset(60, 0.9); // leaves 4410 frames of the 44100 the pad holds
    sampler->setSampleLoop(60, true);
    sampler->setSampleLoopStart(60, 0.05); // 2205 frames in from the beginning of the range
    sampler->processMidiNoteOn(60, 127);

    // Far enough past the end of the range that a loop wrapping to the start of it would be back in
    // the head by now.
    render(*sampler, 5000);

    QVERIFY(!sampler->isFinished(60));
    const auto frame = sampler->playbackPosition(60) * Constants::defaultSampleRate();
    QVERIFY2(frame >= 2205.0 && frame <= 4410.0,
             qPrintable(QString { "position %1 is outside the loop" }.arg(frame)));
}

void SamplerTest::test_loop_loopStart_reverse_shouldWrapToTheLoopPointFromTheEnd()
{
    // Reversed, the pad starts from the far end of the range, so the loop point is counted in from
    // there and the loop is the stretch below it.
    const auto sampler = makeMonoSampler(true);
    sampler->setSampleEndOffset(60, 0.9); // reversed, the range is the last 4410 frames of the file
    sampler->setSampleLoop(60, true);
    sampler->setSampleReverse(60, true);
    sampler->setSampleLoopStart(60, 0.05);
    sampler->processMidiNoteOn(60, 127);

    render(*sampler, 5000);

    QVERIFY(!sampler->isFinished(60));
    const auto frame = sampler->playbackPosition(60) * Constants::defaultSampleRate();
    const auto rangeFirst = 0.9 * Constants::defaultSampleRate();
    const auto loopLast = Constants::defaultSampleRate() - 1.0 - 2205.0;
    QVERIFY2(frame >= rangeFirst && frame <= loopLast,
             qPrintable(QString { "position %1 is outside the loop" }.arg(frame)));
}

void SamplerTest::test_loop_loopStart_shouldPlayTheHeadOfTheRangeOnlyOnce()
{
    // Silent up to frame 441 and loud from there on, with the loop point past the step: the silence is
    // the head of the range, so it is heard on the way in and never again.
    constexpr int64_t stepFrame = 441;
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setStepAt(stepFrame);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, "step.wav");

    sampler.setSampleLoop(60, true);
    sampler.setSampleLoopStart(60, 0.02); // 882 frames in, well past the step
    sampler.processMidiNoteOn(60, 127);

    const auto sampleRate = static_cast<uint32_t>(Constants::defaultSampleRate());
    const auto first = render(sampler, sampleRate);
    QVERIFY2(std::abs(first[0]) == 0.0, "the head of the range was not played on the way in");

    // Everything from here on comes from inside the loop, which holds nothing but the loud part.
    const auto second = render(sampler, sampleRate);
    double quietest = std::numeric_limits<double>::max();
    for (size_t i = 0; i < second.size(); i += 2) {
        quietest = std::min(quietest, std::abs(second[i]));
    }
    QVERIFY2(quietest > 0.0, "the loop wrapped past the loop point and played the head again");
}

void SamplerTest::test_loop_noteOff_shouldEndTheVoiceThroughTheRelease()
{
    // A looping voice never runs off its range, so the amp envelope is the only thing left that can
    // end it. If that ever stops holding, a looping pad pins a voice for the rest of the song.
    const auto sampler = makeMonoSampler();
    sampler->setSampleEndOffset(60, 0.9);
    sampler->setSampleLoop(60, true);
    sampler->processMidiNoteOn(60, 127);

    render(*sampler, 8000);
    QVERIFY(!sampler->isFinished(60));

    sampler->processMidiNoteOff(60);
    render(*sampler, 1024); // The default release is a few milliseconds

    QVERIFY(sampler->isFinished(60));
}

void SamplerTest::test_chokeGroup_shouldSilenceOtherPadsInTheSameGroup()
{
    const auto sampler = makeMonoSampler();
    sampler->loadSample(62, "other.wav");
    sampler->setSampleChokeGroup(60, 1);
    sampler->setSampleChokeGroup(62, 1);
    QCOMPARE(sampler->sampleChokeGroup(60), 1);

    sampler->processMidiNoteOn(60, 127);
    render(*sampler, 256);
    QVERIFY(!sampler->isFinished(60));

    sampler->processMidiNoteOn(62, 127);
    render(*sampler, 1024); // Long enough for the choke fade to run out

    QVERIFY2(sampler->isFinished(60), "the open pad was not choked");
    QVERIFY2(!sampler->isFinished(62), "the pad doing the choking stopped too");
}

void SamplerTest::test_chokeGroup_zero_shouldChokeNothing()
{
    const auto sampler = makeMonoSampler();
    sampler->loadSample(62, "other.wav");
    QCOMPARE(sampler->sampleChokeGroup(60), 0);

    sampler->processMidiNoteOn(60, 127);
    sampler->processMidiNoteOn(62, 127);
    render(*sampler, 1024);

    QVERIFY(!sampler->isFinished(60));
    QVERIFY(!sampler->isFinished(62));
}

void SamplerTest::test_chokeGroup_differentGroups_shouldNotInterfere()
{
    const auto sampler = makeMonoSampler();
    sampler->loadSample(62, "other.wav");
    sampler->setSampleChokeGroup(60, 1);
    sampler->setSampleChokeGroup(62, 2);

    sampler->processMidiNoteOn(60, 127);
    sampler->processMidiNoteOn(62, 127);
    render(*sampler, 1024);

    QVERIFY(!sampler->isFinished(60));
    QVERIFY(!sampler->isFinished(62));
}

void SamplerTest::test_chokeGroup_shouldNotChokeTheTriggeringPad()
{
    // One sample covers a whole octave in chromatic mode. Letting a pad choke itself would quietly
    // make any grouped pad monophonic across its own range.
    const auto sampler = makeMonoSampler();
    sampler->setChromaticMode(true);
    sampler->clearSample(60);
    sampler->loadSample(0, "root.wav");
    sampler->setSampleChokeGroup(0, 1);

    sampler->processMidiNoteOn(3, 127);
    const auto one = render(*sampler, 256);
    sampler->processMidiNoteOn(7, 127);
    const auto both = render(*sampler, 1024);

    // Both notes read the same pad, so isFinished() cannot tell them apart. The pad is a constant,
    // though, so two voices sounding is twice the level of one, and a pad that choked itself would
    // be back down at a single voice by the end of the block.
    QVERIFY(std::abs(one.back()) > 0.0);
    QVERIFY2(std::abs(both.back()) > std::abs(one.back()) * 1.5, "the pad choked its own earlier note");
}

void SamplerTest::test_copySample_shouldCopyLoopAndChokeGroup()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSampleLoop(60, true);
    sampler.setSampleLoopStart(60, 0.005);
    sampler.setSampleChokeGroup(60, 3);

    sampler.copySample(60, 62);

    QCOMPARE(sampler.sampleLoop(62), true);
    QVERIFY(std::abs(sampler.sampleLoopStart(62) - 0.005) < 0.001);
    QCOMPARE(sampler.sampleChokeGroup(62), 3);
}

void SamplerTest::test_copySample_shouldCopyTuningTrimAndEnvelope()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(60, "test.wav");
    sampler.setSampleTune(60, 0.75f);
    sampler.setSampleDetune(60, 0.25f);
    sampler.setSampleAttack(60, 0.2f);
    sampler.setSampleDecay(60, 0.3f);
    sampler.setSampleSustain(60, 0.4f);
    sampler.setSampleRelease(60, 0.6f);
    sampler.setSampleCurve(60, 0.8f);
    sampler.setSampleReverse(60, true);
    sampler.setSampleEndOffset(60, 0.01);

    sampler.copySample(60, 62);

    QCOMPARE(SamplerDevice::tuneSemitones(sampler.sampleTune(62)), SamplerDevice::tuneSemitones(sampler.sampleTune(60)));
    QCOMPARE(sampler.sampleDetune(62), sampler.sampleDetune(60));
    QCOMPARE(sampler.sampleAttack(62), sampler.sampleAttack(60));
    QCOMPARE(sampler.sampleDecay(62), sampler.sampleDecay(60));
    QCOMPARE(sampler.sampleSustain(62), sampler.sampleSustain(60));
    QCOMPARE(sampler.sampleRelease(62), sampler.sampleRelease(60));
    QCOMPARE(sampler.sampleCurve(62), sampler.sampleCurve(60));
    QCOMPARE(sampler.sampleReverse(62), true);
    QVERIFY(std::abs(sampler.sampleEndOffset(62) - sampler.sampleEndOffset(60)) < 1e-6);
}

void SamplerTest::test_reset_shouldResetParametersAndPads()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    sampler.loadSample(36, "test1.wav");
    sampler.loadSample(48, "test2.wav");
    sampler.setVolume(0.1f);
    sampler.setPan(0.1f);
    sampler.setChannelMode(true);

    sampler.reset();

    QCOMPARE(sampler.channelMode(), false);
    QCOMPARE(sampler.volume(), Constants::faderUnityPosition());
    QCOMPARE(sampler.pan(), 0.5f);
    for (uint8_t note = 36; note < 36 + 16; note++) {
        QVERIFY(!sampler.sample(note));
    }
}

void SamplerTest::test_processAudio_shouldProduceOutput()
{
    auto mockReader = std::make_unique<MockAudioFileReader>();
    mockReader->setForceChannels(1);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(mockReader) };
    sampler.loadSample(60, "test.wav");
    sampler.processMidiNoteOn(60, 127);
    std::vector<double> buffer(4, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), 2, static_cast<uint32_t>(Constants::defaultSampleRate()) };
    sampler.processAudio(context);
    // Constant-power center pan: mono sample 1.0 → cos(π/4) on both channels
    const double expected = std::cos(std::numbers::pi * 0.25);
    QVERIFY(std::abs(buffer[0] - expected) < 1e-10);
    QVERIFY(std::abs(buffer[1] - expected) < 1e-10);
}

void SamplerTest::test_serialization_shouldSaveAndLoadGain()
{
    QByteArray data;
    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        sampler.setGain(0.8f);
        sampler.setVolume(0.4f);
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }

    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        NahdXmlReader reader { data };
        while (!reader.atEnd() && !reader.isStartElement()) {
            reader.readNext();
        }
        sampler.deserializeFromXml(reader);
        QCOMPARE(sampler.gain(), 0.8f);
        QCOMPARE(sampler.volume(), 0.4f);
    }
}

void SamplerTest::test_midiCcResetGlobalPanAndVolume_shouldRestoreManualValues()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };

    // 1. Initial manual state
    sampler.setVolume(0.8f);
    sampler.setPan(0.2f);
    sampler.setGain(0.6f);

    // 2. Change via MIDI CC
    sampler.processMidiCc(7, 127, 0); // Volume to unity
    sampler.processMidiCc(10, 127, 0); // Pan to 1.0
    QCOMPARE(sampler.volume(), Constants::faderUnityPosition());
    QCOMPARE(sampler.pan(), 1.0f);

    // 3. Reset All Controllers (CC 121)
    sampler.processMidiCc(121, 0, 0);

    // 4. Should restore to manual values
    QCOMPARE(sampler.volume(), 0.8f);
    QCOMPARE(sampler.pan(), 0.2f);
    QCOMPARE(sampler.gain(), 0.6f);
}

void SamplerTest::test_projectLoadMidiCcResetGlobal_shouldRestoreLoadedValues()
{
    QByteArray data;
    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        sampler.setVolume(0.4f);
        sampler.setPan(0.6f);
        sampler.setGain(0.7f);
        NahdXmlWriter writer { data };
        sampler.serializeToXml(writer);
    }

    {
        SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
        NahdXmlReader reader { data };
        while (!reader.atEnd() && !reader.isStartElement()) {
            reader.readNext();
        }
        sampler.deserializeFromXml(reader);

        QCOMPARE(sampler.volume(), 0.4f);
        QCOMPARE(sampler.pan(), 0.6f);
        QCOMPARE(sampler.gain(), 0.7f);

        // Change via MIDI CC
        sampler.processMidiCc(7, 127, 0);
        sampler.processMidiCc(10, 127, 0);
        QCOMPARE(sampler.volume(), Constants::faderUnityPosition());
        QCOMPARE(sampler.pan(), 1.0f);

        // Reset All Controllers
        sampler.processMidiCc(121, 0, 0);

        // Should return to LOADED values
        QCOMPARE(sampler.volume(), 0.4f);
        QCOMPARE(sampler.pan(), 0.6f);
        QCOMPARE(sampler.gain(), 0.7f);
    }
}

void SamplerTest::test_padMidiCc_shouldNotChangeAuthoredValue()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };
    const uint8_t note = SamplerDevice::padStartNote;
    sampler.loadSample(note, "test.wav");
    sampler.setSamplePan(note, 0.25f);

    // Pad 0 pan
    sampler.processMidiCc(SamplerDevice::padPanCcStart, 127, 0);
    QCOMPARE(sampler.samplePan(note), 1.0f);

    sampler.clearAutomation();

    QCOMPARE(sampler.samplePan(note), 0.25f);
}

void SamplerTest::test_loadSample_relativePath_shouldWorkWithProjectPath()
{
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::make_unique<MockAudioFileReader>() };

    const std::string projectPath { "/tmp/noteahead_test" };
    sampler.setProjectPath(projectPath);

    const std::string relativePath { "samples/kick.wav" };
    sampler.loadSample(60, relativePath);

    const auto expectedPath { QDir { QString::fromStdString(projectPath) }.absoluteFilePath(QString::fromStdString(relativePath)).toStdString() };
    QCOMPARE(sampler.absoluteFilePath(60), expectedPath);
}

void SamplerTest::test_processMidiNoteOn_retrigger_shouldFadeTheSoundingVoiceOut()
{
    // Retriggering a note used to drop the sounding voice where it stood, which steps the output from
    // whatever its waveform was to nothing: a click on every repeated note. The old voice has to keep
    // sounding into a fade instead.
    //
    // The pad is silence followed by a constant, so a voice that has just started is silent and one
    // that has played past the step is not. Everything heard right after the retrigger is therefore
    // the old voice fading out, and used to be nothing at all.
    const int64_t stepFrame = 4800;
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    reader->setStepAt(stepFrame);
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, "step.wav");

    sampler.processMidiNoteOn(60, 127);
    const auto sounding = render(sampler, static_cast<uint32_t>(stepFrame) + 512);
    QVERIFY(std::abs(sounding.back()) > 0.0);

    sampler.processMidiNoteOn(60, 127);
    const auto fading = render(sampler, 32);
    QVERIFY(std::abs(fading.front()) > 0.0);
    QVERIFY(std::abs(fading.back()) < std::abs(fading.front()));

    // And the fade ends: the new voice is still in the pad's silence, so once the old one is gone
    // there is nothing left to hear.
    const auto faded = render(sampler, 1024);
    QVERIFY(qFuzzyIsNull(faded.back()));
}

void SamplerTest::test_processMidiNoteOn_retrigger_fullVoicePool_shouldStillSound()
{
    // Fading the old voice instead of dropping it means the slot is not free again until the fade
    // ends, so on a full pool the retrigger found nowhere to go and the hit fell silent -- the note
    // it was replacing having been sent into the fade already. A fast fill has to keep every hit, so
    // a voice on its way out is taken back rather than waited for.
    //
    // One chromatic pad covers every note, so the pool can be filled with notes that are all still
    // sounding, and the pad being a constant makes the output count them.
    auto reader = std::make_unique<MockAudioFileReader>();
    reader->setForceChannels(1);
    reader->setFrames(static_cast<int64_t>(Constants::defaultSampleRate()));
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.setChromaticMode(true);
    sampler.loadSample(0, "pad.wav");

    sampler.processMidiNoteOn(0, 127);
    const auto oneVoice = std::abs(render(sampler, 8).front());
    QVERIFY(oneVoice > 0.0);

    for (uint8_t note = 1; note < 32; note++) {
        sampler.processMidiNoteOn(note, 127);
        render(sampler, 4);
    }
    const auto full = std::abs(render(sampler, 4).front());
    QVERIFY2(full > oneVoice * 31.5, "the pool did not fill");

    sampler.processMidiNoteOn(5, 127);
    render(sampler, 2048); // Past the choke fade, so only what actually sounds is left

    QVERIFY2(std::abs(render(sampler, 4).front()) > oneVoice * 31.5, "the retriggered hit was dropped");
}

void SamplerTest::test_audibleLength_shouldFollowTheTrimsAndTheTuning()
{
    // Not the file's length: what is heard is the stretch the trims leave, read at whatever rate
    // the tuning asks for. A pad tuned an octave up plays its material twice as fast and so lasts
    // half as long, which is the figure the waveform view quotes a tempo against.
    auto reader = std::make_unique<MockAudioFileReader>();
    auto * mock = reader.get();
    mock->setFrames(static_cast<int64_t>(Constants::defaultSampleRate())); // One second
    SamplerDevice sampler { Constants::samplerDeviceName().toStdString(), std::move(reader) };
    sampler.loadSample(60, "one_second.wav");

    const auto whole = sampler.sampleAudibleLength(60);
    QVERIFY2(std::abs(whole - 1.0) < 0.02, qPrintable(QString::number(whole)));

    // Half a second trimmed off the tail.
    sampler.setSampleEndOffset(60, 0.5);
    const auto trimmed = sampler.sampleAudibleLength(60);
    QVERIFY2(std::abs(trimmed - 0.5) < 0.02, qPrintable(QString::number(trimmed)));

    // An octave up halves what is left of it again.
    sampler.setSampleEndOffset(60, 0.0);
    sampler.setSampleTune(60, 0.75f); // +12 semitones, so twice the rate
    const auto tunedUp = sampler.sampleAudibleLength(60);
    QVERIFY2(std::abs(tunedUp - 0.5) < 0.02, qPrintable(QString::number(tunedUp)));
}

void SamplerTest::test_attackSeconds_curve_shouldRiseFromZeroWithoutAStep()
{
    // The bottom is an instant start, and the first nudge of the knob is a hair longer, not 5 ms
    QCOMPARE(SamplerDevice::attackSeconds(0.0f), 0.0);
    QCOMPARE(SamplerDevice::holdSeconds(0.0f), 0.0);
    QVERIFY(SamplerDevice::attackSeconds(0.001f) < 0.0001);
    QVERIFY(SamplerDevice::holdSeconds(0.001f) < 0.0001);
    QVERIFY(std::abs(SamplerDevice::attackSeconds(1.0f) - 10.0) < 1.0e-6);
    double previous = 0.0;
    for (int i = 1; i <= 1000; i++) {
        const double seconds = SamplerDevice::attackSeconds(static_cast<float>(i) / 1000.0f);
        QVERIFY(seconds > previous);
        // Never more than a few percent of the way at once: no step anywhere on the travel
        QVERIFY2(seconds - previous < 0.01 + 0.01 * seconds, qPrintable(QString::number(i)));
        previous = seconds;
    }
}

void SamplerTest::test_envelopePositionFromLegacy_shouldKeepTheTime()
{
    // The old curve: nothing at zero, exponential over 5 ms to 10 s above it
    QCOMPARE(SamplerDevice::envelopePositionFromLegacy(0.0f), 0.0f);
    for (const float legacy : { 0.0001f, 0.01f, 0.2f, 0.45f, 0.8f, 1.0f }) {
        const double oldSeconds = 0.005 * std::pow(2000.0, static_cast<double>(legacy));
        const double newSeconds = SamplerDevice::attackSeconds(SamplerDevice::envelopePositionFromLegacy(legacy));
        QVERIFY2(std::abs(newSeconds / oldSeconds - 1.0) < 1.0e-5, qPrintable(QString { "%1: %2 s was %3 s" }.arg(legacy).arg(newSeconds).arg(oldSeconds)));
    }
}

void SamplerTest::test_automatableParameters_loadedPad_shouldBeListedUnderItsKey()
{
    // A pad's own parameters, keyed by the pad, in the units of its knobs; an empty pad lists none
    auto sampler = makeMonoSampler();
    const auto list = sampler->automatableParameters();
    const auto cutoffKey = SamplerDevice::padAutomationKey(60, Constants::NahdXml::xmlKeyCutoff().toStdString());
    const auto cutoff = std::ranges::find_if(list, [&](auto && entry) { return entry.key == cutoffKey; });
    QVERIFY(cutoff != list.end());
    QCOMPARE(cutoff->groupNote, std::optional<uint8_t> { 60 });
    QCOMPARE(cutoff->groupName, std::string { "test.wav" });
    QVERIFY(cutoff->parameter.display().has_value());
    QCOMPARE(cutoff->parameter.display()->unit, std::string { "Hz" });
    for (auto && key : { Constants::NahdXml::xmlKeyPan(), Constants::NahdXml::xmlKeyFader(), Constants::NahdXml::xmlKeyHpfCutoff(), Constants::NahdXml::xmlKeyTune(), Constants::NahdXml::xmlKeyDetune(), Constants::NahdXml::xmlKeyAttackTime(), Constants::NahdXml::xmlKeyHoldTime(), Constants::NahdXml::xmlKeyDecay(), Constants::NahdXml::xmlKeySustain(), Constants::NahdXml::xmlKeyReleaseTime() }) {
        const auto padKey = SamplerDevice::padAutomationKey(60, key.toStdString());
        QVERIFY2(std::ranges::any_of(list, [&](auto && entry) { return entry.key == padKey; }), qPrintable(key));
    }
    // Pad 60's, and the device's own channel strip, which belongs to no pad
    QVERIFY(std::ranges::all_of(list, [](auto && entry) {
        const bool channelStrip = entry.key == Constants::NahdXml::xmlKeyFader().toStdString() || entry.key == Constants::NahdXml::xmlKeyGain().toStdString() || entry.key == Constants::NahdXml::xmlKeyPan().toStdString() || entry.key == Constants::NahdXml::xmlKeyStereoWidth().toStdString();
        return entry.groupNote == std::optional<uint8_t> { 60 } || (!entry.groupNote && channelStrip);
    }));
}

void SamplerTest::test_noteSoundName_shouldNameTheLoadedFileOnly()
{
    // The file on the pad, without its extension; an empty pad has nothing to name
    const auto sampler = makeMonoSampler();
    QCOMPARE(sampler->noteSoundName(60), std::optional<std::string> { "test" });
    QVERIFY(!sampler->noteSoundName(61).has_value());
}

void SamplerTest::test_applyParameterModulation_pad_shouldModulateThePadAndClearBack()
{
    // A pad's key reaches the pad, as an automation's does, and its knob stays where it was set
    auto sampler = makeMonoSampler();
    sampler->setSampleCutoff(60, 0.8f);
    const auto key = SamplerDevice::padAutomationKey(60, Constants::NahdXml::xmlKeyCutoff().toStdString());
    const auto padParameter = [&] {
        const auto parameters = sampler->automatableParameters();
        return std::ranges::find_if(parameters, [&key](auto && candidate) { return candidate.key == key; })->parameter;
    };

    // Half way from the knob towards the bottom, where a cutoff rests
    QVERIFY(sampler->applyParameterModulation(key, ModulationSourceId {}, ParameterModulation::Mode::Unipolar, 1.0, 0.5));
    QVERIFY(std::abs(padParameter().value() - 0.4f) < 1.0e-6f);
    QCOMPARE(padParameter().shownValue(), 0.8f);
    // An empty pad has nothing to modulate
    QVERIFY(!sampler->applyParameterModulation(SamplerDevice::padAutomationKey(61, Constants::NahdXml::xmlKeyCutoff().toStdString()), ModulationSourceId {}, ParameterModulation::Mode::Unipolar, 1.0, 1.0));

    sampler->clearParameterModulation(key, ModulationSourceId {});
    QCOMPARE(padParameter().value(), 0.8f);
}

void SamplerTest::test_applyParameterAutomation_pad_shouldDriveThePadAndClearBack()
{
    auto sampler = makeMonoSampler();
    sampler->setSampleCutoff(60, 0.8f);
    const auto key = SamplerDevice::padAutomationKey(60, Constants::NahdXml::xmlKeyCutoff().toStdString());

    QVERIFY(sampler->applyParameterAutomation(key, ParameterAutomation::Mode::Absolute, 0.25));
    QCOMPARE(sampler->sampleCutoff(60), 0.25f);

    // Automation never authors the value: clearing it puts the knob back where the user left it
    sampler->clearParameterAutomation();
    QCOMPARE(sampler->sampleCutoff(60), 0.8f);
}

void SamplerTest::test_applyParameterAutomation_padRelative_shouldScaleTheKnob()
{
    // Relative scales from the control's rest towards the knob: half way to a knob at 0.8 from the bottom
    auto sampler = makeMonoSampler();
    sampler->setSampleCutoff(60, 0.8f);
    const auto key = SamplerDevice::padAutomationKey(60, Constants::NahdXml::xmlKeyCutoff().toStdString());
    QVERIFY(sampler->applyParameterAutomation(key, ParameterAutomation::Mode::Relative, 0.5));
    // What the pad plays...
    const auto parameters = sampler->automatableParameters();
    const auto entry = std::ranges::find_if(parameters, [&key](auto && candidate) { return candidate.key == key; });
    QVERIFY(entry != parameters.end());
    QVERIFY(std::abs(entry->parameter.value() - 0.4f) < 1.0e-6f);
    // ...and what its knob shows, which a relative automation leaves alone
    QVERIFY(std::abs(sampler->sampleCutoff(60) - 0.8f) < 1.0e-6f);
}

void SamplerTest::test_applyParameterAutomation_padMissing_shouldBeRefused()
{
    auto sampler = makeMonoSampler();
    // A pad with nothing loaded, a parameter the pad does not have, and a key that names no pad
    QVERIFY(!sampler->applyParameterAutomation(SamplerDevice::padAutomationKey(61, Constants::NahdXml::xmlKeyCutoff().toStdString()), ParameterAutomation::Mode::Absolute, 0.5));
    QVERIFY(!sampler->applyParameterAutomation(SamplerDevice::padAutomationKey(60, "noSuchParameter"), ParameterAutomation::Mode::Absolute, 0.5));
    QVERIFY(!sampler->applyParameterAutomation("pad/cutoff", ParameterAutomation::Mode::Absolute, 0.5));
    QVERIFY(!sampler->applyParameterAutomation("pad999/cutoff", ParameterAutomation::Mode::Absolute, 0.5));
}

void SamplerTest::test_parsePadAutomationKey_shouldRoundTrip()
{
    const auto parsed = SamplerDevice::parsePadAutomationKey(SamplerDevice::padAutomationKey(36, "cutoff"));
    QVERIFY(parsed.has_value());
    QCOMPARE(parsed->first, uint8_t { 36 });
    QCOMPARE(parsed->second, std::string { "cutoff" });
    QVERIFY(!SamplerDevice::parsePadAutomationKey("cutoff").has_value());
    QVERIFY(!SamplerDevice::parsePadAutomationKey("pad36cutoff").has_value());
    QVERIFY(!SamplerDevice::parsePadAutomationKey("padx/cutoff").has_value());
}

void SamplerTest::test_applyParameterAutomation_padCutoff_shouldReachASoundingNote()
{
    // A note already playing follows the pad's filter as the automation moves it
    auto sampler = makeMonoSampler();
    sampler->processMidiNoteOn(60, 127);
    const auto rms = [](const std::vector<double> & buffer) {
        double power = 0.0;
        for (const double sample : buffer) {
            power += sample * sample;
        }
        return std::sqrt(power / static_cast<double>(buffer.size()));
    };
    const double open = rms(render(*sampler, 2048));
    QVERIFY(open > 0.0);
    QVERIFY(sampler->applyParameterAutomation(SamplerDevice::padAutomationKey(60, Constants::NahdXml::xmlKeyCutoff().toStdString()), ParameterAutomation::Mode::Absolute, 0.0));
    render(*sampler, 2048);
    const double closed = rms(render(*sampler, 2048));
    QVERIFY2(closed < open * 0.1, qPrintable(QString { "%1 -> %2" }.arg(open).arg(closed)));
}

void SamplerTest::test_modulationWheel_pads_shouldOpenTheFilterUnderTheKnob()
{
    const auto sampler = makeMonoSampler();
    sampler->setSampleCutoff(60, 0.3f);
    const auto cutoff = [&sampler] { return sampler->sample(60)->parameter(Constants::NahdXml::xmlKeyCutoff().toStdString())->get().value(); };

    sampler->processMidiCc(static_cast<uint8_t>(MidiCcMapping::Controller::ModulationWheelMSB), 127, 0);
    QVERIFY(std::abs(cutoff() - 1.0f) < 1.0e-5f);
    // The knob stays where it was set
    QVERIFY(std::abs(sampler->sampleCutoff(60) - 0.3f) < 1.0e-5f);

    sampler->processMidiCc(static_cast<uint8_t>(MidiCcMapping::Controller::ResetAllControllers), 127, 0);
    QVERIFY(std::abs(cutoff() - 0.3f) < 1.0e-5f);
}

void SamplerTest::test_padDynamicEq_externalSidechainAndSpectrum_shouldWork()
{
    namespace C = Constants::NahdXml;

    auto sampler = makeMonoSampler();
    const auto dynEq { std::make_shared<DynamicEq>() };
    const auto setParam = [&dynEq](const QString & key, float value) {
        if (const auto p { dynEq->parameter(key.toStdString()) }; p) {
            p->get().update(value);
        }
    };
    setParam(C::xmlKeyFilterType(), static_cast<float>(DynamicEq::BandType::Bell));
    setParam(C::xmlKeyFrequency(), DynamicEq::frequencyPosition(2000.0));
    setParam(C::xmlKeyRange(), static_cast<float>((-12.0 / DynamicEq::MaxRangeDb + 1.0) * 0.5));
    setParam(C::xmlKeyThreshold(), (-30.0f + 60.0f) / 60.0f);
    setParam(C::xmlKeyRatio(), (10.0f - 1.0f) / 19.0f);
    setParam(C::xmlKeyAttack(), 0.0f);
    setParam(C::xmlKeyRelease(), 0.25f);
    setParam(C::xmlKeyDetectorSource(), 1.0f); // External
    setParam(C::xmlKeyDetectorFilter(), 1.0f); // Wide
    setParam(C::xmlKeySideChainSourceDevice(), 0.0f);
    dynEq->sync();

    sampler->sampleEffectRack(60).setEffect(0, dynEq);
    const auto deps { sampler->sidechainDependencies() };
    QVERIFY(std::ranges::find(deps, size_t { 0 }) != deps.end());

    dynEq->spectrumTaps().setEnabled(true, true);
    QVERIFY(!sampler->insertEffectsSettled());

    constexpr uint32_t Sr { 48000 };
    constexpr uint32_t BlockFrames { 512 };
    std::vector<double> mixBuffer(BlockFrames * 2, 0.0);
    std::vector<double> scBuffer(BlockFrames * 2, 0.0);
    std::array<std::span<const double>, 1> deviceOutputs { std::span<const double> { scBuffer.data(), scBuffer.size() } };

    // Sounding pad with silent external sidechain must not self-trigger
    sampler->processMidiNoteOn(60, 127);
    for (int block { 0 }; block < 4; block++) {
        std::fill(mixBuffer.begin(), mixBuffer.end(), 0.0);
        AudioContext ctx { std::span<double> { mixBuffer.data(), mixBuffer.size() }, BlockFrames, Sr, 120.0, deviceOutputs, 1, false, static_cast<uint64_t>(block) * BlockFrames };
        sampler->processAudio(ctx);
    }
    QVERIFY(dynEq->currentGainDb() > -0.1f);
    sampler->resetAudio();

    // Silent pad must still run its rack when external sidechain arrives
    for (uint32_t i { 0 }; i < BlockFrames; i++) {
        const double s { 0.5 * std::sin(2.0 * std::numbers::pi * 100.0 * static_cast<double>(i) / static_cast<double>(Sr)) };
        scBuffer[i * 2] = s;
        scBuffer[i * 2 + 1] = s;
    }
    for (int block { 0 }; block < 8; block++) {
        std::fill(mixBuffer.begin(), mixBuffer.end(), 0.0);
        AudioContext ctx { std::span<double> { mixBuffer.data(), mixBuffer.size() }, BlockFrames, Sr, 120.0, deviceOutputs, 1, false, static_cast<uint64_t>(block) * BlockFrames };
        sampler->processAudio(ctx);
    }
    QVERIFY(dynEq->currentGainDb() < -3.0f);
    const auto * postCore { dynEq->spectrumTaps().core(SpectrumTaps::Tap::Post) };
    QVERIFY(postCore != nullptr);
    QVERIFY(std::ranges::any_of(postCore->bandMagnitudesDb(), [](float db) { return db > -90.0f; }));

    // Silent sidechain must release back to 0 dB even with sounding pad
    dynEq->spectrumTaps().setEnabled(false, false);
    std::fill(scBuffer.begin(), scBuffer.end(), 0.0);
    for (int block { 0 }; block < 40; block++) {
        std::fill(mixBuffer.begin(), mixBuffer.end(), 0.0);
        AudioContext ctx { std::span<double> { mixBuffer.data(), mixBuffer.size() }, BlockFrames, Sr, 120.0, deviceOutputs, 1, false, 0 };
        sampler->processAudio(ctx);
    }
    QVERIFY(dynEq->currentGainDb() > -0.1f);
    QVERIFY(sampler->insertEffectsSettled());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(sampler_test, noteahead::SamplerTest)
