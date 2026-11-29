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

#include "drum_hit_waveform_model.hpp"

#include "../../domain/devices/device.hpp"
#include "../../domain/utility/rta_core.hpp"
#include "../qml/Dialogs/rta_renderer.hpp"

#include <algorithm>

namespace noteahead {

DrumHitWaveformModel::DrumHitWaveformModel(Source source, QObject * parent)
  : QObject { parent }
  , m_source { std::move(source) }
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(DebounceMs);
    connect(&m_timer, &QTimer::timeout, this, &DrumHitWaveformModel::render);
}

DrumHitWaveformModel::~DrumHitWaveformModel()
{
    if (const auto device = m_tappedDevice.lock()) {
        device->outputSpectrum().setEnabled(false, false);
    }
}

QVariantList DrumHitWaveformModel::waveformData() const
{
    return m_data;
}

double DrumHitWaveformModel::waveformDuration() const
{
    return m_duration;
}

double DrumHitWaveformModel::audibleLength() const
{
    return m_audibleLength;
}

double DrumHitWaveformModel::envelopeAttack() const
{
    return m_envelope.attack;
}

double DrumHitWaveformModel::envelopeHold() const
{
    return m_envelope.hold;
}

double DrumHitWaveformModel::envelopeDecay() const
{
    return m_envelope.decay;
}

double DrumHitWaveformModel::envelopeSustain() const
{
    return m_envelope.sustain;
}

double DrumHitWaveformModel::envelopeRelease() const
{
    return m_envelope.release;
}

double DrumHitWaveformModel::envelopeCurve() const
{
    return m_envelope.curve;
}

double DrumHitWaveformModel::playbackPosition() const
{
    if (m_duration <= 0.0 || !m_source.elapsedSeconds) {
        return 0.0;
    }
    const auto elapsed = m_source.elapsedSeconds();
    // Against the picture rather than the sound: an envelope pulled in ends the hit before the
    // drum does, and the playhead has to stop where it is heard to
    return elapsed ? std::clamp(*elapsed / m_duration, 0.0, 1.0) : 0.0;
}

bool DrumHitWaveformModel::sounding() const
{
    return m_source.elapsedSeconds && m_source.elapsedSeconds().has_value();
}

int DrumHitWaveformModel::mode() const
{
    return static_cast<int>(m_mode);
}

void DrumHitWaveformModel::setMode(int mode)
{
    const auto newMode = hasSpectrum() ? static_cast<Mode>(std::clamp(mode, 0, static_cast<int>(Mode::Spectrum))) : Mode::Waveform;
    if (newMode != m_mode) {
        m_mode = newMode;
        emit modeChanged();
        updateLiveTap();
        // What the knobs did while another mode was shown has not been drawn yet
        render();
    }
}

bool DrumHitWaveformModel::hasSpectrum() const
{
    return static_cast<bool>(m_source.device);
}

void DrumHitWaveformModel::setRequest(int peakCount, bool visible)
{
    const bool changed = peakCount != m_peakCount || visible != m_visible;
    m_peakCount = peakCount;
    m_visible = visible;
    updateLiveTap();
    if (changed) {
        schedule();
    }
}

void DrumHitWaveformModel::updateSpectrumRenderer(QObject * rendererObject)
{
    const auto renderer = qobject_cast<RtaRenderer *>(rendererObject);
    if (!renderer || m_mode != Mode::Spectrum) {
        return;
    }
    // The dialog may have been handed another device since the last frame
    updateLiveTap();
    const auto device = m_tappedDevice.lock();
    const auto core = device ? device->outputSpectrum().core(SpectrumTaps::Tap::Post) : nullptr;
    if (!core) {
        renderer->setBandLevels({});
        return;
    }
    if (const auto generation = core->layoutGeneration(); renderer != m_layoutRenderer || generation != m_rendererGeneration) {
        m_layoutRenderer = renderer;
        m_rendererGeneration = generation;
        renderer->setBandLayout(core->bandLogPositions(), generation);
    }
    renderer->setBandLevels(core->bandMagnitudesDb());
}

void DrumHitWaveformModel::updateLiveTap()
{
    const auto wanted = m_mode == Mode::Spectrum && m_visible && m_source.device ? m_source.device() : nullptr;
    if (const auto tapped = m_tappedDevice.lock(); tapped != wanted) {
        if (tapped) {
            tapped->outputSpectrum().setEnabled(false, false);
        }
        if (wanted) {
            wanted->outputSpectrum().setEnabled(false, true);
        }
        m_tappedDevice = wanted;
    }
}

void DrumHitWaveformModel::updatePlaybackStatus()
{
    emit playbackStatusChanged();
}

void DrumHitWaveformModel::schedule()
{
    if (!m_visible || m_peakCount <= 0) {
        m_timer.stop();
        return;
    }
    m_timer.start();
}

void DrumHitWaveformModel::render()
{
    m_timer.stop();
    if (!m_visible || m_peakCount <= 0 || !m_source.render) {
        return;
    }
    // Only what is shown is rendered: the waveform waits until it is picked again
    if (m_mode == Mode::Spectrum) {
        return;
    }
    const auto preview = m_source.render(m_peakCount);
    m_data = preview.peaks;
    m_duration = preview.durationSeconds;
    m_audibleLength = preview.audibleSeconds;
    m_envelope = m_source.envelope ? m_source.envelope() : Envelope {};
    emit waveformChanged();
}

} // namespace noteahead
