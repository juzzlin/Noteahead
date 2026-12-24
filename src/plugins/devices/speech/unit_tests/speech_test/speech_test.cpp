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

#include "speech_test.hpp"

#include "../../../../../domain/dsp/fft.hpp"
#include "../../../../../domain/dsp/speech/glottal_source.hpp"
#include "../../../../../domain/dsp/speech/speech_sequencer.hpp"
#include "../../../../../domain/dsp/speech/text_to_phonemes.hpp"
#include "../../../synth/synth_device.hpp"
#include "../../speech_device.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QFile>
#include <QTest>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <ranges>
#include <string>
#include <vector>

namespace noteahead {

namespace {

constexpr double SampleRate = 48000.0;

SpeechSequencer makeSequencer(const std::string & phrase)
{
    SpeechSequencer sequencer;
    sequencer.setSampleRate(SampleRate);
    sequencer.setBpm(120.0);
    sequencer.setPhonemes(textToPhonemes(phrase));
    return sequencer;
}

//! Runs an utterance to its end, returning how many frames each phoneme occupied, in order.
std::vector<size_t> phonemeFrames(SpeechSequencer & sequencer)
{
    std::vector<size_t> frames;
    const PhonemeSpec * previous = nullptr;
    size_t count = 0;

    // Generous ceiling: a stuck sequencer must fail the assertions rather than hang the suite.
    for (size_t frame = 0; frame < static_cast<size_t>(SampleRate * 60); frame++) {
        const auto * spec = sequencer.phoneme();
        if (!spec) {
            break;
        }
        if (spec != previous && previous) {
            frames.push_back(count);
            count = 0;
        }
        previous = spec;
        count++;
        if (!sequencer.advance()) {
            frames.push_back(count);
            break;
        }
    }
    return frames;
}

size_t totalFrames(SpeechSequencer & sequencer)
{
    const auto frames = phonemeFrames(sequencer);
    size_t total = 0;
    for (auto && f : frames) {
        total += f;
    }
    return total;
}

//! The phoneme names an utterance spoke, in order.
std::vector<std::string> spokenNames(SpeechSequencer & sequencer)
{
    std::vector<std::string> names;
    const PhonemeSpec * previous = nullptr;
    for (size_t frame = 0; frame < static_cast<size_t>(SampleRate * 60); frame++) {
        const auto * spec = sequencer.phoneme();
        if (!spec) {
            break;
        }
        if (spec != previous) {
            names.emplace_back(spec->name);
            previous = spec;
        }
        if (!sequencer.advance()) {
            break;
        }
    }
    return names;
}

//! Fundamental by autocorrelation with a parabolic fit on the peak.
//!
//! Not limited to whole samples, unlike the plain version above: at 261 Hz one sample of lag is
//! already six cents, which is more than the whole tolerance a tuning test is worth having.
double preciseFundamental(const std::vector<double> & buffer)
{
    std::vector<double> mono;
    for (size_t i = 0; i < buffer.size(); i += 2) {
        mono.push_back(buffer[i]);
    }

    const auto minLag = static_cast<size_t>(SampleRate / 1000.0);
    const auto maxLag = static_cast<size_t>(SampleRate / 50.0);
    if (mono.size() < maxLag * 2) {
        return 0.0;
    }

    std::vector<double> correlation(maxLag + 2, 0.0);
    for (size_t lag = minLag; lag <= maxLag + 1; lag++) {
        double sum = 0.0;
        for (size_t i = 0; i + lag < mono.size(); i++) {
            sum += mono[i] * mono[i + lag];
        }
        correlation[lag] = sum;
    }

    size_t best = minLag;
    for (size_t lag = minLag + 1; lag <= maxLag; lag++) {
        if (correlation[lag] > correlation[best]) {
            best = lag;
        }
    }

    const double a = correlation[best - 1];
    const double b = correlation[best];
    const double c = correlation[best + 1];
    const double divisor = a - 2.0 * b + c;
    const double offset = divisor != 0.0 ? 0.5 * (a - c) / divisor : 0.0;
    return SampleRate / (static_cast<double>(best) + offset);
}

//! Centre of gravity of the speech band, from an interleaved buffer. What "brighter" means when the
//! two things being compared are the same vowel said by two different speakers.
double spectralCentroid(const std::vector<double> & buffer)
{
    constexpr int size = 16384;
    std::vector<double> re(size, 0.0);
    std::vector<double> im(size, 0.0);
    for (int i = 0; i < size && static_cast<size_t>(i) * 2 < buffer.size(); i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1));
        re[static_cast<size_t>(i)] = buffer[static_cast<size_t>(i) * 2] * window;
    }
    Fft::forward(re.data(), im.data(), size);

    const auto low = static_cast<size_t>(std::lround(100.0 * size / SampleRate));
    const auto high = static_cast<size_t>(std::lround(8000.0 * size / SampleRate));
    double weighted = 0.0, total = 0.0;
    for (size_t i = low; i <= high; i++) {
        const double magnitude = std::hypot(re[i], im[i]);
        weighted += magnitude * static_cast<double>(i) * SampleRate / size;
        total += magnitude;
    }
    return total > 0.0 ? weighted / total : 0.0;
}

//! Level of the fundamental over that of the second harmonic, in dB, from an interleaved buffer.
//!
//! The one number that says how a voice is produced rather than what it is saying: open folds put
//! nearly everything in the first harmonic, a hard short pulse spreads it. It is also most of what
//! separates a man's voice from a woman's at the same pitch.
double firstToSecondHarmonic(const std::vector<double> & buffer, double f0)
{
    constexpr int size = 32768;
    std::vector<double> re(size, 0.0);
    std::vector<double> im(size, 0.0);
    for (int i = 0; i < size && static_cast<size_t>(i) * 2 < buffer.size(); i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1));
        re[static_cast<size_t>(i)] = buffer[static_cast<size_t>(i) * 2] * window;
    }
    Fft::forward(re.data(), im.data(), size);

    const auto peakNear = [&](double hz) {
        const auto centre = static_cast<size_t>(std::lround(hz * size / SampleRate));
        double best = 0.0;
        for (size_t b = centre - 2; b <= centre + 2; b++) {
            best = std::max(best, std::hypot(re[b], im[b]));
        }
        return best;
    };
    return 20.0 * std::log10(std::max(1e-12, peakNear(f0)) / std::max(1e-12, peakNear(2.0 * f0)));
}

//! Magnitude near one frequency, from a mono buffer.
double magnitudeNear(const std::vector<double> & mono, double hz)
{
    constexpr int size = 32768;
    std::vector<double> re(size, 0.0);
    std::vector<double> im(size, 0.0);
    for (int i = 0; i < size && static_cast<size_t>(i) < mono.size(); i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1));
        re[static_cast<size_t>(i)] = mono[static_cast<size_t>(i)] * window;
    }
    Fft::forward(re.data(), im.data(), size);

    const auto centre = static_cast<size_t>(std::lround(hz * size / SampleRate));
    double best = 0.0;
    for (size_t b = centre - 2; b <= centre + 2; b++) {
        best = std::max(best, std::hypot(re[b], im[b]));
    }
    return best;
}

//! Frequency of the strongest spectral component between two bounds, from an interleaved buffer.
double spectralPeak(const std::vector<double> & buffer, double lowHz, double highHz)
{
    constexpr int size = 16384;
    std::vector<double> re(size, 0.0);
    std::vector<double> im(size, 0.0);
    for (int i = 0; i < size && static_cast<size_t>(i) * 2 < buffer.size(); i++) {
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1));
        re[static_cast<size_t>(i)] = buffer[static_cast<size_t>(i) * 2] * window;
    }
    Fft::forward(re.data(), im.data(), size);

    const auto low = static_cast<size_t>(std::lround(lowHz * size / SampleRate));
    const auto high = static_cast<size_t>(std::lround(highHz * size / SampleRate));
    size_t peak = low;
    for (size_t i = low; i <= high && i < static_cast<size_t>(size / 2); i++) {
        if (std::hypot(re[i], im[i]) > std::hypot(re[peak], im[peak])) {
            peak = i;
        }
    }
    return static_cast<double>(peak) * SampleRate / size;
}

std::vector<double> renderDevice(Device & device, uint32_t frames, double bpm = 120.0)
{
    std::vector<double> buffer(frames * 2, 0.0);
    AudioContext context { std::span<double>(buffer.data(), buffer.size()), frames, static_cast<uint32_t>(SampleRate), bpm, {}, 1, false };
    device.processAudio(context);
    return buffer;
}

double peakAmplitude(const std::vector<double> & buffer)
{
    double peak = 0.0;
    for (auto && sample : buffer) {
        peak = std::max(peak, std::abs(sample));
    }
    return peak;
}

//! A held vowel from a device set up to say nothing else, so that what is measured is the voice
//! rather than the phrase. Interleaved, with the onset already spent.
std::vector<double> heldVowel(SpeechDevice & device, uint8_t note)
{
    device.setPhrase("/AA/");
    device.setIntonation(0.0f);
    device.setVibratoDepth(0.0f);
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
    device.processMidiNoteOn(note, 100);
    renderDevice(device, 16384);
    return renderDevice(device, 65536);
}

