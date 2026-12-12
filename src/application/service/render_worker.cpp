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

#include "render_worker.hpp"

#include "../../contrib/SimpleLogger/src/simple_logger.hpp"
#include "../../domain/dsp/dither.hpp"
#include "../../domain/effects/effect.hpp"
#include "../../domain/effects/effect_rack.hpp"
#include "../../domain/effects/master_calibration.hpp"
#include "../../domain/midi/midi_cc_data.hpp"
#include "../../domain/midi/pitch_bend_data.hpp"
#include "../../domain/tracker/event.hpp"
#include "../../domain/tracker/instrument.hpp"
#include "../../domain/tracker/note_data.hpp"
#include "../../domain/tracker/parameter_automation_target.hpp"
#include "../../domain/utility/loudness_analyzer.hpp"
#include "../../domain/utility/mix_advisor.hpp"
#include "../../domain/utility/spectrum_analyzer.hpp"
#include "../../domain/utility/stereo_analyzer.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../infra/audio/audio_file_recorder.hpp"
#include "../../infra/audio/backend/sndfile_reader.hpp"
#include "analysis_report_formatter.hpp"
#include "device_service.hpp"
#include "mixer_service.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace noteahead {

static const auto TAG = "RenderWorker";

namespace {

//! How long a block the render aims for when it can join event-free ticks together. Chosen to sit
//! in the same range as a real-time audio buffer: large enough that the per-block costs stop
//! dominating, small enough to keep the progress reporting and the trim clamp responsive.
constexpr double targetRenderBlockFrames { 2048.0 };

} // namespace

RenderWorker::RenderWorker(AudioEngineS audioEngine, DeviceServiceS deviceService, MixerServiceS mixerService, QObject * parent)
  : QObject { parent }
  , m_audioEngine { std::move(audioEngine) }
  , m_deviceService { std::move(deviceService) }
  , m_mixerService { std::move(mixerService) }
{
}

RenderWorker::~RenderWorker() = default;

void RenderWorker::setAudioFileReaderFactory(AudioFileReaderFactory factory)
{
    m_audioFileReaderFactory = std::move(factory);
}

void RenderWorker::cancel()
{
    m_cancelRequested = true;
}

void RenderWorker::resetCancel()
{
    m_cancelRequested = false;
}

bool RenderWorker::isCanceled() const
{
    return m_cancelRequested;
}

void RenderWorker::cleanupAfterRender()
{
    m_deviceService->processMidiAllNotesOff();
    m_audioEngine->reset();
    m_deviceService->clearAutomation();
    m_audioEngine->setMeasureDeviceOutputsOffline(false);
    m_audioEngine->setFastRender(false);
    m_audioEngine->setIsExclusive(false);
    m_isRendering = false;
}

