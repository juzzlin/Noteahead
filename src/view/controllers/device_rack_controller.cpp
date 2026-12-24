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

#include "device_rack_controller.hpp"

#include "../plugins/plugin_catalog.hpp"

#include "../../application/service/automation_service.hpp"
#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/gallery_search.hpp"
#include "../../common/constants/application_keys.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../domain/devices/device_factory.hpp"
#include "../../infra/audio/audio_engine.hpp"
#include "../../plugins/devices/bass_synth/bass_synth_device.hpp"
#include "../../plugins/devices/bass_synth/bass_synth_dialog_model.hpp"
#include "../../plugins/devices/drum_synth/drum_synth_device.hpp"
#include "../../plugins/devices/drum_synth/drum_synth_dialog_model.hpp"
#include "../../plugins/devices/drum_synth_v2/drum_synth_v2_device.hpp"
#include "../../plugins/devices/electric_bass/electric_bass_device.hpp"
#include "../../plugins/devices/fm_drums/fm_drums_device.hpp"
#include "../../plugins/devices/fm_synth/fm_synth_device.hpp"
#include "../../plugins/devices/ju_synth/ju_synth_device.hpp"
#include "../../plugins/devices/ju_synth_08/ju_synth_08_device.hpp"
#include "../../plugins/devices/kick_808/kick_808_device.hpp"
#include "../../plugins/devices/kick_808/kick_808_dialog_model.hpp"
#include "../../plugins/devices/kick_909/kick_909_device.hpp"
#include "../../plugins/devices/kick_synth/kick_synth_device.hpp"
#include "../../plugins/devices/lfo/lfo_device.hpp"
#include "../../plugins/devices/noise_fx/noise_fx_device.hpp"
#include "../../plugins/devices/piano_synth/piano_synth_device.hpp"
#include "../../plugins/devices/piano_synth/piano_synth_dialog_model.hpp"
#include "../../plugins/devices/piano_synth_acoustic/piano_synth_acoustic_device.hpp"
#include "../../plugins/devices/piano_synth_v2/piano_synth_v2_device.hpp"
#include "../../plugins/devices/piano_synth_v3/piano_synth_v3_device.hpp"
#include "../../plugins/devices/sampler/sampler_device.hpp"
#include "../../plugins/devices/sampler/sampler_dialog_model.hpp"
#include "../../plugins/devices/snare_synth/snare_synth_device.hpp"
#include "../../plugins/devices/snare_synth/snare_synth_dialog_model.hpp"
#include "../../plugins/devices/speech/speech_device.hpp"
#include "../../plugins/devices/string_ensemble/string_ensemble_device.hpp"
#include "../../plugins/devices/string_voice/string_voice_device.hpp"
#include "../../plugins/devices/string_voice_v2/string_voice_v2_device.hpp"
#include "../../plugins/devices/string_voice_v3/string_voice_v3_device.hpp"
#include "../../plugins/devices/sub_mixer/sub_mixer_device.hpp"
#include "../../plugins/devices/synth/synth_device.hpp"
#include "../../plugins/devices/synth/synth_dialog_model.hpp"
#include "../../plugins/devices/synth_d/synth_d_device.hpp"
#include "../../plugins/devices/wavetable_synth/wavetable_synth_device.hpp"
#include "../../plugins/devices/xy_pad/xy_pad_device.hpp"

#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace noteahead {

DeviceRackController::DeviceRackController(DeviceServiceS deviceService, DialogModelList controllers, EditorServiceS editorService, AutomationServiceS automationService, QObject * parent)
  : QAbstractListModel { parent }
  , m_deviceService { std::move(deviceService) }
  , m_dialogModels { std::move(controllers) }
  , m_editorService { std::move(editorService) }
  , m_automationService { std::move(automationService) }
{
    if (m_deviceService) {
        connect(m_deviceService.get(), &DeviceService::dataChanged, this, [this]() { m_dataChangedRefresh.schedule(0); });
        connect(&m_dataChangedRefresh, &AutomationRefreshThrottle::refreshDue, this, [this]() {
            m_revision++;
            emit revisionChanged();
            refresh();
        });
    }
    if (m_editorService) {
        connect(m_editorService.get(), &EditorService::songChanged, this, &DeviceRackController::refresh);
    }
    refresh();
}

DeviceRackController::~DeviceRackController() = default;

void DeviceRackController::setPresetService(DeviceDialogModel::PresetServiceS presetService)
{
    for (auto && controller : m_dialogModels) {
        controller->setPresetService(presetService);
    }
}