//! Fundamental of the left channel, by autocorrelation over the range a speaking voice covers.
//!
//! Counting zero crossings does not work here: the formants are far louder than the fundamental, so
//! a crossing count returns whichever resonance dominates and reads the same for every note. The
//! fundamental is a periodicity rather than a peak, which is what autocorrelation finds.
double fundamentalFrequency(const std::vector<double> & buffer)
{
    std::vector<double> mono;
    for (size_t i = 0; i < buffer.size(); i += 2) {
        mono.push_back(buffer[i]);
    }

    const auto minLag = static_cast<size_t>(SampleRate / 500.0);
    const auto maxLag = static_cast<size_t>(SampleRate / 60.0);
    if (mono.size() < maxLag * 2) {
        return 0.0;
    }

    double best = 0.0;
    size_t bestLag = 0;
    for (size_t lag = minLag; lag <= maxLag; lag++) {
        double sum = 0.0;
        for (size_t i = 0; i + lag < mono.size(); i++) {
            sum += mono[i] * mono[i + lag];
        }
        if (sum > best) {
            best = sum;
            bestLag = lag;
        }
    }
    return bestLag ? SampleRate / static_cast<double>(bestLag) : 0.0;
}

} // namespace

void SpeechTest::test_sequencer_freeMode_shouldUseNaturalDurations()
{
    auto sequencer = makeSequencer("hello");
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Free);
    sequencer.setRate(1.0);
    sequencer.trigger();

    const auto phonemes = textToPhonemes("hello");
    const auto frames = phonemeFrames(sequencer);
    QCOMPARE(frames.size(), phonemes.size());

    // Natural duration is the phoneme's own length as the prosody scales it: a phrase-final syllable
    // runs long and a function word runs short, and the sequencer has to honour both.
    for (size_t i = 0; i < frames.size(); i++) {
        const auto expected = static_cast<size_t>(phonemes[i].spec->nominalMs * phonemes[i].lengthScale * SampleRate / 1000.0);
        QVERIFY2(std::abs(static_cast<long>(frames[i]) - static_cast<long>(expected)) <= 2, phonemes[i].spec->name.data());
    }
}

void SpeechTest::test_sequencer_freeMode_rate_shouldScaleTheWholePhrase()
{
    auto slow = makeSequencer("hello world");
    slow.setSyncMode(SpeechSequencer::SyncMode::Free);
    slow.setRate(1.0);
    slow.trigger();
    const auto slowFrames = totalFrames(slow);

    auto fast = makeSequencer("hello world");
    fast.setSyncMode(SpeechSequencer::SyncMode::Free);
    fast.setRate(2.0);
    fast.trigger();
    const auto fastFrames = totalFrames(fast);

    QVERIFY(fastFrames < slowFrames);
    QVERIFY(std::abs(static_cast<double>(slowFrames) / static_cast<double>(fastFrames) - 2.0) < 0.05);
}

void SpeechTest::test_sequencer_fitMode_shouldSpanTheGivenLength_data()
{
    QTest::addColumn<double>("bpm");
    QTest::addColumn<double>("beats");

    QTest::newRow("120 bpm, one bar") << 120.0 << 4.0;
    QTest::newRow("120 bpm, two beats") << 120.0 << 2.0;
    QTest::newRow("90 bpm, one bar") << 90.0 << 4.0;
    QTest::newRow("174 bpm, two bars") << 174.0 << 8.0;
}

void SpeechTest::test_sequencer_fitMode_shouldSpanTheGivenLength()
{
    QFETCH(double, bpm);
    QFETCH(double, beats);

    auto sequencer = makeSequencer("this is the speech device speaking");
    sequencer.setBpm(bpm);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Fit);
    sequencer.setLengthBeats(beats);
    sequencer.trigger();

    // The whole point of Fit: whatever the tempo, the phrase ends on the beat it was told to.
    const auto expected = beats * 60.0 / bpm * SampleRate;
    const auto actual = static_cast<double>(totalFrames(sequencer));
    QVERIFY2(std::abs(actual - expected) / expected < 0.02, qPrintable(QString::number(actual) + " vs " + QString::number(expected)));
}

void SpeechTest::test_sequencer_fitMode_shouldKeepTheRelativeRhythm()
{
    auto sequencer = makeSequencer("hello world");
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Fit);
    sequencer.setLengthBeats(4.0);
    sequencer.trigger();

    const auto phonemes = textToPhonemes("hello world");
    const auto frames = phonemeFrames(sequencer);
    QCOMPARE(frames.size(), phonemes.size());

    // Scaled together rather than flattened: a phoneme that is naturally twice as long as another
    // stays twice as long. Making them all equal would land on the beat too, and sound nothing like
    // speech.
    for (size_t i = 1; i < frames.size(); i++) {
        const double nominal = phonemes[i].spec->nominalMs * phonemes[i].lengthScale;
        const double previous = phonemes[i - 1].spec->nominalMs * phonemes[i - 1].lengthScale;
        const double actualRatio = static_cast<double>(frames[i]) / static_cast<double>(frames[i - 1]);
        QVERIFY2(std::abs(actualRatio - nominal / previous) < 0.05, phonemes[i].spec->name.data());
    }
}

void SpeechTest::test_sequencer_gridMode_shouldGiveEachSyllableOneDivision()
{
    auto sequencer = makeSequencer("hello world");
    sequencer.setBpm(120.0);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);
    sequencer.setDivisionBeats(0.5);
    sequencer.trigger();

    const auto events = textToPhonemes("hello world");
    const auto syllables = static_cast<double>(std::ranges::count(events, true, &PhonemeEvent::syllableStart));
    QVERIFY(syllables > 0.0);

    const auto expected = syllables * 0.5 * 60.0 / 120.0 * SampleRate;
    const auto actual = static_cast<double>(totalFrames(sequencer));
    QVERIFY2(std::abs(actual - expected) / expected < 0.02, qPrintable(QString::number(actual) + " vs " + QString::number(expected)));
}

void SpeechTest::test_sequencer_gridMode_shouldStretchTheVowelNotTheConsonants()
{
    const auto measure = [](double division) {
        auto sequencer = makeSequencer("/hh eh l ow/");
        sequencer.setBpm(120.0);
        sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);
        sequencer.setDivisionBeats(division);
        sequencer.trigger();
        std::map<std::string, size_t> byName;
        const auto frames = phonemeFrames(sequencer);
        const auto names = std::vector<std::string> { "HH", "EH", "L", "OW" };
        for (size_t i = 0; i < frames.size() && i < names.size(); i++) {
            byName[names[i]] = frames[i];
        }
        return byName;
    };

    const auto tight = measure(0.5);
    const auto loose = measure(1.5);

    // Consonants are near enough constant in real speech while vowels are what stretch. Sharing a
    // syllable's slot out proportionally instead makes every consonant stretch with the tempo, and
    // it stops sounding like speech.
    QCOMPARE(tight.at("HH"), loose.at("HH"));
    QCOMPARE(tight.at("L"), loose.at("L"));
    QVERIFY(loose.at("EH") > tight.at("EH") * 2);
    QVERIFY(loose.at("OW") > tight.at("OW") * 2);
}

void SpeechTest::test_sequencer_anyMode_shouldNeverProduceAnInaudiblePhoneme()
{
    // A tempo fast enough to squeeze the phrase below the length of a formant transition must slur
    // it, not turn it into clicks.
    for (auto && mode : { SpeechSequencer::SyncMode::Fit, SpeechSequencer::SyncMode::Grid }) {
        auto sequencer = makeSequencer("this is the speech device speaking");
        sequencer.setBpm(300.0);
        sequencer.setSyncMode(mode);
        sequencer.setLengthBeats(0.25);
        sequencer.setDivisionBeats(0.0625);
        sequencer.trigger();

        for (auto && frames : phonemeFrames(sequencer)) {
            QVERIFY(frames >= static_cast<size_t>(0.010 * SampleRate));
        }
    }
}

void SpeechTest::test_sequencer_phraseMode_shouldSpeakEverythingFromTheStart()
{
    auto sequencer = makeSequencer("hello world");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Phrase);
    sequencer.trigger();

    const auto spoken = spokenNames(sequencer);
    QCOMPARE(spoken.size(), textToPhonemes("hello world").size());
    QCOMPARE(spoken.front(), std::string { "HH" });
    QCOMPARE(spoken.back(), std::string { "D" });

    // And it starts over rather than continuing.
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer).front(), std::string { "HH" });
}

void SpeechTest::test_sequencer_stepMode_shouldAdvanceOneSyllablePerTrigger()
{
    auto sequencer = makeSequencer("hello world");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Step);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);

    // "hello world" is HH EH | L OW | W ER L D, so three notes speak it.
    QCOMPARE(sequencer.syllableCount(), size_t { 3 });

    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "HH", "EH" }));
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "L", "OW" }));
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "W", "ER", "L", "D" }));
}

void SpeechTest::test_sequencer_stepMode_shouldWrapAtTheEndOfThePhrase()
{
    auto sequencer = makeSequencer("hello world");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Step);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);

    for (size_t i = 0; i < sequencer.syllableCount(); i++) {
        sequencer.trigger();
        spokenNames(sequencer);
    }

    // Back to the beginning, so a pattern longer than the phrase keeps saying it.
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "HH", "EH" }));
}

void SpeechTest::test_sequencer_stepMode_heldNote_shouldSustainTheFinalVowel()
{
    auto sequencer = makeSequencer("hello world");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Step);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Free);
    sequencer.trigger();

    // A syllable on a note lasts as long as the note, so its vowel holds while the note is down.
    const auto held = static_cast<size_t>(SampleRate * 2);
    for (size_t frame = 0; frame < held; frame++) {
        QVERIFY(sequencer.advance());
    }
    QVERIFY(sequencer.isActive());
    QCOMPARE(std::string { sequencer.phoneme()->name }, std::string { "EH" });

    sequencer.release();
    size_t remaining = 0;
    while (sequencer.advance() && remaining < static_cast<size_t>(SampleRate)) {
        remaining++;
    }
    QVERIFY(!sequencer.isActive());
}

