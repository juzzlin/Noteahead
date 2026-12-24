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

#include "drum_pad_dialog_model.hpp"

#include <QMetaObject>
#include <QVariant>

#include "../../application/service/device_service.hpp"
#include "../../application/service/drum_voice_preview.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../common/parameter_mapper.hpp"
#include "../../domain/devices/drum_pad_device.hpp"
#include "../../plugins/devices/drum_synth_v2/drum_synth_v2_constants.hpp"

#include <algorithm>
#include <cmath>

namespace noteahead {

DrumPadDialogModel::DrumPadDialogModel(std::shared_ptr<DeviceService> deviceService, QObject * parent)
  : DeviceDialogModel { parent }
  , m_deviceService { std::move(deviceService) }
{
    m_waveformPool.setMaxThreadCount(1);
    m_waveformTimer.setSingleShot(true);
    m_waveformTimer.setInterval(WaveformDebounceMs);
    connect(&m_waveformTimer, &QTimer::timeout, this, &DrumPadDialogModel::renderWaveform);
}

DrumPadDialogModel::~DrumPadDialogModel()
{
    m_waveformTimer.stop();
    cancelPendingWaveform();
    m_waveformPool.waitForDone();
}

DeviceDialogModel::DeviceS DrumPadDialogModel::device() const
{
    return m_device;
}

bool DrumPadDialogModel::setDevice(DeviceS device)
{
    if (const auto drumSynth = std::dynamic_pointer_cast<DrumPadDevice>(device); drumSynth && acceptsDevice(device)) {
        m_waveformTimer.stop();
        cancelPendingWaveform();
        m_waveformFingerprint.reset();
        if (m_device) {
            disconnect(m_device.get(), nullptr, this, nullptr);
        }
        m_device = drumSynth;
        connectDeviceSignals();
        requestSettings();
        return true;
    }
    return false;
}

void DrumPadDialogModel::setDevice(const QString & deviceName)
{
    setDevice(m_deviceService->device(deviceName.toStdString()));
}

int DrumPadDialogModel::lpfSlope() const
{
    return m_device ? m_device->lpfSlope() : 0;
}

void DrumPadDialogModel::setLpfSlope(int value)
{
    if (m_device) {
        m_device->setLpfSlope(value);
        emit lpfSlopeChanged();
    }
}

int DrumPadDialogModel::hpfSlope() const
{
    return m_device ? m_device->hpfSlope() : 0;
}

void DrumPadDialogModel::setHpfSlope(int value)
{
    if (m_device) {
        m_device->setHpfSlope(value);
        emit hpfSlopeChanged();
    }
}

int DrumPadDialogModel::selectedVoice() const
{
    return m_selectedVoice;
}

void DrumPadDialogModel::setSelectedVoice(int index)
{
    if (m_selectedVoice != index) {
        m_selectedVoice = index;
        emit selectedVoiceChanged();
        requestSettings();
        // Without waiting, but not here either. Rendering a voice takes a third of a second for a
        // crash, and the pad that changed this also plays the note: doing it inside this call
        // leaves the drum silent until the picture is finished. Zero puts it on the next turn of
        // the event loop, by which time the click has been served and the note has sounded.
        scheduleWaveform(0);
    }
}

double DrumPadDialogModel::voiceAmpAttackSeconds() const
{
    return ParameterMapper::mapCubic(static_cast<double>(voiceAmpAttack()) / Constants::uiInternalScaling(), 0.0, DrumSynthV2::AmpEnvelopeMaxAttackSeconds);
}

double DrumPadDialogModel::voiceAmpHoldSeconds() const
{
    return ParameterMapper::mapCubic(static_cast<double>(voiceAmpHold()) / Constants::uiInternalScaling(), 0.0, DrumSynthV2::AmpEnvelopeMaxHoldSeconds);
}

double DrumPadDialogModel::voiceAmpDecaySeconds() const
{
    return ParameterMapper::mapExponential(static_cast<double>(voiceAmpDecay()) / Constants::uiInternalScaling(), DrumSynthV2::AmpEnvelopeMinDecaySeconds, DrumSynthV2::AmpEnvelopeMaxDecaySeconds);
}

double DrumPadDialogModel::voiceAmpReleaseSeconds() const
{
    return ParameterMapper::mapExponential(static_cast<double>(voiceAmpRelease()) / Constants::uiInternalScaling(), DrumSynthV2::AmpEnvelopeMinDecaySeconds, DrumSynthV2::AmpEnvelopeMaxDecaySeconds);
}

double DrumPadDialogModel::playbackPosition() const
{
    if (!m_device || m_waveformDuration <= 0.0) {
        return 0.0;
    }
    const auto elapsed = m_device->voiceElapsedSeconds(m_selectedVoice);
    if (!elapsed) {
        return 0.0;
    }
    // Against the picture rather than against the sound: a voice whose envelope has been pulled in
    // stops before the end of the material, and the playhead has to stop where it is heard to.
    return std::clamp(*elapsed / m_waveformDuration, 0.0, 1.0);
}

bool DrumPadDialogModel::voiceSounding() const
{
    return m_device && m_device->voiceElapsedSeconds(m_selectedVoice).has_value();
}

void DrumPadDialogModel::updatePlaybackStatus()
{
    emit playbackStatusChanged();
}

QVariantList DrumPadDialogModel::waveformData() const
{
    return m_waveformData;
}

double DrumPadDialogModel::waveformDuration() const
{
    return m_waveformDuration;
}

double DrumPadDialogModel::audibleLength() const
{
    return m_audibleLength;
}

void DrumPadDialogModel::setWaveformRequest(int peakCount, bool visible)
{
    // A resize changes the picture as surely as a parameter does, so it goes through the same wait:
    // dragging a dialog edge would otherwise render on every frame of the drag.
    const bool changed { peakCount != m_waveformPeakCount || visible != m_waveformVisible };
    m_waveformPeakCount = peakCount;
    m_waveformVisible = visible;
    if (!m_waveformVisible || m_waveformPeakCount <= 0) {
        m_waveformTimer.stop();
        cancelPendingWaveform();
        m_waveformFingerprint.reset();
    } else if (changed) {
        m_waveformFingerprint = currentWaveformFingerprint();
        scheduleWaveform();
    }
}

void DrumPadDialogModel::cancelPendingWaveform()
{
    m_waveformGeneration->fetch_add(1, std::memory_order_acq_rel);
    m_waveformPool.clear();
}

DrumPadDialogModel::WaveformFingerprint DrumPadDialogModel::currentWaveformFingerprint() const
{
    if (!m_device) {
        return {};
    }
    WaveformFingerprint fingerprint {
        .device = m_device.get(),
        .selectedVoice = m_selectedVoice,
        .peakCount = m_waveformPeakCount,
        .lpfSlope = m_device->lpfSlope(),
        .hpfSlope = m_device->hpfSlope(),
        .volume = m_device->volume(),
        .gain = m_device->gain(),
        .pan = m_device->pan(),
        .voiceRackVersion = m_device->voiceEffectRack(m_selectedVoice).version(),
        .voiceParamValues = {},
    };
    const std::string prefix { currentVoicePrefix() };
    for (const auto & [key, param] : m_device->parameters()) {
        if (key.starts_with(prefix)) {
            fingerprint.voiceParamValues.push_back(param.shownValue());
        }
    }
    return fingerprint;
}

void DrumPadDialogModel::scheduleWaveform(int delayMs)
{
    if (!m_waveformVisible || m_waveformPeakCount <= 0) {
        m_waveformTimer.stop();
        cancelPendingWaveform();
        return;
    }
    cancelPendingWaveform();
    // Restarted rather than left running, which is what collapses a drag into one render.
    m_waveformTimer.setInterval(delayMs);
    m_waveformTimer.start();
}

void DrumPadDialogModel::renderWaveform()
{
    m_waveformTimer.stop();
    if (!m_device || !m_waveformVisible || m_waveformPeakCount <= 0) {
        return;
    }

    const auto device { m_device };
    const int voiceIndex { m_selectedVoice };
    const int peakCount { m_waveformPeakCount };
    const double sampleRate { Constants::defaultSampleRate() };
    const WaveformEnvelope envelope {
        .attack = voiceAmpAttackSeconds(),
        .hold = voiceAmpHoldSeconds(),
        .decay = voiceAmpDecaySeconds(),
        .sustain = static_cast<double>(voiceAmpSustain()) / Constants::uiInternalScaling(),
        .release = voiceAmpReleaseSeconds(),
        .curve = static_cast<double>(voiceAmpCurve()) / Constants::uiInternalScaling()
    };

    const uint64_t gen { m_waveformGeneration->fetch_add(1, std::memory_order_acq_rel) + 1 };
    m_waveformPool.clear();
    m_waveformPool.start([this, device, voiceIndex, peakCount, sampleRate, envelope, generation = m_waveformGeneration, gen]() {
        const auto isCancelled = [&generation, gen]() {
            return generation->load(std::memory_order_acquire) != gen;
        };
        if (isCancelled()) {
            return;
        }
        auto preview { DrumVoicePreview::render(*device, voiceIndex, peakCount, sampleRate, isCancelled) };
        if (isCancelled()) {
            return;
        }
        QMetaObject::invokeMethod(this, [this, gen, preview = std::move(preview), envelope]() {
            if (m_waveformGeneration->load(std::memory_order_acquire) != gen) {
                return;
            }
            m_waveformData = preview.peaks;
            m_waveformDuration = preview.durationSeconds;
            m_audibleLength = preview.audibleSeconds;
            m_waveformEnvelope = envelope;
            emit waveformChanged();
        }, Qt::QueuedConnection);
    });
}

double DrumPadDialogModel::waveformEnvelopeAttack() const
{
    return m_waveformEnvelope.attack;
}

double DrumPadDialogModel::waveformEnvelopeHold() const
{
    return m_waveformEnvelope.hold;
}

double DrumPadDialogModel::waveformEnvelopeDecay() const
{
    return m_waveformEnvelope.decay;
}

double DrumPadDialogModel::waveformEnvelopeSustain() const
{
    return m_waveformEnvelope.sustain;
}

double DrumPadDialogModel::waveformEnvelopeRelease() const
{
    return m_waveformEnvelope.release;
}

double DrumPadDialogModel::waveformEnvelopeCurve() const
{
    return m_waveformEnvelope.curve;
}

int DrumPadDialogModel::voiceLevel() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyFader().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceLevel(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyFader().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voicePan() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyPan().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumPadDialogModel::setVoicePan(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyPan().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceLpfCutoff() const
{
    if (!m_device) {
        return 1000;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyCutoff().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 1000;
}

void DrumPadDialogModel::setVoiceLpfCutoff(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyCutoff().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceHpfCutoff() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyHpfCutoff().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceHpfCutoff(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyHpfCutoff().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceAmpAttack() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyAmpAttack().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceAmpAttack(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyAmpAttack().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceAmpHold() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyAmpHold().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceAmpHold(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyAmpHold().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceAmpSustain() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyAmpSustain().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceAmpSustain(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyAmpSustain().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceAmpRelease() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyAmpRelease().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceAmpRelease(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyAmpRelease().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceAmpDecay() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyAmpDecay().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceAmpDecay(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyAmpDecay().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumPadDialogModel::voiceAmpCurve() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyAmpCurve().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumPadDialogModel::setVoiceAmpCurve(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyAmpCurve().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

QVariantList DrumPadDialogModel::activeNotes() const
{
    QVariantList list;
    if (m_device) {
        for (int i = 0; i < DrumSynthV2::NumVoices; i++) {
            if (const uint8_t note = m_device->voiceNote(i); note > 0) {
                list.append(note);
            }
        }
        // Not the pedal hi-hat's note: it only chokes the open hat and plays nothing of its own
    }
    return list;
}

void DrumPadDialogModel::playVoice(int index)
{
    if (m_device) {
        if (const uint8_t note = m_device->voiceNote(index); note > 0) {
            playNote(note, 1.0);
            m_device->clearHeldNote(note);
        }
    }
}

int DrumPadDialogModel::voiceCount() const
{
    return DrumSynthV2::NumVoices;
}

QString DrumPadDialogModel::voiceName(int index) const
{
    return m_device ? QString::fromStdString(m_device->voiceName(index)) : DrumSynthV2::voiceName(index);
}

std::string DrumPadDialogModel::currentVoicePrefix() const
{
    return DrumSynthV2::voiceId(m_selectedVoice) + "_";
}

void DrumPadDialogModel::requestSettings()
{
    // Everything that changes a voice arrives here: the dialog's own knobs through the device's
    // dataChanged, and so do presets, automation and incoming MIDI CC. Scope redraws to changes that
    // actually affect the selected voice or global kit mix so unrelated pad CC doesn't trigger work.
    if (m_waveformVisible && m_waveformPeakCount > 0) {
        const auto fingerprint { currentWaveformFingerprint() };
        if (!m_waveformFingerprint || *m_waveformFingerprint != fingerprint) {
            m_waveformFingerprint = fingerprint;
            scheduleWaveform();
        }
    }

    emit selectedVoiceChanged();
    emit voiceLevelChanged();
    emit voicePanChanged();
    emit voiceLpfCutoffChanged();
    emit voiceHpfCutoffChanged();
    emit lpfSlopeChanged();
    emit hpfSlopeChanged();
    emit voiceAmpAttackChanged();
    emit voiceAmpHoldChanged();
    emit voiceAmpDecayChanged();
    emit voiceAmpSustainChanged();
    emit voiceAmpReleaseChanged();
    emit voiceAmpCurveChanged();
    emit activeNotesChanged();
    emit volumeChanged();
    emit gainChanged();
    emit panChanged();
    emit sampleRateChanged();
}

} // namespace noteahead
