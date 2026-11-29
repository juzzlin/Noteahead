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

#ifndef DRUM_HIT_WAVEFORM_MODEL_HPP
#define DRUM_HIT_WAVEFORM_MODEL_HPP

#include "../../application/service/drum_hit_preview.hpp"

#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <functional>
#include <memory>
#include <optional>

namespace noteahead {

class Device;

//! The waveform view of a single drum such as Kick 808 or Kick 909: one hit rendered, the amp
//! envelope it was rendered with, and the playhead running over it while the drum sounds.
//!
//! Owned by the drum's dialog model, which hands it the functions that reach the device, and
//! exposed to the dialog as that model's `waveform`.
class DrumHitWaveformModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList waveformData READ waveformData NOTIFY waveformChanged)
    Q_PROPERTY(double waveformDuration READ waveformDuration NOTIFY waveformChanged)
    Q_PROPERTY(double audibleLength READ audibleLength NOTIFY waveformChanged)
    // The envelope the picture was rendered with, so the overlay never runs ahead of the waveform
    Q_PROPERTY(double envelopeAttack READ envelopeAttack NOTIFY waveformChanged)
    Q_PROPERTY(double envelopeHold READ envelopeHold NOTIFY waveformChanged)
    Q_PROPERTY(double envelopeDecay READ envelopeDecay NOTIFY waveformChanged)
    Q_PROPERTY(double envelopeSustain READ envelopeSustain NOTIFY waveformChanged)
    Q_PROPERTY(double envelopeRelease READ envelopeRelease NOTIFY waveformChanged)
    Q_PROPERTY(double envelopeCurve READ envelopeCurve NOTIFY waveformChanged)
    //! Where the playhead sits, 0..1 of the picture, and whether there is anything to draw it for
    Q_PROPERTY(double playbackPosition READ playbackPosition NOTIFY playbackStatusChanged)
    Q_PROPERTY(bool sounding READ sounding NOTIFY playbackStatusChanged)
    //! What the view shows: the waveform, or the live spectrum of the device's output
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
    //! Whether the drum offers the spectrum at all; without it the view is the waveform alone
    Q_PROPERTY(bool hasSpectrum READ hasSpectrum CONSTANT)

public:
    enum class Mode
    {
        Waveform,
        Spectrum
    };
    Q_ENUM(Mode)

    //! In seconds, sustain and curve 0..1, as the waveform view draws them
    struct Envelope
    {
        double attack {};
        double hold {};
        double decay {};
        double sustain { 1.0 };
        double release {};
        double curve {};
    };

    //! How the model reaches the drum. Each may be called with no device to reach, and answers so.
    struct Source
    {
        std::function<DrumHitPreview::Preview(int peakCount)> render;
        std::function<Envelope()> envelope;
        //! How far into the hit sounding now, or nothing when the drum is silent
        std::function<std::optional<double>()> elapsedSeconds;
        //! The device whose output the spectrum is of; left empty by a drum that shows none
        std::function<std::shared_ptr<Device>()> device;
    };

    explicit DrumHitWaveformModel(Source source, QObject * parent = nullptr);
    ~DrumHitWaveformModel() override;

    QVariantList waveformData() const;
    double waveformDuration() const;
    double audibleLength() const;
    double envelopeAttack() const;
    double envelopeHold() const;
    double envelopeDecay() const;
    double envelopeSustain() const;
    double envelopeRelease() const;
    double envelopeCurve() const;

    double playbackPosition() const;
    bool sounding() const;

    int mode() const;
    void setMode(int mode);
    bool hasSpectrum() const;

    //! How many points the view has room for, and whether it is on screen: the drum is only
    //! rendered while someone can see it
    Q_INVOKABLE void setRequest(int peakCount, bool visible);
    //! Polled by the view while the dialog is open: the playhead moves with the audio, which
    //! nothing in the device has reason to signal about
    Q_INVOKABLE void updatePlaybackStatus();

    //! Hands the live spectrum to @p renderer, an RtaRenderer. Polled by the view while it is shown.
    Q_INVOKABLE void updateSpectrumRenderer(QObject * renderer);

    //! Renders again once the knobs have settled: a drag would otherwise render on every step
    void schedule();

signals:
    void waveformChanged();
    void playbackStatusChanged();
    void modeChanged();

private:
    void render();
    //! Switches the live tap on for the device it is shown for, and off for any other
    void updateLiveTap();

    static constexpr int DebounceMs { 150 };

    Source m_source;
    QTimer m_timer;
    int m_peakCount { 0 };
    bool m_visible { false };
    QVariantList m_data;
    double m_duration { 0.0 };
    double m_audibleLength { 0.0 };
    Envelope m_envelope;
    Mode m_mode { Mode::Waveform };
    //! The device whose live tap is on, kept weakly so that a device gone from the rack is not held
    std::weak_ptr<Device> m_tappedDevice;
    //! The renderer and layout generation last given a layout, so that it is sent only when moved
    QObject * m_layoutRenderer { nullptr };
    uint32_t m_rendererGeneration { 0 };
};

} // namespace noteahead

#endif // DRUM_HIT_WAVEFORM_MODEL_HPP
