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

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../view/controllers/effect_rack_controller.hpp"
#include "magic_master.hpp"
#include "magic_master_profile_learner.hpp"

#include <QMetaObject>

#include <algorithm>
#include <cmath>
#include <utility>

namespace noteahead {

MagicMasterDialogModel::MagicMasterDialogModel(QObject * parent)
  : EffectDialogModel { parent }
{
    connect(this, &EffectDialogModel::rackChanged, this, &MagicMasterDialogModel::connectRackRevisionSignal);
    connect(this, &EffectDialogModel::rackChanged, this, &MagicMasterDialogModel::onRackRevisionChanged);
    connect(this, &EffectDialogModel::effectIndexChanged, this, &MagicMasterDialogModel::onRackRevisionChanged);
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

namespace {

QString formatSignedDb(double db)
{
    if (std::abs(db) < 0.05) {
        return QStringLiteral("0.0");
    }
    return (db > 0.0 ? QStringLiteral("+") : QString {}) + QString::number(db, 'f', 1);
}

} // namespace

float MagicMasterDialogModel::autoEqBandDb(int band) const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->autoEqBandDb(band);
    }
    return 0.0f;
}

bool MagicMasterDialogModel::autoEqBandLimited(int band) const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->autoEqBandLimited(band);
    }
    return false;
}

QString MagicMasterDialogModel::autoEqBandLabel(int band) const
{
    if (band < 0 || static_cast<size_t>(band) >= MagicMaster::EqBandCount) {
        return {};
    }
    const double hz { MagicMaster::EqCenterHz[static_cast<size_t>(band)] };
    if (hz < 1000.0) {
        return QString { "%1 Hz" }.arg(std::lround(hz));
    }
    const double khz { hz / 1000.0 };
    if (std::abs(khz - std::round(khz)) < 0.05) {
        return QString { "%1 kHz" }.arg(std::lround(khz));
    }
    return QString { "%1 kHz" }.arg(khz, 0, 'f', 1);
}

QString MagicMasterDialogModel::autoEqBandTooltip(int band) const
{
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm || band < 0 || static_cast<size_t>(band) >= MagicMaster::EqBandCount) {
        return {};
    }
    const QString label { autoEqBandLabel(band) };
    const QString appliedStr { formatSignedDb(static_cast<double>(mm->autoEqBandDb(band))) };
    if (!mm->autoEqBandLimited(band)) {
        return QString { "%1: %2 dB" }.arg(label, appliedStr);
    }
    const QString limitStr { formatSignedDb(static_cast<double>(mm->autoEqBandLimitDb(band))) };
    const QString desiredStr { formatSignedDb(static_cast<double>(mm->autoEqBandDesiredDb(band))) };
    if (mm->autoEqBandBassExcessHeld(band)) {
        return tr("%1: %2 dB (boost held at %3 dB by bass excess; wanted %4 dB)").arg(label, appliedStr, limitStr, desiredStr);
    }
    return tr("%1: %2 dB (at %3 dB limit; wanted %4 dB)").arg(label, appliedStr, limitStr, desiredStr);
}

bool MagicMasterDialogModel::hasAutoEqLimitWarning() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->anyAutoEqBandLimited();
    }
    return false;
}

bool MagicMasterDialogModel::hasLimitWarnings() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        return mm->anyAutoEqBandLimited() || mm->inputTrimLimit().reason != MagicMaster::InputTrimLimit::Reason::None;
    }
    return false;
}

QString MagicMasterDialogModel::limitWarningSummary() const
{
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm) {
        return {};
    }
    QStringList parts;
    const auto trimLimit { mm->inputTrimLimit() };
    if (trimLimit.reason == MagicMaster::InputTrimLimit::Reason::RangeLimit) {
        parts.push_back(tr("Input Trim at %1 dB limit (wanted %2 dB)").arg(formatSignedDb(trimLimit.appliedDb), formatSignedDb(trimLimit.desiredDb)));
    } else if (trimLimit.reason == MagicMaster::InputTrimLimit::Reason::PeakHeadroom) {
        parts.push_back(tr("Input Trim capped at %1 dB by peak headroom").arg(formatSignedDb(trimLimit.appliedDb)));
    }
    QStringList limitedBands;
    for (int b = 0; b < static_cast<int>(MagicMaster::EqBandCount); b++) {
        if (mm->autoEqBandLimited(b)) {
            limitedBands.push_back(QString { "%1 (%2 dB)" }.arg(autoEqBandLabel(b), formatSignedDb(static_cast<double>(mm->autoEqBandDb(b)))));
        }
    }
    if (!limitedBands.isEmpty()) {
        if (mm->eqMode() != MagicMaster::EqMode::Wide) {
            parts.push_back(tr("Auto EQ limit reached: %1 — try Wide mode, Tone EQ, or adjust in the mix").arg(limitedBands.join(QStringLiteral(", "))));
        } else {
            parts.push_back(tr("Auto EQ limit reached: %1 — adjust in the mix or Tone EQ").arg(limitedBands.join(QStringLiteral(", "))));
        }
    }
    return parts.join(QStringLiteral(" · "));
}