int DeviceRackController::rowCount(const QModelIndex & parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return deviceCount();
}

QVariant DeviceRackController::data(const QModelIndex & index, int role) const
{
    if (!index.isValid() || index.row() >= deviceCount()) {
        return {};
    }

    const auto slotIndex = static_cast<size_t>(index.row());
    const auto dev = m_deviceService->device(slotIndex);

    switch (static_cast<DataRole>(role)) {
    case DataRole::Name:
        return dev ? QString::fromStdString(dev->name()) : QString {};
    case DataRole::TrackNames:
        return dev ? trackNames(static_cast<int>(slotIndex)) : QString {};
    case DataRole::TypeName:
        return dev ? QString::fromStdString(dev->typeName()) : QString {};
    case DataRole::TypeId:
        return dev ? QString::fromStdString(dev->typeId()) : QString {};
    }
    return {};
}

QHash<int, QByteArray> DeviceRackController::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { static_cast<int>(DataRole::Name), "name" },
        { static_cast<int>(DataRole::TrackNames), "trackNames" },
        { static_cast<int>(DataRole::TypeName), "typeName" },
        { static_cast<int>(DataRole::TypeId), "typeId" }
    };
    return roles;
}

int DeviceRackController::deviceCount() const
{
    return static_cast<int>(Constants::deviceRackSize());
}

int DeviceRackController::revision() const
{
    return m_revision;
}

void DeviceRackController::refresh()
{
    m_revision++;
    emit revisionChanged();
    const auto names = m_deviceService ? m_deviceService->internalDeviceNamesQt() : QStringList {};
    if (names != m_devices) {
        beginResetModel();
        m_devices = names;
        endResetModel();
    } else {
        emit dataChanged(index(0, 0), index(deviceCount() - 1, 0));
    }
}

void DeviceRackController::openDevice(const QString & name)
{
    if (const auto device = m_deviceService->device(name.toStdString()); device) {
        // The SubMixer has no per-type controller to bind: its dialog works straight off the device
        // service, so it is dispatched by slot before the controller lookup below.
        if (device->typeId() == SubMixerDevice::typeIdString()) {
            emit subMixerDialogRequested(static_cast<int>(device->id()));
            return;
        }
        for (const auto & controller : m_dialogModels) {
            if (controller->setDevice(device)) {
                // Every device dialog is opened from here, so this is the one place that has to
                // remember what its Cancel button puts back.
                device->saveState();
                if (const auto plugin = PluginCatalog::deviceByTypeId(device->typeId()); plugin) {
                    emit pluginDeviceDialogRequested(plugin->dialogFile);
                }
                return;
            }
        }
    }
}

void DeviceRackController::openDevice(int slotIndex)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        openDevice(QString::fromStdString(device->name()));
    }
}

int DeviceRackController::slotAt(int position) const
{
    return position >= 0 ? static_cast<int>(m_deviceService->slotAt(static_cast<size_t>(position))) : position;
}

int DeviceRackController::positionOf(int slotIndex) const
{
    return slotIndex >= 0 ? static_cast<int>(m_deviceService->positionOf(static_cast<size_t>(slotIndex))) : slotIndex;
}

void DeviceRackController::moveSlot(int slotIndex, int position)
{
    if (slotIndex >= 0 && position >= 0) {
        m_deviceService->moveSlot(static_cast<size_t>(slotIndex), static_cast<size_t>(position));
    }
}

int DeviceRackController::slotOfDevice(const QString & deviceName) const
{
    for (int slotIndex = 0; slotIndex < deviceCount(); slotIndex++) {
        if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex)); device && device->name() == deviceName.toStdString()) {
            return slotIndex;
        }
    }
    return -1;
}

void DeviceRackController::setDevice(int slotIndex, const QString & typeId)
{
    const auto name = Constants::internalDevicePortPrefix().toStdString() + " " + std::to_string(slotIndex + 1);
    if (const auto device = DeviceFactory::createDevice(typeId.toStdString(), name); device) {
        m_deviceService->addDevice(static_cast<size_t>(slotIndex), std::move(device));
        m_editorService->setIsModified(true);
        m_revision++;
        emit revisionChanged();
    }
}