void RenderWorker::render(const QString & fileName,
                          const noteahead::RenderWorker::EventList & events,
                          const noteahead::RenderWorker::Timing & timing,
                          quint64 maxTick,
                          quint32 sampleRate,
                          noteahead::RenderOptions options,
                          std::map<noteahead::AudioFileReader::TagType, std::string> tags)
{
    const auto bitDepth = options.bitDepth;
    const auto normalize = options.normalize;
    const auto analyze = options.analyze;
    const auto format = options.format;

    if (m_isRendering) {
        return;
    }

    if (isCanceled()) {
        juzzlin::L(TAG).info() << "Render canceled before start";
        emit canceled();
        return;
    }

    m_isRendering = true;

    juzzlin::L(TAG).info() << "Starting render to " << fileName.toStdString() << " events=" << events.size() << " maxTick=" << maxTick;

    // Isolate engine from real-time process
    m_audioEngine->setIsExclusive(true);
    m_audioEngine->setFastRender(options.fastRender);

    QString tempPath {};
    bool tempFileOpened { false };
    bool finalFileOpened { false };

    const auto finishCanceled = [&](const char * reason, AudioFileRecorder * activeRecorder = nullptr) {
        if (activeRecorder) {
            activeRecorder->abort();
        }
        if (tempFileOpened && !tempPath.isEmpty()) {
            QFile::remove(tempPath);
        }
        if (finalFileOpened) {
            QFile::remove(fileName);
        }
        cleanupAfterRender();
        juzzlin::L(TAG).info() << reason;
        emit canceled();
    };

    try {
        bool hasCalibrationPass { false };
        std::optional<size_t> firstConsumerSlot;
        auto & masterRack = m_deviceService->insertEffectRack();
        const auto masterEffects = masterRack.effects();
        if (options.calibrateMaster) {
            for (size_t i = 0; i < masterEffects.size(); i++) {
                const auto & effect = masterEffects[i];
                if (effect && effect->enabled() && std::dynamic_pointer_cast<MasterCalibrationConsumer>(effect)) {
                    hasCalibrationPass = true;
                    if (!firstConsumerSlot) {
                        firstConsumerSlot = i;
                    }
                }
            }
        }

        const double secondsPerTick = 60.0 / (static_cast<double>(timing.beatsPerMinute * timing.linesPerBeat * timing.ticksPerLine));
        const double samplesPerTick = secondsPerTick * sampleRate;
        const quint64 predictedFrames = static_cast<quint64>(std::llround(static_cast<double>(maxTick + 1) * samplesPerTick));
        const quint64 masterLatencyFrames = m_deviceService->masterLatencyFrames(static_cast<double>(sampleRate));

        bool canReusePreMaster { false };
        if (hasCalibrationPass && masterRack.enabled() && firstConsumerSlot) {
            constexpr quint64 MaxReuseFrames { 32ULL * 1024 * 1024 };
            bool hasPostConsumerSidechain { false };
            std::vector<const ParameterAutomationTarget *> postConsumerTargets;
            for (size_t i = *firstConsumerSlot; i < masterEffects.size(); i++) {
                if (const auto & effect = masterEffects[i]) {
                    postConsumerTargets.push_back(effect.get());
                    if (effect->enabled() && effect->sidechainSourceDeviceIndex().has_value()) {
                        hasPostConsumerSidechain = true;
                        break;
                    }
                }
            }

            bool hasPostConsumerAutomation { false };
            if (!hasPostConsumerSidechain && !postConsumerTargets.empty()) {
                for (const auto & event : events) {
                    if (const auto paramData = event->parameterData()) {
                        if (const auto target = paramData->target().lock()) {
                            if (std::ranges::find(postConsumerTargets, target.get()) != postConsumerTargets.end()) {
                                hasPostConsumerAutomation = true;
                                break;
                            }
                        }
                    }
                }
            }

            canReusePreMaster = !hasPostConsumerSidechain && !hasPostConsumerAutomation && !m_audioEngine->hasModulationSources() && (predictedFrames + masterLatencyFrames <= MaxReuseFrames);
        }

        const quint64 preLatencyFrames = canReusePreMaster ? masterRack.latencyFramesRange(static_cast<double>(sampleRate), 0, *firstConsumerSlot) : 0;
        const quint64 extraTrailingFrames = (canReusePreMaster && masterLatencyFrames > preLatencyFrames) ? (masterLatencyFrames - preLatencyFrames) : 0;

        std::vector<double> preMasterAudio;
        std::vector<quint32> preMasterBlockSizes;
        double progressBase { 0.0 };
        if (hasCalibrationPass) {
            QString calibrationStatus;
            runMasterCalibrationPass(events, timing, maxTick, sampleRate,
                                     options.oversampleFactor,
                                     0.0, 0.35, calibrationStatus,
                                     canReusePreMaster ? firstConsumerSlot : std::nullopt,
                                     canReusePreMaster ? &preMasterAudio : nullptr,
                                     extraTrailingFrames,
                                     canReusePreMaster ? &preMasterBlockSizes : nullptr);
            if (isCanceled()) {
                finishCanceled("Render canceled during master calibration");
                return;
            }
            juzzlin::L(TAG).info() << "Pre-render master calibration: " << calibrationStatus.toStdString();
            progressBase = 0.35;
        }

        std::map<quint64, std::vector<EventS>> eventMap {};
        if (!canReusePreMaster) {
            for (auto && event : events) {
                eventMap[event->tick()].push_back(event);
            }
        }

        // Normalizing is what needs two passes: the gain cannot be applied until the whole song has
        // been scanned for its peak, so the first pass goes to a float scratch file and the second
        // one applies the gain and encodes. Analyzing needs no such thing -- it reads the finished
        // file -- so an analyze-only render writes that file directly and skips a full write, a
        // full read and a full encode.
        QString renderPath = fileName;
        BitDepth actualBitDepth = bitDepth;
        if (normalize) {
            tempPath = QString { "%1/noteahead_temp_render_%2.wav" }
                         .arg(QDir::tempPath())
                         .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
            renderPath = tempPath;
            actualBitDepth = BitDepth::Float_32;
        }

        AudioFileRecorder recorder { m_audioFileReaderFactory ? m_audioFileReaderFactory() : nullptr };
        const quint32 channelCount = 2;
        const size_t recordingBufferSize = static_cast<size_t>(sampleRate) * channelCount * 10; // 10 seconds buffer
        const AudioFormat actualFormat = tempPath.isEmpty() ? format : AudioFormat::Wav;
        const BitDepth resolvedBitDepth = Dither::effectiveBitDepth(actualBitDepth, actualFormat);
        const bool useDither = tempPath.isEmpty() && Dither::appliesTo(options.ditherMode, resolvedBitDepth);
        Dither dither {};
        if (useDither) {
            dither.configure(options.ditherMode, resolvedBitDepth, channelCount);
        }
        // The scratch file is a WAV whatever the export format is; the final file is not. Tags go on
        // whichever of the two is the one being kept, which without a second pass is this one.
        recorder.start(renderPath.toStdString(), sampleRate, channelCount, recordingBufferSize, actualBitDepth,
                       actualFormat, useDither);
        if (tempPath.isEmpty()) {
            finalFileOpened = true;
        } else {
            tempFileOpened = true;
        }
        if (tempPath.isEmpty()) {
            for (const auto & [type, value] : tags) {
                recorder.setTag(type, value);
            }
        }

        m_audioEngine->setBpm(static_cast<float>(timing.beatsPerMinute));
        m_timing = timing;

        // A render has to be a function of the project and nothing else: the same song must come out
        // the same whatever the session did beforehand. Three things go into that, in this order.
        //
        // Notes first, so nothing is left ringing into the first tick.
        m_deviceService->processMidiAllNotesOff();
        // Then whatever MIDI CC left behind -- an automation from an earlier playback, a knob moved
        // on a controller, a track's own settings from a previous take. Every parameter goes back
        // to the value the project holds, which is the only state a render may start from.
        m_deviceService->clearAutomation();
        if (!hasCalibrationPass) {
            m_audioEngine->prime(sampleRate, options.oversampleFactor);
        }
        // And the audio itself: filters, delay lines, reverb tails.
        m_audioEngine->reset();

        // Now the song's own instrument settings, which are part of the project rather than of the
        // session. Playback applies these when the song is rewound; a render always does.
        // The events carry the instruments, so no extra plumbing is needed to find them.
        std::set<const Instrument *> applied;
        for (auto && event : events) {
            if (auto && instrument = event->instrument(); instrument && applied.insert(instrument.get()).second) {
                m_deviceService->applyInstrumentSettings(*instrument);
            }
        }

        double sampleCounter = 0.0;
        std::vector<double> audioBuffer {};
        std::vector<float> finalBuffer {};
        std::vector<int32_t> finalPcmBuffer {};

        quint64 totalFramesWritten = 0;
        const auto tenthsToFrames = [sampleRate](bool enabled, int seconds, int tenths) -> quint64 {
            return enabled ? static_cast<quint64>(seconds * 10 + tenths) * sampleRate / 10 : 0;
        };
        const quint64 targetTrimFrames = static_cast<quint64>(options.trimMinutes * 60 + options.trimSeconds) * sampleRate;
        const quint64 silenceFrames = tenthsToFrames(options.silence, options.silenceSeconds, options.silenceTenths);
        const quint64 requestedLeadInFrames = tenthsToFrames(options.leadIn, options.leadInSeconds, options.leadInTenths);
        const quint64 requestedFadeInFrames = tenthsToFrames(options.fadeIn, options.fadeInSeconds, options.fadeInTenths);
        const quint64 requestedFadeFrames = tenthsToFrames(options.fadeOut, options.fadeOutSeconds, options.fadeOutTenths);

        // Trimming fixes the length of the whole file, so the lead-in and the tail silence are both
        // carved out of it. Without it there is nothing to fit inside and they simply extend the file
        // past either end of the song. The prediction matches what the loop below writes to within a
        // single sample, which the fade's flat landing on zero absorbs.
        const quint64 targetTotalFrames = options.trim ? targetTrimFrames : requestedLeadInFrames + predictedFrames + silenceFrames;
        // A trim too short for both leaves a file of silence, the lead-in taking precedence.
        const quint64 leadInFrames = std::min(requestedLeadInFrames, targetTotalFrames);
        const quint64 audioEndFrames = std::max(leadInFrames, targetTotalFrames > silenceFrames ? targetTotalFrames - silenceFrames : 0);
        const quint64 fadeInEndFrames = std::min(leadInFrames + requestedFadeInFrames, audioEndFrames);
        const quint64 fadeInFrames = fadeInEndFrames - leadInFrames;
        const quint64 fadeStartFrames = audioEndFrames > requestedFadeFrames ? std::max(leadInFrames, audioEndFrames - requestedFadeFrames) : leadInFrames;
        // A fade longer than the music itself simply fades the whole of it.
        const quint64 fadeFrames = audioEndFrames - fadeStartFrames;
        // Only trimming and the tail silence fix the length of the file. A plain render still runs
        // for as long as it runs, so that a mispredicted end cannot truncate it.
        const bool hasFixedLength = options.trim || silenceFrames > 0;
        const bool applyFade = options.fadeIn || options.fadeOut;

        // Equal-power cosine: it leaves the music at full level and lands on zero with zero slope, so
        // being a sample off at either end cannot be heard. The fade in is the same curve mirrored,
        // and where the two overlap in a short song their gains multiply.
        const auto fadeGain = [&options, leadInFrames, fadeInEndFrames, fadeInFrames, fadeStartFrames, audioEndFrames, fadeFrames](quint64 frame) {
            double gain = 1.0;
            if (options.fadeIn && frame < fadeInEndFrames) {
                const double position = static_cast<double>(frame - leadInFrames) / static_cast<double>(fadeInFrames);
                gain *= 0.5 * (1.0 - std::cos(std::numbers::pi * position));
            }
            if (options.fadeOut) {
                if (frame >= audioEndFrames) {
                    return 0.0;
                }
                if (frame > fadeStartFrames) {
                    const double position = static_cast<double>(frame - fadeStartFrames) / static_cast<double>(fadeFrames);
                    gain *= 0.5 * (1.0 + std::cos(std::numbers::pi * position));
                }
            }
            return gain;
        };

        // A linear-phase master is late by its latency. The frames it owes are dropped from the start
        // and rendered on at the end, so the file starts with the song and is as long as it.
        quint64 latencyFramesToDrop = masterLatencyFrames;

        // Both the per-tick chunk and the sub-sample remainder below go out through this. Returns how
        // many frames went to the file.
        const auto convertAndPush = [&](size_t totalSamples, quint64 startFrame) -> quint64 {
            const quint64 dropped = std::min<quint64>(latencyFramesToDrop, totalSamples / 2);
            latencyFramesToDrop -= dropped;
            const size_t first = static_cast<size_t>(dropped) * 2;
            totalSamples -= first;
            if (useDither) {
                if (finalPcmBuffer.size() < totalSamples) {
                    finalPcmBuffer.resize(totalSamples);
                }
                for (size_t i = 0; i < totalSamples; i++) {
                    auto sample = audioBuffer[first + i];
                    if (applyFade) {
                        sample *= fadeGain(startFrame + i / 2);
                    }
                    finalPcmBuffer[i] = dither.quantizeToPcmInt32(std::clamp(sample, -1.0, 1.0), i % channelCount);
                }
                while (totalSamples > 0 && !recorder.pushPcm(finalPcmBuffer.data(), totalSamples)) {
                    if (isCanceled()) {
                        return 0;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds { 1 });
                }
            } else {
                for (size_t i = 0; i < totalSamples; i++) {
                    auto sample = audioBuffer[first + i];
                    if (applyFade) {
                        sample *= fadeGain(startFrame + i / 2);
                    }
                    // Clamp to prevent overflow when writing to PCM, but leave Float_32 alone
                    finalBuffer[i] = static_cast<float>(actualBitDepth == BitDepth::Float_32 ? sample : std::clamp(sample, -1.0, 1.0));
                }
                while (totalSamples > 0 && !recorder.push(finalBuffer.data(), totalSamples)) {
                    if (isCanceled()) {
                        return 0;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds { 1 });
                }
            }
            return totalSamples / 2;
        };

        // Silence goes to the file as it is, past the fades and the latency compensation: the
        // master's latency is owed by the song, not by the silence around it.
        const auto pushSilence = [&](quint64 frames) {
            std::vector<float> silenceBuffer(useDither ? 0 : 16384 * 2, 0.0f);
            std::vector<int32_t> silencePcmBuffer(useDither ? 16384 * 2 : 0, 0);
            quint64 framesLeft = frames;
            while (!isCanceled() && framesLeft > 0) {
                const size_t chunkFrames = std::min(static_cast<size_t>(framesLeft), size_t { 16384 });
                if (useDither) {
                    for (size_t i = 0; i < chunkFrames * 2; i++) {
                        silencePcmBuffer[i] = dither.quantizeToPcmInt32(0.0, i % channelCount);
                    }
                    while (!recorder.pushPcm(silencePcmBuffer.data(), chunkFrames * 2)) {
                        if (isCanceled()) {
                            break;
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds { 1 });
                    }
                } else {
                    while (!recorder.push(silenceBuffer.data(), chunkFrames * 2)) {
                        if (isCanceled()) {
                            break;
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds { 1 });
                    }
                }
                framesLeft -= chunkFrames;
            }
        };

        if (leadInFrames > 0) {
            pushSilence(leadInFrames);
            totalFramesWritten = leadInFrames;
        }

        if (canReusePreMaster) {
            const size_t rackCount = masterEffects.size();
            const quint64 preMasterFrames = preMasterAudio.size() / 2;
            const quint64 framesToReplay = hasFixedLength ? std::min(preMasterFrames, audioEndFrames - leadInFrames + masterLatencyFrames) : preMasterFrames;
            const quint64 chunkFramesLimit = static_cast<quint64>(targetRenderBlockFrames);
            quint64 offsetFrames = 0;
            quint64 lastReportedReplayFrame = 0;

            const auto replayChunk = [&](quint32 frames) {
                if (frames == 0) {
                    return;
                }
                const size_t totalSamples = static_cast<size_t>(frames) * 2;
                if (audioBuffer.size() < totalSamples) {
                    audioBuffer.resize(totalSamples);
                    finalBuffer.resize(totalSamples);
                }
                std::copy_n(preMasterAudio.data() + static_cast<size_t>(offsetFrames) * 2, totalSamples, audioBuffer.data());

                AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), frames, sampleRate };
                audioContext.bpm = static_cast<double>(timing.beatsPerMinute);
                audioContext.oversampleFactor = options.oversampleFactor;
                audioContext.offline = true;
                audioContext.startFrame = offsetFrames;
                masterRack.processInPlaceRange(audioContext, *firstConsumerSlot, rackCount);

                totalFramesWritten += convertAndPush(totalSamples, totalFramesWritten);
                offsetFrames += frames;

                if (offsetFrames - lastReportedReplayFrame >= 32768 || offsetFrames == framesToReplay) {
                    lastReportedReplayFrame = offsetFrames;
                    const double frac { framesToReplay > 0 ? static_cast<double>(offsetFrames) / static_cast<double>(framesToReplay) : 1.0 };
                    emit progressChanged(progressBase + (1.0 - progressBase) * frac);
                }
            };

            for (const quint32 recordedFrames : preMasterBlockSizes) {
                if (isCanceled() || offsetFrames >= framesToReplay) {
                    break;
                }
                const quint32 frames = static_cast<quint32>(std::min<quint64>(recordedFrames, framesToReplay - offsetFrames));
                replayChunk(frames);
            }

            while (!isCanceled() && offsetFrames < framesToReplay) {
                const quint32 frames = static_cast<quint32>(std::min<quint64>(chunkFramesLimit, framesToReplay - offsetFrames));
                replayChunk(frames);
            }
        } else {
            // A tick is a very short block -- 93 frames at 148 BPM -- and driving the engine one tick at a
            // time makes every per-block cost fall due five times more often than it does at a real-time
            // buffer size. Ticks that carry no events are indistinguishable from each other, so they are
            // run as one block instead. Events still land on the tick they were written on: only stretches
            // with nothing happening in them are joined, and with 24 ticks to a line most of them qualify.
            const quint64 maxTicksPerBlock = std::max<quint64>(1, static_cast<quint64>(targetRenderBlockFrames / samplesPerTick));

            quint64 tick = 0;
            quint64 lastReportedProgressTick = 0;
            while (!isCanceled() && tick <= maxTick) {
                if (hasFixedLength && totalFramesWritten >= audioEndFrames) {
                    break;
                }

                if (auto it = eventMap.find(tick); it != eventMap.end()) {
                    for (auto && event : it->second) {
                        handleEvent(*event);
                    }
                }

                // How far the next event is, capped so one quiet stretch cannot become a single huge
                // block: the progress reporting and the trim clamp both want to be checked regularly.
                quint64 tickSpan = 1;
                while (tick + tickSpan <= maxTick && tickSpan < maxTicksPerBlock && !eventMap.contains(tick + tickSpan)) {
                    tickSpan++;
                }

                sampleCounter += samplesPerTick * static_cast<double>(tickSpan);
                quint32 framesToProcess = static_cast<quint32>(sampleCounter);
                if (hasFixedLength && totalFramesWritten + framesToProcess > audioEndFrames) {
                    framesToProcess = static_cast<quint32>(audioEndFrames - totalFramesWritten);
                }

                if (framesToProcess > 0) {
                    const size_t totalSamples = static_cast<size_t>(framesToProcess) * 2;
                    if (audioBuffer.size() < totalSamples) {
                        audioBuffer.resize(totalSamples);
                        finalBuffer.resize(totalSamples);
                    }

                    std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
                    AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), framesToProcess, sampleRate };
                    audioContext.oversampleFactor = options.oversampleFactor;
                    audioContext.offline = true;
                    m_audioEngine->process(audioContext);

                    totalFramesWritten += convertAndPush(totalSamples, totalFramesWritten);
                    sampleCounter -= static_cast<double>(framesToProcess);
                }

                if (tick - lastReportedProgressTick >= 100) {
                    lastReportedProgressTick = tick;
                    const double frac { maxTick > 0 ? static_cast<double>(tick) / static_cast<double>(maxTick) : 1.0 };
                    emit progressChanged(progressBase + (1.0 - progressBase) * frac);
                }

                tick += tickSpan;
            }

            // Process any remaining sub-sample (round to nearest)
            quint32 finalFrames = static_cast<quint32>(std::round(sampleCounter));
            if (hasFixedLength && totalFramesWritten >= audioEndFrames) {
                finalFrames = 0;
            } else if (hasFixedLength && totalFramesWritten + finalFrames > audioEndFrames) {
                finalFrames = static_cast<quint32>(audioEndFrames - totalFramesWritten);
            }

            if (!isCanceled() && finalFrames > 0) {
                const size_t totalSamples = static_cast<size_t>(finalFrames) * 2;
                if (audioBuffer.size() < totalSamples) {
                    audioBuffer.resize(totalSamples);
                    finalBuffer.resize(totalSamples);
                }
                std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
                AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), finalFrames, sampleRate };
                audioContext.oversampleFactor = options.oversampleFactor;
                audioContext.offline = true;
                m_audioEngine->process(audioContext);

                totalFramesWritten += convertAndPush(totalSamples, totalFramesWritten);
            }

            // The end of the song, still inside the master's latency. Rendered on for as many frames as
            // were dropped from the start, with nothing new played into it.
            quint64 latencyFramesOwed = masterLatencyFrames - latencyFramesToDrop;
            latencyFramesToDrop = 0;
            while (!isCanceled() && latencyFramesOwed > 0 && !(hasFixedLength && totalFramesWritten >= audioEndFrames)) {
                quint32 frames = static_cast<quint32>(std::min(latencyFramesOwed, static_cast<quint64>(targetRenderBlockFrames)));
                if (hasFixedLength) {
                    frames = static_cast<quint32>(std::min<quint64>(frames, audioEndFrames - totalFramesWritten));
                }
                const size_t totalSamples = static_cast<size_t>(frames) * 2;
                if (audioBuffer.size() < totalSamples) {
                    audioBuffer.resize(totalSamples);
                    finalBuffer.resize(totalSamples);
                }
                std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
                AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), frames, sampleRate };
                audioContext.oversampleFactor = options.oversampleFactor;
                audioContext.offline = true;
                m_audioEngine->process(audioContext);
                totalFramesWritten += convertAndPush(totalSamples, totalFramesWritten);
                latencyFramesOwed -= frames;
            }
        }

        // Pads out to the target length: the tail silence, and the shortfall when the song is shorter
        // than the trim
        if (!isCanceled() && hasFixedLength && totalFramesWritten < targetTotalFrames) {
            pushSilence(targetTotalFrames - totalFramesWritten);
            totalFramesWritten = targetTotalFrames;
        }

        if (isCanceled()) {
            finishCanceled("Render canceled", &recorder);
            return;
        }

        juzzlin::L(TAG).info() << "Finalizing record...";
        recorder.stop();

        if (isCanceled()) {
            finishCanceled("Render canceled during recorder finalization");
            return;
        }

        double gain = 1.0;
        if (normalize && !tempPath.isEmpty()) {
            const double maxPeak = runNormalizationScan(tempPath);
            if (isCanceled()) {
                finishCanceled("Render canceled during normalization scan");
                return;
            }
            if (maxPeak > 0.0) {
                gain = std::pow(10.0, options.normalizeTargetDb / 20.0) / maxPeak;
            }
            juzzlin::L(TAG).info() << "Normalization scan finished. Max peak: " << maxPeak << ", calculated gain factor: " << gain;
        }

        if (!tempPath.isEmpty()) {
            writeFinalFile(tempPath, fileName, gain, sampleRate, recordingBufferSize, bitDepth, format, options.ditherMode, tags);
            tempFileOpened = false;
            if (isCanceled()) {
                finishCanceled("Render canceled while writing final file");
                return;
            }
            finalFileOpened = true;
        }

        QString report = "";
        if (analyze) {
            const auto result = runLoudnessAnalysis(fileName, sampleRate);
            if (isCanceled()) {
                finishCanceled("Render canceled during loudness analysis");
                return;
            }
            report = AnalysisReportFormatter::html(result);
            const auto reportPath = AnalysisReportFormatter::analysisFilePath(fileName);
            AnalysisReportFormatter::writeReportFile(reportPath, AnalysisReportFormatter::text(result));
            report += QString { "<br/>Saved to: %1" }.arg(QFileInfo { reportPath }.fileName());
        }

        // A render drives the devices with the song's automation exactly as playback does, so it
        // has to hand them back the same way. Otherwise exporting a song would leave the panels
        // wherever the last rendered tick put them.
        cleanupAfterRender();
        juzzlin::L(TAG).info() << "Render finished successfully";
        emit finished(true, report);
    } catch (const std::exception & e) {
        if (tempFileOpened && !tempPath.isEmpty()) {
            QFile::remove(tempPath);
        }
        cleanupAfterRender();
        juzzlin::L(TAG).error() << "Render failed: " << e.what();
        emit finished(false, QString::fromStdString(e.what()));
    }
}

