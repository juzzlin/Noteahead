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

#ifndef MAGIC_MASTER_DIALOG_MODEL_HPP
#define MAGIC_MASTER_DIALOG_MODEL_HPP

#include "../../../view/controllers/effect_dialog_model.hpp"
#include "magic_master_profile_library.hpp"

#include <QMetaObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <atomic>
#include <memory>
#include <optional>
#include <thread>

namespace noteahead {

class MagicMaster;

class MagicMasterDialogModel : public EffectDialogModel
{
    Q_OBJECT

    Q_PROPERTY(QStringList learnedProfileNames READ learnedProfileNames NOTIFY learnedProfilesChanged)
    Q_PROPERTY(bool isLearning READ isLearning NOTIFY isLearningChanged)
    Q_PROPERTY(double learnProgress READ learnProgress NOTIFY learnProgressChanged)
    Q_PROPERTY(QString learnStatus READ learnStatus NOTIFY learnStatusChanged)
    Q_PROPERTY(QString activeCustomProfileName READ activeCustomProfileName NOTIFY customProfileChanged)
    Q_PROPERTY(int activeCustomProfileTrackCount READ activeCustomProfileTrackCount NOTIFY customProfileChanged)
    Q_PROPERTY(double activeCustomProfileTargetLufs READ activeCustomProfileTargetLufs NOTIFY customProfileChanged)
    Q_PROPERTY(double activeCustomProfileTargetLra READ activeCustomProfileTargetLra NOTIFY customProfileChanged)
    Q_PROPERTY(QString lufsMatchedProfileName READ lufsMatchedProfileName NOTIFY lufsMatchChanged)
    Q_PROPERTY(double preMatchThresholdDb READ preMatchThresholdDb NOTIFY lufsMatchChanged)

public:
    explicit MagicMasterDialogModel(QObject * parent = nullptr);
    ~MagicMasterDialogModel() override;

    void setProfileLibraryRoot(const QString & rootDirectory);

    Q_INVOKABLE float shortTermLufs() const;
    Q_INVOKABLE float integratedLufs() const;
    Q_INVOKABLE float truePeakDb() const;
    Q_INVOKABLE float truePeakHoldDb() const;
    Q_INVOKABLE float limiterBoostDb() const;
    Q_INVOKABLE bool isCalibrated() const;
    Q_INVOKABLE QString songContextSummary() const;

    Q_INVOKABLE float subHpfHz() const;
    Q_INVOKABLE float monoBassHz() const;
    Q_INVOKABLE float autoEqBandDb(int band) const;
    Q_INVOKABLE bool autoEqBandLimited(int band) const;
    Q_INVOKABLE QString autoEqBandLabel(int band) const;
    Q_INVOKABLE QString autoEqBandTooltip(int band) const;
    Q_INVOKABLE bool hasLimitWarnings() const;
    Q_INVOKABLE bool hasAutoEqLimitWarning() const;
    Q_INVOKABLE QString limitWarningSummary() const;
    Q_INVOKABLE QString limitWarningDetails() const;
    Q_INVOKABLE float autoEqMaxMoveDb() const;
    //! The gain a full-height band bar stands for
    Q_INVOKABLE float autoEqScaleDb() const;
    Q_INVOKABLE float resonanceCutDb() const;
    Q_INVOKABLE float multibandReductionDb(int band) const;
    Q_INVOKABLE float stereoCorrelation() const;
    Q_INVOKABLE float stereoWidthPercent() const;
    Q_INVOKABLE float clipperReductionDb() const;
    Q_INVOKABLE float limiterReductionDb() const;

    Q_INVOKABLE void resetMeters();
    Q_INVOKABLE void clearCalibration();
    Q_INVOKABLE void resetToneEq();
    Q_INVOKABLE void notifyRackParametersChanged();

    QStringList learnedProfileNames() const;
    bool isLearning() const;
    double learnProgress() const;
    QString learnStatus() const;
    QString activeCustomProfileName() const;
    int activeCustomProfileTrackCount() const;
    double activeCustomProfileTargetLufs() const;
    double activeCustomProfileTargetLra() const;
    QString lufsMatchedProfileName() const;
    double preMatchThresholdDb() const;

    Q_INVOKABLE QVariantMap learnedProfileDetails(const QString & name) const;
    Q_INVOKABLE void applyLearnedProfile(const QString & name);
    Q_INVOKABLE bool renameLearnedProfile(const QString & oldName, const QString & newName);
    Q_INVOKABLE void deleteLearnedProfile(const QString & name);
    Q_INVOKABLE void matchLearnedProfileLoudness();
    Q_INVOKABLE void unmatchLearnedProfileLoudness();
    Q_INVOKABLE void toggleMatchLearnedProfileLoudness(const QString & name);
    Q_INVOKABLE QStringList scanAudioFolder(const QUrl & folderUrl) const;
    Q_INVOKABLE QString localPathFromUrl(const QUrl & url) const;
    Q_INVOKABLE void startLearning(const QString & profileName, const QStringList & filePaths);
    Q_INVOKABLE void refreshLearnedProfiles();

signals:
    void learnedProfilesChanged();
    void isLearningChanged();
    void learnProgressChanged();
    void learnStatusChanged();
    void customProfileChanged();
    void lufsMatchChanged();
    void learningFinished(bool success, const QString & name, const QString & message);

private:
    void connectRackRevisionSignal();
    void onRackRevisionChanged();
    void reconcileLufsMatchState();
    void clearLufsMatchState();
    void finishLearningOnMainThread(const MasterProfile & profile, int totalFiles);

    MagicMasterProfileLibrary m_profileLibrary;
    std::thread m_learnThread;
    std::atomic<bool> m_isLearning = false;
    double m_learnProgress = 0.0;
    QString m_learnStatus;
    QMetaObject::Connection m_rackRevisionConnection;
    std::weak_ptr<MagicMaster> m_lufsMatchEffect;
    QString m_lufsMatchedProfileName;
    std::optional<double> m_preMatchThresholdDb;
    bool m_updatingLufsMatch = false;
    QString m_lastActiveCustomProfileName;
};

} // namespace noteahead

#endif // MAGIC_MASTER_DIALOG_MODEL_HPP