void DeviceRackController::replaceDevice(int slotIndex, const QString & typeId)
{
    if (slotIndex < 0) {
        return;
    }
    const auto previous { m_deviceService->device(static_cast<size_t>(slotIndex)) };
    const auto oldUuid { previous ? previous->uuid() : std::string {} };
    const auto oldDisplayName { previous ? deviceDisplayName(slotIndex) : QString {} };
    const auto name = Constants::internalDevicePortPrefix().toStdString() + " " + std::to_string(slotIndex + 1);
    if (const auto device = DeviceFactory::createDevice(typeId.toStdString(), name); device) {
        m_deviceService->replaceDevice(static_cast<size_t>(slotIndex), std::move(device));
        m_editorService->setIsModified(true);
        m_revision++;
        emit revisionChanged();
        checkAutomationMigration(slotIndex, oldUuid, oldDisplayName);
    }
}

void DeviceRackController::checkAutomationMigration(int slotIndex, const std::string & oldDeviceUuid, const QString & oldDeviceName)
{
    if (slotIndex < 0 || oldDeviceUuid.empty() || !m_deviceService) {
        return;
    }
    const auto newDevice { m_deviceService->device(static_cast<size_t>(slotIndex)) };
    if (!newDevice || newDevice->uuid() == oldDeviceUuid) {
        return;
    }

    size_t matchedAutomations { 0 };
    size_t unmatchedAutomations { 0 };
    if (m_automationService) {
        for (const auto & automation : m_automationService->parameterAutomationsForDevice(oldDeviceUuid)) {
            if (newDevice->resolveAutomatableParameter(automation.target().parameter).has_value()) {
                matchedAutomations++;
            } else {
                unmatchedAutomations++;
            }
        }
    }

    const auto modSummary { m_deviceService->inspectDeviceModulationMigration(oldDeviceUuid, *newDevice) };
    if (matchedAutomations + modSummary.matched > 0) {
        emit automationMigrationRequested(slotIndex,
                                          QString::fromStdString(oldDeviceUuid),
                                          oldDeviceName,
                                          deviceDisplayName(slotIndex),
                                          static_cast<int>(matchedAutomations),
                                          static_cast<int>(unmatchedAutomations),
                                          static_cast<int>(modSummary.matched),
                                          static_cast<int>(modSummary.unmatched));
    }
}

void DeviceRackController::migrateDeviceAutomations(int slotIndex, const QString & oldDeviceUuid)
{
    if (slotIndex < 0 || oldDeviceUuid.isEmpty() || !m_deviceService) {
        return;
    }
    const auto newDevice { m_deviceService->device(static_cast<size_t>(slotIndex)) };
    if (!newDevice) {
        return;
    }

    const auto oldUuid { oldDeviceUuid.toStdString() };
    bool changed { false };

    if (m_automationService) {
        AutomationSet additions {};
        AutomationSet deletions {};
        for (const auto & automation : m_automationService->parameterAutomationsForDevice(oldUuid)) {
            if (const auto resolved { newDevice->resolveAutomatableParameter(automation.target().parameter) }; resolved) {
                deletions.parameter.push_back(automation);
                auto updated { automation };
                auto updatedTarget { updated.target() };
                updatedTarget.ownerId = newDevice->uuid();
                updatedTarget.parameter = *resolved;
                updated.setTarget(updatedTarget);
                additions.parameter.push_back(std::move(updated));
            }
        }
        if (!additions.empty()) {
            if (m_editorService) {
                m_editorService->requestAutomationEdit(std::move(additions), std::move(deletions));
            } else {
                for (const auto & updated : additions.parameter) {
                    m_automationService->updateParameterAutomation(updated);
                }
            }
            changed = true;
        }
    }

    if (m_deviceService->retargetDeviceModulations(oldUuid, *newDevice) > 0) {
        if (m_editorService) {
            m_editorService->setIsModified(true);
        }
        changed = true;
    }

    if (changed) {
        m_revision++;
        emit revisionChanged();
    }
}

void DeviceRackController::clearDevice(int slotIndex)
{
    m_deviceService->clearDevice(static_cast<size_t>(slotIndex));
    m_editorService->setIsModified(true);
    m_revision++;
    emit revisionChanged();
}

void DeviceRackController::exportSettings(int index, const QUrl & fileUrl)
{
    auto filePath = fileUrl.toLocalFile();
    if (!filePath.endsWith(Constants::deviceSettingsExtension())) {
        filePath += Constants::deviceSettingsExtension();
    }
    m_deviceService->exportDeviceSettings(index, filePath);
}