void RenderWorker::calibrateMasterOnly(const noteahead::RenderWorker::EventList & events,
                                       const noteahead::RenderWorker::Timing & timing,
                                       quint64 maxTick,
                                       quint32 sampleRate,
                                       quint8 oversampleFactor)
{
    if (m_isRendering) {
        return;
    }

    m_isRendering = true;
    m_audioEngine->setIsExclusive(true);
    m_audioEngine->setFastRender(true);

    struct CleanupGuard
    {
        RenderWorker * self { nullptr };

        void release()
        {
            if (self) {
                self->cleanupAfterRender();
                self = nullptr;
            }
        }

        ~CleanupGuard()
        {
            release();
        }
    } guard { this };

    QString statusMessage;
    bool ok { false };
    bool calibrationApplied { false };
    try {
        ok = runMasterCalibrationPass(events, timing, maxTick, sampleRate, oversampleFactor, 0.0, 1.0, statusMessage, std::nullopt, nullptr, 0, nullptr, &calibrationApplied, true);
    } catch (const std::exception & e) {
        juzzlin::L(TAG).error() << "Calibration failed: " << e.what();
        statusMessage = QString::fromStdString(e.what());
        ok = false;
    }

    if (isCanceled()) {
        ok = false;
        statusMessage = tr("Calibration canceled.");
    }

    guard.release();
    emit calibrationFinished(ok, statusMessage, ok && calibrationApplied);
}

