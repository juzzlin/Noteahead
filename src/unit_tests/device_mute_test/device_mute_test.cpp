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

#include "device_mute_test.hpp"

#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/xml/nahd_xml_reader.hpp"
#include "../../infra/xml/nahd_xml_writer.hpp"
#include "../../plugins/devices/sub_mixer/sub_mixer_device.hpp"
#include "../../plugins/effects/auto_ducker/auto_ducker.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace noteahead {

namespace {

constexpr uint32_t SampleRate { 48000 };
//! Longer than the ramp, so the first muted block ends silent
constexpr uint32_t FrameCount { 512 };

//! DC at full scale on both channels while it plays, which makes any gain on the way out read
//! directly off a sample.
class DcDevice : public Device
{
public:
    explicit DcDevice(const std::string & name)
      : m_name { name }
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
        return "DcDevice";
    }

    std::string typeId() const override
    {
        return "dc-device";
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
        if (!m_playing) {
            return;
        }
        for (uint32_t i = 0; i < context.frameCount * 2; i++) {
            context.buffer[i] = 1.0;
        }
    }

    bool hasActiveAudio() const override
    {
        return m_playing;
    }

    void setPlaying(bool playing)
    {
        m_playing = playing;
    }

private:
    std::string m_name;
    bool m_playing { true };
};

//! Returns the send bus as it is. A bus returns only what its effect adds, so it needs a Mix for
//! its wet signal to count.
class PassEffect : public Effect
{
public:
    PassEffect()
    {
        addMixParameter(1.0f);
    }

    std::string type() const override
    {
        return "TestPass";
    }

    std::string typeId() const override
    {
        return "test-pass";
    }

    void processSample(double &, double &) override
    {
    }
};

std::vector<double> renderBlock(AudioEngine & engine)
{
    std::vector<double> buffer(static_cast<size_t>(FrameCount) * 2, 0.0);
    AudioContext context { std::span(buffer.data(), buffer.size()), FrameCount, SampleRate };
    engine.process(context);
    return buffer;
}

double peakOf(const std::vector<double> & samples)
{
    return std::ranges::max(samples, {}, [](double sample) { return std::abs(sample); });
}

double largestStep(const std::vector<double> & interleaved)
{
    double step = 0.0;
    for (size_t i = 2; i < interleaved.size(); i += 2) {
        step = std::max(step, std::abs(interleaved[i] - interleaved[i - 2]));
    }
    return step;
}

void setParameter(const std::shared_ptr<Effect> & effect, const QString & key, float value)
{
    if (const auto p = effect->parameter(key.toStdString()); p) {
        p->get().setValue(value);
        effect->sync();
    }
}

std::shared_ptr<AutoDucker> hardDucker()
{
    auto ducker = std::make_shared<AutoDucker>();
    setParameter(ducker, Constants::NahdXml::xmlKeyThreshold(), 0.66667f); // -20 dB
    setParameter(ducker, Constants::NahdXml::xmlKeyKnee(), 0.0f);
    setParameter(ducker, Constants::NahdXml::xmlKeyAttack(), 0.0f); // 0.1 ms
    setParameter(ducker, Constants::NahdXml::xmlKeyRelease(), 0.0f); // 1 ms
    setParameter(ducker, Constants::NahdXml::xmlKeyAmount(), 0.25f); // -12 dB
    return ducker;
}

QString serialized(const Device & device)
{
    QString xml;
    {
        NahdXmlWriter writer { xml };
        device.serializeToXml(writer);
    }
    return xml;
}

} // namespace

void DeviceMuteTest::test_mute_master_shouldRampToSilence()
{
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    engine.setDevice(0, device);
    QVERIFY(peakOf(renderBlock(engine)) > 0.5);

    device->setMuted(true);
    const auto ramp = renderBlock(engine);
    QVERIFY(ramp.front() > 0.9);
    QCOMPARE(ramp.back(), 0.0);
    QVERIFY(largestStep(ramp) < 1.5 / (Device::MuteRampSeconds * SampleRate));

    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
}

void DeviceMuteTest::test_mute_unmute_shouldRampBackWithoutAStep()
{
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    device->setMuted(true);
    engine.setDevice(0, device);
    device->resetAudio();
    QCOMPARE(peakOf(renderBlock(engine)), 0.0);

    device->setMuted(false);
    const auto ramp = renderBlock(engine);
    QVERIFY(ramp.front() < 0.1);
    QVERIFY(std::abs(ramp.back() - device->faderGain()) < 1.0e-12);
    QVERIFY(largestStep(ramp) < 1.5 / (Device::MuteRampSeconds * SampleRate));
}

void DeviceMuteTest::test_mute_whileIdle_shouldFinishRampingBeforeTheNextNote()
{
    // The engine skips a silent device, and a ramp that waited for it would fade the attack of the
    // next note in rather than switch during the silence
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    device->setMuted(true);
    engine.setDevice(0, device);
    device->resetAudio();
    device->setPlaying(false);
    renderBlock(engine);

    device->setMuted(false);
    renderBlock(engine);

    device->setPlaying(true);
    const auto attack = renderBlock(engine);
    QVERIFY(std::abs(attack.front() - device->faderGain()) < 1.0e-12);
}

void DeviceMuteTest::test_mute_sends_shouldSilenceTheSendBus()
{
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    device->setReverbSend(0, 1.0f);
    engine.setDevice(0, device);
    engine.sendEffectRack().setEffect(0, std::make_shared<PassEffect>());
    // The direct path and the bus both: more than the device on its own
    QVERIFY(renderBlock(engine).back() > 1.5);

    device->setMuted(true);
    renderBlock(engine);
    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
}

