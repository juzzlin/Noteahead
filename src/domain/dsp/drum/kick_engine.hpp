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

#ifndef KICK_ENGINE_HPP
#define KICK_ENGINE_HPP

#include "../cascaded_svf.hpp"
#include "drum_engine.hpp"
#include <cstdint>
#include <optional>
#include <random>

namespace noteahead {

class KickEngine : public DrumEngine
{
public:
    KickEngine();
    virtual ~KickEngine() override = default;

    void trigger(float velocity) override;
    float nextSample() override;
    bool isActive() const override;
    void reset() override;
    void stop() override;

    void setTune(float tune);
    void setAttack(float attack);
    void setClickTune(float tune);
    void setDecay(float decay);
    void setPitchDepth(float depth);
    void setPitchDecay(float decay);

    //! Base frequency the kick pitch sweep settles to for @p tune (0..1), in Hz.
    static double settledHz(float tune);
    //! The Tune (0..1) whose settled pitch is @p hz, or nullopt when outside the range.
    static std::optional<float> tuneForHz(double hz);

    void updateRates();

private:
    double m_phase { 0.0 };
    double m_clickPhase { 0.0 };
    float m_ampEnv { 0.0f };
    float m_clickEnv { 0.0f };
    float m_pitchEnv { 0.0f };
    bool m_active { false };

    float m_tune { 0.5f };
    float m_attack { 0.5f };
    float m_attackEnv { 0.0f };
    float m_clickTune { 0.5f };
    float m_decay { 0.5f };
    float m_pitchDepth { 0.5f };
    float m_pitchDecay { 0.5f };
    float m_velocity { 1.0f };
    float m_lastOut { 0.0f };
    float m_retriggerOffset { 0.0f };

    float m_ampDecayRate { 1.0f };
    float m_clickDecayRate { 1.0f };
    float m_pitchDecayRate { 1.0f };
    double m_lastSampleRate { 0.0 };
    bool m_stopping { false };

    //! Fixed so a render is reproducible: the engine is re-seeded in reset(), which
    //! every render start runs, rather than carrying state over from earlier playback.
    static constexpr uint32_t RngSeed { 1003 };
    std::mt19937 m_rng { RngSeed };
    std::uniform_real_distribution<float> m_dist { -1.0f, 1.0f };
    CascadedSvf m_noiseFilter;
};

} // namespace noteahead

#endif // KICK_ENGINE_HPP