void SpeechTest::test_sequencer_emptyPhrase_shouldNeverBecomeActive()
{
    auto sequencer = makeSequencer("");
    sequencer.trigger();
    QVERIFY(!sequencer.isActive());
    QCOMPARE(sequencer.phoneme(), nullptr);
    QVERIFY(!sequencer.advance());
}

void SpeechTest::test_sequencer_lineMode_shouldSpeakOneSentencePerTrigger()
{
    auto sequencer = makeSequencer("hi. go. up");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);

    // Three sentences, so three notes carry the lyric however many syllables it holds.
    QCOMPARE(sequencer.lineCount(), size_t { 3 });

    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "HH", "IH" }));
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "G", "OW" }));
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "AH", "P" }));
}

void SpeechTest::test_sequencer_lineMode_shouldWrapAtTheEndOfThePhrase()
{
    auto sequencer = makeSequencer("hi. go");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);

    for (size_t i = 0; i < sequencer.lineCount(); i++) {
        sequencer.trigger();
        spokenNames(sequencer);
    }

    // Back to the first line, so a song longer than the lyric keeps saying it.
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "HH", "IH" }));
}

void SpeechTest::test_sequencer_lineMode_shouldLeaveTheTrailingSilenceOut()
{
    // The pause a full stop leaves behind belongs between the lines. Left in, Grid would spend a
    // whole division on it -- a lone silence has no vowel to absorb the slack -- and Fit would
    // squeeze the words to make room for it.
    auto sequencer = makeSequencer("hi. go");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);
    sequencer.trigger();

    const auto spoken = spokenNames(sequencer);
    QCOMPARE(spoken, (std::vector<std::string> { "HH", "IH" }));
    QVERIFY(std::ranges::find(spoken, std::string { "_" }) == spoken.end());
}

//! Frames one trigger of the sequencer takes from end to end.
size_t utteranceFrames(SpeechSequencer & sequencer)
{
    size_t frames = 0;
    while (sequencer.advance() && frames < static_cast<size_t>(SampleRate * 60)) {
        frames++;
    }
    return frames + 1;
}

void SpeechTest::test_sequencer_lineMode_fitMode_shouldSpanTheNote()
{
    // A lyric's lines are not the same length as each other, so one Length either races the long
    // ones or drawls the short ones. The note is already the right length and the pattern shows it.
    const auto framesFor = [](const std::string & phrase, size_t line, double noteBeats) {
        auto sequencer = makeSequencer(phrase);
        sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
        sequencer.setSyncMode(SpeechSequencer::SyncMode::Fit);
        sequencer.setLengthBeats(4.0);
        sequencer.setNoteBeats(noteBeats);
        for (size_t i = 0; i <= line; i++) {
            sequencer.trigger();
            if (i != line) {
                utteranceFrames(sequencer);
            }
        }
        return utteranceFrames(sequencer);
    };

    // At 120 bpm a beat is half a second, so two beats is one second whichever line it carries.
    const double beatFrames = 60.0 / 120.0 * SampleRate;
    const auto shortLine = framesFor("hi. I never wanted to say goodbye", 0, 2.0);
    const auto longLine = framesFor("hi. I never wanted to say goodbye", 1, 6.0);

    QVERIFY2(std::abs(static_cast<double>(shortLine) - 2.0 * beatFrames) < beatFrames * 0.05,
             qPrintable(QString::number(shortLine) + " frames for two beats"));
    QVERIFY2(std::abs(static_cast<double>(longLine) - 6.0 * beatFrames) < beatFrames * 0.05,
             qPrintable(QString::number(longLine) + " frames for six beats"));
}

void SpeechTest::test_sequencer_lineMode_fitMode_withoutANote_shouldFallBackToLength()
{
    // Live play has no timeline to measure a note against, and neither has a note whose note-off
    // was dropped before it reached the device. Length is what Fit spans then.
    auto sequencer = makeSequencer("hi. go");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Fit);
    sequencer.setLengthBeats(3.0);
    sequencer.setNoteBeats(std::nullopt);
    sequencer.trigger();

    const double beatFrames = 60.0 / 120.0 * SampleRate;
    const auto frames = utteranceFrames(sequencer);
    QVERIFY2(std::abs(static_cast<double>(frames) - 3.0 * beatFrames) < beatFrames * 0.05,
             qPrintable(QString::number(frames) + " frames for three beats"));
}

void SpeechTest::test_sequencer_lineMode_gridMode_shouldGiveEachSyllableOneDivision()
{
    // Grid is the other answer to uneven lines: the syllables march at the division, so a long line
    // simply takes longer than a short one.
    const auto framesFor = [](size_t line) {
        auto sequencer = makeSequencer("hi. hello world");
        sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
        sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);
        sequencer.setDivisionBeats(0.5);
        for (size_t i = 0; i <= line; i++) {
            sequencer.trigger();
            if (i != line) {
                utteranceFrames(sequencer);
            }
        }
        return utteranceFrames(sequencer);
    };

    // "hi" is one syllable and "hello world" three, at half a beat each.
    const double halfBeat = 0.5 * 60.0 / 120.0 * SampleRate;
    QVERIFY2(std::abs(static_cast<double>(framesFor(0)) - halfBeat) < halfBeat * 0.1, "one division");
    QVERIFY2(std::abs(static_cast<double>(framesFor(1)) - 3.0 * halfBeat) < halfBeat * 0.1, "three divisions");
}

void SpeechTest::test_sequencer_noteBeats_shouldNotReachTheOtherTriggerModes()
{
    // Nothing about Phrase or Step moves when a note happens to carry a length. Only Line mode has
    // an utterance that was meant to fit inside one.
    const auto framesFor = [](SpeechSequencer::TriggerMode mode) {
        auto sequencer = makeSequencer("hello world");
        sequencer.setTriggerMode(mode);
        sequencer.setSyncMode(SpeechSequencer::SyncMode::Fit);
        sequencer.setLengthBeats(2.0);
        sequencer.setNoteBeats(8.0);
        sequencer.trigger();
        return utteranceFrames(sequencer);
    };

    const double beatFrames = 60.0 / 120.0 * SampleRate;
    for (auto && mode : { SpeechSequencer::TriggerMode::Phrase, SpeechSequencer::TriggerMode::Step }) {
        const auto frames = framesFor(mode);
        QVERIFY2(std::abs(static_cast<double>(frames) - 2.0 * beatFrames) < beatFrames * 0.05,
                 qPrintable(QString::number(frames) + " frames, expected Length rather than the note"));
    }
}

void SpeechTest::test_sequencer_setCursor_shouldPlaceTheNextTrigger()
{
    // What the player seeds, so that starting from the middle of a song speaks the line the note
    // count says rather than whichever one the last run left behind.
    auto sequencer = makeSequencer("hi. go. up");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Grid);

    sequencer.setCursor(2);
    QCOMPARE(sequencer.lineCursor(), size_t { 2 });
    sequencer.trigger();
    QCOMPARE(spokenNames(sequencer), (std::vector<std::string> { "AH", "P" }));

    // And it wraps, so a count from the top of a long song still names a line.
    sequencer.setCursor(4);
    QCOMPARE(sequencer.lineCursor(), size_t { 1 });
}

void SpeechTest::test_sequencer_lineMode_heldNote_shouldNotSustain()
{
    // A line is an event and runs to its end. Only a Step-mode syllable holds its vowel for the
    // length of the note, because there the note is what the syllable is being sung on.
    auto sequencer = makeSequencer("hi. go");
    sequencer.setTriggerMode(SpeechSequencer::TriggerMode::Line);
    sequencer.setSyncMode(SpeechSequencer::SyncMode::Free);
    sequencer.trigger();

    size_t frames = 0;
    while (sequencer.advance() && frames < static_cast<size_t>(SampleRate * 10)) {
        frames++;
    }
    QVERIFY(!sequencer.isActive());
}

void SpeechTest::test_device_utteranceEnd_shouldNotCollapseToSilence_data()
{
    QTest::addColumn<int>("engine");
    QTest::addColumn<int>("mode");

    for (int engine = 0; engine <= 1; engine++) {
        for (int mode = 0; mode <= 2; mode++) {
            QTest::newRow(qPrintable(QString("%1 engine, mode %2").arg(engine == 0 ? "legacy" : "modern").arg(mode)))
              << engine << mode;
        }
    }
}