void DeviceMuteTest::test_mute_sendsPreFader_shouldSilenceTheSendBus()
{
    // A pre-fader send is copied off before the fader, so it is a buffer of its own to mute
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    device->setSendTap(Device::SendTap::PreFader);
    device->setReverbSend(0, 1.0f);
    engine.setDevice(0, device);
    engine.sendEffectRack().setEffect(0, std::make_shared<PassEffect>());
    QVERIFY(renderBlock(engine).back() > 1.5);

    device->setMuted(true);
    renderBlock(engine);
    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
}

void DeviceMuteTest::test_mute_sideChain_shouldStopKeying()
{
    // Muted means gone: a side chain keyed from the device stops hearing it too
    AudioEngine engine;
    const auto kick = std::make_shared<DcDevice>("Kick");
    engine.setDevice(0, kick);
    engine.setDevice(1, std::make_shared<DcDevice>("Bass"));
    const auto ducker = hardDucker();
    setParameter(ducker, Constants::NahdXml::xmlKeySideChainSourceDevice(), 0.0f);
    engine.insertEffectRack().setEffect(0, ducker);

    renderBlock(engine);
    QVERIFY2(ducker->gainDb() < -6.0f, qPrintable(QString { "an unmuted key did not duck: %1 dB" }.arg(static_cast<double>(ducker->gainDb()))));

    kick->setMuted(true);
    for (int i = 0; i < 4; i++) {
        renderBlock(engine);
    }
    QVERIFY2(ducker->gainDb() > -0.5f, qPrintable(QString { "a muted key still ducked: %1 dB" }.arg(static_cast<double>(ducker->gainDb()))));
}

void DeviceMuteTest::test_mute_subMixerMember_shouldLeaveTheGroup()
{
    AudioEngine engine;
    const auto member = std::make_shared<DcDevice>("Member");
    engine.setDevice(0, member);
    const auto subMixer = std::make_shared<SubMixerDevice>("Sub");
    subMixer->setMembers({ 0 });
    engine.setDevice(1, subMixer);
    QVERIFY(peakOf(renderBlock(engine)) > 0.5);

    member->setMuted(true);
    renderBlock(engine);
    QCOMPARE(peakOf(renderBlock(engine)), 0.0);

    // And muting the Sub Mixer silences the whole group
    member->setMuted(false);
    subMixer->setMuted(true);
    renderBlock(engine);
    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
}

void DeviceMuteTest::test_mute_outputMeter_shouldStillRead()
{
    // A muted strip shows what the device would contribute, which is the point of looking at it
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    device->setMuted(true);
    device->outputMeter().setActive(true);
    engine.setDevice(0, device);
    device->resetAudio();

    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
    QVERIFY(device->outputMeter().peakDb() > -1.0f);
}

void DeviceMuteTest::test_muteBypassed_shouldBeHeard()
{
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    device->setMuted(true);
    device->setMuteBypassed(true);
    engine.setDevice(0, device);
    device->resetAudio();
    QVERIFY(std::abs(renderBlock(engine).front() - device->faderGain()) < 1.0e-12);

    // And the device itself still says muted, which is what gets saved
    QVERIFY(device->muted());
    device->setMuteBypassed(false);
    renderBlock(engine);
    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
}

void DeviceMuteTest::test_resetAudio_muted_shouldStartSilent()
{
    // A render resets before its first block, and must not fade the song's opening out
    AudioEngine engine;
    const auto device = std::make_shared<DcDevice>("Dc");
    engine.setDevice(0, device);
    renderBlock(engine);

    device->setMuted(true);
    device->resetAudio();
    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
}

void DeviceMuteTest::test_setMuted_shouldSignalOnlyOnChange()
{
    DcDevice device { "Dc" };
    QSignalSpy spy { &device, &Device::dataChanged };
    device.setMuted(true);
    device.setMuted(true);
    device.setMuted(false);
    QCOMPARE(spy.count(), 2);

    // Bypassing is not part of the project, so it announces nothing
    device.setMuteBypassed(true);
    QCOMPARE(spy.count(), 2);
}

void DeviceMuteTest::test_serializeToXml_shouldKeepTheMuteAndOmitUnmuted()
{
    const auto readBack = [](const QString & xml, bool startingFrom) {
        NahdXmlReader reader { xml };
        while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
        }
        SubMixerDevice device { "In" };
        device.setMuted(startingFrom);
        device.deserializeFromXml(reader);
        return device.muted();
    };

    SubMixerDevice muted { "Out" };
    muted.setMuted(true);
    const auto mutedXml = serialized(muted);
    QVERIFY(mutedXml.contains("muted=\"true\""));
    QVERIFY(readBack(mutedXml, false));

    // Left out unmuted, so a project that never mutes is written exactly as before, and a device
    // read without it is unmuted whatever it was before
    const SubMixerDevice unmuted { "Out" };
    const auto unmutedXml = serialized(unmuted);
    QVERIFY(!unmutedXml.contains("muted="));
    QVERIFY(!readBack(unmutedXml, true));

    // Not a parameter, so a preset saved from a muted device cannot mute the next one
    QVERIFY(!muted.parameter(Constants::NahdXml::xmlKeyMuted().toStdString()));
}

void DeviceMuteTest::test_adoptChannelStripFrom_shouldTakeTheMute()
{
    // Swapping the instrument in a slot keeps the strip around it, the mute included
    DcDevice old { "Old" };
    old.setMuted(true);
    DcDevice replacement { "New" };
    replacement.adoptChannelStripFrom(old);
    QVERIFY(replacement.muted());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(device_mute_test, noteahead::DeviceMuteTest)
