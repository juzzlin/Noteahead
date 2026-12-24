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

#include "master_profile.hpp"

#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"

#include <QStringList>
#include <QVariant>

#include <algorithm>
#include <array>
#include <cmath>

namespace noteahead {

namespace {

template<size_t N>
QString joinDoubles(const std::array<double, N> & values)
{
    QStringList parts;
    parts.reserve(static_cast<qsizetype>(N));
    for (const double value : values) {
        parts.append(QString::number(value, 'g', 9));
    }
    return parts.join(',');
}

template<size_t N>
bool parseDoubles(const QString & text, std::array<double, N> & out)
{
    if (text.isEmpty()) {
        return false;
    }
    const auto parts { text.split(u',') };
    if (parts.size() != static_cast<qsizetype>(N)) {
        return false;
    }
    for (size_t i = 0; i < N; i++) {
        bool ok { false };
        const double value { parts.at(static_cast<qsizetype>(i)).toDouble(&ok) };
        if (!ok || !std::isfinite(value)) {
            return false;
        }
        out[i] = value;
    }
    return true;
}

} // namespace

void serializeMasterProfileToXml(ProjectWriter & writer, const MasterProfile & profile)
{
    if (!profile.valid) {
        return;
    }

    namespace C = Constants::NahdXml;
    writer.writeStartElement(C::xmlKeyMasterProfile());
    writer.writeAttribute(C::xmlKeyName(), QString::fromStdString(profile.name));
    writer.writeAttribute(C::xmlKeySourceTrackCount(), QString::number(profile.sourceTrackCount));
    writer.writeAttribute(C::xmlKeyContour(), joinDoubles(profile.contour));
    writer.writeAttribute(C::xmlKeyMbVoicing(), joinDoubles(std::array<double, 4> { profile.mbLowAttackMs, profile.mbLowRatioScale, profile.mbLowPushScale, profile.mbThresholdTrimDb }));
    writer.writeAttribute(C::xmlKeyStereoVoicing(), joinDoubles(std::array<double, 3> { profile.stereoMidWidthTrim, profile.stereoHighWidthTrim, profile.stereoSheenOffsetDb }));
    writer.writeAttribute(C::xmlKeyClipperVoicing(), joinDoubles(std::array<double, 2> { profile.clipCeilingOffsetDb, profile.clipKneeDb }));
    writer.writeAttribute(C::xmlKeyTargetLufs(), QString::number(profile.targetLufs, 'g', 9));
    writer.writeAttribute(C::xmlKeyTargetLra(), QString::number(profile.targetLra, 'g', 9));
    writer.writeEndElement();
}

MasterProfile deserializeMasterProfileFromXml(ProjectReader & reader)
{
    namespace C = Constants::NahdXml;
    MasterProfile profile {};
    profile.name = reader.attribute(C::xmlKeyName()).toString().toStdString();

    bool countOk { false };
    if (const auto countVal { reader.attribute(C::xmlKeySourceTrackCount()).toString().toULongLong(&countOk) }; countOk) {
        profile.sourceTrackCount = static_cast<size_t>(countVal);
    }

    const bool contourOk { parseDoubles(reader.attribute(C::xmlKeyContour()).toString(), profile.contour) };

    std::array<double, 4> mb {};
    const bool mbOk { parseDoubles(reader.attribute(C::xmlKeyMbVoicing()).toString(), mb) };
    if (mbOk) {
        profile.mbLowAttackMs = std::clamp(mb[0], 5.0, 100.0);
        profile.mbLowRatioScale = std::clamp(mb[1], 0.5, 2.0);
        profile.mbLowPushScale = std::clamp(mb[2], 0.5, 2.0);
        profile.mbThresholdTrimDb = std::clamp(mb[3], -6.0, 6.0);
    }

    std::array<double, 3> stereo {};
    const bool stereoOk { parseDoubles(reader.attribute(C::xmlKeyStereoVoicing()).toString(), stereo) };
    if (stereoOk) {
        profile.stereoMidWidthTrim = std::clamp(stereo[0], -0.25, 0.25);
        profile.stereoHighWidthTrim = std::clamp(stereo[1], -0.25, 0.30);
        profile.stereoSheenOffsetDb = std::clamp(stereo[2], -18.0, 6.0);
    }

    std::array<double, 2> clipper {};
    const bool clipperOk { parseDoubles(reader.attribute(C::xmlKeyClipperVoicing()).toString(), clipper) };
    if (clipperOk) {
        profile.clipCeilingOffsetDb = std::clamp(clipper[0], 0.0, 6.0);
        profile.clipKneeDb = std::clamp(clipper[1], 0.5, 6.0);
    }

    bool lufsOk { false };
    if (const auto s { reader.attribute(C::xmlKeyTargetLufs()).toString() }; !s.isEmpty()) {
        if (const double v { s.toDouble(&lufsOk) }; lufsOk && std::isfinite(v)) {
            profile.targetLufs = std::clamp(v, -60.0, 0.0);
        }
    }

    bool lraOk { false };
    if (const auto s { reader.attribute(C::xmlKeyTargetLra()).toString() }; !s.isEmpty()) {
        if (const double v { s.toDouble(&lraOk) }; lraOk && std::isfinite(v)) {
            profile.targetLra = std::clamp(v, 0.0, 30.0);
        }
    }

    reader.skipCurrentElement();

    profile.valid = contourOk && mbOk && stereoOk && clipperOk;
    return profile;
}

} // namespace noteahead
