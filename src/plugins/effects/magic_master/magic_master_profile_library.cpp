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

#include "../../../common/constants/application_keys.hpp"
#include "../../../common/constants/parameter_keys.hpp"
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
#include <vector>

namespace noteahead {

namespace {

std::optional<MasterProfile> readProfileFromFile(const QString & path)
{
    QFile file { path };
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    NahdXmlReader reader { file };
    if (!reader.readNextStartElement() || reader.name() != Constants::NahdXml::xmlKeyMasterProfile()) {
        return std::nullopt;
    }
    const auto profile { deserializeMasterProfileFromXml(reader) };
    return profile.valid ? std::optional<MasterProfile> { profile } : std::nullopt;
}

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

QString MagicMasterProfileLibrary::findProfilePath(const QString & name) const
{
    if (name.isEmpty()) {
        return {};
    }

    const QDir dir { m_rootDirectory };
    if (!dir.exists()) {
        return {};
    }

    const QString directPath { profileFilePath(name) };
    if (QFileInfo::exists(directPath)) {
        if (const auto profile { readProfileFromFile(directPath) }; profile && profile->name == name.toStdString()) {
            return directPath;
        }
    }

    const auto entries { dir.entryInfoList(QStringList { QStringLiteral("*.xml") }, QDir::Files | QDir::Readable) };
    for (const auto & entry : entries) {
        if (const auto profile { readProfileFromFile(entry.filePath()) }; profile && profile->name == name.toStdString()) {
            return entry.filePath();
        }
    }
    return {};
}

std::optional<MasterProfile> MagicMasterProfileLibrary::loadProfile(const QString & name) const
{
    const QString path { findProfilePath(name) };
    return path.isEmpty() ? std::nullopt : readProfileFromFile(path);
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

    NahdXmlWriter writer { file };
    writer.setAutoFormatting(true);
    writer.writeStartDocument();
    serializeMasterProfileToXml(writer, profile);
    writer.writeEndDocument();
    return true;
}

bool MagicMasterProfileLibrary::renameProfile(const QString & oldName, const QString & newName) const
{
    const QString trimmedNew { newName.trimmed() };
    if (oldName.isEmpty() || trimmedNew.isEmpty() || oldName == trimmedNew) {
        return false;
    }
    if (!findProfilePath(trimmedNew).isEmpty()) {
        return false;
    }

    const QString oldPath { findProfilePath(oldName) };
    if (oldPath.isEmpty()) {
        return false;
    }

    auto profileOpt { readProfileFromFile(oldPath) };
    if (!profileOpt || !profileOpt->valid) {
        return false;
    }

    const QString newPath { profileFilePath(trimmedNew) };
    if (newPath != oldPath && QFileInfo::exists(newPath)) {
        return false;
    }

    profileOpt->name = trimmedNew.toStdString();
    if (!saveProfile(*profileOpt)) {
        return false;
    }
    if (oldPath != newPath) {
        QFile::remove(oldPath);
    }
    return true;
}

bool MagicMasterProfileLibrary::deleteProfile(const QString & name) const
{
    const QString path { findProfilePath(name) };
    return !path.isEmpty() && QFile::remove(path);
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
