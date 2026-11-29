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

#include "drum_amp_envelope_test.hpp"

#include "../../domain/dsp/drum/drum_amp_envelope.hpp"
#include "../../domain/dsp/drum/drum_engine.hpp"
#include "../../domain/dsp/drum/drum_strike.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace noteahead {

namespace {

constexpr double sampleRate = 48000.0;

//! Runs the envelope for the given time and hands back the level it ended on.
double advance(DrumAmpEnvelope & envelope, double seconds)
{
    const auto samples = static_cast<int>(seconds * sampleRate);
    double level = envelope.value();
    for (int i = 0; i < samples; i++) {
        level = envelope.nextSample();
    }
    return level;
}

DrumAmpEnvelope makeEnvelope(double attack, double hold, double decay)
{
    DrumAmpEnvelope envelope;
    envelope.setSampleRate(sampleRate);
    envelope.setAttackTime(attack);
    envelope.setHoldTime(hold);
    envelope.setDecayTime(decay);
    return envelope;
}

//! A 100 Hz sine from its start at every strike, as a drum starts from silence, until stopped.
class SineEngine : public DrumEngine
{
public:
    void trigger(float) override
    {
        m_phase = 0;
        m_active = true;
        strikes++;
    }

    float nextSample() override
    {
        return m_active ? static_cast<float>(std::sin(2.0 * std::numbers::pi * 100.0 * static_cast<double>(m_phase++) / noteahead::sampleRate)) : 0.0f;
    }

    bool isActive() const override
    {
        return m_active;
    }

    void reset() override
    {
        m_active = false;
    }

    int strikes { 0 };

private:
    size_t m_phase { 0 };
    bool m_active { false };
};

//! The engine under the envelope for @p samples, as a device renders it, and the largest step.
double render(SineEngine & engine, DrumAmpEnvelope & envelope, DrumStrike & strike, int samples)
{
    double largest = 0.0;
    double previous = 0.0;
    for (int i = 0; i < samples; i++) {
        strike.advance(engine, envelope);
        const double sample = static_cast<double>(engine.nextSample()) * envelope.nextSample();
        largest = std::max(largest, std::abs(sample - previous));
        previous = sample;
    }
    return largest;
}

} // namespace

void DrumAmpEnvelopeTest::test_envelope_beforeTrigger_shouldBeIdleAndSilent()
{
    auto envelope = makeEnvelope(0.0, 0.1, 0.1);

    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Idle);
    QVERIFY(!envelope.isActive());
    QCOMPARE(envelope.nextSample(), 0.0);
}

void DrumAmpEnvelopeTest::test_envelope_zeroAttack_shouldOpenImmediately()
{
    // A drum is struck, so the default attack has to be a step rather than a ramp: anything else
    // would take the edge off every transient in the kit.
    auto envelope = makeEnvelope(0.0, 0.1, 0.1);
    envelope.trigger();

    QCOMPARE(envelope.nextSample(), 1.0);
    QVERIFY(envelope.isActive());
}

void DrumAmpEnvelopeTest::test_envelope_hold_shouldStayOpenForItsTime()
{
    auto envelope = makeEnvelope(0.0, 0.1, 0.5);
    envelope.trigger();

    QCOMPARE(advance(envelope, 0.05), 1.0);
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Hold);
    QCOMPARE(advance(envelope, 0.04), 1.0);

    // Past the hold, the decay has taken over and the level is on its way down.
    advance(envelope, 0.02);
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Decay);
    QVERIFY(envelope.value() < 1.0);
}

void DrumAmpEnvelopeTest::test_envelope_decay_shouldReachSilenceAndGoIdle()
{
    auto envelope = makeEnvelope(0.0, 0.05, 0.1);
    envelope.trigger();

    advance(envelope, 0.2);

    QCOMPARE(envelope.value(), 0.0);
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Idle);
    // This is what lets the voice stop being rendered, so a short envelope is cheaper than a long
    // one rather than merely quieter.
    QVERIFY(!envelope.isActive());
}

void DrumAmpEnvelopeTest::test_envelope_attack_shouldRiseOverItsTime()
{
    auto envelope = makeEnvelope(0.1, 0.1, 0.1);
    envelope.trigger();

    const auto quarterWay = advance(envelope, 0.025);
    QVERIFY2(quarterWay > 0.2 && quarterWay < 0.3, qPrintable(QString::number(quarterWay)));
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Attack);

    advance(envelope, 0.08);
    QCOMPARE(envelope.value(), 1.0);
}

void DrumAmpEnvelopeTest::test_envelope_curve_shouldMoveTravelToTheStartOfTheDecay()
{
    const auto halfWayLevel = [](double curve) {
        auto envelope = makeEnvelope(0.0, 0.0, 0.2);
        envelope.setCurve(curve);
        envelope.trigger();
        advance(envelope, 0.1);
        return envelope.value();
    };

    // Straight down is still at half level half way through; bent, most of the fall has happened by
    // then, which is what a struck drum actually does.
    const auto straight = halfWayLevel(0.0);
    QVERIFY2(std::abs(straight - 0.5) < 0.01, qPrintable(QString::number(straight)));

    const auto bent = halfWayLevel(1.0);
    QVERIFY2(bent < straight - 0.2, qPrintable(QString { "straight %1, bent %2" }.arg(straight).arg(bent)));
}

