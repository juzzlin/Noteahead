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

#ifndef DEVICE_RACK_CONTROLLER_HPP
#define DEVICE_RACK_CONTROLLER_HPP

#include <QAbstractListModel>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

#include <memory>
#include <vector>

#include "automation_refresh_throttle.hpp"
#include "device_dialog_model.hpp"

namespace noteahead {

class AutomationService;
class DeviceService;
class EditorService;

class DeviceRackController : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int deviceCount READ deviceCount NOTIFY deviceCountChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

public:
    enum class DataRole
    {
        Name = Qt::UserRole + 1,
        TrackNames,
        TypeName,
        TypeId
    };
    Q_ENUM(DataRole)

    using DeviceServiceS = std::shared_ptr<DeviceService>;
    using DeviceDialogModelS = DeviceDialogModel::DeviceDialogModelS;
    using EditorServiceS = std::shared_ptr<EditorService>;
    using AutomationServiceS = std::shared_ptr<AutomationService>;
    using DialogModelList = std::vector<DeviceDialogModelS>;
    explicit DeviceRackController(DeviceServiceS deviceService, DialogModelList controllers, EditorServiceS editorService, AutomationServiceS automationService = nullptr, QObject * parent = nullptr);
    ~DeviceRackController() override;

    //! Hands the user's preset store to every device controller. Done here rather than one line per
    //! controller in Application, so that a device added later cannot be left out of it.
    void setPresetService(DeviceDialogModel::PresetServiceS presetService);

    int rowCount(const QModelIndex & parent = QModelIndex()) const override;
    QVariant data(const QModelIndex & index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int deviceCount() const;
    int revision() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void openDevice(const QString & name);
    Q_INVOKABLE void openDevice(int slotIndex);
    //! The slot the rack draws at @p position. Lists that follow the rack's order ask this for
    //! each row and pass the slot on to everything else, which only ever takes slots.
    Q_INVOKABLE int slotAt(int position) const;
    Q_INVOKABLE int positionOf(int slotIndex) const;
    //! Draws @p slotIndex at @p position in the rack. No device moves, so nothing routed to one is
    //! touched. See DeviceService::slotAt().
    Q_INVOKABLE void moveSlot(int slotIndex, int position);

    Q_INVOKABLE void setDevice(int slotIndex, const QString & typeId);
    //! Puts a new device in the slot but keeps the channel strip the old one had. What the Device
    //! Gallery calls, so that changing the instrument does not take the mix around it along.
    Q_INVOKABLE void replaceDevice(int slotIndex, const QString & typeId);
    //! Migrates matching parameter automations and modulation targets from @p oldDeviceUuid onto
    //! the current device in @p slotIndex.
    Q_INVOKABLE void migrateDeviceAutomations(int slotIndex, const QString & oldDeviceUuid);
    Q_INVOKABLE void clearDevice(int slotIndex);

    Q_INVOKABLE void exportSettings(int index, const QUrl & fileUrl);
    Q_INVOKABLE void importSettings(int index, const QUrl & fileUrl);
    Q_INVOKABLE void confirmImportSettings(int index, const QUrl & fileUrl);

    Q_INVOKABLE void copyDevice(int sourceSlot, int targetSlot);
    Q_INVOKABLE QVariantList populatedDevices() const;

    Q_INVOKABLE QString deviceType(int slotIndex) const;
    //! False for a device with no sound of its own, whose mixer strip, sends and inserts are hidden.
    Q_INVOKABLE bool deviceProducesAudio(int slotIndex) const;
    Q_INVOKABLE QString deviceTypeName(int slotIndex) const;
    //! Whether the slot holds a SubMixer, whose name the rack and the mixer set apart.
    Q_INVOKABLE bool isSubMixer(int slotIndex) const;
    Q_INVOKABLE QString deviceName(int slotIndex) const;
    Q_INVOKABLE QString trackNames(int slotIndex) const;
    //! What the Device Rack shows beside a device: the tracks it plays on, or for a SubMixer the
    //! tracks its members play on.
    Q_INVOKABLE QString usageSummary(int slotIndex) const;
    //! The gallery's entries that @p filter finds: see deviceTypes()
    Q_INVOKABLE QVariantList availableDevices(const QString & filter = {}) const;
    //! Every device the gallery offers that @p filter finds (all of them for an empty one), by the
    //! name it is shown under: the one list both the gallery and the dialogs' titles read, so a
    //! device's name is set in one place. Each has its name, typeId, category and, when only a
    //! keyword found it, that keyword as matchedKeyword.
    static QVariantList deviceTypes(const QString & filter = {});
    //! The name a device type is shown under, "Bass Synth", or empty for a type not in the gallery.
    static QString displayNameOf(const QString & typeId);
    //! The name the device in a slot is shown under, or its type's internal name for one the
    //! gallery does not list.
    Q_INVOKABLE QString deviceDisplayName(int slotIndex) const;

    //! Every occupied slot a SubMixer could take, with whether it already belongs to one.
    //!
    //! Entries carry "owner" so the dialog can show a device as claimed elsewhere rather than
    //! silently stealing it, and "blocked" for slots that would close a routing loop.
    Q_INVOKABLE QVariantList subMixerCandidates(int subMixerSlot) const;

    //! Slot index of a device by name, or -1 when no such device is in the rack.
    Q_INVOKABLE int slotOfDevice(const QString & deviceName) const;

    Q_INVOKABLE bool addSubMixerMember(int subMixerSlot, int memberSlot);
    Q_INVOKABLE bool removeSubMixerMember(int subMixerSlot, int memberSlot);

signals:
    void deviceCountChanged();
    void revisionChanged();
    void importSettingsConfirmationRequested(int slotIndex, QUrl fileUrl, QString currentTypeName, QString importedTypeName, bool typeMismatch);
    //! A device dialog open on the slot is bound to the device object that was there before the
    //! import, which a file of a different type replaces outright, so it has to react to this.
    void deviceSettingsImported(int slotIndex);
    //! A device that registers itself asks for its dialog by file name. See PluginCatalog.
    void pluginDeviceDialogRequested(QString dialogFile);
    void subMixerDialogRequested(int slotIndex);
    //! Emitted after replacing a slot's device when at least one automation or modulation target
    //! aimed at @p oldDeviceUuid matches a parameter on the replacement device.
    void automationMigrationRequested(int slotIndex, QString oldDeviceUuid, QString oldDeviceName, QString newDeviceName, int matchedAutomations, int unmatchedAutomations, int matchedModulators, int unmatchedModulators);

private:
    void checkAutomationMigration(int slotIndex, const std::string & oldDeviceUuid, const QString & oldDeviceName);
    QString trackNames(const QString & deviceName) const;
    QStringList trackNameList(int slotIndex) const;
    QStringList usageTrackNames(int slotIndex) const;

    DeviceServiceS m_deviceService;
    DialogModelList m_dialogModels;
    EditorServiceS m_editorService;
    AutomationServiceS m_automationService;

    QStringList m_devices;
    int m_revision { 0 };

    //! A drag or a busy MIDI controller changes a device dozens of times a second, and every change
    //! re-reads each binding on the revision and each row of the rack. The device takes the value at
    //! once; what is shown catches up at most once a frame.
    AutomationRefreshThrottle m_dataChangedRefresh;
};

} // namespace noteahead

#endif // DEVICE_RACK_CONTROLLER_HPP
