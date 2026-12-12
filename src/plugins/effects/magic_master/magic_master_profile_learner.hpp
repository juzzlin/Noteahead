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

#ifndef MAGIC_MASTER_PROFILE_LEARNER_HPP
#define MAGIC_MASTER_PROFILE_LEARNER_HPP

#include "../../../domain/effects/master_profile.hpp"
#include "../../../domain/utility/loudness_analyzer.hpp"
#include "../../../domain/utility/spectrum_analyzer.hpp"
#include "../../../domain/utility/stereo_analyzer.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace noteahead {

//! Aggregates spectral balance, dynamics, and stereo metrics from 1..N reference masters into a bounded MasterProfile.
class MagicMasterProfileLearner
{
public:
    struct TrackMeasurements
    {
        SpectrumAnalyzer::Result spectrum {};
        LoudnessAnalyzer::Result loudness {};
        StereoAnalyzer::Result stereo {};
        bool valid = false;
    };

    //! Converts mono or >2ch interleaved samples into 2-channel interleaved stereo for analyzers that require stereo input.
    static void convertToStereo(std::span<const float> input, int channels, std::vector<float> & stereoOut);

    //! Analyzes an interleaved audio buffer (mono or stereo) into TrackMeasurements.
    static TrackMeasurements analyzeInterleaved(std::span<const float> interleaved, uint32_t sampleRate, int channels);

    //! Aggregates 1..N track measurements into a safe, bounded MasterProfile.
    static MasterProfile learnFromMeasurements(const std::string & name, const std::vector<TrackMeasurements> & tracks);

    //! Suggests a MagicMaster limiter thresholdDb to approximate targetLufs given calibrated -16 LUFS input and ceilingDb.
    static double computeThresholdForTargetLufs(double targetLufs, double ceilingDb);
};

} // namespace noteahead

#endif // MAGIC_MASTER_PROFILE_LEARNER_HPP
