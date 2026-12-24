// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "utils.hpp"

#include "constants/project_keys.hpp"
#include "parameter_mapper.hpp"
#include "xml/project_reader.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <string>

#include <QVariant>

namespace noteahead::Utils {
namespace Midi {

uint8_t scaleVelocityByKey(uint8_t velocity, uint8_t note, int keyTrackPercentage, int keyTrackOffset)
{
    if (keyTrackPercentage <= 0) {
        return velocity;
    }
    const double effectiveNote = std::max(0.0, static_cast<double>(note) - static_cast<double>(keyTrackOffset));
    const double factor = 1.0 - (static_cast<double>(keyTrackPercentage) / 100.0) * (effectiveNote / 127.0);
    return static_cast<uint8_t>(std::clamp(static_cast<double>(velocity) * factor, 0.0, 127.0));
}

double portNameMatchScore(const std::string & s1, const std::string & s2)
{
    if (s1.empty() || s2.empty()) {
        return 0;
    } else if (s1 == s2) {
        return 1;
    } else {
        size_t count = 0;
        while (count < s1.size() && count < s2.size() && s1.at(count) == s2.at(count)) {
            count++;
        }
        return static_cast<double>(count) / static_cast<double>(std::max(s1.size(), s2.size()));
    }
}
} // namespace Midi

namespace Misc {
void ensureFileExists(const std::filesystem::path & filePath)
{
    if (!filePath.empty() && !std::filesystem::exists(filePath)) {
        throw std::runtime_error("File does not exist: " + filePath.string());
    }
}

std::optional<double> parseDecimal(std::string_view str)
{
    double value;
    if (const auto [ptr, ec] = std::from_chars(str.begin(), str.end(), value); ec == std::errc()) {
        return value;
    } else {
        return std::nullopt;
    }
}

QStringList stdStringVectorToQStringList(const std::vector<std::string> & stringVector)
{
    QStringList stringList;
    std::ranges::transform(stringVector, std::back_inserter(stringList),
                           [](const auto & string) { return QString::fromStdString(string); });
    return stringList;
}
} // namespace Misc

namespace Xml {
std::optional<bool> readBoolAttribute(ProjectReader & reader, QString name, bool required)
{
    const auto attribute = reader.attribute(name);
    if (!attribute.isValid()) {
        if (required) {
            throw std::runtime_error { "Attribute '" + name.toStdString() + "' not found!" };
        }
        return {};
    } else {
        return attribute.toString() == Constants::NahdXml::xmlValueTrue();
    }
}

std::optional<int> readIntAttribute(ProjectReader & reader, QString name, bool required)
{
    const auto attribute = reader.attribute(name);
    if (!attribute.isValid()) {
        if (required) {
            throw std::runtime_error { "Attribute '" + name.toStdString() + "' not found!" };
        }
        return {};
    } else {
        return attribute.toInt();
    }
}

namespace {
constexpr double NormalizedXmlScale { 10000.0 };
} // namespace

int normalizedToXml(double value)
{
    return static_cast<int>(std::lround(value * NormalizedXmlScale));
}

double normalizedFromXml(int xmlValue)
{
    return static_cast<double>(xmlValue) / NormalizedXmlScale;
}

std::optional<double> readNormalizedAttribute(ProjectReader & reader, QString name)
{
    const auto xmlValue = readIntAttribute(reader, name, false);
    return xmlValue ? std::optional { normalizedFromXml(*xmlValue) } : std::nullopt;
}

std::optional<double> readDoubleAttribute(ProjectReader & reader, QString name, bool required)
{
    const auto attribute = reader.attribute(name);
    if (!attribute.isValid()) {
        if (required) {
            throw std::runtime_error { "Attribute '" + name.toStdString() + "' not found!" };
        }
        return {};
    } else {
        return attribute.toDouble();
    }
}

std::optional<size_t> readUIntAttribute(ProjectReader & reader, QString name, bool required)
{
    const auto attribute = reader.attribute(name);
    if (!attribute.isValid()) {
        if (required) {
            throw std::runtime_error { "Attribute '" + name.toStdString() + "' not found!" };
        }
        return {};
    } else {
        return attribute.toUInt();
    }
}

std::optional<QString> readStringAttribute(ProjectReader & reader, QString name, bool required)
{
    const auto attribute = reader.attribute(name);
    if (!attribute.isValid()) {
        if (required) {
            throw std::runtime_error { "Attribute '" + name.toStdString() + "' not found!" };
        }
        return {};
    } else {
        return attribute.toString();
    }
}

std::optional<std::chrono::milliseconds> readMSecAttribute(ProjectReader & reader, QString name, bool required)
{
    const auto attribute = reader.attribute(name);
    if (!attribute.isValid()) {
        if (required) {
            throw std::runtime_error { "Attribute '" + name.toStdString() + "' not found!" };
        }
        return {};
    } else {
        return static_cast<std::chrono::milliseconds>(attribute.toInt());
    }
}

} // namespace Xml

namespace Dsp {
float cutoffToHz(float cutoff, float sampleRate)
{
    const float maxFreq = std::min(20000.0f, sampleRate * 0.49f);
    return static_cast<float>(ParameterMapper::mapLogFrequency(cutoff, 0, maxFreq));
}

float dbToLinear(float db)
{
    return std::pow(10.0f, db / 20.0f);
}

float linearToDb(float linear)
{
    if (linear <= 1e-6f) {
        return -120.0f;
    }
    return 20.0f * std::log10(linear);
}

namespace {

double fastTanhImpl(double x)
{
    const double ax = std::abs(x);
    if (ax <= 1.0) {
        const double x2 = x * x;
        const double num = x * (135135.0 + x2 * (17325.0 + x2 * (378.0 + x2)));
        const double den = 135135.0 + x2 * (62370.0 + x2 * (3150.0 + x2 * 28.0));
        return num / den;
    }
    if (ax <= 4.0) {
        const double y = x * 0.25;
        const double y2 = y * y;
        const double num = y * (135135.0 + y2 * (17325.0 + y2 * (378.0 + y2)));
        const double den = 135135.0 + y2 * (62370.0 + y2 * (3150.0 + y2 * 28.0));
        double t = num / den;
        t = (2.0 * t) / (1.0 + t * t);
        t = (2.0 * t) / (1.0 + t * t);
        return t;
    }
    if (ax >= 18.5) {
        return x > 0.0 ? 1.0 : -1.0;
    }
    const double e = std::exp(-2.0 * ax);
    const double y = (1.0 - e) / (1.0 + e);
    return x >= 0.0 ? y : -y;
}

} // namespace

double fastTanh(double x)
{
    return fastTanhImpl(x);
}

void fastTanhPair(double & a, double & b)
{
    a = fastTanhImpl(a);
    b = fastTanhImpl(b);
}

void fastTanhBlock(float * data, size_t count, float gain)
{
    const double gainD = static_cast<double>(gain);
    for (size_t i = 0; i < count; i++) {
        data[i] = static_cast<float>(fastTanhImpl(static_cast<double>(data[i]) * gainD));
    }
}

float voiceStackGain(int voicesPerNote)
{
    return voicesPerNote > 1 ? 1.0f / std::sqrt(static_cast<float>(voicesPerNote)) : 1.0f;
}

double supersawCentreGain(double depth)
{
    return -0.55366 * depth + 0.99785;
}

double supersawSideGain(double depth)
{
    return -0.73764 * depth * depth + 1.2841 * depth + 0.044372;
}

double partlyRandomPhase(double fixed, double random, float randomness)
{
    double offset = random - fixed;
    offset -= std::round(offset);
    return std::fmod(fixed + static_cast<double>(randomness) * offset + 1.0, 1.0);
}
} // namespace Dsp
} // namespace noteahead::Utils