void RenderWorker::scanMixOverview(const noteahead::RenderWorker::EventList & events,
                                   const noteahead::RenderWorker::Timing & timing,
                                   quint64 maxTick,
                                   quint32 sampleRate)
{
    if (m_isRendering) {
        return;
    }

    m_isRendering = true;
    m_audioEngine->setIsExclusive(true);
    m_audioEngine->setFastRender(true);
    m_audioEngine->setMeasureDeviceOutputsOffline(true);
    m_audioEngine->setMasterRackProcessLimit(std::nullopt);

    struct CleanupGuard
    {
        RenderWorker * self { nullptr };

        void release()
        {
            if (self) {
                self->cleanupAfterRender();
                self = nullptr;
            }
        }

        ~CleanupGuard()
        {
            release();
        }
    } guard { this };

    struct TrackedDevice
    {
        int slot { -1 };
        std::shared_ptr<Device> device;
        bool prevMeterActive { false };
        float maxPeakDb { -120.0f };
        float maxRmsDb { -120.0f };
    };

    std::vector<TrackedDevice> trackedDevices;
    for (size_t pos = 0; pos < Constants::deviceRackSize(); pos++) {
        const int slot { static_cast<int>(m_deviceService->slotAt(pos)) };
        const auto dev { m_deviceService->device(static_cast<size_t>(slot)) };
        if (!dev || !dev->producesAudio()) {
            continue;
        }
        const bool wasActive { dev->outputMeter().active() };
        dev->outputMeter().setActive(true);
        dev->outputMeter().restartSource();
        dev->clipDetector().clear();
        trackedDevices.push_back({ slot, dev, wasActive, -120.0f, -120.0f });
    }

    struct MeterGuard
    {
        std::vector<TrackedDevice> * list { nullptr };

        void release()
        {
            if (list) {
                for (const auto & td : *list) {
                    if (td.device) {
                        td.device->outputMeter().setActive(td.prevMeterActive);
                        td.device->clipDetector().clear();
                    }
                }
                list = nullptr;
            }
        }

        ~MeterGuard()
        {
            release();
        }
    } meterGuard { &trackedDevices };

    MixAudioScanResult scanResult {};
    scanResult.sampleRate = sampleRate;
    QString statusMessage;
    bool ok { false };

    try {
        std::map<quint64, std::vector<EventS>> eventMap {};
        for (const auto & event : events) {
            eventMap[event->tick()].push_back(event);
        }

        m_audioEngine->setBpm(static_cast<float>(timing.beatsPerMinute));
        m_timing = timing;
        m_deviceService->processMidiAllNotesOff();
        m_deviceService->clearAutomation();
        constexpr quint8 oversampleFactor { 1 };
        m_audioEngine->prime(sampleRate, oversampleFactor);
        m_audioEngine->reset();

        std::set<const Instrument *> applied;
        for (const auto & event : events) {
            if (const auto & instrument { event->instrument() }; instrument && applied.insert(instrument.get()).second) {
                m_deviceService->applyInstrumentSettings(*instrument);
            }
        }

        const double secondsPerTick { 60.0 / (static_cast<double>(timing.beatsPerMinute * timing.linesPerBeat * timing.ticksPerLine)) };
        const double samplesPerTick { secondsPerTick * static_cast<double>(sampleRate) };
        const size_t maxAnalyzeFrames { static_cast<size_t>(sampleRate) * 60 * 15 };
        quint64 latencyFramesToDrop { m_deviceService->masterLatencyFrames(static_cast<double>(sampleRate)) };
        const quint64 initialLatencyFrames { latencyFramesToDrop };

        LoudnessAnalyzer loudness { static_cast<double>(sampleRate) };
        SpectrumAnalyzer spectrum { static_cast<double>(sampleRate), 2 };
        StereoAnalyzer stereo { static_cast<double>(sampleRate) };
        std::vector<double> audioBuffer {};
        std::vector<float> floatBuf {};
        quint64 analyzedFrames { 0 };

        const auto processBlockOutput = [&](size_t totalSamples) {
            for (auto & td : trackedDevices) {
                td.maxPeakDb = std::max(td.maxPeakDb, td.device->outputMeter().takeSourcePeakDb());
                td.maxRmsDb = std::max(td.maxRmsDb, td.device->outputMeter().takeSourceRmsDb());
            }
            const quint64 dropped { std::min<quint64>(latencyFramesToDrop, totalSamples / 2) };
            latencyFramesToDrop -= dropped;
            const size_t first { static_cast<size_t>(dropped) * 2 };
            const size_t remaining { totalSamples - first };
            const size_t remainingCap { analyzedFrames < maxAnalyzeFrames ? (maxAnalyzeFrames - analyzedFrames) * 2 : 0 };
            const size_t toAnalyze { std::min(remaining, remainingCap) };
            if (toAnalyze >= 2) {
                floatBuf.resize(toAnalyze);
                for (size_t i = 0; i < toAnalyze; i++) {
                    floatBuf[i] = static_cast<float>(audioBuffer[first + i]);
                }
                loudness.process(floatBuf.data(), toAnalyze);
                spectrum.process(floatBuf.data(), toAnalyze);
                stereo.process(floatBuf.data(), toAnalyze);
                analyzedFrames += toAnalyze / 2;
            }
        };

        const quint64 maxTicksPerBlock { std::max<quint64>(1, static_cast<quint64>(targetRenderBlockFrames / samplesPerTick)) };
        auto nextEventIt { eventMap.begin() };
        double sampleCounter { 0.0 };
        quint64 tick { 0 };
        quint64 lastReportedProgressTick { 0 };

        while (!isCanceled() && tick <= maxTick && analyzedFrames < maxAnalyzeFrames) {
            if (nextEventIt != eventMap.end() && nextEventIt->first == tick) {
                for (const auto & event : nextEventIt->second) {
                    handleEvent(*event);
                }
                ++nextEventIt;
            }

            const quint64 nextEventTick { nextEventIt != eventMap.end() ? nextEventIt->first : (maxTick + 1) };
            const quint64 ticksToNextEvent { nextEventTick > tick ? (nextEventTick - tick) : 1 };
            const quint64 remainingTicks { (maxTick + 1) - tick };
            const quint64 tickSpan { std::min({ maxTicksPerBlock, remainingTicks, ticksToNextEvent }) };

            sampleCounter += samplesPerTick * static_cast<double>(tickSpan);
            const quint32 framesToProcess { static_cast<quint32>(sampleCounter) };
            if (framesToProcess > 0) {
                const size_t totalSamples { static_cast<size_t>(framesToProcess) * 2 };
                if (audioBuffer.size() < totalSamples) {
                    audioBuffer.resize(totalSamples);
                }
                std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
                AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), framesToProcess, sampleRate };
                audioContext.oversampleFactor = oversampleFactor;
                audioContext.offline = true;
                m_audioEngine->process(audioContext);
                processBlockOutput(totalSamples);
                sampleCounter -= static_cast<double>(framesToProcess);
            }

            if (tick - lastReportedProgressTick >= 100) {
                lastReportedProgressTick = tick;
                const double frac { maxTick > 0 ? static_cast<double>(tick) / static_cast<double>(maxTick) : 1.0 };
                emit progressChanged(0.95 * frac);
            }

            tick += tickSpan;
        }

        const quint32 finalFrames { static_cast<quint32>(std::round(sampleCounter)) };
        if (!isCanceled() && finalFrames > 0 && analyzedFrames < maxAnalyzeFrames) {
            const size_t totalSamples { static_cast<size_t>(finalFrames) * 2 };
            if (audioBuffer.size() < totalSamples) {
                audioBuffer.resize(totalSamples);
            }
            std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
            AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), finalFrames, sampleRate };
            audioContext.oversampleFactor = oversampleFactor;
            audioContext.offline = true;
            m_audioEngine->process(audioContext);
            processBlockOutput(totalSamples);
        }

        quint64 latencyFramesOwed { initialLatencyFrames - latencyFramesToDrop };
        latencyFramesToDrop = 0;
        while (!isCanceled() && latencyFramesOwed > 0 && analyzedFrames < maxAnalyzeFrames) {
            const quint32 frames { static_cast<quint32>(std::min(latencyFramesOwed, static_cast<quint64>(targetRenderBlockFrames))) };
            const size_t totalSamples { static_cast<size_t>(frames) * 2 };
            if (audioBuffer.size() < totalSamples) {
                audioBuffer.resize(totalSamples);
            }
            std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
            AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), frames, sampleRate };
            audioContext.oversampleFactor = oversampleFactor;
            audioContext.offline = true;
            m_audioEngine->process(audioContext);
            processBlockOutput(totalSamples);
            latencyFramesOwed -= frames;
        }

        if (!isCanceled() && analyzedFrames > 0) {
            scanResult.loudness = loudness.calculate();
            scanResult.spectrum = spectrum.calculate();
            scanResult.stereo = stereo.calculate();
            scanResult.advice = MixAdvisor::advise(scanResult.spectrum, scanResult.loudness);
            scanResult.durationSeconds = static_cast<double>(analyzedFrames) / static_cast<double>(std::max<quint32>(1, sampleRate));
            for (const auto & td : trackedDevices) {
                scanResult.devicePeaks.push_back({ td.slot, td.maxPeakDb, td.maxRmsDb, td.device->clipDetector().clipped() });
            }
            scanResult.isValid = true;
            ok = true;
            statusMessage = tr("Measured %1 s at 1x (%2 LUFS, %3 dBTP)")
                              .arg(scanResult.durationSeconds, 0, 'f', 1)
                              .arg(static_cast<double>(scanResult.loudness.integratedLoudness), 0, 'f', 1)
                              .arg(static_cast<double>(scanResult.loudness.truePeak), 0, 'f', 1);
            emit progressChanged(1.0);
        } else if (isCanceled()) {
            statusMessage = tr("Mix audio scan canceled.");
            ok = false;
        } else {
            statusMessage = tr("Mix audio scan found no frames to analyze.");
            ok = false;
        }
    } catch (const std::exception & e) {
        juzzlin::L(TAG).error() << "Mix overview scan failed: " << e.what();
        statusMessage = QString::fromStdString(e.what());
        ok = false;
    }

    meterGuard.release();
    guard.release();
    emit mixOverviewScanFinished(ok, statusMessage, scanResult);
}