void SpeechTest::test_device_utteranceEnd_shouldNotCollapseToSilence()
{
    QFETCH(int, engine);
    QFETCH(int, mode);

    // The output fade exists so that a phrase running out, or a note being let go of, is not a step
    // to zero. It used to be multiplied into a sample that had already been forced to zero the
    // moment the sequencer went quiet, so it faded silence and covered nothing: the waveform stopped
    // wherever it happened to be -- measured at a fifth of full scale in one sample at the end of a
    // syllable -- and a step is a click however short the fade after it is.
    //
    // Stated as a collapse rather than as a step size, because a step is also what a loud waveform
    // does at its steepest and the two are only told apart by what follows: a waveform goes on, and
    // a cut does not.
    SpeechDevice device { "Speech" };
    device.setVoiceEngine(engine);
    device.setTriggerMode(mode);
    device.processMidiNoteOn(48, 100);

    std::vector<double> mono;
    for (int i = 0; i < 20; i++) {
        const auto rendered = renderDevice(device, 512);
        for (size_t k = 0; k < rendered.size(); k += 2) {
            mono.push_back(rendered[k]);
        }
    }
    device.processMidiNoteOff(48);
    while (device.hasActiveAudio() && mono.size() < static_cast<size_t>(SampleRate * 8)) {
        const auto rendered = renderDevice(device, 512);
        for (size_t k = 0; k < rendered.size(); k += 2) {
            mono.push_back(rendered[k]);
        }
    }

    double peak = 0.0;
    for (auto && sample : mono) {
        peak = std::max(peak, std::abs(sample));
    }
    QVERIFY(peak > 0.001);

    constexpr size_t after = 32;
    for (size_t i = 0; i + after < mono.size(); i++) {
        if (std::abs(mono[i]) < peak * 0.05) {
            continue;
        }
        double loudest = 0.0;
        for (size_t k = i + 1; k <= i + after; k++) {
            loudest = std::max(loudest, std::abs(mono[k]));
        }
        QVERIFY2(loudest > std::abs(mono[i]) * 0.05,
                 qPrintable(QString("collapsed from %1 to %2 at frame %3").arg(mono[i]).arg(loudest).arg(i)));
    }
}

void SpeechTest::test_device_noteOn_shouldProduceAudio()
{
    SpeechDevice device { "Speech" };
    QVERIFY(!device.hasActiveAudio());

    device.processMidiNoteOn(60, 100);
    const auto rendered = renderDevice(device, 8192);
    QVERIFY(peakAmplitude(rendered) > 0.001);
    QVERIFY(device.hasActiveAudio());
}

void SpeechTest::test_device_loudness_shouldMatchTheRestOfTheRack()
{
    const auto loudness = [](Device & device, size_t maxFrames) {
        std::vector<double> mono;
        while (mono.size() < maxFrames && (device.hasActiveAudio() || mono.empty())) {
            const auto block = renderDevice(device, 1024);
            for (size_t i = 0; i < block.size(); i += 2) {
                mono.push_back(block[i]);
            }
        }
        double sum = 0.0;
        for (auto && sample : mono) {
            sum += sample * sample;
        }
        return std::sqrt(sum / std::max<size_t>(1, mono.size()));
    };

    SpeechDevice speech { "Speech" };
    speech.setPhrase("I will destroy the whole world");
    speech.processMidiNoteOn(60, 100);
    const double spoken = loudness(speech, static_cast<size_t>(SampleRate * 12));

    SynthDevice synth { "Synth" };
    synth.processMidiNoteOn(60, 100);
    const double played = loudness(synth, static_cast<size_t>(SampleRate * 2));

    // Against loudness, not peaks. Matched peak for peak the device came out 10 dB quieter than the
    // rest of the rack in practice, because a held note has a crest factor near 5 dB and a spoken
    // phrase near 13 -- speech is mostly the quieter things between the vowels. A fader is set by
    // what a thing sounds like, so this is the comparison that decides whether it sits in a mix.
    const double difference = 20.0 * std::log10(spoken / played);
    QVERIFY2(std::abs(difference) < 6.0, qPrintable(QString::number(difference, 'f', 1) + " dB against a synth"));
}

void SpeechTest::test_device_velocitySensitivity_shouldScaleTheLevel_data()
{
    QTest::addColumn<double>("sensitivity");
    QTest::addColumn<double>("expected");

    // 1 - sensitivity + sensitivity * velocity, the formula the other devices use. Soft is velocity
    // 32 against loud at 127, so the ratio the level should fall by is that of the two velocities
    // put through it.
    const double soft = 32.0 / 127.0;
    QTest::newRow("off") << 0.0 << 1.0;
    QTest::newRow("half") << 0.5 << (1.0 - 0.5 + 0.5 * soft);
    QTest::newRow("full") << 1.0 << soft;
}

void SpeechTest::test_device_velocitySensitivity_shouldScaleTheLevel()
{
    QFETCH(double, sensitivity);
    QFETCH(double, expected);

    const auto peakAt = [sensitivity](uint8_t velocity) {
        SpeechDevice device { "Speech" };
        device.setPhrase("/aa/");
        device.setVelocitySensitivity(static_cast<float>(sensitivity));
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
        device.processMidiNoteOn(60, velocity);
        renderDevice(device, 8192);
        return peakAmplitude(renderDevice(device, 16384));
    };

    const double ratio = peakAt(32) / peakAt(127);
    QVERIFY2(std::abs(ratio - expected) < 0.03, qPrintable(QString::number(ratio, 'f', 3) + " against " + QString::number(expected, 'f', 3)));
}

void SpeechTest::test_device_velocitySensitivity_shouldDefaultToHalf()
{
    SpeechDevice device { "Speech" };
    QVERIFY(std::abs(device.velocitySensitivity() - 0.5f) < 0.001f);
}

void SpeechTest::test_device_noteOn_shouldFollowTheNotePitch()
{
    const auto pitchOf = [](uint8_t note) {
        SpeechDevice device { "Speech" };
        device.setPhrase("/aa/");
        device.setIntonation(0.0f);
        device.setVibratoDepth(0.0f);
        // Step mode holds its final vowel for as long as the note is down, which is the only way to
        // get a steady tone long enough to measure a pitch from.
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
        device.processMidiNoteOn(note, 100);
        renderDevice(device, 4096); // Let the level glide arrive before measuring.
        return fundamentalFrequency(renderDevice(device, 32768));
    };

    // Two octaves apart, so nothing but the note itself could account for the difference.
    const auto low = pitchOf(36);
    const auto high = pitchOf(60);
    QVERIFY2(std::abs(low - 65.4) < 3.0, qPrintable(QString::number(low)));
    QVERIFY2(std::abs(high - 261.6) < 8.0, qPrintable(QString::number(high)));
}

void SpeechTest::test_device_stressedSyllable_shouldTakeAPitchAccent()
{
    const auto pitchOfPhrase = [](float intonation, size_t syllable) {
        SpeechDevice device { "Speech" };
        // "de-STROY": the second syllable is the stressed one.
        device.setPhrase("destroy");
        device.setIntonation(intonation);
        device.setVibratoDepth(0.0f);
        device.setRate(0.0f); // Slowest, so each syllable is long enough to measure a pitch from.
        device.processMidiNoteOn(60, 100);

        std::vector<double> rendered;
        while (device.hasActiveAudio() && rendered.size() < static_cast<size_t>(SampleRate * 8)) {
            const auto block = renderDevice(device, 2048);
            rendered.insert(rendered.end(), block.begin(), block.end());
        }
        // Frames, not samples: the buffer is interleaved stereo.
        const size_t frames = rendered.size() / 2;
        const size_t from = syllable == 0 ? frames / 8 : frames * 5 / 8;
        return fundamentalFrequency(std::vector<double>(rendered.begin() + static_cast<long>(from * 2),
                                                        rendered.begin() + static_cast<long>(std::min(frames, from + frames / 4) * 2)));
    };

    // A pitch accent is the other half of what marks stress, the first half being length. With the
    // intonation control at zero there is no contour at all, so the two syllables must agree.
    const double weakFlat = pitchOfPhrase(0.0f, 0);
    const double strongFlat = pitchOfPhrase(0.0f, 1);
    QVERIFY(weakFlat > 0.0 && strongFlat > 0.0);
    QVERIFY2(std::abs(strongFlat - weakFlat) < weakFlat * 0.03, qPrintable(QString::number(weakFlat) + " vs " + QString::number(strongFlat)));

    const double weak = pitchOfPhrase(1.0f, 0);
    const double strong = pitchOfPhrase(1.0f, 1);
    QVERIFY2(strong > weak, qPrintable(QString::number(weak) + " -> " + QString::number(strong)));
}

void SpeechTest::test_device_stressedSyllable_shouldBeReachedGradually()
{
    // "MO-ney", whose every phoneme is voiced, so the fundamental can be tracked right through it
    // without a stop's silence or a fricative's noise breaking the measurement. The stress is on the
    // first syllable, so the contour asks for the accent and then drops it.
    SpeechDevice device { "Speech" };
    device.setPhrase("money");
    device.setIntonation(1.0f);
    device.setRate(0.0f);
    // What is under test is the contour, and the glottal source's jitter is deliberate roughness on
    // top of it: at the default depth it puts some 15 cents of wander between two adjacent windows,
    // which is measurement noise here however much it is the point elsewhere.
    device.setVoicePerturbation(0.0f);
    device.processMidiNoteOn(48, 100);

    std::vector<double> rendered;
    while (device.hasActiveAudio() && rendered.size() < static_cast<size_t>(SampleRate * 8)) {
        const auto block = renderDevice(device, 1024);
        rendered.insert(rendered.end(), block.begin(), block.end());
    }

    const size_t frames = rendered.size() / 2;
    const auto hop = static_cast<size_t>(SampleRate * 0.020);
    const auto window = static_cast<size_t>(SampleRate * 0.060);

    // Which window each measurement came from is kept with it. A dropped one leaves its neighbours
    // 40 ms apart rather than 20, and a step measured across that gap is twice the size through no
    // fault of the contour -- which is how a perfectly good glide reads as a jump.
    std::vector<std::pair<size_t, double>> track;
    for (size_t from = 0, index = 0; from + window < frames; from += hop, index++) {
        const double f0 = preciseFundamental(std::vector<double>(rendered.begin() + static_cast<long>(from * 2),
                                                                 rendered.begin() + static_cast<long>((from + window) * 2)));
        // A nasal's murmur sits near the fundamental and an autocorrelation will now and then lock
        // an octave off it. A contour never moves that far, so anything out here is the measurement
        // failing rather than the pitch.
        if (f0 > 0.0 && std::abs(1200.0 * std::log2(f0 / 130.8128)) < 700.0) {
            track.emplace_back(index, f0);
        }
    }
    QVERIFY(track.size() > 8);

    double largestStep = 0.0;
    for (size_t i = 1; i < track.size(); i++) {
        if (track[i].first != track[i - 1].first + 1) {
            continue;
        }
        largestStep = std::max(largestStep, std::abs(1200.0 * std::log2(track[i].second / track[i - 1].second)));
    }
    const auto [low, high] = std::ranges::minmax(track | std::views::transform([](const auto & point) { return point.second; }));
    const double range = 1200.0 * std::log2(high / low);

    // The accent has to be there to be gradual about: at full intonation it is three semitones, on
    // top of the two the phrase falls by as it goes.
    QVERIFY2(range > 350.0, qPrintable(QString::number(range, 'f', 1) + " cents of range"));

    // And no 20 ms of it may cover the whole accent. Measured, the step is 300 cents without the
    // glide and under 100 with it, so this sits between the two rather than at either.
    QVERIFY2(largestStep < 150.0, qPrintable(QString::number(largestStep, 'f', 1) + " cents in one step, over a range of " + QString::number(range, 'f', 1)));
}