void DeviceRackController::importSettings(int index, const QUrl & fileUrl)
{
    const auto fileInfo = m_deviceService->peekDeviceTypeInfo(fileUrl.toLocalFile());
    const auto currentDev = m_deviceService->device(static_cast<size_t>(index));
    const auto currentTypeName = currentDev ? QString::fromStdString(currentDev->typeName()) : QString {};
    const auto currentTypeId = currentDev ? QString::fromStdString(currentDev->typeId()) : QString {};
    const bool typeMismatch = currentDev && !fileInfo.typeId.isEmpty() && currentTypeId != fileInfo.typeId;
    emit importSettingsConfirmationRequested(index, fileUrl, currentTypeName, fileInfo.typeName, typeMismatch);
}

void DeviceRackController::confirmImportSettings(int index, const QUrl & fileUrl)
{
    const auto previous { index >= 0 ? m_deviceService->device(static_cast<size_t>(index)) : nullptr };
    const auto oldUuid { previous ? previous->uuid() : std::string {} };
    const auto oldDisplayName { previous ? deviceDisplayName(index) : QString {} };
    if (m_deviceService->importDeviceSettings(index, fileUrl.toLocalFile())) {
        m_editorService->setIsModified(true);
        m_revision++;
        emit revisionChanged();
        emit deviceSettingsImported(index);
        checkAutomationMigration(index, oldUuid, oldDisplayName);
    }
}

void DeviceRackController::copyDevice(int sourceSlot, int targetSlot)
{
    const auto previous { targetSlot >= 0 ? m_deviceService->device(static_cast<size_t>(targetSlot)) : nullptr };
    const auto oldUuid { previous ? previous->uuid() : std::string {} };
    const auto oldDisplayName { previous ? deviceDisplayName(targetSlot) : QString {} };
    if (m_deviceService->copyDevice(sourceSlot, targetSlot)) {
        m_editorService->setIsModified(true);
        m_revision++;
        emit revisionChanged();
        checkAutomationMigration(targetSlot, oldUuid, oldDisplayName);
    }
}

QVariantList DeviceRackController::populatedDevices() const
{
    QVariantList list;
    for (int i = 0; i < deviceCount(); i++) {
        if (const auto device = m_deviceService->device(static_cast<size_t>(i))) {
            QVariantMap map;
            map["slotIndex"] = i;
            map["name"] = QString::fromStdString(device->name());
            map["typeName"] = QString::fromStdString(device->typeName());
            map["trackNames"] = trackNames(i);
            list.append(map);
        }
    }
    return list;
}

QString DeviceRackController::deviceType(int slotIndex) const
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        return QString::fromStdString(device->typeId());
    }
    return "";
}

bool DeviceRackController::deviceProducesAudio(int slotIndex) const
{
    const auto device = m_deviceService ? m_deviceService->device(static_cast<size_t>(slotIndex)) : nullptr;
    return !device || device->producesAudio();
}

QString DeviceRackController::deviceTypeName(int slotIndex) const
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        return QString::fromStdString(device->typeName());
    }
    return "";
}

bool DeviceRackController::isSubMixer(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device && device->typeId() == SubMixerDevice::typeIdString();
}

QString DeviceRackController::deviceName(int slotIndex) const
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        return QString::fromStdString(device->name());
    }
    return "";
}

QStringList DeviceRackController::trackNameList(int slotIndex) const
{
    QStringList trackNames;
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        const auto deviceName = QString::fromStdString(device->name());
        for (const auto index : m_editorService->trackIndices()) {
            if (const auto portName = m_editorService->instrumentPortName(index); portName == deviceName) {
                trackNames << m_editorService->trackName(index);
            }
        }
    }
    return trackNames;
}

QString DeviceRackController::trackNames(int slotIndex) const
{
    return trackNameList(slotIndex).join(", ");
}

QStringList DeviceRackController::usageTrackNames(int slotIndex) const
{
    // A SubMixer plays nothing itself; what it carries is whatever its members play, so it borrows
    // their tracks, through any SubMixer nested inside it. DeviceService rules out cycles.
    if (const auto subMixer = std::dynamic_pointer_cast<SubMixerDevice>(m_deviceService->device(static_cast<size_t>(slotIndex)))) {
        QStringList names;
        for (const auto memberSlot : subMixer->members()) {
            names << usageTrackNames(static_cast<int>(memberSlot));
        }
        names.removeDuplicates();
        return names;
    }
    return trackNameList(slotIndex);
}

QString DeviceRackController::usageSummary(int slotIndex) const
{
    return usageTrackNames(slotIndex).join(", ");
}

QVariantList DeviceRackController::availableDevices(const QString & filter) const
{
    return deviceTypes(filter);
}