bool RenderWorker::runMasterCalibrationPass(const EventList & events,
                                            const Timing & timing,
                                            quint64 maxTick,
                                            quint32 sampleRate,
                                            quint8 oversampleFactor,
                                            double progressStart,
                                            double progressEnd,
                                            QString & statusMessage,
                                            std::optional<size_t> stopBeforeSlot,
                                            std::vector<double> * preMasterCapture,
                                            quint64 extraTrailingFrames,
                                            std::vector<quint32> * preMasterBlockSizes,
                                            bool * calibrationApplied,
                                            bool autoSetInputTrim)
{
    if (calibrationApplied) {
        *calibrationApplied = false;
    }
    std::vector<std::shared_ptr<MasterCalibrationConsumer>> consumers;
    std::optional<size_t> firstConsumerSlot;
    const auto masterEffects { m_deviceService->insertEffectRack().effects() };
    for (size_t i = 0; i < masterEffects.size(); i++) {
        const auto & effect { masterEffects[i] };
        if (effect && effect->enabled()) {
            if (const auto consumer { std::dynamic_pointer_cast<MasterCalibrationConsumer>(effect) }; consumer) {
                consumers.push_back(consumer);
                if (!firstConsumerSlot) {
                    firstConsumerSlot = i;
                }
            }
        }
    }

    if (consumers.empty()) {
        statusMessage = tr("Enable Magic Master on Master Effects to calibrate.");
        return false;
    }

    const std::optional<size_t> effectiveStopBeforeSlot { stopBeforeSlot ? stopBeforeSlot : firstConsumerSlot };

    struct ProcessLimitGuard
    {
        AudioEngine * engine {};

        void release()
        {
            if (engine) {
                engine->setMasterRackProcessLimit(std::nullopt);
                engine = nullptr;
            }
        }

        ~ProcessLimitGuard()
        {
            release();
        }
    } processLimitGuard { effectiveStopBeforeSlot ? m_audioEngine.get() : nullptr };

    if (effectiveStopBeforeSlot) {
        m_audioEngine->setMasterRackProcessLimit(effectiveStopBeforeSlot);
    }

    struct BypassGuard
    {
        std::vector<std::shared_ptr<MasterCalibrationConsumer>> list;

        void release()
        {
            for (const auto & consumer : list) {
                if (consumer) {
                    consumer->setCalibrationBypass(false);
                }
            }
            list.clear();
        }

        ~BypassGuard()
        {
            release();
        }
    } bypassGuard { consumers };

    for (const auto & consumer : consumers) {
        consumer->setCalibrationBypass(true);
    }

    std::map<quint64, std::vector<EventS>> eventMap {};
    for (const auto & event : events) {
        eventMap[event->tick()].push_back(event);
    }

    m_audioEngine->setBpm(static_cast<float>(timing.beatsPerMinute));
    m_timing = timing;
    m_deviceService->processMidiAllNotesOff();
    m_deviceService->clearAutomation();
    m_audioEngine->prime(sampleRate, oversampleFactor);
    m_audioEngine->reset();

    std::set<const Instrument *> applied;
    for (const auto & event : events) {
        if (const auto & instrument { event->instrument() }; instrument && applied.insert(instrument.get()).second) {
            m_deviceService->applyInstrumentSettings(*instrument);
        }
    }

    const double secondsPerTick { 60.0 / (static_cast<double>(timing.beatsPerMinute * timing.linesPerBeat * timing.ticksPerLine)) };
    const double samplesPerTick { secondsPerTick * static_cast<double>(sampleRate) };
    const size_t maxCaptureFloats { static_cast<size_t>(sampleRate) * 2 * 60 * 15 };

    std::vector<float> captured;
    const quint64 predictedFrames { static_cast<quint64>(std::llround(static_cast<double>(maxTick + 1) * samplesPerTick)) };
    captured.reserve(std::min(maxCaptureFloats, static_cast<size_t>(predictedFrames) * 2));

    double sampleCounter { 0.0 };
    std::vector<double> audioBuffer {};
    const quint64 calibrationLatencyFrames { effectiveStopBeforeSlot ? m_deviceService->insertEffectRack().latencyFramesRange(static_cast<double>(sampleRate), 0, *effectiveStopBeforeSlot) : m_deviceService->masterLatencyFrames(static_cast<double>(sampleRate)) };
    if (preMasterCapture) {
        preMasterCapture->clear();
        preMasterCapture->reserve(static_cast<size_t>(predictedFrames + calibrationLatencyFrames + extraTrailingFrames + 2048) * 2);
    }
    if (preMasterBlockSizes) {
        preMasterBlockSizes->clear();
    }
    quint64 latencyFramesToDrop { calibrationLatencyFrames };

    const auto appendBuffer = [&](size_t totalSamples) {
        if (preMasterCapture) {
            preMasterCapture->insert(preMasterCapture->end(), audioBuffer.begin(), audioBuffer.begin() + totalSamples);
        }
        const quint64 dropped { std::min<quint64>(latencyFramesToDrop, totalSamples / 2) };
        latencyFramesToDrop -= dropped;
        const size_t first { static_cast<size_t>(dropped) * 2 };
        const size_t count { totalSamples - first };
        const size_t remainingCap { captured.size() < maxCaptureFloats ? maxCaptureFloats - captured.size() : 0 };
        const size_t toCopy { std::min(count, remainingCap) };
        for (size_t i = 0; i < toCopy; i++) {
            captured.push_back(static_cast<float>(audioBuffer[first + i]));
        }
    };

    const quint64 maxTicksPerBlock { std::max<quint64>(1, static_cast<quint64>(targetRenderBlockFrames / samplesPerTick)) };
    auto nextEventIt { eventMap.begin() };
    quint64 tick { 0 };
    quint64 lastReportedProgressTick { 0 };
    while (!isCanceled() && tick <= maxTick && (preMasterCapture != nullptr || captured.size() < maxCaptureFloats)) {
        if (nextEventIt != eventMap.end() && nextEventIt->first == tick) {
            for (const auto & event : nextEventIt->second) {
                handleEvent(*event);
            }
            ++nextEventIt;
        }

        const quint64 nextEventTick { nextEventIt != eventMap.end() ? nextEventIt->first : (maxTick + 1) };
        const quint64 ticksToNextEvent { nextEventTick > tick ? (nextEventTick - tick) : 1 };
        const quint64 remainingTicks { (maxTick + 1) - tick };
        const quint64 tickSpan { std::min({ maxTicksPerBlock, remainingTicks, ticksToNextEvent }) };

        sampleCounter += samplesPerTick * static_cast<double>(tickSpan);
        const quint32 framesToProcess { static_cast<quint32>(sampleCounter) };
        if (framesToProcess > 0) {
            const size_t totalSamples { static_cast<size_t>(framesToProcess) * 2 };
            if (audioBuffer.size() < totalSamples) {
                audioBuffer.resize(totalSamples);
            }
            std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
            AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), framesToProcess, sampleRate };
            audioContext.oversampleFactor = oversampleFactor;
            audioContext.offline = true;
            m_audioEngine->process(audioContext);

            appendBuffer(totalSamples);
            if (preMasterBlockSizes) {
                preMasterBlockSizes->push_back(framesToProcess);
            }
            sampleCounter -= static_cast<double>(framesToProcess);
        }

        if (tick - lastReportedProgressTick >= 100) {
            lastReportedProgressTick = tick;
            const double frac { maxTick > 0 ? static_cast<double>(tick) / static_cast<double>(maxTick) : 1.0 };
            emit progressChanged(progressStart + (progressEnd - progressStart) * 0.85 * frac);
        }

        tick += tickSpan;
    }

    const quint32 finalFrames { static_cast<quint32>(std::round(sampleCounter)) };
    if (!isCanceled() && finalFrames > 0 && (preMasterCapture != nullptr || captured.size() < maxCaptureFloats)) {
        const size_t totalSamples { static_cast<size_t>(finalFrames) * 2 };
        if (audioBuffer.size() < totalSamples) {
            audioBuffer.resize(totalSamples);
        }
        std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
        AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), finalFrames, sampleRate };
        audioContext.oversampleFactor = oversampleFactor;
        audioContext.offline = true;
        m_audioEngine->process(audioContext);
        appendBuffer(totalSamples);
        if (preMasterBlockSizes) {
            preMasterBlockSizes->push_back(finalFrames);
        }
    }

    quint64 latencyFramesOwed { calibrationLatencyFrames - latencyFramesToDrop };
    latencyFramesToDrop = 0;
    while (!isCanceled() && latencyFramesOwed > 0 && (preMasterCapture != nullptr || captured.size() < maxCaptureFloats)) {
        const quint32 frames { static_cast<quint32>(std::min(latencyFramesOwed, static_cast<quint64>(targetRenderBlockFrames))) };
        const size_t totalSamples { static_cast<size_t>(frames) * 2 };
        if (audioBuffer.size() < totalSamples) {
            audioBuffer.resize(totalSamples);
        }
        std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
        AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), frames, sampleRate };
        audioContext.oversampleFactor = oversampleFactor;
        audioContext.offline = true;
        m_audioEngine->process(audioContext);
        appendBuffer(totalSamples);
        if (preMasterBlockSizes) {
            preMasterBlockSizes->push_back(frames);
        }
        latencyFramesOwed -= frames;
    }

    if (!isCanceled() && preMasterCapture && extraTrailingFrames > 0) {
        quint64 extraRemaining { extraTrailingFrames };
        while (!isCanceled() && extraRemaining > 0) {
            const quint32 frames { static_cast<quint32>(std::min(extraRemaining, static_cast<quint64>(targetRenderBlockFrames))) };
            const size_t totalSamples { static_cast<size_t>(frames) * 2 };
            if (audioBuffer.size() < totalSamples) {
                audioBuffer.resize(totalSamples);
            }
            std::fill(audioBuffer.begin(), audioBuffer.begin() + totalSamples, 0.0);
            AudioContext audioContext { std::span(audioBuffer.data(), totalSamples), frames, sampleRate };
            audioContext.oversampleFactor = oversampleFactor;
            audioContext.offline = true;
            m_audioEngine->process(audioContext);
            preMasterCapture->insert(preMasterCapture->end(), audioBuffer.begin(), audioBuffer.begin() + totalSamples);
            if (preMasterBlockSizes) {
                preMasterBlockSizes->push_back(frames);
            }
            extraRemaining -= frames;
        }
    }

    if (isCanceled()) {
        statusMessage = tr("Calibration canceled.");
        return false;
    }

    bypassGuard.release();
    processLimitGuard.release();

    const MasterCalibration result { consumers.front()->calibrateFromStereo(captured, sampleRate) };
    emit progressChanged(progressEnd);

    if (result.valid) {
        if (calibrationApplied) {
            *calibrationApplied = true;
        }
        for (const auto & consumer : consumers) {
            consumer->setCalibration(result);
            if (autoSetInputTrim) {
                consumer->applyCalibratedInputTrim(result.recommendedInputTrimDb);
            }
        }
        double maxEq { 0.0 };
        for (const double eqDb : result.autoEqBandDb) {
            if (std::abs(eqDb) > std::abs(maxEq)) {
                maxEq = eqDb;
            }
        }
        statusMessage = autoSetInputTrim
          ? tr("Calibrated Input Trim (%1%2 dB), EQ (max %3%4 dB) & Multiband")
              .arg(result.recommendedInputTrimDb >= 0.0 ? "+" : "")
              .arg(result.recommendedInputTrimDb, 0, 'f', 1)
              .arg(maxEq >= 0.0 ? "+" : "")
              .arg(maxEq, 0, 'f', 1)
          : tr("Calibrated EQ & Multiband (max EQ %1%2 dB)")
              .arg(maxEq >= 0.0 ? "+" : "")
              .arg(maxEq, 0, 'f', 1);
    } else {
        statusMessage = tr("Calibration skipped: song audio is silent; kept live mode.");
    }

    return true;
}

