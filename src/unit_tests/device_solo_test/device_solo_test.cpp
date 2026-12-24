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

#include "device_solo_test.hpp"

#include "../../application/service/device_service.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../domain/devices/device.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/data_service.hpp"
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
constexpr uint32_t FrameCount { 512 };

class ConstDevice : public Device
{
public:
    explicit ConstDevice(std::string name, double amplitude = 1.0, bool audio = true)
      : m_name { std::move(name) }
      , m_amplitude { amplitude }
      , m_audio { audio }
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
        return "ConstDevice";
    }

    std::string typeId() const override
    {
        return "const-device";
    }

    bool producesAudio() const override
    {
        return m_audio;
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
        if (!m_audio) {
            return;
        }
        for (uint32_t i { 0 }; i < context.frameCount * 2; i++) {
            context.buffer[i] = m_amplitude;
        }
    }

    bool hasActiveAudio() const override
    {
        return true;
    }

private:
    std::string m_name;
    double m_amplitude { 1.0 };
    bool m_audio { true };
};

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
    double step { 0.0 };
    for (size_t i { 2 }; i < interleaved.size(); i += 2) {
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
    auto ducker { std::make_shared<AutoDucker>() };
    setParameter(ducker, Constants::NahdXml::xmlKeyThreshold(), 0.66667f);
    setParameter(ducker, Constants::NahdXml::xmlKeyKnee(), 0.0f);
    setParameter(ducker, Constants::NahdXml::xmlKeyAttack(), 0.0f);
    setParameter(ducker, Constants::NahdXml::xmlKeyRelease(), 0.0f);
    setParameter(ducker, Constants::NahdXml::xmlKeyAmount(), 0.25f);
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

void DeviceSoloTest::test_solo_singleDevice_shouldSilenceOthersWithRamp()
{
    AudioEngine engine;
    const auto a = std::make_shared<ConstDevice>("A", 0.25);
    const auto b = std::make_shared<ConstDevice>("B", 0.50);
    engine.setDevice(0, a);
    engine.setDevice(1, b);
    QVERIFY(std::abs(renderBlock(engine).back() - 0.75) < 1.0e-9);

    // Soloing B ramps A down smoothly to silence across 5 ms while B keeps playing
    b->setSoloed(true);
    const auto ramp = renderBlock(engine);
    QVERIFY(ramp.front() > 0.70);
    QVERIFY(std::abs(ramp.back() - 0.50) < 1.0e-9);
    QVERIFY(largestStep(ramp) < 0.30 / (Device::MuteRampSeconds * SampleRate) * 2.0);

    const auto steady = renderBlock(engine);
    QVERIFY(std::abs(steady.front() - 0.50) < 1.0e-9);
    QVERIFY(std::abs(steady.back() - 0.50) < 1.0e-9);
}

void DeviceSoloTest::test_solo_unsolo_shouldRampBackWithoutAStep()
{
    AudioEngine engine;
    const auto a = std::make_shared<ConstDevice>("A", 0.25);
    const auto b = std::make_shared<ConstDevice>("B", 0.50);
    b->setSoloed(true);
    engine.setDevice(0, a);
    engine.setDevice(1, b);
    engine.reset();
    QVERIFY(std::abs(renderBlock(engine).back() - 0.50) < 1.0e-9);

    b->setSoloed(false);
    const auto ramp = renderBlock(engine);
    QVERIFY(ramp.front() < 0.55);
    QVERIFY(std::abs(ramp.back() - 0.75) < 1.0e-9);
    QVERIFY(largestStep(ramp) < 1.5 / (Device::MuteRampSeconds * SampleRate));
}

void DeviceSoloTest::test_solo_multipleDevices_shouldBeAdditive()
{
    AudioEngine engine;
    const auto a = std::make_shared<ConstDevice>("A", 0.125);
    const auto b = std::make_shared<ConstDevice>("B", 0.250);
    const auto c = std::make_shared<ConstDevice>("C", 0.500);
    engine.setDevice(0, a);
    engine.setDevice(1, b);
    engine.setDevice(2, c);

    a->setSoloed(true);
    b->setSoloed(true);
    engine.reset();

    const auto out = renderBlock(engine);
    QVERIFY(std::abs(out.back() - 0.375) < 1.0e-9);
}

void DeviceSoloTest::test_solo_explicitMute_shouldWinOverSolo()
{
    AudioEngine engine;
    const auto a = std::make_shared<ConstDevice>("A", 0.25);
    const auto b = std::make_shared<ConstDevice>("B", 0.50);
    a->setSoloed(true);
    a->setMuted(true);
    engine.setDevice(0, a);
    engine.setDevice(1, b);
    engine.reset();

    QCOMPARE(peakOf(renderBlock(engine)), 0.0);
}

void DeviceSoloTest::test_solo_subMixer_shouldPlayMembersAndRespectExplicitMute()
{
    AudioEngine engine;
    const auto m1 = std::make_shared<ConstDevice>("M1", 0.20);
    const auto m2 = std::make_shared<ConstDevice>("M2", 0.30);
    const auto outside = std::make_shared<ConstDevice>("Out", 0.50);
    const auto sub = std::make_shared<SubMixerDevice>("Sub");
    sub->setMembers({ 0, 1 });
    engine.setDevice(0, m1);
    engine.setDevice(1, m2);
    engine.setDevice(2, outside);
    engine.setDevice(3, sub);

    const double centerPanGain { std::sqrt(0.5) };
    sub->setSoloed(true);
    engine.reset();
    QVERIFY(std::abs(renderBlock(engine).back() - 0.50 * centerPanGain) < 1.0e-9);

    // Explicit mute on a member inside the soloed SubMixer still silences that member
    m2->setMuted(true);
    renderBlock(engine);
    QVERIFY(std::abs(renderBlock(engine).back() - 0.20 * centerPanGain) < 1.0e-9);
}

void DeviceSoloTest::test_solo_subMixerMember_shouldPlayThroughSubMixerAndSilenceSiblings()
{
    AudioEngine engine;
    const auto m1 = std::make_shared<ConstDevice>("M1", 0.20);
    const auto m2 = std::make_shared<ConstDevice>("M2", 0.30);
    const auto outside = std::make_shared<ConstDevice>("Out", 0.50);
    const auto sub = std::make_shared<SubMixerDevice>("Sub");
    sub->setMembers({ 0, 1 });
    engine.setDevice(0, m1);
    engine.setDevice(1, m2);
    engine.setDevice(2, outside);
    engine.setDevice(3, sub);

    const double centerPanGain { std::sqrt(0.5) };
    m1->setSoloed(true);
    engine.reset();
    QVERIFY(std::abs(renderBlock(engine).back() - 0.20 * centerPanGain) < 1.0e-9);
}

void DeviceSoloTest::test_solo_nestedSubMixer_shouldIsolateMemberAndInnerGroup()
{
    AudioEngine engine;
    const auto deep = std::make_shared<ConstDevice>("Deep", 0.10);
    const auto innerSibling = std::make_shared<ConstDevice>("InnerSib", 0.20);
    const auto outerSibling = std::make_shared<ConstDevice>("OuterSib", 0.40);
    const auto innerSub = std::make_shared<SubMixerDevice>("InnerSub");
    const auto outerSub = std::make_shared<SubMixerDevice>("OuterSub");
    innerSub->setMembers({ 0, 1 });
    outerSub->setMembers({ 2, 3 });
    engine.setDevice(0, deep);
    engine.setDevice(1, innerSibling);
    engine.setDevice(2, outerSibling);
    engine.setDevice(3, innerSub);
    engine.setDevice(4, outerSub);

    // Each center-panned SubMixer scales stereo sum by sqrt(0.5); two in series scale by 0.5
    const double twoSubGain { 0.5 };

    // Solo deepest member -> flows through InnerSub and OuterSub alone
    deep->setSoloed(true);
    engine.reset();
    QVERIFY(std::abs(renderBlock(engine).back() - 0.10 * twoSubGain) < 1.0e-9);

    // Solo InnerSub -> plays deep + innerSibling (0.30) through OuterSub, silencing outerSibling
    deep->setSoloed(false);
    innerSub->setSoloed(true);
    engine.reset();
    QVERIFY(std::abs(renderBlock(engine).back() - 0.30 * twoSubGain) < 1.0e-9);
}

void DeviceSoloTest::test_solo_sends_shouldKeepSoloedSendsAndSilenceNonSoloedSendsAndSideChain()
{
    AudioEngine engine;
    const auto soloed = std::make_shared<ConstDevice>("Soloed", 0.40);
    const auto silenced = std::make_shared<ConstDevice>("Silenced", 1.00);
    soloed->setReverbSend(0, 1.0f);
    silenced->setReverbSend(0, 1.0f);
    silenced->setSendTap(Device::SendTap::PreFader);
    engine.setDevice(0, soloed);
    engine.setDevice(1, silenced);
    engine.sendEffectRack().setEffect(0, std::make_shared<PassEffect>());

    // Key AutoDucker from the silenced device on master to verify sidechain suppression
    const auto ducker = hardDucker();
    setParameter(ducker, Constants::NahdXml::xmlKeySideChainSourceDevice(), 1.0f);
    engine.insertEffectRack().setEffect(0, ducker);

    soloed->setSoloed(true);
    engine.reset();
    const auto out = renderBlock(engine);
    // Soloed direct (0.40) + Soloed send (0.40) = 0.80, with zero AutoDucker reduction from silenced slot 1
    QVERIFY(std::abs(out.back() - 0.80) < 1.0e-6);
    QVERIFY(ducker->gainDb() > -0.5f);
}

void DeviceSoloTest::test_solo_nonAudioDevice_shouldNotTriggerOrBeSilenced()
{
    AudioEngine engine;
    const auto audio = std::make_shared<ConstDevice>("Audio", 0.50, true);
    const auto modulator = std::make_shared<ConstDevice>("Lfo", 1.00, false);
    modulator->setSoloed(true);
    engine.setDevice(0, audio);
    engine.setDevice(1, modulator);
    engine.reset();

    // A soloed non-audio modulator does not silence audio tracks, nor gets solo-silenced itself
    QVERIFY(std::abs(renderBlock(engine).back() - 0.50) < 1.0e-9);
    QVERIFY(!audio->soloSilenced());
    QVERIFY(!modulator->soloSilenced());

    // Conversely, soloing an audio device never sets soloSilenced on a non-audio modulator
    modulator->setSoloed(false);
    audio->setSoloed(true);
    engine.reset();
    QVERIFY(!modulator->soloSilenced());
}

void DeviceSoloTest::test_solo_outputMeter_shouldStillReadWhenSoloSilenced()
{
    AudioEngine engine;
    const auto silenced = std::make_shared<ConstDevice>("Silenced", 1.0);
    const auto soloed = std::make_shared<ConstDevice>("Soloed", 0.25);
    silenced->outputMeter().setActive(true);
    soloed->setSoloed(true);
    engine.setDevice(0, silenced);
    engine.setDevice(1, soloed);
    engine.reset();

    QVERIFY(std::abs(renderBlock(engine).back() - 0.25) < 1.0e-9);
    QVERIFY(silenced->outputMeter().peakDb() > -1.0f);
}

void DeviceSoloTest::test_solo_resetAudio_shouldStartSilencedAtZero()
{
    AudioEngine engine;
    const auto a = std::make_shared<ConstDevice>("A", 0.50);
    const auto b = std::make_shared<ConstDevice>("B", 0.25);
    engine.setDevice(0, a);
    engine.setDevice(1, b);
    renderBlock(engine);

    b->setSoloed(true);
    engine.reset();
    const auto block = renderBlock(engine);
    QVERIFY(std::abs(block.front() - 0.25) < 1.0e-9);
    QVERIFY(std::abs(block.back() - 0.25) < 1.0e-9);
}

void DeviceSoloTest::test_solo_muteBypassed_shouldBeHeardWithoutClearingSolo()
{
    AudioEngine engine;
    const auto a = std::make_shared<ConstDevice>("A", 0.25);
    const auto b = std::make_shared<ConstDevice>("B", 0.50);
    b->setSoloed(true);
    a->setMuteBypassed(true);
    b->setMuteBypassed(true);
    engine.setDevice(0, a);
    engine.setDevice(1, b);
    engine.reset();

    QVERIFY(std::abs(renderBlock(engine).back() - 0.75) < 1.0e-9);
    QVERIFY(b->soloed());
    QVERIFY(a->soloSilenced());

    a->setMuteBypassed(false);
    b->setMuteBypassed(false);
    renderBlock(engine);
    QVERIFY(std::abs(renderBlock(engine).back() - 0.50) < 1.0e-9);
}

void DeviceSoloTest::test_setSoloed_shouldSignalOnlyOnChange()
{
    ConstDevice device { "D" };
    QSignalSpy spy { &device, &Device::dataChanged };
    device.setSoloed(true);
    device.setSoloed(true);
    device.setSoloed(false);
    QCOMPARE(spy.count(), 2);

    device.setSoloSilenced(true);
    QCOMPARE(spy.count(), 2);
}

void DeviceSoloTest::test_serializeToXml_shouldKeepSoloAndOmitUnsoloed()
{
    const auto readBack = [](const QString & xml, bool startingFrom) {
        NahdXmlReader reader { xml };
        while (reader.readNextStartElement() && reader.name() != Constants::NahdXml::xmlKeyDevice()) {
        }
        SubMixerDevice device { "In" };
        device.setSoloed(startingFrom);
        device.deserializeFromXml(reader);
        return device.soloed();
    };

    SubMixerDevice soloed { "Out" };
    soloed.setSoloed(true);
    const auto soloedXml = serialized(soloed);
    QVERIFY(soloedXml.contains("soloed=\"true\""));
    QVERIFY(readBack(soloedXml, false));

    const SubMixerDevice unsoloed { "Out" };
    const auto unsoloedXml = serialized(unsoloed);
    QVERIFY(!unsoloedXml.contains("soloed="));
    QVERIFY(!readBack(unsoloedXml, true));

    QVERIFY(!soloed.parameter(Constants::NahdXml::xmlKeySoloed().toStdString()));
}

void DeviceSoloTest::test_adoptChannelStripFrom_shouldTakeSolo()
{
    ConstDevice old { "Old" };
    old.setSoloed(true);
    ConstDevice replacement { "New" };
    replacement.adoptChannelStripFrom(old);
    QVERIFY(replacement.soloed());
}

void DeviceSoloTest::test_deviceService_invertSoloAndInvertMuteAndClearSolos()
{
    const auto engine = std::make_shared<AudioEngine>();
    DeviceService service { engine, std::make_shared<DataService>() };
    const auto d0 = std::make_shared<ConstDevice>("D0", 0.5, true);
    const auto d1 = std::make_shared<ConstDevice>("D1", 0.5, true);
    const auto d2 = std::make_shared<ConstDevice>("D2", 0.5, true);
    const auto mod = std::make_shared<ConstDevice>("Mod", 0.0, false);
    service.setDevice(0, d0);
    service.setDevice(1, d1);
    service.setDevice(2, d2);
    service.setDevice(3, mod);

    // 1. None soloed + invert on d0 -> solos all OTHER audio devices (d1, d2)
    QVERIFY(service.invertDeviceSolo(0));
    QVERIFY(!d0->soloed());
    QVERIFY(d1->soloed());
    QVERIFY(d2->soloed());
    QVERIFY(!mod->soloed());
    QVERIFY(service.hasSoloedDevices());
    QVERIFY(service.isDeviceSoloSilenced(0));
    QVERIFY(!service.isDeviceSoloSilenced(1));
    QVERIFY(!service.isDeviceSoloSilenced(3));

    // 2. d0 unsoloed while others are soloed -> invert on d0 clears ALL solos
    QVERIFY(service.invertDeviceSolo(0));
    QVERIFY(!d0->soloed());
    QVERIFY(!d1->soloed());
    QVERIFY(!d2->soloed());
    QVERIFY(!service.hasSoloedDevices());

    // 3. d0 soloed -> invert on d0 swaps to d1 + d2
    d0->setSoloed(true);
    QVERIFY(service.invertDeviceSolo(0));
    QVERIFY(!d0->soloed());
    QVERIFY(d1->soloed());
    QVERIFY(d2->soloed());

    // Clear all solos
    QVERIFY(service.clearAllDeviceSolos());
    QVERIFY(!service.hasSoloedDevices());
    QVERIFY(!service.clearAllDeviceSolos());

    // Mute invert follows the exact same 3-case pattern
    QVERIFY(service.invertDeviceMute(1));
    QVERIFY(d0->muted());
    QVERIFY(!d1->muted());
    QVERIFY(d2->muted());
    QVERIFY(!mod->muted());
    QVERIFY(service.invertDeviceMute(1));
    QVERIFY(!d0->muted());
    QVERIFY(!d1->muted());
    QVERIFY(!d2->muted());
    d1->setMuted(true);
    QVERIFY(service.invertDeviceMute(1));
    QVERIFY(d0->muted());
    QVERIFY(!d1->muted());
    QVERIFY(d2->muted());

    // Non-audio or empty slots are ignored
    QVERIFY(!service.invertDeviceSolo(3));
    QVERIFY(!service.invertDeviceMute(9));
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(device_solo_test, noteahead::DeviceSoloTest)