QString DeviceRackController::deviceDisplayName(int slotIndex) const
{
    if (const auto name = displayNameOf(deviceType(slotIndex)); !name.isEmpty()) {
        return name;
    }
    return deviceTypeName(slotIndex);
}

QString DeviceRackController::displayNameOf(const QString & typeId)
{
    for (auto && item : deviceTypes()) {
        if (const auto map = item.toMap(); map["typeId"].toString() == typeId) {
            return map["name"].toString();
        }
    }
    return {};
}

QVariantList DeviceRackController::deviceTypes(const QString & filter)
{
    QVariantList list;

    // The gallery's grouping, shown after each name: finer than Device::category(), which is saved
    const auto synths = tr("Synths");
    const auto keys = tr("Keys");
    const auto stringsAndVoice = tr("Strings & Voice");
    const auto drums = tr("Drums");
    const auto samplers = tr("Samplers");
    const auto mixers = tr("Mixers");
    const auto modulators = tr("Modulators");

    const auto addDevice = [&](const QString & name, const QString & typeId, const QString & category, const QStringList & keywords) {
        const auto match = GallerySearch::match({ name, category, keywords }, filter);
        if (!match) {
            return;
        }
        QVariantMap map;
        map["name"] = name;
        map["typeId"] = typeId;
        map["category"] = category;
        map["keywords"] = keywords;
        map["matchedKeyword"] = match->keyword.value_or(QString {});
        list.append(map);
    };

    addDevice("Sub Mixer", QString::fromStdString(SubMixerDevice::typeIdString()), mixers, { "group", "bus", "sum", "stem" });

    // The devices that register themselves
    for (auto && device : PluginCatalog::devices()) {
        const auto category = [&]() {
            switch (device.category) {
            case PluginCatalog::DeviceCategory::Synths:
                return synths;
            case PluginCatalog::DeviceCategory::Keys:
                return keys;
            case PluginCatalog::DeviceCategory::StringsAndVoice:
                return stringsAndVoice;
            case PluginCatalog::DeviceCategory::Drums:
                return drums;
            case PluginCatalog::DeviceCategory::Samplers:
                return samplers;
            case PluginCatalog::DeviceCategory::Mixers:
                return mixers;
            case PluginCatalog::DeviceCategory::Modulators:
                return modulators;
            }
            return synths;
        }();
        addDevice(device.name, QString::fromStdString(device.typeId), category, device.keywords);
    }

    // One flat list read top to bottom, so in the order of the names: a list kept in order by hand
    // drifts every time a device is added. Case-insensitive, as the effects gallery is.
    std::ranges::sort(list, [](const QVariant & a, const QVariant & b) {
        return QString::compare(a.toMap()["name"].toString(), b.toMap()["name"].toString(), Qt::CaseInsensitive) < 0;
    });

    return list;
}

QVariantList DeviceRackController::subMixerCandidates(int subMixerSlot) const
{
    QVariantList list;
    for (int slotIndex = 0; slotIndex < deviceCount(); slotIndex++) {
        if (slotIndex == subMixerSlot) {
            continue;
        }
        const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
        if (!device) {
            continue;
        }

        const auto owner = m_deviceService->subMixerOwningSlot(slotIndex);
        QVariantMap map;
        map["slot"] = slotIndex;
        // Name and type are kept apart so the member list can compose the same "Slot N: name (type)"
        // caption the Device Rack listing uses, rather than a second, drifting format.
        map["name"] = QString::fromStdString(device->name());
        map["typeName"] = QString::fromStdString(device->typeName());
        map["trackNames"] = trackNames(slotIndex);
        map["member"] = owner == subMixerSlot;
        map["owner"] = owner;
        // Probe the real rule rather than reimplementing it here, so the dialog cannot drift out of
        // step with what the service will actually accept.
        map["blocked"] = owner != subMixerSlot && !m_deviceService->canAddSubMixerMember(subMixerSlot, slotIndex);
        list.append(map);
    }
    return list;
}

bool DeviceRackController::addSubMixerMember(int subMixerSlot, int memberSlot)
{
    const auto added = m_deviceService->addSubMixerMember(subMixerSlot, memberSlot);
    if (added) {
        refresh();
    }
    return added;
}

bool DeviceRackController::removeSubMixerMember(int subMixerSlot, int memberSlot)
{
    const auto removed = m_deviceService->removeSubMixerMember(subMixerSlot, memberSlot);
    if (removed) {
        refresh();
    }
    return removed;
}

} // namespace noteahead
