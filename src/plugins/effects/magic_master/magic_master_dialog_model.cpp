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

#include "magic_master_dialog_model.hpp"

#include "../../../common/constants.hpp"
#include "magic_master.hpp"
#include "magic_master_profile_learner.hpp"

#include <QMetaObject>

#include <algorithm>
#include <utility>

namespace noteahead {

MagicMasterDialogModel::MagicMasterDialogModel(QObject * parent)
  : EffectDialogModel { parent }
{
    connect(this, &EffectDialogModel::rackChanged, this, &MagicMasterDialogModel::customProfileChanged);
    connect(this, &EffectDialogModel::effectIndexChanged, this, &MagicMasterDialogModel::customProfileChanged);
}

MagicMasterDialogModel::~MagicMasterDialogModel()
{
    if (m_learnThread.joinable()) {
        m_learnThread.join();
    }
}

void MagicMasterDialogModel::setProfileLibraryRoot(const QString & rootDirectory)
{
    m_profileLibrary = MagicMasterProfileLibrary { rootDirectory };
    emit learnedProfilesChanged();
}

float MagicMasterDialogModel::shortTermLufs() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->shortTermLufs();
    }
    return -70.0f;
}

float MagicMasterDialogModel::integratedLufs() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->integratedLufs();
    }
    return -70.0f;
}

float MagicMasterDialogModel::truePeakDb() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->truePeakDb();
    }
    return -70.0f;
}

float MagicMasterDialogModel::truePeakHoldDb() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->truePeakHoldDb();
    }
    return -70.0f;
}

float MagicMasterDialogModel::limiterBoostDb() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->limiterBoostDb();
    }
    return 0.0f;
}

bool MagicMasterDialogModel::isCalibrated() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->isCalibrated();
    }
    return false;
}

QString MagicMasterDialogModel::songContextSummary() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return QString::fromStdString(mm->songContextSummary());
    }
    return {};
}

float MagicMasterDialogModel::subHpfHz() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->subHpfHz();
    }
    return 28.0f;
}

float MagicMasterDialogModel::monoBassHz() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->monoBassHz();
    }
    return 125.0f;
}

float MagicMasterDialogModel::autoEqBandDb(int band) const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->autoEqBandDb(band);
    }
    return 0.0f;
}

float MagicMasterDialogModel::autoEqMaxMoveDb() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->autoEqMaxMoveDb();
    }
    return 0.0f;
}

float MagicMasterDialogModel::resonanceCutDb() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->resonanceCutDb();
    }
    return 0.0f;
}

float MagicMasterDialogModel::multibandReductionDb(int band) const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->multibandReductionDb(band);
    }
    return 0.0f;
}

float MagicMasterDialogModel::stereoCorrelation() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->stereoCorrelation();
    }
    return 1.0f;
}

float MagicMasterDialogModel::stereoWidthPercent() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->stereoWidthPercent();
    }
    return 100.0f;
}

float MagicMasterDialogModel::clipperReductionDb() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->clipperReductionDb();
    }
    return 0.0f;
}

float MagicMasterDialogModel::limiterReductionDb() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->limiterReductionDb();
    }
    return 0.0f;
}

void MagicMasterDialogModel::resetMeters()
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        mm->requestResetMeters();
    }
}

void MagicMasterDialogModel::clearCalibration()
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        mm->clearCalibration();
    }
}

void MagicMasterDialogModel::resetToneEq()
{
    if (!std::dynamic_pointer_cast<MagicMaster>(effect())) {
        return;
    }
    namespace C = Constants::NahdXml;
    const float flat { MagicMaster::toneGainPosition(0.0) };
    setParameterValues({
      { C::xmlKeyLowGain(), flat },
      { C::xmlKeyMidGain(), flat },
      { C::xmlKeyHighGain(), flat },
    });
}

void MagicMasterDialogModel::notifyRackParametersChanged()
{
    notifyRackChanged();
}

QStringList MagicMasterDialogModel::learnedProfileNames() const
{
    return m_profileLibrary.listProfileNames();
}

bool MagicMasterDialogModel::isLearning() const
{
    return m_isLearning.load(std::memory_order_acquire);
}

double MagicMasterDialogModel::learnProgress() const
{
    return m_learnProgress;
}

QString MagicMasterDialogModel::learnStatus() const
{
    return m_learnStatus;
}

QString MagicMasterDialogModel::activeCustomProfileName() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return QString::fromStdString(profile.name);
        }
    }
    return {};
}

int MagicMasterDialogModel::activeCustomProfileTrackCount() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return static_cast<int>(profile.sourceTrackCount);
        }
    }
    return 0;
}

double MagicMasterDialogModel::activeCustomProfileTargetLufs() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return profile.targetLufs;
        }
    }
    return -9.0;
}

double MagicMasterDialogModel::activeCustomProfileTargetLra() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return profile.targetLra;
        }
    }
    return 4.0;
}

QVariantMap MagicMasterDialogModel::learnedProfileDetails(const QString & name) const
{
    const auto profileOpt { m_profileLibrary.loadProfile(name) };
    if (!profileOpt) {
        return {};
    }
    const auto & profile { *profileOpt };
    QVariantList contour;
    for (const double bandDb : profile.contour) {
        contour.append(bandDb);
    }
    QVariantMap map;
    map.insert(QStringLiteral("valid"), profile.valid);
    map.insert(QStringLiteral("name"), QString::fromStdString(profile.name));
    map.insert(QStringLiteral("trackCount"), static_cast<int>(profile.sourceTrackCount));
    map.insert(QStringLiteral("targetLufs"), profile.targetLufs);
    map.insert(QStringLiteral("targetLra"), profile.targetLra);
    map.insert(QStringLiteral("contour"), contour);
    map.insert(QStringLiteral("midWidthTrim"), profile.stereoMidWidthTrim);
    map.insert(QStringLiteral("highWidthTrim"), profile.stereoHighWidthTrim);
    return map;
}