void SpeechTest::test_device_noteOn_shouldLandOnThePitchAtOnce()
{
    // The accent glides, but a note does not: a note is the melody the user wrote, and a melody
    // whose every note slides in from the one before it is out of tune for as long as the slide
    // lasts. Measured over the first 43 ms, which is inside the glide's own time constant.
    SpeechDevice device { "Speech" };
    device.setPhrase("/aa/");
    device.setIntonation(0.0f);
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));

    // An octave below first, so a glide from the previous note would be audible in the measurement.
    device.processMidiNoteOn(48, 100);
    renderDevice(device, 8192);
    device.processMidiNoteOn(60, 100);

    const double measured = preciseFundamental(renderDevice(device, 2048));
    const double cents = 1200.0 * std::log2(measured / 261.6256);
    QVERIFY2(std::abs(cents) < 20.0, qPrintable(QString::number(cents, 'f', 1) + " cents at " + QString::number(measured, 'f', 2) + " Hz"));
}

void SpeechTest::test_device_flutter_shouldKeepTheFundamentalMoving()
{
    // Every real voice wanders; an oscillator does not, and a fundamental held to the sample is most
    // of what makes one sound synthetic. The flutter is three sinusoids at rates with no common
    // period, so what it adds is an instability rather than a modulation -- which is why this
    // asserts both halves: it has to move, and it has to move too little to be heard as vibrato.
    SpeechDevice device { "Speech" };
    device.setPhrase("/aa/");
    device.setIntonation(0.0f);
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
    device.processMidiNoteOn(60, 100);
    renderDevice(device, 8192); // Let the level arrive before measuring.

    std::vector<double> measured;
    for (int window = 0; window < 12; window++) {
        measured.push_back(preciseFundamental(renderDevice(device, 4096)));
    }

    const auto [low, high] = std::ranges::minmax(measured);
    QVERIFY(low > 0.0);
    const double cents = 1200.0 * std::log2(high / low);
    QVERIFY2(cents > 1.0, qPrintable(QString::number(cents, 'f', 2) + " cents of flutter"));
    QVERIFY2(cents < 20.0, qPrintable(QString::number(cents, 'f', 2) + " cents of flutter"));
}

void SpeechTest::test_device_vibratoDepth_shouldDefaultToOff()
{
    // A speaking voice has no vibrato: it is a thing a singer does on purpose, and a regular
    // modulation on top of a contour that already moves reads as a warble rather than as a voice.
    // The flutter is what a voice has instead, and it is not a control.
    SpeechDevice device { "Speech" };
    QCOMPARE(device.vibratoDepth(), 0.0f);
}

void SpeechTest::test_device_tuning_shouldBeExact_data()
{
    QTest::addColumn<int>("note");

    // Three octaves of the range a voice is played over.
    for (auto && note : { 36, 43, 48, 55, 60, 67, 72 }) {
        QTest::newRow(QString::number(note).toUtf8()) << note;
    }
}

void SpeechTest::test_device_tuning_shouldBeExact()
{
    QFETCH(int, note);

    SpeechDevice device { "Speech" };
    device.setPhrase("/aa/");
    // Intonation and vibrato both move the pitch on purpose -- a phrase falls as it goes and a
    // stressed syllable is lifted -- so tuning is what is left when neither is applied.
    device.setIntonation(0.0f);
    device.setVibratoDepth(0.0f);
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
    device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
    device.processMidiNoteOn(static_cast<uint8_t>(note), 100);

    renderDevice(device, 8192); // Let the level arrive before measuring.
    const double measured = preciseFundamental(renderDevice(device, 65536));
    const double expected = 440.0 * std::pow(2.0, (note - 69) / 12.0);
    const double cents = 1200.0 * std::log2(measured / expected);

    // A cent is already far below anything audible; the measurement itself is good to a few
    // hundredths, so this is as tight as the test can honestly be.
    QVERIFY2(std::abs(cents) < 1.0, qPrintable(QString::number(cents, 'f', 3) + " cents at " + QString::number(measured, 'f', 2) + " Hz"));
}

void SpeechTest::test_device_voiceType_shouldRaiseTheFormants()
{
    const auto firstFormant = [](int type) {
        SpeechDevice device { "Speech" };
        device.setPhrase("/aa/");
        device.setVoiceType(type);
        device.setIntonation(0.0f);
        device.setVibratoDepth(0.0f);
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
        device.processMidiNoteOn(48, 100);
        renderDevice(device, 8192);
        return spectralPeak(renderDevice(device, 65536), 300.0, 1400.0);
    };

    // A woman's tract is about a sixth shorter, which lifts every formant by about that much. The
    // note is held the same on purpose: this is the part of the difference that is not pitch.
    const double male = firstFormant(0);
    const double female = firstFormant(1);
    QVERIFY2(female > male * 1.08, qPrintable(QString::number(male, 'f', 0) + " -> " + QString::number(female, 'f', 0) + " Hz"));
}

void SpeechTest::test_device_voiceType_everyType_shouldSpeak_data()
{
    QTest::addColumn<int>("type");

    QTest::newRow("male") << 0;
    QTest::newRow("female") << 1;
    QTest::newRow("child") << 2;
    QTest::newRow("deep") << 3;
    QTest::newRow("breathy") << 4;
    QTest::newRow("giant") << 5;
    QTest::newRow("elder") << 6;
    QTest::newRow("alien") << 7;
    QTest::newRow("monster") << 8;
}

void SpeechTest::test_device_voiceType_everyType_shouldSpeak()
{
    QFETCH(int, type);

    // A type whose settings put the source outside what the pulse can make would go silent rather
    // than sound wrong, and silence is the one failure nobody notices while auditioning presets.
    SpeechDevice device { "Speech" };
    device.setVoiceType(type);
    device.processMidiNoteOn(57, 100);

    QVERIFY(peakAmplitude(renderDevice(device, 16384)) > 0.001);
    QVERIFY(device.hasActiveAudio());
}

void SpeechTest::test_device_voiceType_shouldSeparateTheVoiceQualities()
{
    // What two numbers could not do. Before the glottal source, every type was the same larynx at a
    // different tract length, and the whole pressed-to-breathy axis measured 1.3 dB wide.
    const auto balance = [](int type) {
        SpeechDevice device { "Speech" };
        device.setVoiceType(type);
        return firstToSecondHarmonic(heldVowel(device, 57), 220.0);
    };

    const double deep = balance(3);
    const double male = balance(0);
    const double breathy = balance(4);

    QVERIFY2(male > deep + 2.0, qPrintable(QString("deep %1 dB, male %2 dB").arg(deep).arg(male)));
    QVERIFY2(breathy > male + 6.0, qPrintable(QString("male %1 dB, breathy %2 dB").arg(male).arg(breathy)));
}

void SpeechTest::test_device_femaleVoice_shouldBeBrighterThanTheMale()
{
    // The bug the glottal source was added to fix. A woman's tract is shorter, so on the same vowel
    // at the same note her voice is the brighter of the two. What made the old female voice fail to
    // read as one is that the two settings carrying her fought: the shorter tract brightened and the
    // extra rolloff darkened, and measured together she came out *darker* than the man.
    const auto brightness = [](int type) {
        SpeechDevice device { "Speech" };
        device.setVoiceType(type);
        return spectralCentroid(heldVowel(device, 57));
    };

    const double male = brightness(0);
    const double female = brightness(1);
    QVERIFY2(female > male, qPrintable(QString("male %1 Hz, female %2 Hz").arg(male).arg(female)));
}

void SpeechTest::test_device_voiceEngine_shouldDefaultToTheGlottalSource()
{
    // A device made now gets the new voice; only a project that predates it asks for the old one,
    // and it asks by carrying no voiceEngine at all.
    SpeechDevice device { "Speech" };
    QCOMPARE(device.voiceEngine(), 1);
}