std::optional<double> RenderWorker::noteBeatsOf(const Event & event) const
{
    const auto noteOffTick = event.noteOffTick();
    if (!noteOffTick || *noteOffTick <= event.tick()) {
        return std::nullopt;
    }
    const auto ticksPerBeat = static_cast<double>(m_timing.ticksPerLine * m_timing.linesPerBeat);
    if (ticksPerBeat <= 0.0) {
        return std::nullopt;
    }
    return static_cast<double>(*noteOffTick - event.tick()) / ticksPerBeat;
}

void RenderWorker::handleEvent(const Event & event)
{
    event.visit([&](auto && data) {
        using T = std::decay_t<decltype(data)>;
        if constexpr (std::is_same_v<T, NoteData>) {
            if (auto && instrument = event.instrument(); instrument) {
                if (const auto portName = instrument->midiAddress().portName(); m_deviceService->isInternalDevice(portName)) {
                    if (data.type() == NoteData::Type::NoteOff) {
                        m_deviceService->processMidiNoteOff(portName, *data.note());
                    } else if (data.type() == NoteData::Type::NoteOn && data.note().has_value()) {
                        if (m_mixerService->shouldColumnPlay(data.track(), data.column())) {
                            const auto effectiveVelocity = m_mixerService->effectiveVelocity(data.track(), data.column(), data.velocity());
                            // With the note's length, as the player sends it. Without it Speech's
                            // Line mode has nothing to fit a line inside and falls back to Length,
                            // so a rendered song spoke to a different clock than the played one.
                            m_deviceService->processMidiNoteOn(portName, *data.note(), effectiveVelocity, noteBeatsOf(event));
                        }
                    }
                }
            }
        } else if constexpr (std::is_same_v<T, MidiCcData>) {
            if (auto && instrument = event.instrument(); instrument) {
                if (const auto portName = instrument->midiAddress().portName(); m_deviceService->isInternalDevice(portName)) {
                    if (!m_deviceService->scheduleSideChainCc(portName, data, std::nullopt)) {
                        m_deviceService->processMidiCc(portName, data.controller(), data.value(), instrument->midiAddress().channel());
                    }
                }
            }
        } else if constexpr (std::is_same_v<T, PitchBendData>) {
            if (auto && instrument = event.instrument(); instrument) {
                if (const auto portName = instrument->midiAddress().portName(); m_deviceService->isInternalDevice(portName)) {
                    m_deviceService->processMidiPitchBend(portName, data.value14(), instrument->midiAddress().channel());
                }
            }
        } else if constexpr (std::is_same_v<T, ParameterData>) {
            // Without a frame: the render hands each event over just before the block that starts
            // on it, which is the block the engine applies it at.
            m_deviceService->scheduleParameterChange(data, std::nullopt);
        } else if constexpr (std::is_same_v<T, Event::InstrumentSettingsS>) {
            if (data) {
                if (auto && instrument = event.instrument(); instrument) {
                    m_deviceService->processMidiAllNotesOff(instrument->midiAddress().portName());
                    // Settings like transpose/delay are already applied to events by Song::applyInstrumentsOnEvents
                }
            }
        }
    });
}