QString MagicMasterDialogModel::limitWarningDetails() const
{
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm) {
        return {};
    }
    QStringList lines;
    const auto trimLimit { mm->inputTrimLimit() };
    if (trimLimit.reason == MagicMaster::InputTrimLimit::Reason::RangeLimit) {
        lines.push_back(tr("• Input Trim hit its %1 dB limit (calibration wanted %2 dB to reach -16 LUFS).")
                          .arg(formatSignedDb(trimLimit.appliedDb), formatSignedDb(trimLimit.desiredDb)));
    } else if (trimLimit.reason == MagicMaster::InputTrimLimit::Reason::PeakHeadroom) {
        lines.push_back(tr("• Input Trim capped at %1 dB to keep peaks below -1 dBFS (calibration wanted %2 dB for -16 LUFS).")
                          .arg(formatSignedDb(trimLimit.appliedDb), formatSignedDb(trimLimit.desiredDb)));
    }
    bool anyBand { false };
    for (int b = 0; b < static_cast<int>(MagicMaster::EqBandCount); b++) {
        if (!mm->autoEqBandLimited(b)) {
            continue;
        }
        anyBand = true;
        const QString label { autoEqBandLabel(b) };
        const QString limitStr { formatSignedDb(static_cast<double>(mm->autoEqBandLimitDb(b))) };
        const QString desiredStr { formatSignedDb(static_cast<double>(mm->autoEqBandDesiredDb(b))) };
        if (mm->autoEqBandBassExcessHeld(b)) {
            lines.push_back(tr("• %1: boost held at %2 dB because 85 Hz bass is above target (wanted %3 dB).").arg(label, limitStr, desiredStr));
        } else {
            lines.push_back(tr("• %1: capped at %2 dB limit (wanted %3 dB).").arg(label, limitStr, desiredStr));
        }
    }
    if (anyBand) {
        if (mm->eqMode() != MagicMaster::EqMode::Wide) {
            lines.push_back(tr("Auto EQ safety limits prevent boosting hiss or cutting too aggressively. Switch Auto EQ to Wide for higher limits, or make larger tonal changes in the mix or with Tone EQ."));
        } else {
            lines.push_back(tr("Auto EQ safety limits prevent boosting hiss or cutting too aggressively. Larger tonal changes are best made in the mix or with Tone EQ."));
        }
    }
    return lines.join(QStringLiteral("\n"));
}

float MagicMasterDialogModel::autoEqScaleDb() const
{
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    return static_cast<float>(mm ? mm->eqCaps().moveDb : MagicMaster::DefaultEqCaps.moveDb);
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
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm && mm->eqProfile() == MagicMaster::EqProfile::Custom) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return QString::fromStdString(profile.name);
        }
    }
    return {};
}

int MagicMasterDialogModel::activeCustomProfileTrackCount() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm && mm->eqProfile() == MagicMaster::EqProfile::Custom) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return static_cast<int>(profile.sourceTrackCount);
        }
    }
    return 0;
}

double MagicMasterDialogModel::activeCustomProfileTargetLufs() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm && mm->eqProfile() == MagicMaster::EqProfile::Custom) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return profile.targetLufs;
        }
    }
    return -9.0;
}

double MagicMasterDialogModel::activeCustomProfileTargetLra() const
{
    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm && mm->eqProfile() == MagicMaster::EqProfile::Custom) {
        const auto profile { mm->customProfile() };
        if (profile.valid) {
            return profile.targetLra;
        }
    }
    return 4.0;
}

QString MagicMasterDialogModel::lufsMatchedProfileName() const
{
    if (m_lufsMatchedProfileName.isEmpty()) {
        return {};
    }
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm || m_lufsMatchEffect.lock() != mm) {
        return {};
    }
    return m_lufsMatchedProfileName;
}

double MagicMasterDialogModel::preMatchThresholdDb() const
{
    return m_preMatchThresholdDb.value_or(-6.0);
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
        m_lastActiveCustomProfileName = activeCustomProfileName();
        emit customProfileChanged();
    }
}

bool MagicMasterDialogModel::renameLearnedProfile(const QString & oldName, const QString & newName)
{
    const QString trimmedNew { newName.trimmed() };
    if (m_isLearning.load(std::memory_order_acquire) || !m_profileLibrary.renameProfile(oldName, trimmedNew)) {
        return false;
    }

    bool renamedMatchedProfile { false };
    if (m_lufsMatchedProfileName == oldName) {
        m_lufsMatchedProfileName = trimmedNew;
        renamedMatchedProfile = true;
    }

    if (const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) }; mm) {
        auto activeProfile { mm->customProfile() };
        if (activeProfile.valid && activeProfile.name == oldName.toStdString()) {
            activeProfile.name = trimmedNew.toStdString();
            mm->setCustomProfile(activeProfile);
            mm->sync();
            notifyRackChanged();
            m_lastActiveCustomProfileName = activeCustomProfileName();
            emit customProfileChanged();
        }
    }

    if (renamedMatchedProfile) {
        emit lufsMatchChanged();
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

    const bool alreadyUpdating { m_updatingLufsMatch };
    m_updatingLufsMatch = true;
    if (m_lufsMatchEffect.lock() != mm || !m_preMatchThresholdDb.has_value()) {
        m_preMatchThresholdDb = mm->thresholdDb();
    }

    const double targetThresholdDb { MagicMasterProfileLearner::computeThresholdForTargetLufs(profile.targetLufs, mm->ceilingDb()) };
    m_lufsMatchEffect = mm;
    m_lufsMatchedProfileName = QString::fromStdString(profile.name);
    setParameterValues({ { Constants::NahdXml::xmlKeyThreshold(), MagicMaster::thresholdPosition(targetThresholdDb) } });
    mm->sync();
    notifyRackChanged();
    m_updatingLufsMatch = alreadyUpdating;
    emit lufsMatchChanged();
}

