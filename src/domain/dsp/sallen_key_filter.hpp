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

#ifndef SALLEN_KEY_FILTER_HPP
#define SALLEN_KEY_FILTER_HPP

#include "dsp_component.hpp"

namespace noteahead {

//! Zero-delay-feedback (Zavalishin TPT) two-pole MS-style Sallen-Key low-pass filter with
//! asymmetric diode clipping in the resonance path.
class SallenKeyFilter : public DspComponent
{
public:
    void setSampleRate(double sampleRate) override;

    //! \param frequency Corner in Hz.
    void setCutoff(double frequency);

    //! \param resonance 0..1 resonance amount.
    void setResonance(double resonance);

    //! \param drive 0..1 input and resonance saturation drive.
    void setDrive(double drive);

    double process(double input);
    void reset();

private:
    void updateCoefficients();

    double m_cutoff { 1000.0 };
    double m_k { 0.0 };
    double m_drive { 1.0 };
    double m_lastCutoff { -1.0 };
    double m_lastSampleRate { -1.0 };
    double m_G { 0.0 };
    double m_s1 { 0.0 };
    double m_s2 { 0.0 };
};

} // namespace noteahead

#endif // SALLEN_KEY_FILTER_HPP