double RenderWorker::runNormalizationScan(const QString & tempPath)
{
    juzzlin::L(TAG).info() << "Running normalization scan on temporary file...";
    auto reader = m_audioFileReaderFactory ? m_audioFileReaderFactory() : std::make_unique<SndFileReader>();
    AudioFileReader::Info info {};
    if (!reader->open(tempPath.toStdString(), AudioFileReader::Mode::Read, info)) {
        throw std::runtime_error { "Failed to open temporary file for normalization scan: " + tempPath.toStdString() };
    }

    double maxPeak = 0.0;
    std::vector<float> scanBuffer(16384);
    int64_t read = 0;
    while (!isCanceled() && (read = reader->readFloat(scanBuffer)) > 0) {
        const int64_t numSamples = read * info.channels;
        for (int64_t i = 0; i < numSamples; i++) {
            maxPeak = std::max(maxPeak, static_cast<double>(std::abs(scanBuffer[i])));
        }
    }
    reader->close();
    return maxPeak;
}

void RenderWorker::writeFinalFile(const QString & tempPath,
                                  const QString & finalPath,
                                  double gain,
                                  quint32 sampleRate,
                                  quint32 recordingBufferSize,
                                  noteahead::BitDepth bitDepth,
                                  noteahead::AudioFormat format,
                                  noteahead::DitherMode ditherMode,
                                  const std::map<noteahead::AudioFileReader::TagType, std::string> & tags)
{
    juzzlin::L(TAG).info() << "Writing final audio to " << finalPath.toStdString();
    auto reader = m_audioFileReaderFactory ? m_audioFileReaderFactory() : std::make_unique<SndFileReader>();
    AudioFileRecorder finalRecorder { m_audioFileReaderFactory ? m_audioFileReaderFactory() : nullptr };
    const BitDepth resolvedBitDepth = Dither::effectiveBitDepth(bitDepth, format);
    const bool useDither = Dither::appliesTo(ditherMode, resolvedBitDepth);
    Dither dither {};
    if (useDither) {
        dither.configure(ditherMode, resolvedBitDepth, 2);
    }
    finalRecorder.start(finalPath.toStdString(), sampleRate, 2, recordingBufferSize, bitDepth, format, useDither);

    for (const auto & [type, value] : tags) {
        finalRecorder.setTag(type, value);
    }

    AudioFileReader::Info info {};
    if (!reader->open(tempPath.toStdString(), AudioFileReader::Mode::Read, info)) {
        throw std::runtime_error { "Failed to open temporary file for writing pass: " + tempPath.toStdString() };
    }

    std::vector<float> writeBuffer(16384);
    std::vector<int32_t> pcmBuffer(useDither ? 16384 : 0);
    int64_t read = 0;
    while (!isCanceled() && (read = reader->readFloat(writeBuffer)) > 0) {
        const int64_t numSamples = read * info.channels;
        if (useDither) {
            if (pcmBuffer.size() < static_cast<size_t>(numSamples)) {
                pcmBuffer.resize(static_cast<size_t>(numSamples));
            }
            for (int64_t i = 0; i < numSamples; i++) {
                const double scaled { std::clamp(static_cast<double>(writeBuffer[i]) * gain, -1.0, 1.0) };
                pcmBuffer[i] = dither.quantizeToPcmInt32(scaled, static_cast<size_t>(i % info.channels));
            }
            while (!finalRecorder.pushPcm(pcmBuffer.data(), static_cast<size_t>(numSamples))) {
                if (isCanceled()) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds { 1 });
            }
        } else {
            for (int64_t i = 0; i < numSamples; i++) {
                writeBuffer[i] = static_cast<float>(std::clamp(writeBuffer[i] * gain, -1.0, 1.0));
            }
            while (!finalRecorder.push(writeBuffer.data(), static_cast<size_t>(numSamples))) {
                if (isCanceled()) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds { 1 });
            }
        }
    }
    reader->close();
    if (isCanceled()) {
        finalRecorder.abort();
        QFile::remove(finalPath);
        QFile::remove(tempPath);
        return;
    }
    finalRecorder.stop();

    juzzlin::L(TAG).info() << "Removing temporary file: " << tempPath.toStdString();
    QFile::remove(tempPath);
}