void MagicMasterDialogModel::unmatchLearnedProfileLoudness()
{
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm || m_lufsMatchEffect.lock() != mm || !m_preMatchThresholdDb.has_value()) {
        clearLufsMatchState();
        return;
    }

    const double restoreThresholdDb { *m_preMatchThresholdDb };
    const bool alreadyUpdating { m_updatingLufsMatch };
    m_updatingLufsMatch = true;
    m_lufsMatchEffect.reset();
    m_lufsMatchedProfileName.clear();
    m_preMatchThresholdDb.reset();
    setParameterValues({ { Constants::NahdXml::xmlKeyThreshold(), MagicMaster::thresholdPosition(restoreThresholdDb) } });
    mm->sync();
    notifyRackChanged();
    m_updatingLufsMatch = alreadyUpdating;
    emit lufsMatchChanged();
}

void MagicMasterDialogModel::toggleMatchLearnedProfileLoudness(const QString & name)
{
    reconcileLufsMatchState();
    if (!m_lufsMatchedProfileName.isEmpty() && m_lufsMatchedProfileName == name) {
        unmatchLearnedProfileLoudness();
        return;
    }

    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm) {
        return;
    }

    const double preMatchDb { (m_lufsMatchEffect.lock() == mm && m_preMatchThresholdDb.has_value()) ? *m_preMatchThresholdDb : mm->thresholdDb() };
    m_updatingLufsMatch = true;
    applyLearnedProfile(name);

    const auto profile { mm->customProfile() };
    if (mm->eqProfile() != MagicMaster::EqProfile::Custom || !profile.valid || QString::fromStdString(profile.name) != name) {
        m_updatingLufsMatch = false;
        reconcileLufsMatchState();
        return;
    }

    m_lufsMatchEffect = mm;
    m_preMatchThresholdDb = preMatchDb;
    matchLearnedProfileLoudness();
    m_updatingLufsMatch = false;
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
    reconcileLufsMatchState();
    m_lastActiveCustomProfileName = activeCustomProfileName();
    emit learnedProfilesChanged();
    emit customProfileChanged();
    emit lufsMatchChanged();
}

void MagicMasterDialogModel::connectRackRevisionSignal()
{
    disconnect(m_rackRevisionConnection);
    if (const auto * controller { qobject_cast<EffectRackController *>(rack()) }; controller) {
        m_rackRevisionConnection = connect(controller, &EffectRackController::revisionChanged, this, &MagicMasterDialogModel::onRackRevisionChanged);
    }
}

void MagicMasterDialogModel::onRackRevisionChanged()
{
    if (!m_updatingLufsMatch) {
        reconcileLufsMatchState();
    }
    const QString currentActive { activeCustomProfileName() };
    if (currentActive != m_lastActiveCustomProfileName) {
        m_lastActiveCustomProfileName = currentActive;
        emit customProfileChanged();
    }
}

void MagicMasterDialogModel::reconcileLufsMatchState()
{
    if (m_lufsMatchedProfileName.isEmpty()) {
        return;
    }
    const auto mm { std::dynamic_pointer_cast<MagicMaster>(effect()) };
    if (!mm || m_lufsMatchEffect.lock() != mm) {
        clearLufsMatchState();
        return;
    }
    const auto profile { mm->customProfile() };
    if (mm->eqProfile() != MagicMaster::EqProfile::Custom || !profile.valid || QString::fromStdString(profile.name) != m_lufsMatchedProfileName) {
        clearLufsMatchState();
        return;
    }
    const double expectedThresholdDb { MagicMasterProfileLearner::computeThresholdForTargetLufs(profile.targetLufs, mm->ceilingDb()) };
    if (std::abs(mm->thresholdDb() - expectedThresholdDb) > 0.05) {
        clearLufsMatchState();
        return;
    }
}

void MagicMasterDialogModel::clearLufsMatchState()
{
    const bool hadMatch { !m_lufsMatchedProfileName.isEmpty() || m_preMatchThresholdDb.has_value() };
    m_lufsMatchEffect.reset();
    m_lufsMatchedProfileName.clear();
    m_preMatchThresholdDb.reset();
    if (hadMatch) {
        emit lufsMatchChanged();
    }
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