void DrumAmpEnvelopeTest::test_envelope_retrigger_duringDecay_shouldChokeThenAttack()
{
    // A drum voice is one voice rather than a pool, so a hit during the last one's tail reuses the
    // envelope that tail rides on. It used to start the attack from where the level stood, which
    // left a retrigger at any height with less attack to travel -- and at full height with none at
    // all, so a slow attack was heard on the first hit and never again.
    auto envelope = makeEnvelope(0.02, 0.0, 0.5);
    envelope.trigger();
    advance(envelope, 0.1);
    const auto beforeRetrigger = envelope.value();
    QVERIFY(beforeRetrigger > 0.0 && beforeRetrigger < 1.0);

    envelope.trigger();
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Choke);

    // Down to silence within the choke, and climbing again immediately after it. A hair past the
    // millisecond, because the last step of the ramp lands a floating-point whisker short.
    advance(envelope, 0.0015);
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Attack);
    QVERIFY2(envelope.value() < beforeRetrigger * 0.1, qPrintable(QString::number(envelope.value())));
}

void DrumAmpEnvelopeTest::test_envelope_retrigger_shouldGiveTheAttackItsFullTime()
{
    // The whole point of the choke: an attack that was inaudible on every hit after the first is
    // now heard on all of them, because it always has the full range to travel.
    auto envelope = makeEnvelope(0.05, 0.2, 0.5);
    envelope.trigger();
    advance(envelope, 0.1);
    QCOMPARE(envelope.value(), 1.0);

    envelope.trigger();
    // Half way through the attack it must be part way up, not already at the top.
    advance(envelope, 0.001 + 0.025);
    QVERIFY2(envelope.value() > 0.1 && envelope.value() < 0.9, qPrintable(QString::number(envelope.value())));

    advance(envelope, 0.03);
    QCOMPARE(envelope.value(), 1.0);
}

void DrumAmpEnvelopeTest::test_envelope_retrigger_shouldNotStepToSilence()
{
    // Why the level is walked down rather than reset: the step from a loud tail straight to zero is
    // an edge, and an edge is a click.
    auto envelope = makeEnvelope(0.05, 0.2, 0.5);
    envelope.trigger();
    advance(envelope, 0.1);

    envelope.trigger();
    double previous = envelope.value();
    double largestStep = 0.0;
    for (int i = 0; i < static_cast<int>(0.001 * sampleRate); i++) {
        const auto level = envelope.nextSample();
        largestStep = std::max(largestStep, std::abs(level - previous));
        previous = level;
    }
    // One sample of a millisecond ramp, with a little room: nothing like the full-scale step a
    // reset would have made.
    QVERIFY2(largestStep < 0.03, qPrintable(QString::number(largestStep)));
}

void DrumAmpEnvelopeTest::test_envelope_retrigger_fromSilence_shouldAttackAtOnce()
{
    // Nothing to walk down from, so the hit is not delayed to fade silence.
    auto envelope = makeEnvelope(0.02, 0.0, 0.1);
    envelope.trigger();
    advance(envelope, 0.5);
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Idle);

    envelope.trigger();
    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Attack);
}

void DrumAmpEnvelopeTest::test_envelope_reset_shouldGoIdle()
{
    auto envelope = makeEnvelope(0.0, 1.0, 1.0);
    envelope.trigger();
    advance(envelope, 0.1);
    QVERIFY(envelope.isActive());

    envelope.reset();

    QCOMPARE(envelope.state(), DrumAmpEnvelope::State::Idle);
    QCOMPARE(envelope.value(), 0.0);
    QVERIFY(!envelope.isActive());
}

void DrumAmpEnvelopeTest::test_strike_retrigger_shouldNotStep()
{
    // A sine moves at most 0.013 a sample at 100 Hz; restarting it inside the fade and jumping back
    // to full level afterwards is a step of about 0.1
    auto envelope = makeEnvelope(0.0, 0.0, 2.0);
    SineEngine engine;
    DrumStrike strike;
    strike.strike(engine, envelope, 1.0f);
    render(engine, envelope, strike, static_cast<int>(0.1 * sampleRate));

    strike.strike(engine, envelope, 1.0f);
    QCOMPARE(engine.strikes, 1);
    const double largest = render(engine, envelope, strike, static_cast<int>(0.05 * sampleRate));
    QCOMPARE(engine.strikes, 2);
    QVERIFY2(largest < 0.02, qPrintable(QString::number(largest)));
}

void DrumAmpEnvelopeTest::test_strike_silentEngine_shouldStrikeAtOnce()
{
    auto envelope = makeEnvelope(0.0, 0.0, 2.0);
    SineEngine engine;
    DrumStrike strike;
    strike.strike(engine, envelope, 1.0f);
    render(engine, envelope, strike, 100);
    engine.reset();

    // The envelope still stands high, but nothing is sounding under it to fade
    strike.strike(engine, envelope, 1.0f);
    QCOMPARE(engine.strikes, 2);
    QVERIFY(!strike.isPending());
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(drum_amp_envelope_test, noteahead::DrumAmpEnvelopeTest)
