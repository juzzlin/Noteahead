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

#ifndef SYNTH_SAW_OSCILLATOR_HPP
#define SYNTH_SAW_OSCILLATOR_HPP

#include <array>
#include <cstddef>
#include <vector>

namespace noteahead {

struct SynthSawTableParams
{
    double character { 0.0 };
    double spectralTilt { 0.5 };
    double harmonicLimit { 1.0 };
    double oddEven { 0.5 };

    bool operator==(const SynthSawTableParams &) const = default;
};

//! Holds band-limited mip-mapped wavetables for Models 0 (Fourier / Gibbs) and 1 (Lanczos Smooth),
//! and evaluates all four morphable saw models for Synth Saw:
//!   0: Fourier / Gibbs (band-limited with controllable Gibbs edge ringing & spectral tilt)
//!   1: Lanczos Smooth (sigma-smoothed Fourier spectrum)
//!   2: PolyBLEP (analytical anti-aliased ramp with asymmetric curve & harmonic folding)
//!   3: Curved Ramp (analog RC exponential charge ramp with finite reset discharge)
class SynthSawTableBank
{
public:
    static constexpr size_t TableSize { 2048 };
    static constexpr size_t MipCount { 10 };

    SynthSawTableBank();

    void rebuild(const SynthSawTableParams & params);

    double sampleFourier(double phase, double phaseStep, double curve) const;
    double sampleLanczos(double phase, double phaseStep, double curve) const;

    static double samplePolyBlep(double phase, double phaseStep, double curve, double oddEven, double character);
    static double sampleCurvedRamp(double phase, double phaseStep, double curve, double oddEven, double character);

    double sampleMorphed(double phase, double phaseStep, double modelMorph, double curve, double oddEven, double character) const;

    std::vector<float> previewWaveform(double modelMorph, double curve, double oddEven, double character, size_t points) const;

private:
    static double sampleMipTable(const std::array<std::array<double, TableSize>, MipCount> & tables,
                                 double phase, double phaseStep, double curve);

    bool m_initialized { false };
    SynthSawTableParams m_lastParams {};
    std::array<std::array<double, TableSize>, MipCount> m_fourierTables {};
    std::array<std::array<double, TableSize>, MipCount> m_lanczosTables {};
};

} // namespace noteahead

#endif // SYNTH_SAW_OSCILLATOR_HPP