void MagicMasterDialogModel::applyLearnedProfile(const QString & name)
{
    const auto profileOpt { m_profileLibrary.loadProfile(name) };
    if (!profileOpt || !profileOpt->valid) {
        return;
    }
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        mm->setCustomProfile(*profileOpt);
        setParameterValues({ { Constants::NahdXml::xmlKeyEqProfile(), static_cast<float>(MagicMaster::EqProfile::Custom) } });
        mm->sync();
        notifyRackChanged();
        emit customProfileChanged();
    }
}

bool MagicMasterDialogModel::renameLearnedProfile(const QString & oldName, const QString & newName)
{
    const QString trimmedNew { newName.trimmed() };
    if (m_isLearning.load(std::memory_order_acquire) || !m_profileLibrary.renameProfile(oldName, trimmedNew)) {
        return false;
    }

    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        auto activeProfile { mm->customProfile() };
        if (activeProfile.valid && activeProfile.name == oldName.toStdString()) {
            activeProfile.name = trimmedNew.toStdString();
            mm->setCustomProfile(activeProfile);
            mm->sync();
            notifyRackChanged();
            emit customProfileChanged();
        }
    }

    emit learnedProfilesChanged();
    return true;
}

void MagicMasterDialogModel::deleteLearnedProfile(const QString & name)
{
    if (m_profileLibrary.deleteProfile(name)) {
        emit learnedProfilesChanged();
    }
}

void MagicMasterDialogModel::matchLearnedProfileLoudness()
{
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm) {
        return;
    }
    const auto profile { mm->customProfile() };
    if (!profile.valid) {
        return;
    }
    const double targetThresholdDb { MagicMasterProfileLearner::computeThresholdForTargetLufs(profile.targetLufs, mm->ceilingDb()) };
    setParameterValues({ { Constants::NahdXml::xmlKeyThreshold(), MagicMaster::thresholdPosition(targetThresholdDb) } });
    mm->sync();
    notifyRackChanged();
}

QStringList MagicMasterDialogModel::scanAudioFolder(const QUrl & folderUrl) const
{
    return MagicMasterProfileLibrary::scanFolderForAudioFiles(localPathFromUrl(folderUrl));
}

QString MagicMasterDialogModel::localPathFromUrl(const QUrl & url) const
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

void MagicMasterDialogModel::refreshLearnedProfiles()
{
    emit learnedProfilesChanged();
    emit customProfileChanged();
}

void MagicMasterDialogModel::startLearning(const QString & profileName, const QStringList & filePaths)
{
    const QString trimmedName { profileName.trimmed() };
    if (m_isLearning.load(std::memory_order_acquire) || trimmedName.isEmpty() || filePaths.isEmpty()) {
        return;
    }

    if (m_learnThread.joinable()) {
        m_learnThread.join();
    }

    m_isLearning.store(true, std::memory_order_release);
    m_learnProgress = 0.0;
    m_learnStatus = tr("Scanning %1 file(s)...").arg(filePaths.size());
    emit isLearningChanged();
    emit learnProgressChanged();
    emit learnStatusChanged();

    m_learnThread = std::thread([this, trimmedName, filePaths]() {
        const auto learned { MagicMasterProfileLibrary::learnFromFiles(trimmedName, filePaths, [this](int done, int total, const QString & currentFile) {
            const double progress { total > 0 ? static_cast<double>(done) / static_cast<double>(total) : 0.0 };
            const QString status { currentFile.isEmpty() ? tr("Finalizing profile...") : tr("Analyzing %1 (%2/%3)").arg(currentFile).arg(done + 1).arg(total) };
            QMetaObject::invokeMethod(this, [this, progress, status]() {
                m_learnProgress = progress;
                m_learnStatus = status;
                emit learnProgressChanged();
                emit learnStatusChanged(); }, Qt::QueuedConnection);
        }) };

        const int fileCount { static_cast<int>(filePaths.size()) };
        QMetaObject::invokeMethod(this, [this, learned, fileCount]() { finishLearningOnMainThread(learned, fileCount); }, Qt::QueuedConnection);
    });
}

void MagicMasterDialogModel::finishLearningOnMainThread(const MasterProfile & profile, int totalFiles)
{
    m_isLearning.store(false, std::memory_order_release);
    m_learnProgress = 1.0;

    if (!profile.valid) {
        m_learnStatus = tr("Could not extract a valid profile from the selected files.");
        emit learnProgressChanged();
        emit learnStatusChanged();
        emit isLearningChanged();
        emit learningFinished(false, {}, m_learnStatus);
        return;
    }

    const QString name { QString::fromStdString(profile.name) };
    if (!m_profileLibrary.saveProfile(profile)) {
        m_learnStatus = tr("Failed to save profile '%1'.").arg(name);
        emit learnProgressChanged();
        emit learnStatusChanged();
        emit isLearningChanged();
        emit learningFinished(false, name, m_learnStatus);
        return;
    }

    m_learnStatus = tr("Learned '%1' from %2/%3 track(s) (target %4 LUFS)")
                      .arg(name)
                      .arg(profile.sourceTrackCount)
                      .arg(totalFiles)
                      .arg(profile.targetLufs, 0, 'f', 1);
    emit learnedProfilesChanged();
    applyLearnedProfile(name);
    emit learnProgressChanged();
    emit learnStatusChanged();
    emit isLearningChanged();
    emit learningFinished(true, name, m_learnStatus);
}

} // namespace noteahead
