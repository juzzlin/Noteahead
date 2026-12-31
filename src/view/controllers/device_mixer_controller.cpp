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

#include "device_mixer_controller.hpp"

#include "../../application/service/device_service.hpp"
#include "../../application/service/editor_service.hpp"
#include "../../application/service/gain_staging_service.hpp"
#include "../../common/constants/audio_keys.hpp"
#include "../../common/constants/song_keys.hpp"
#include "../../common/constants/ui_keys.hpp"
#include "../../domain/devices/device.hpp"

namespace noteahead {

DeviceMixerController::DeviceMixerController(DeviceServiceS deviceService, EditorServiceS editorService, GainStagingServiceS gainStagingService, QObject * parent)
  : QObject { parent }
  , m_deviceService { std::move(deviceService) }
  , m_editorService { std::move(editorService) }
  , m_gainStagingService { std::move(gainStagingService) }
{
    connect(m_gainStagingService.get(), &GainStagingService::activeSlotChanged, this, &DeviceMixerController::gainStagingSlotChanged);
}

DeviceMixerController::~DeviceMixerController() = default;

int DeviceMixerController::deviceVolume(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    // The unity point of the throw, matching the parameter default, so an absent device reads as unity.
    return device ? static_cast<int>(std::round(device->volume() * Constants::uiInternalScaling())) : static_cast<int>(std::round(Constants::faderUnityPosition() * Constants::uiInternalScaling()));
}

void DeviceMixerController::setDeviceVolume(int slotIndex, int value)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setVolume(static_cast<float>(value) / Constants::uiInternalScaling());
        m_editorService->setIsModified(true);
    }
}

int DeviceMixerController::deviceGain(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    // Centre of the range is 0 dB, which is also what an absent device should read as.
    return device ? static_cast<int>(std::round(device->gain() * Constants::uiInternalScaling())) : 500;
}

void DeviceMixerController::setDeviceGain(int slotIndex, int value)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setGain(static_cast<float>(value) / Constants::uiInternalScaling());
        m_editorService->setIsModified(true);
    }
}

int DeviceMixerController::devicePan(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    // Centre, which is also the sane answer for an absent device.
    return device ? static_cast<int>(std::round(device->pan() * Constants::uiInternalScaling())) : 500;
}

void DeviceMixerController::setDevicePan(int slotIndex, int value)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setPan(static_cast<float>(value) / Constants::uiInternalScaling());
        m_editorService->setIsModified(true);
    }
}

int DeviceMixerController::deviceWidth(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    // Full width, which is also the sane answer for an absent device.
    return static_cast<int>(std::round((device ? device->width() : 1.0f) * Constants::uiInternalScaling()));
}

void DeviceMixerController::setDeviceWidth(int slotIndex, int value)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setWidth(static_cast<float>(value) / Constants::uiInternalScaling());
        m_editorService->setIsModified(true);
    }
}

bool DeviceMixerController::deviceMuted(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device && device->muted();
}

void DeviceMixerController::setDeviceMuted(int slotIndex, bool muted)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex)); device && device->muted() != muted) {
        device->setMuted(muted);
        m_editorService->setIsModified(true);
    }
}

bool DeviceMixerController::deviceSoloed(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device && device->soloed();
}

void DeviceMixerController::setDeviceSoloed(int slotIndex, bool soloed)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex)); device && device->soloed() != soloed) {
        device->setSoloed(soloed);
        m_editorService->setIsModified(true);
    }
}

bool DeviceMixerController::deviceSoloSilenced(int slotIndex) const
{
    return slotIndex >= 0 && m_deviceService->isDeviceSoloSilenced(static_cast<size_t>(slotIndex));
}

bool DeviceMixerController::hasSoloedDevices() const
{
    return m_deviceService->hasSoloedDevices();
}

void DeviceMixerController::invertDeviceMute(int slotIndex)
{
    if (slotIndex >= 0 && m_deviceService->invertDeviceMute(static_cast<size_t>(slotIndex))) {
        m_editorService->setIsModified(true);
    }
}

void DeviceMixerController::invertDeviceSolo(int slotIndex)
{
    if (slotIndex >= 0 && m_deviceService->invertDeviceSolo(static_cast<size_t>(slotIndex))) {
        m_editorService->setIsModified(true);
    }
}

void DeviceMixerController::clearAllDeviceSolos()
{
    if (m_deviceService->clearAllDeviceSolos()) {
        m_editorService->setIsModified(true);
    }
}