void SpeechTest::test_device_voiceEngine_shouldNotChangeTheLevel()
{
    // Turning the switch changes how the voice is made, not how loud it is. A user comparing the two
    // has to be hearing a voice change rather than a level change, or the louder one simply wins.
    const auto loudness = [](int engine) {
        SpeechDevice device { "Speech" };
        device.setVoiceEngine(engine);
        device.processMidiNoteOn(57, 100);
        std::vector<double> mono;
        while (mono.size() < static_cast<size_t>(SampleRate * 4) && (device.hasActiveAudio() || mono.empty())) {
            const auto block = renderDevice(device, 1024);
            for (size_t i = 0; i < block.size(); i += 2) {
                mono.push_back(block[i]);
            }
        }
        double sum = 0.0;
        for (auto && sample : mono) {
            sum += sample * sample;
        }
        return std::sqrt(sum / static_cast<double>(std::max<size_t>(1, mono.size())));
    };

    const double difference = 20.0 * std::log10(loudness(1) / loudness(0));
    QVERIFY2(std::abs(difference) < 1.0, qPrintable(QString::number(difference, 'f', 2) + " dB"));
}

void SpeechTest::test_device_openness_shouldChangeTheHarmonicBalance()
{
    // The control the sawtooth had no way to offer. Half travel is whatever the voice type chose, so
    // the two ends are a deviation from a voice rather than two different voices.
    const auto balance = [](float openness) {
        SpeechDevice device { "Speech" };
        device.setOpenQuotient(openness);
        return firstToSecondHarmonic(heldVowel(device, 57), 220.0);
    };

    const double pressed = balance(0.0f);
    const double breathy = balance(1.0f);
    QVERIFY2(breathy > pressed + 6.0, qPrintable(QString("pressed %1 dB, breathy %2 dB").arg(pressed).arg(breathy)));
}

void SpeechTest::test_device_legacyEngine_shouldIgnoreThePerturbation()
{
    // Jitter is the other half of what the new engine adds, and a project saved before it existed
    // must not acquire any. It is forced to zero on the legacy path rather than merely defaulted
    // there, so that neither the control nor a voice type carrying one can leak it in -- which is
    // stated here as the output being the same sample for sample however far the control is turned.
    const auto render = [](int engine, float perturbation) {
        SpeechDevice device { "Speech" };
        device.setVoiceEngine(engine);
        device.setVoicePerturbation(perturbation);
        return heldVowel(device, 57);
    };

    QCOMPARE(render(0, 1.0f), render(0, 0.0f));
    QVERIFY(render(1, 1.0f) != render(1, 0.0f));
}

void SpeechTest::test_device_legacyEngine_shouldMatchTheSourceItReplaced()
{
    // The whole of the backwards-compatibility guarantee, pinned to a number.
    //
    // These were measured on the commit before the glottal source existed, by rendering the default
    // phrase through the device exactly as below. A song saved against that build has to go on
    // sounding the way it did, and "the legacy branch is untouched" is an argument about code that
    // stops being true the moment somebody edits the shared path by accident. This is the assertion
    // that notices.
    //
    // If this fails, the legacy voice has moved and some project somewhere now sounds different.
    // Fix the cause -- do not re-measure the constants.
    //
    // The tolerance is set by how far two machines disagree, not by what is audible. The device
    // runs the phrase through sin, tan, pow and exp2 some forty-five thousand times, and those are
    // libm's to round: the same source measured 2e-5 apart in relative terms on two build machines
    // against a first attempt at 4e-6, which failed on both. A real regression -- a coefficient, a
    // filter order, a branch taken differently -- moves this by percent rather than by parts per
    // hundred thousand, so a relative tolerance five times the observed spread still catches one.
    constexpr double referenceRms = 0.025627327;
    constexpr double referencePeak = 0.092176670;
    constexpr double tolerance = 1e-4;

    SpeechDevice device { "Speech" };
    device.setVoiceEngine(0);
    device.processMidiNoteOn(57, 100);

    std::vector<double> mono;
    while (mono.size() < static_cast<size_t>(SampleRate * 4) && (device.hasActiveAudio() || mono.empty())) {
        const auto block = renderDevice(device, 1024);
        for (size_t i = 0; i < block.size(); i += 2) {
            mono.push_back(block[i]);
        }
    }

    double sum = 0.0, peak = 0.0;
    for (auto && sample : mono) {
        sum += sample * sample;
        peak = std::max(peak, std::abs(sample));
    }
    const double rms = std::sqrt(sum / static_cast<double>(std::max<size_t>(1, mono.size())));

    QVERIFY2(std::abs(rms - referenceRms) < referenceRms * tolerance, qPrintable(QString::number(rms, 'f', 9)));
    QVERIFY2(std::abs(peak - referencePeak) < referencePeak * tolerance, qPrintable(QString::number(peak, 'f', 9)));
}

void SpeechTest::test_device_formantShift_shouldBeNeutralAtHalfTravel()
{
    const auto firstFormant = [](float shift, int type) {
        SpeechDevice device { "Speech" };
        device.setPhrase("/aa/");
        device.setVoiceType(type);
        device.setFormantShift(shift);
        device.setIntonation(0.0f);
        device.setVibratoDepth(0.0f);
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
        device.processMidiNoteOn(48, 100);
        renderDevice(device, 8192);
        return spectralPeak(renderDevice(device, 65536), 300.0, 1400.0);
    };

    // Half travel is no trim: the voice type alone decides the voice unless the user says otherwise.
    // /a/ has its first formant at 730 Hz, and the male type is the table's own voice.
    QVERIFY2(std::abs(firstFormant(0.5f, 0) - 730.0) < 80.0, qPrintable(QString::number(firstFormant(0.5f, 0), 'f', 0)));
    QVERIFY(firstFormant(1.0f, 0) > firstFormant(0.5f, 0));
    QVERIFY(firstFormant(0.0f, 0) < firstFormant(0.5f, 0));
}

void SpeechTest::test_device_lineCount_shouldCountSentences()
{
    SpeechDevice device { "Speech" };

    device.setPhrase("hello world");
    QCOMPARE(device.lineCount(), size_t { 1 });

    device.setPhrase("hello. world");
    QCOMPARE(device.lineCount(), size_t { 2 });

    // A comma is a pause inside a line, not a line of its own.
    device.setPhrase("hello, world");
    QCOMPARE(device.lineCount(), size_t { 1 });
}

void SpeechTest::test_device_noteIndexSeek_shouldBeWantedOnlyInLineMode()
{
    // The player renders the song twice to answer this, so a song with nothing counting notes in it
    // must not be asked to pay for it. Only Line mode holds a position the song does not carry.
    SpeechDevice device { "Speech" };
    device.setPhrase("hello. world");

    for (auto && mode : { SpeechSequencer::TriggerMode::Phrase, SpeechSequencer::TriggerMode::Step }) {
        device.setTriggerMode(static_cast<int>(mode));
        QVERIFY(!device.wantsNoteIndexSeek());
    }

    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
    QVERIFY(device.wantsNoteIndexSeek());
}

void SpeechTest::test_device_phrasePhonemes_shouldBreakPerLineOnlyInLineMode()
{
    // The readout says a different thing where lines mean something, and the same thing as before
    // everywhere else.
    SpeechDevice device { "Speech" };
    device.setPhrase("hi. go");

    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Phrase));
    const auto asPhrase = device.phrasePhonemes();
    QVERIFY(asPhrase.find('\n') == std::string::npos);

    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
    QVERIFY(device.phrasePhonemes().find('\n') != std::string::npos);

    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
    QCOMPARE(device.phrasePhonemes(), asPhrase);
}

void SpeechTest::test_device_phrase_shouldCompileOnAssignment()
{
    SpeechDevice device { "Speech" };
    QCOMPARE(device.phrase(), SpeechDevice::defaultPhrase());
    QVERIFY(!device.phrasePhonemes().empty());

    device.setPhrase("noteahead");
    QCOMPARE(device.phrase(), std::string { "noteahead" });
    QCOMPARE(device.phrasePhonemes(), std::string { "N OW T IY HH AX D" });
    QVERIFY(device.syllableCount() > 0);
}

void SpeechTest::test_device_emptyPhrase_shouldStaySilent()
{
    SpeechDevice device { "Speech" };
    device.setPhrase("");
    device.processMidiNoteOn(60, 100);
    QCOMPARE(peakAmplitude(renderDevice(device, 8192)), 0.0);
}

void SpeechTest::test_device_afterThePhrase_shouldGoInactive()
{
    SpeechDevice device { "Speech" };
    device.setPhrase("/aa/");
    device.processMidiNoteOn(60, 100);

    // A phrase is an event and runs to its end, so the device has to release the slot by itself
    // rather than waiting for a note off that may never come.
    for (int block = 0; block < 200 && device.hasActiveAudio(); block++) {
        renderDevice(device, 4096);
    }
    QVERIFY(!device.hasActiveAudio());
}