AudioAnalysis RenderWorker::runLoudnessAnalysis(const QString & finalPath, quint32 sampleRate)
{
    juzzlin::L(TAG).info() << "Running loudness/peak and balance analysis on final file...";
    auto reader = m_audioFileReaderFactory ? m_audioFileReaderFactory() : std::make_unique<SndFileReader>();
    AudioFileReader::Info info {};
    if (!reader->open(finalPath.toStdString(), AudioFileReader::Mode::Read, info)) {
        throw std::runtime_error { "Failed to open final file for analysis: " + finalPath.toStdString() };
    }

    LoudnessAnalyzer loudness { static_cast<double>(sampleRate) };
    SpectrumAnalyzer spectrum { static_cast<double>(sampleRate), info.channels };
    StereoAnalyzer stereo { static_cast<double>(sampleRate) };
    std::vector<float> analyzeBuffer(16384);
    int64_t read = 0;
    while (!isCanceled() && (read = reader->readFloat(analyzeBuffer)) > 0) {
        const int64_t numSamples = read * info.channels;
        loudness.process(analyzeBuffer.data(), static_cast<size_t>(numSamples));
        spectrum.process(analyzeBuffer.data(), static_cast<size_t>(numSamples));
        if (info.channels == 2) {
            stereo.process(analyzeBuffer.data(), static_cast<size_t>(numSamples));
        }
    }
    reader->close();

    if (isCanceled()) {
        return {};
    }

    return AudioAnalysis {
        loudness.calculate(),
        spectrum.calculate(),
        info.channels == 2 ? stereo.calculate() : StereoAnalyzer::Result {},
        finalPath,
        sampleRate,
        info.channels,
        info.frames,
        true
    };
}

} // namespace noteahead
