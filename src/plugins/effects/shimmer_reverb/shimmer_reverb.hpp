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

#ifndef SHIMMER_REVERB_HPP
#define SHIMMER_REVERB_HPP

#include "../../../domain/dsp/cascaded_svf.hpp"
#include "../../../domain/dsp/shimmer_reverb_core.hpp"
#include "../../../domain/effects/effect.hpp"

#include <atomic>

namespace noteahead {

//! A long, bright reverb whose tail is shifted up an octave and fed back into itself, so that every
//! pass climbs and the tail blooms into a choir above the source. The Space FX device's reverb as a
//! rack effect, with every control of the core out on the panel.
class ShimmerReverb : public Effect
{
public:
    ShimmerReverb();

    static std::string typeIdString();
    std::string type() const override;
    std::string typeId() const override;
    std::vector<std::string> modulationPriority() const override;

    void setSampleRate(double sampleRate) override;
    void reset() override;
    void sync() override;
    bool isSettled() const override;

    const EffectPresetList & factoryPresets() const override;

    //! The Mod Rate a knob position stands for, and back.
    static double modRateHz(float position);
    static float modRatePosition(double hz);

protected:
    void processSample(double & left, double & right) override;

private:
    void syncParameters();

    ShimmerReverbCore m_core;
    //! On the tail only, after the core: the dry never passes them. Each is an exact pass-through at
    //! the open end of its range, and stays smooth when swept there, so they always run.
    CascadedSvf m_lpfL;
    CascadedSvf m_lpfR;
    CascadedSvf m_hpfL;
    CascadedSvf m_hpfR;
    //! Set by sync() on the UI thread, taken by the audio thread, which alone touches the core.
    std::atomic<bool> m_shouldSyncParameters { true };
};

} // namespace noteahead

#endif // SHIMMER_REVERB_HPP
