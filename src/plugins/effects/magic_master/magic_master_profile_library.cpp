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

#include "magic_master_profile_library.hpp"

#include "../../../common/constants.hpp"
#include "../../../domain/utility/loudness_analyzer.hpp"
#include "../../../domain/utility/spectrum_analyzer.hpp"
#include "../../../domain/utility/stereo_analyzer.hpp"
#include "../../../infra/audio/backend/sndfile_reader.hpp"
#include "../../../infra/xml/nahd_xml_reader.hpp"
#include "../../../infra/xml/nahd_xml_writer.hpp"
#include "magic_master_profile_learner.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace noteahead {

namespace {

QString sanitizedFileName(const QString & profileName)
{
    QString sanitized;
    for (const auto & character : profileName) {
        sanitized.append(character.isLetterOrNumber() || character == '-' || character == '_' || character == ' ' ? character : QChar { '_' });
    }
    sanitized = sanitized.simplified();
    if (sanitized.isEmpty() || sanitized == QString { sanitized.size(), QChar { '_' } }) {
        sanitized = QString::fromLatin1(QCryptographicHash::hash(profileName.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    }
    return sanitized;
}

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

MagicMasterProfileLearner::TrackMeasurements analyzeFile(const QString & filePath)
{
    MagicMasterProfileLearner::TrackMeasurements result {};

    SndFileReader reader;
    AudioFileReader::Info info {};
    if (!reader.open(filePath.toStdString(), AudioFileReader::Mode::Read, info)) {
        return result;
    }
    if (info.samplerate <= 0 || info.channels <= 0) {
        reader.close();
        return result;
    }

    const double sr { static_cast<double>(info.samplerate) };
    const int channels { info.channels };
    LoudnessAnalyzer loudness { sr };
    SpectrumAnalyzer spectrum { sr, channels };
    StereoAnalyzer stereo { sr };

    constexpr size_t FramesPerChunk = 8192;
    std::vector<float> buffer(FramesPerChunk * static_cast<size_t>(channels));
    std::vector<float> stereoBuffer;
    int64_t framesRead { 0 };
    while ((framesRead = reader.readFloat(buffer)) > 0) {
        const size_t numSamples { static_cast<size_t>(framesRead * channels) };
        if (channels == 2) {
            loudness.process(buffer.data(), numSamples);
            stereo.process(buffer.data(), numSamples);
        } else {
            MagicMasterProfileLearner::convertToStereo(std::span<const float> { buffer.data(), numSamples }, channels, stereoBuffer);
            loudness.process(stereoBuffer.data(), stereoBuffer.size());
        }
        spectrum.process(buffer.data(), numSamples);
    }
    reader.close();

    result.loudness = loudness.calculate();
    result.spectrum = spectrum.calculate();
    result.stereo = channels == 2 ? stereo.calculate() : StereoAnalyzer::Result {};
    result.valid = result.spectrum.isValid && result.loudness.integratedLoudness > -60.0f;
    return result;
}

} // namespace

MagicMasterProfileLibrary::MagicMasterProfileLibrary(QString rootDirectory)
  : m_rootDirectory { std::move(rootDirectory) }
{
    if (m_rootDirectory.isEmpty()) {
        m_rootDirectory = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
          + QDir::separator() + Constants::applicationName()
          + QDir::separator() + Constants::magicMasterProfileDirectoryName();
    }
}

QString MagicMasterProfileLibrary::rootDirectory() const
{
    return m_rootDirectory;
}

QString MagicMasterProfileLibrary::profileFilePath(const QString & name) const
{
    return m_rootDirectory + QDir::separator() + sanitizedFileName(name) + QStringLiteral(".xml");
}

QStringList MagicMasterProfileLibrary::listProfileNames() const
{
    const QDir dir { m_rootDirectory };
    if (!dir.exists()) {
        return {};
    }

    QStringList names;
    const auto entries { dir.entryInfoList(QStringList { QStringLiteral("*.xml") }, QDir::Files | QDir::Readable, QDir::Name) };
    for (const auto & entry : entries) {
        QFile file { entry.filePath() };
        if (!file.open(QIODevice::ReadOnly)) {
            continue;
        }
        NahdXmlReader reader { file };
        if (reader.readNextStartElement() && reader.name() == Constants::NahdXml::xmlKeyMasterProfile()) {
            const auto name { reader.attribute(Constants::NahdXml::xmlKeyName()).toString() };
            if (!name.isEmpty()) {
                names.push_back(name);
            }
        }
    }
    std::sort(names.begin(), names.end(), [](const QString & a, const QString & b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    return names;
}

std::optional<MasterProfile> MagicMasterProfileLibrary::loadProfile(const QString & name) const
{
    if (name.isEmpty()) {
        return std::nullopt;
    }

    const QDir dir { m_rootDirectory };
    if (!dir.exists()) {
        return std::nullopt;
    }

    auto readFromFile = [](const QString & path) -> std::optional<MasterProfile> {
        QFile file { path };
        if (!file.open(QIODevice::ReadOnly)) {
            return std::nullopt;
        }
        NahdXmlReader reader { file };
        namespace C = Constants::NahdXml;
        if (!reader.readNextStartElement() || reader.name() != C::xmlKeyMasterProfile()) {
            return std::nullopt;
        }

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

        profile.valid = contourOk && mbOk && stereoOk && clipperOk;
        return profile.valid ? std::optional<MasterProfile> { profile } : std::nullopt;
    };

    const QString directPath { profileFilePath(name) };
    if (QFileInfo::exists(directPath)) {
        if (const auto profile { readFromFile(directPath) }; profile && profile->name == name.toStdString()) {
            return profile;
        }
    }

    const auto entries { dir.entryInfoList(QStringList { QStringLiteral("*.xml") }, QDir::Files | QDir::Readable) };
    for (const auto & entry : entries) {
        if (const auto profile { readFromFile(entry.filePath()) }; profile && profile->name == name.toStdString()) {
            return profile;
        }
    }
    return std::nullopt;
}

bool MagicMasterProfileLibrary::saveProfile(const MasterProfile & profile) const
{
    if (!profile.valid || profile.name.empty()) {
        return false;
    }

    QDir dir { m_rootDirectory };
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    const QString path { profileFilePath(QString::fromStdString(profile.name)) };
    QFile file { path };
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }

    namespace C = Constants::NahdXml;
    NahdXmlWriter writer { file };
    writer.setAutoFormatting(true);
    writer.writeStartDocument();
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
    writer.writeEndDocument();
    return true;
}

bool MagicMasterProfileLibrary::deleteProfile(const QString & name) const
{
    if (name.isEmpty()) {
        return false;
    }

    const QString directPath { profileFilePath(name) };
    if (QFileInfo::exists(directPath)) {
        return QFile::remove(directPath);
    }

    const QDir dir { m_rootDirectory };
    if (!dir.exists()) {
        return false;
    }
    const auto entries { dir.entryInfoList(QStringList { QStringLiteral("*.xml") }, QDir::Files | QDir::Readable) };
    for (const auto & entry : entries) {
        QFile file { entry.filePath() };
        if (file.open(QIODevice::ReadOnly)) {
            NahdXmlReader reader { file };
            if (reader.readNextStartElement() && reader.name() == Constants::NahdXml::xmlKeyMasterProfile()) {
                if (reader.attribute(Constants::NahdXml::xmlKeyName()).toString() == name) {
                    file.close();
                    return QFile::remove(entry.filePath());
                }
            }
        }
    }
    return false;
}

QStringList MagicMasterProfileLibrary::supportedExtensions()
{
    return {
        QStringLiteral("wav"),
        QStringLiteral("flac"),
        QStringLiteral("mp3"),
        QStringLiteral("ogg"),
        QStringLiteral("aiff"),
        QStringLiteral("aif")
    };
}

QStringList MagicMasterProfileLibrary::scanFolderForAudioFiles(const QString & folderPath)
{
    const QDir dir { folderPath };
    if (!dir.exists()) {
        return {};
    }

    QStringList filters;
    for (const auto & ext : supportedExtensions()) {
        filters.append(QStringLiteral("*.") + ext);
    }

    QStringList files;
    const auto entries { dir.entryInfoList(filters, QDir::Files | QDir::Readable, QDir::Name) };
    files.reserve(entries.size());
    for (const auto & entry : entries) {
        files.push_back(entry.absoluteFilePath());
    }
    return files;
}

MasterProfile MagicMasterProfileLibrary::learnFromFiles(
  const QString & profileName,
  const QStringList & filePaths,
  const std::function<void(int done, int total, const QString & currentFile)> & onProgress)
{
    std::vector<MagicMasterProfileLearner::TrackMeasurements> tracks;
    tracks.reserve(static_cast<size_t>(filePaths.size()));

    const int total { static_cast<int>(filePaths.size()) };
    for (int i = 0; i < total; i++) {
        const QString & filePath { filePaths.at(i) };
        if (onProgress) {
            onProgress(i, total, QFileInfo { filePath }.fileName());
        }
        tracks.push_back(analyzeFile(filePath));
    }
    if (onProgress) {
        onProgress(total, total, QString {});
    }

    return MagicMasterProfileLearner::learnFromMeasurements(profileName.toStdString(), tracks);
}

} // namespace noteahead