void SpeechTest::test_device_endOfPhrase_shouldNotStep()
{
    SpeechDevice device { "Speech" };
    device.setPhrase("/aa/");
    device.processMidiNoteOn(60, 100);

    std::vector<double> left;
    for (int block = 0; block < 60; block++) {
        const auto rendered = renderDevice(device, 4096);
        for (size_t i = 0; i < rendered.size(); i += 2) {
            left.push_back(rendered[i]);
        }
    }

    // The phrase running out must be a fade, not a step to zero, which would click.
    //
    // Measured against what the signal does while it is still speaking, rather than against a fixed
    // number: a sawtooth-excited bank steps once per period by its nature, and the question is only
    // whether the ending steps harder than that.
    const auto stepIn = [&](size_t from, size_t to) {
        double peak = 0.0;
        for (size_t i = std::max<size_t>(from, 1); i < std::min(to, left.size()); i++) {
            peak = std::max(peak, std::abs(left[i] - left[i - 1]));
        }
        return peak;
    };

    size_t lastSounding = left.size();
    while (lastSounding > 1 && std::abs(left[lastSounding - 1]) < 1.0e-5) {
        lastSounding--;
    }

    const double ending = stepIn(lastSounding > 4096 ? lastSounding - 4096 : 0, lastSounding + 4096);
    const double speaking = stepIn(4096, 12288);
    QVERIFY2(ending < speaking * 1.5, qPrintable(QString::number(ending) + " vs " + QString::number(speaking)));
}

void SpeechTest::test_device_fitMode_shouldFollowTheContextTempo()
{
    const auto framesAtBpm = [](double bpm) {
        SpeechDevice device { "Speech" };
        device.setPhrase("hello world");
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
        device.setSyncLength(16); // One bar of sixteenths.
        device.processMidiNoteOn(60, 100);

        size_t frames = 0;
        while (device.hasActiveAudio() && frames < static_cast<size_t>(SampleRate * 30)) {
            renderDevice(device, 512, bpm);
            frames += 512;
        }
        return frames;
    };

    // The tempo is read from the audio context per block rather than cached, so an offline render
    // follows the same tempo playback does. Halving it must double the phrase.
    const auto fast = framesAtBpm(160.0);
    const auto slow = framesAtBpm(80.0);
    QVERIFY2(std::abs(static_cast<double>(slow) / static_cast<double>(fast) - 2.0) < 0.15,
             qPrintable(QString::number(fast) + " -> " + QString::number(slow)));
}

void SpeechTest::test_device_midiCc_shouldReachTheParameters_data()
{
    QTest::addColumn<int>("controller");
    QTest::addColumn<QString>("name");

    // The four every device answers to, on the numbers the rack uses throughout.
    QTest::newRow("CC 7 fader") << 7 << "fader";
    QTest::newRow("CC 10 pan") << 10 << "pan";
    QTest::newRow("CC 74 LPF") << 74 << "lpfCutoff";
    QTest::newRow("CC 81 HPF") << 81 << "hpfCutoff";
}

void SpeechTest::test_device_midiCc_shouldReachTheParameters()
{
    QFETCH(int, controller);
    QFETCH(QString, name);

    SpeechDevice device { "Speech" };

    // Advertised, or nothing in the application offers it to the user.
    const auto available = device.availableMidiCcControllers();
    QVERIFY2(std::ranges::any_of(available, [controller](const MidiCcController & c) {
                 return c.number == controller;
             }),
             qPrintable(QString::number(controller)));

    const auto valueOf = [&] {
        const auto parameter = device.parameter(name.toStdString());
        return parameter ? parameter->get().value() : -1.0f;
    };

    device.processMidiCc(static_cast<uint8_t>(controller), 0, 0);
    const float low = valueOf();
    device.processMidiCc(static_cast<uint8_t>(controller), 127, 0);
    const float high = valueOf();

    QVERIFY2(high > low, qPrintable(name + ": " + QString::number(low) + " -> " + QString::number(high)));
}

void SpeechTest::test_device_midiCc_shouldNotAuthorTheProject()
{
    SpeechDevice device { "Speech" };
    const auto authored = device.parameter("lpfCutoff")->get().authoredValue();

    device.processMidiCc(74, 0, 0);

    // A CC writes the live layer only. Otherwise playing a song back would rewrite the patch it is
    // playing, and saving afterwards would keep whatever the automation last sent.
    QCOMPARE(device.parameter("lpfCutoff")->get().authoredValue(), authored);
    QVERIFY(device.parameter("lpfCutoff")->get().value() < authored);
}

void SpeechTest::test_device_midiCc_reset_shouldRestoreTheAuthoredValues()
{
    SpeechDevice device { "Speech" };
    const auto authored = device.parameter("hpfCutoff")->get().authoredValue();

    device.processMidiCc(81, 127, 0);
    QVERIFY(device.parameter("hpfCutoff")->get().value() > authored);

    // CC 121, Reset All Controllers: what the transport sends when it stops.
    device.processMidiCc(121, 0, 0);
    QCOMPARE(device.parameter("hpfCutoff")->get().value(), authored);
}

void SpeechTest::test_device_allNotesOff_shouldStopSpeaking()
{
    SpeechDevice device { "Speech" };
    device.processMidiNoteOn(60, 100);
    renderDevice(device, 4096);
    QVERIFY(device.hasActiveAudio());

    device.processMidiAllNotesOff();
    for (int block = 0; block < 20 && device.hasActiveAudio(); block++) {
        renderDevice(device, 4096);
    }
    QVERIFY(!device.hasActiveAudio());
}

void SpeechTest::test_device_reset_shouldRestoreTheDefaultPhrase()
{
    SpeechDevice device { "Speech" };
    device.setPhrase("something else");
    device.setIntonation(0.9f);
    device.reset();

    QCOMPARE(device.phrase(), SpeechDevice::defaultPhrase());
    QVERIFY(std::abs(device.intonation() - 0.4f) < 0.001f);
}

void SpeechTest::test_device_lineMode_overlappingNote_shouldRepitchNotAdvance()
{
    // Write the line as one long note on one column and the melody on another, and the melody must
    // move the pitch without fetching the next line. This is the whole of what makes a synced line
    // singable: before it, every note in the second column jumped a line ahead.
    SpeechDevice device { "Speech" };
    device.setPhrase("hi there. go away");
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
    QCOMPARE(device.lineCursor(), size_t { 0 });

    // The column holding the line.
    device.processMidiNoteOn(60, 100);
    QCOMPARE(device.lineCursor(), size_t { 1 });
    renderDevice(device, 4096);

    // The melody over it, while the first note is still down.
    device.processMidiNoteOn(67, 100);
    QCOMPARE(device.lineCursor(), size_t { 1 });
    device.processMidiNoteOff(67);
    device.processMidiNoteOn(69, 100);
    QCOMPARE(device.lineCursor(), size_t { 1 });

    // And the next line only once the column holding this one lets go.
    device.processMidiNoteOff(69);
    device.processMidiNoteOff(60);
    device.processMidiNoteOn(62, 100);
    QCOMPARE(device.lineCursor(), size_t { 0 });
}

void SpeechTest::test_device_lineMode_overlappingNote_shouldFollowTheNewPitch()
{
    const auto fundamentalAfter = [](uint8_t second) {
        SpeechDevice device { "Speech" };
        device.setPhrase("laa laa laa laa");
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
        device.setSyncLength(64);
        device.processMidiNoteOn(60, 100);
        renderDevice(device, 8192);
        device.processMidiNoteOn(second, 100);
        // Past the glide, which is at its default of none here, and past the contour smoothing.
        renderDevice(device, 8192);
        return preciseFundamental(renderDevice(device, 16384));
    };

    // A fifth up is a ratio of 1.5, and the declination pulls both ends down together.
    const auto lower = fundamentalAfter(60);
    const auto upper = fundamentalAfter(67);
    QVERIFY2(lower > 0.0 && upper > 0.0, qPrintable(QString::number(lower) + " / " + QString::number(upper)));
    const auto ratio = upper / lower;
    QVERIFY2(std::abs(ratio - 1.5) < 0.05, qPrintable(QString::number(ratio) + " instead of 1.5"));
}

void SpeechTest::test_device_lineMode_noteOff_whileAnotherHeld_shouldKeepSpeaking()
{
    // The melody column letting go of a note must not end the line the other column is holding.
    SpeechDevice device { "Speech" };
    device.setPhrase("this line is long enough to still be running");
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));

    device.processMidiNoteOn(60, 100);
    device.processMidiNoteOn(67, 100);
    renderDevice(device, 4096);
    device.processMidiNoteOff(67);
    QVERIFY(device.hasActiveAudio());
    QVERIFY(peakAmplitude(renderDevice(device, 4096)) > 0.001);
}

void SpeechTest::test_device_stepMode_overlappingNote_shouldStillAdvance()
{
    // Step mode is deliberately left out of the legato rule: every note there fetches the next
    // syllable, and a song written against that must go on doing what it did.
    SpeechDevice device { "Speech" };
    device.setPhrase("one two three four");
    device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));

    const auto first = device.syllableCursor();
    device.processMidiNoteOn(60, 100);
    const auto second = device.syllableCursor();
    QVERIFY(second != first);
    device.processMidiNoteOn(67, 100);
    QVERIFY(device.syllableCursor() != second);
}

void SpeechTest::test_device_portamento_shouldDefaultToOff()
{
    // A project saved before the control existed has to glide no more than it always did.
    SpeechDevice device { "Speech" };
    QCOMPARE(device.portamento(), 0.0f);
}

void SpeechTest::test_device_portamento_shouldGlideToTheNewNote()
{
    // How far the pitch has got a short way into the slide. With no portamento the note is reached
    // in one sample, so the two must differ; the glide is only heard on a note that slurs into an
    // utterance already being spoken, which is what the second note here does.
    const auto fundamentalJustAfter = [](float portamento) {
        SpeechDevice device { "Speech" };
        device.setPhrase("laa laa laa laa");
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Line));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Fit));
        device.setSyncLength(64);
        device.setPortamento(portamento);
        device.processMidiNoteOn(60, 100);
        renderDevice(device, 8192);
        device.processMidiNoteOn(72, 100);
        return preciseFundamental(renderDevice(device, 4096));
    };

    const auto immediate = fundamentalJustAfter(0.0f);
    const auto glided = fundamentalJustAfter(1.0f);
    QVERIFY2(immediate > 0.0 && glided > 0.0, qPrintable(QString::number(immediate) + " / " + QString::number(glided)));
    // Still on its way up an octave, so measurably below where the jump lands at once.
    QVERIFY2(glided < immediate * 0.9, qPrintable(QString::number(glided) + " vs " + QString::number(immediate)));
}

