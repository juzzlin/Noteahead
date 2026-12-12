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

#ifndef MASTER_PROFILE_HPP
#define MASTER_PROFILE_HPP

#include <array>
#include <cstddef>
#include <string>

namespace noteahead {

class ProjectReader;
class ProjectWriter;

//! Learned mastering reference voicing extracted from 1..N finished audio tracks.
struct MasterProfile
{
    static constexpr size_t EqBandCount = 7;

    std::string name;
    size_t sourceTrackCount = 0;

    //! 7-band tonal contour relative to 100 Hz - 8 kHz average (40, 85, 200, 500, 1.4k, 4.8k, 13k Hz).
    std::array<double, EqBandCount> contour { 4.0, 3.5, 1.6, 0.2, -0.3, -1.7, -5.5 };

    //! Multiband glue voicing.
    double mbLowAttackMs = 22.0;
    double mbLowRatioScale = 1.0;
    double mbLowPushScale = 1.0;
    double mbThresholdTrimDb = 0.0;

    //! Stereo & sheen voicing.
    double stereoMidWidthTrim = 0.0;
    double stereoHighWidthTrim = 0.0;
    double stereoSheenOffsetDb = 0.0;

    //! Soft clipper voicing.
    double clipCeilingOffsetDb = 2.0;
    double clipKneeDb = 3.0;

    //! Informational reference loudness metadata (opt-in matching).
    double targetLufs = -9.0;
    double targetLra = 4.0;
    bool valid = false;
};

class MasterProfileConsumer
{
public:
    virtual ~MasterProfileConsumer() = default;

    virtual void setCustomProfile(const MasterProfile & profile) = 0;
    virtual void clearCustomProfile() = 0;
    virtual MasterProfile customProfile() const = 0;
};

void serializeMasterProfileToXml(ProjectWriter & writer, const MasterProfile & profile);
MasterProfile deserializeMasterProfileFromXml(ProjectReader & reader);

} // namespace noteahead

#endif // MASTER_PROFILE_HPP