int DeviceMixerController::deviceFaderPosition(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device ? static_cast<int>(device->faderPosition()) : static_cast<int>(Device::FaderPosition::PreInserts);
}

void DeviceMixerController::setDeviceFaderPosition(int slotIndex, int value)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setFaderPosition(static_cast<Device::FaderPosition>(value));
        m_editorService->setIsModified(true);
    }
}

int DeviceMixerController::deviceEffectiveFaderPosition(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device ? static_cast<int>(device->effectiveFaderPosition()) : static_cast<int>(Device::FaderPosition::PreInserts);
}

bool DeviceMixerController::isDeviceFaderPositionForced(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    if (!device) {
        return false;
    }
    const auto tap = device->sendTap();
    return Device::effectiveFaderPosition(Device::FaderPosition::PreInserts, tap) == Device::effectiveFaderPosition(Device::FaderPosition::PostInserts, tap);
}

int DeviceMixerController::deviceSendTap(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device ? static_cast<int>(device->sendTap()) : static_cast<int>(Device::SendTap::PostFader);
}

void DeviceMixerController::setDeviceSendTap(int slotIndex, int value)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setSendTap(static_cast<Device::SendTap>(value));
        m_editorService->setIsModified(true);
    }
}

void DeviceMixerController::startGainStaging(int slotIndex)
{
    if (slotIndex >= 0) {
        m_gainStagingService->start(static_cast<size_t>(slotIndex));
    }
}

void DeviceMixerController::stopGainStaging()
{
    if (m_gainStagingService->stop()) {
        m_editorService->setIsModified(true);
    }
}

int DeviceMixerController::gainStagingSlot() const
{
    const auto slot = m_gainStagingService->activeSlot();
    return slot ? static_cast<int>(*slot) : -1;
}

double DeviceMixerController::deviceGainStagingTrim(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device ? device->gainStagingTrimDb() : 0.0;
}

void DeviceMixerController::setDeviceGainStagingTrim(int slotIndex, double trimDb)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setGainStagingTrimDb(trimDb);
        m_editorService->setIsModified(true);
    }
}

int DeviceMixerController::deviceGainStagingMode(int slotIndex) const
{
    const auto device = m_deviceService->device(static_cast<size_t>(slotIndex));
    return device ? static_cast<int>(device->gainStagingMode()) : static_cast<int>(Device::GainStagingMode::Peak);
}

void DeviceMixerController::setDeviceGainStagingMode(int slotIndex, int value)
{
    if (const auto device = m_deviceService->device(static_cast<size_t>(slotIndex))) {
        device->setGainStagingMode(value ? Device::GainStagingMode::Rms : Device::GainStagingMode::Peak);
        m_editorService->setIsModified(true);
    }
}

void DeviceMixerController::snapshotMixer()
{
    std::vector<DeviceSnapshot> snapshot {};
    for (size_t slotIndex = 0; slotIndex < Constants::deviceRackSize(); slotIndex++) {
        if (const auto device = m_deviceService->device(slotIndex); device) {
            snapshot.push_back(DeviceSnapshot { slotIndex, device, device->gain(), device->volume(), device->pan(), device->width(), device->muted(), device->soloed() });
        }
    }
    m_mixerSnapshot = std::move(snapshot);
}

void DeviceMixerController::revertMixer()
{
    // Stop through the service directly so canceling does not dirty the song when nothing moved.
    m_gainStagingService->stop();
    if (!m_mixerSnapshot) {
        return;
    }
    for (const auto & entry : *m_mixerSnapshot) {
        if (const auto live = entry.device.lock(); live && m_deviceService->device(entry.slotIndex) == live) {
            if (live->gain() != entry.gain) {
                live->setGain(entry.gain);
            }
            if (live->volume() != entry.volume) {
                live->setVolume(entry.volume);
            }
            if (live->pan() != entry.pan) {
                live->setPan(entry.pan);
            }
            if (live->width() != entry.width) {
                live->setWidth(entry.width);
            }
            if (live->muted() != entry.muted) {
                live->setMuted(entry.muted);
            }
            if (live->soloed() != entry.soloed) {
                live->setSoloed(entry.soloed);
            }
        }
    }
    m_mixerSnapshot.reset();
}

void DeviceMixerController::discardMixerSnapshot()
{
    m_mixerSnapshot.reset();
}

} // namespace noteahead