void SpeechTest::test_glottalSource_subharmonic_shouldPutEnergyAtHalfTheFundamental()
{
    // What separates a growl from a rough voice, measured where the difference is: a real component
    // at half the fundamental. Jitter at any depth leaves that band empty, because a wandering
    // period is not a doubled one.
    const auto halfToFull = [](double subharmonic, double jitter) {
        GlottalSource source;
        source.setSampleRate(SampleRate);
        source.setModel(GlottalSource::Model::Rosenberg);
        source.setFrequency(110.0);
        source.setSubharmonic(subharmonic);
        source.setJitter(jitter);
        source.reset();
        source.setFrequency(110.0);

        std::vector<double> mono;
        mono.reserve(65536);
        for (size_t i = 0; i < 65536; i++) {
            mono.push_back(source.nextSample());
        }
        return magnitudeNear(mono, 55.0) / std::max(1e-12, magnitudeNear(mono, 110.0));
    };

    const auto plain = halfToFull(0.0, 0.0);
    const auto rough = halfToFull(0.0, 0.012);
    const auto growl = halfToFull(0.55, 0.0);

    QVERIFY2(growl > 0.25, qPrintable(QString::number(growl)));
    // An order of magnitude over either, which is why the subharmonic had to be its own control.
    QVERIFY2(growl > plain * 10.0, qPrintable(QString::number(growl) + " vs " + QString::number(plain)));
    QVERIFY2(growl > rough * 10.0, qPrintable(QString::number(growl) + " vs " + QString::number(rough)));
}

void SpeechTest::test_device_voiceType_monster_shouldGrowl()
{
    const auto halfToFull = [](int type) {
        SpeechDevice device { "Speech" };
        device.setVoiceType(type);
        const auto rendered = heldVowel(device, 40);
        std::vector<double> mono;
        for (size_t i = 0; i < rendered.size(); i += 2) {
            mono.push_back(rendered[i]);
        }
        const auto f0 = fundamentalFrequency(rendered);
        return magnitudeNear(mono, f0 * 0.5) / std::max(1e-12, magnitudeNear(mono, f0));
    };

    const auto male = halfToFull(0);
    const auto monster = halfToFull(8);
    QVERIFY2(monster > male * 5.0, qPrintable(QString::number(monster) + " vs " + QString::number(male)));
}

void SpeechTest::test_device_voiceType_giant_shouldBeLargerThanTheDeep()
{
    // Size is the tract, not the note, so both are held on the same one: what is left is the part
    // of being big that pitch cannot stand in for.
    const auto firstFormant = [](int type) {
        SpeechDevice device { "Speech" };
        device.setPhrase("/aa/");
        device.setVoiceType(type);
        device.setIntonation(0.0f);
        device.setVibratoDepth(0.0f);
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
        device.processMidiNoteOn(48, 100);
        renderDevice(device, 8192);
        return spectralPeak(renderDevice(device, 65536), 300.0, 1400.0);
    };

    const auto deep = firstFormant(3);
    const auto giant = firstFormant(5);
    QVERIFY2(giant < deep * 0.92, qPrintable(QString::number(deep, 'f', 0) + " -> " + QString::number(giant, 'f', 0) + " Hz"));
}

void SpeechTest::test_device_voiceType_alien_shouldBeSmallerThanTheChild()
{
    const auto firstFormant = [](int type) {
        SpeechDevice device { "Speech" };
        device.setPhrase("/aa/");
        device.setVoiceType(type);
        device.setIntonation(0.0f);
        device.setVibratoDepth(0.0f);
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
        device.processMidiNoteOn(48, 100);
        renderDevice(device, 8192);
        return spectralPeak(renderDevice(device, 65536), 300.0, 1600.0);
    };

    const auto child = firstFormant(2);
    const auto alien = firstFormant(7);
    QVERIFY2(alien > child * 1.08, qPrintable(QString::number(child, 'f', 0) + " -> " + QString::number(alien, 'f', 0) + " Hz"));
}

void SpeechTest::test_device_sampleRate_shouldNotChangeTheVoice()
{
    // A song rendered at 44.1 kHz has to sound like the one played back at 48. Nothing in the voice
    // is allowed to be measured in samples rather than in seconds: a formant that moved with the
    // rate, or a filter whose corner did, would make the render a different instrument.
    struct Measured
    {
        double f1 {};
        double f2 {};
        double mid {};
        double high {};
    };

    const auto measure = [](double rate) {
        SpeechDevice device { "Speech" };
        device.setPhrase("/aa/");
        device.setIntonation(0.0f);
        device.setVibratoDepth(0.0f);
        device.setTriggerMode(static_cast<int>(SpeechSequencer::TriggerMode::Step));
        device.setSyncMode(static_cast<int>(SpeechSequencer::SyncMode::Free));
        device.processMidiNoteOn(48, 100);

        const auto renderAt = [&](uint32_t frames) {
            std::vector<double> buffer(frames * 2, 0.0);
            AudioContext context { std::span<double>(buffer.data(), buffer.size()), frames, static_cast<uint32_t>(rate), 120.0, {}, 1, false };
            device.processAudio(context);
            return buffer;
        };
        renderAt(8192);
        const auto rendered = renderAt(65536);

        std::vector<double> mono;
        for (size_t i = 0; i < rendered.size(); i += 2) {
            mono.push_back(rendered[i]);
        }
        constexpr int size = 32768;
        std::vector<double> re(size, 0.0), im(size, 0.0);
        for (int i = 0; i < size && static_cast<size_t>(i) < mono.size(); i++) {
            re[static_cast<size_t>(i)] = mono[static_cast<size_t>(i)] * (0.5 - 0.5 * std::cos(2.0 * M_PI * i / (size - 1)));
        }
        Fft::forward(re.data(), im.data(), size);

        const auto bandDb = [&](double low, double high) {
            double sum = 0.0;
            for (int bin = static_cast<int>(low * size / rate); bin <= static_cast<int>(high * size / rate) && bin < size / 2; bin++) {
                sum += re[bin] * re[bin] + im[bin] * im[bin];
            }
            return 10.0 * std::log10(std::max(1e-20, sum));
        };
        const auto peakIn = [&](double low, double high) {
            double best = 0.0;
            int at = 0;
            for (int bin = static_cast<int>(low * size / rate); bin <= static_cast<int>(high * size / rate) && bin < size / 2; bin++) {
                if (const double magnitude = std::hypot(re[bin], im[bin]); magnitude > best) {
                    best = magnitude;
                    at = bin;
                }
            }
            return at * rate / size;
        };
        return Measured { peakIn(300.0, 1200.0), peakIn(1200.0, 2400.0), bandDb(500.0, 2000.0), bandDb(2000.0, 6000.0) };
    };

    const auto at48 = measure(48000.0);
    const auto at44 = measure(44100.0);

    // A bin is about 1.5 Hz at 48 kHz, so a formant may land one or two bins away and no further.
    QVERIFY2(std::abs(at44.f1 - at48.f1) < at48.f1 * 0.01, qPrintable(QString::number(at48.f1) + " -> " + QString::number(at44.f1)));
    QVERIFY2(std::abs(at44.f2 - at48.f2) < at48.f2 * 0.01, qPrintable(QString::number(at48.f2) + " -> " + QString::number(at44.f2)));

    // The one honest difference is the noise floor: white noise drawn per sample carries its power
    // over a narrower band at the lower rate, which is 10*log10(48/44.1) = 0.37 dB and no more.
    QVERIFY2(std::abs(at44.mid - at48.mid) < 1.0, qPrintable(QString::number(at48.mid) + " -> " + QString::number(at44.mid)));
    QVERIFY2(std::abs(at44.high - at48.high) < 1.0, qPrintable(QString::number(at48.high) + " -> " + QString::number(at44.high)));
}

void SpeechTest::test_device_lfoLed_idle_shouldGoDark()
{
    SpeechDevice device { "Speech" };
    std::vector<double> buffer(2, 0.0);
    device.advanceIdle(AudioContext { std::span(buffer.data(), buffer.size()), 1, 48000 });
    QCOMPARE(device.lfoLed(0), -1.0f);
}

void SpeechTest::test_textToPhonemes_ibleSuffix_shouldReduceToSchwa()
{
    const auto incredible { textToPhonemes("incredible") };
    QCOMPARE(QString::fromStdString(phonemeNames(incredible)), QString { "IH N K R EH D AX B AX L" });
    QVERIFY(!incredible.at(0).stressed);
    QVERIFY(incredible.at(4).stressed); // EH in CRED

    const auto possible { textToPhonemes("possible") };
    QVERIFY(QString::fromStdString(phonemeNames(possible)).endsWith("AX B AX L"));

    // "bible" has no vowel before -ible, so the suffix rule does not match.
    const auto bible { textToPhonemes("bible") };
    QCOMPARE(QString::fromStdString(phonemeNames(bible)), QString { "B IH B AX L" });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(speech_test, noteahead::SpeechTest)
