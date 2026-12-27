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

#include "drum_synth_v2_dialog_model.hpp"

#include "../../../application/note_tuning.hpp"
#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "../../../domain/dsp/drum/kick_engine.hpp"
#include "../../../domain/dsp/drum/tom_engine.hpp"
#include "drum_synth_v2_constants.hpp"
#include "drum_synth_v2_device.hpp"
#include "drum_synth_v2_keys.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace noteahead {

namespace {
std::vector<int> kickNotes()
{
    return NoteTuning::notesInRange(KickEngine::settledHz(0.0f), KickEngine::settledHz(1.0f));
}

std::vector<int> tomNotes()
{
    return NoteTuning::notesInRange(TomEngine::settledHz(0.0f, TomEngine::Voicing::Rd9), TomEngine::settledHz(1.0f, TomEngine::Voicing::Rd9));
}
} // namespace

DrumSynthV2DialogModel::DrumSynthV2DialogModel(std::shared_ptr<DeviceService> deviceService, QObject * parent)
  : DrumPadDialogModel { std::move(deviceService), parent }
{
}

bool DrumSynthV2DialogModel::acceptsDevice(const DeviceS & device) const
{
    return std::dynamic_pointer_cast<DrumSynthV2Device>(device) != nullptr;
}

QStringList DrumSynthV2DialogModel::factoryPresetNames() const
{
    return { "Init" };
}

void DrumSynthV2DialogModel::loadFactoryPreset(int index)
{
    if (index == 0) {
        reset();
    }
}

int DrumSynthV2DialogModel::voiceTune() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyTune().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setVoiceTune(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyTune().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

bool DrumSynthV2DialogModel::hasNoteTuning() const
{
    return isKick() || isTom();
}

QVariantList DrumSynthV2DialogModel::voiceNoteChoices() const
{
    if (!m_device) {
        return {};
    }
    if (isKick()) {
        return NoteTuning::noteChoices(kickNotes());
    }
    if (isTom()) {
        return NoteTuning::noteChoices(tomNotes());
    }
    return {};
}

int DrumSynthV2DialogModel::voiceNoteIndex() const
{
    if (!m_device || !hasNoteTuning()) {
        return -1;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyTune().toStdString());
    if (!parameter) {
        return -1;
    }
    const float tune { parameter->get().shownValue() };
    const auto notes { isKick() ? kickNotes() : tomNotes() };
    const double hz { isKick() ? KickEngine::settledHz(tune) : TomEngine::settledHz(tune, TomEngine::Voicing::Rd9) };
    const auto index = NoteTuning::nearestNoteIndex(hz, notes);
    return index ? static_cast<int>(*index) : -1;
}

void DrumSynthV2DialogModel::setVoiceNote(int midiNote)
{
    if (!m_device || !hasNoteTuning()) {
        return;
    }
    const auto notes { isKick() ? kickNotes() : tomNotes() };
    if (!std::ranges::binary_search(notes, midiNote)) {
        return;
    }
    const double hz { NoteTuning::midiNoteToHz(midiNote) };
    const std::optional<float> tune { isKick() ? KickEngine::tuneForHz(hz) : TomEngine::tuneForHz(hz, TomEngine::Voicing::Rd9) };
    if (tune) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyTune().toStdString(), *tune);
    }
}

int DrumSynthV2DialogModel::voiceDecay() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyDecay().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setVoiceDecay(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyDecay().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::voiceAttack() const
{
    if (!m_device) {
        return 0;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyAttack().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 0;
}

void DrumSynthV2DialogModel::setVoiceAttack(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyAttack().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::kickAttack() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyAttack().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setKickAttack(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Kick), Constants::NahdXml::xmlKeyAttack().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::kickClickTune() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyClickTune().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setKickClickTune(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Kick), Constants::NahdXml::xmlKeyClickTune().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::kickPitchDepth() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyPitchDepth().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setKickPitchDepth(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Kick), Constants::NahdXml::xmlKeyPitchDepth().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::kickPitchDecay() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Kick)) + "_" + Constants::NahdXml::xmlKeyPitchDecay().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setKickPitchDecay(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Kick), Constants::NahdXml::xmlKeyPitchDecay().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::rimClick() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Rim)) + "_" + Constants::NahdXml::xmlKeyClick().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setRimClick(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Rim), Constants::NahdXml::xmlKeyClick().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

bool DrumSynthV2DialogModel::isRim() const
{
    return m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::Rim);
}

int DrumSynthV2DialogModel::snareSnappy() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Snare)) + "_" + Constants::NahdXml::xmlKeySnappy().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setSnareSnappy(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Snare), Constants::NahdXml::xmlKeySnappy().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::snareTone() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(DrumSynthV2::voiceId(static_cast<int>(DrumSynthV2::VoiceIndex::Snare)) + "_" + Constants::NahdXml::xmlKeyTone().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setSnareTone(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(static_cast<int>(DrumSynthV2::VoiceIndex::Snare), Constants::NahdXml::xmlKeyTone().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::tomPitchDepth() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyPitchDepth().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setTomPitchDepth(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyPitchDepth().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::tomPitchDecay() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyPitchDecay().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setTomPitchDecay(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyPitchDecay().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::voiceResonance() const
{
    if (!m_device) {
        return 300;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyResonance().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 300;
}

void DrumSynthV2DialogModel::setVoiceResonance(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyResonance().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int DrumSynthV2DialogModel::voiceWobble() const
{
    if (!m_device) {
        return 500;
    }
    const auto parameter = m_device->parameter(currentVoicePrefix() + Constants::NahdXml::xmlKeyWobble().toStdString());
    return parameter ? static_cast<int>(std::round(parameter->get().shownValue() * Constants::uiInternalScaling())) : 500;
}

void DrumSynthV2DialogModel::setVoiceWobble(int value)
{
    if (m_device) {
        m_device->updateVoiceParameter(m_selectedVoice, Constants::NahdXml::xmlKeyWobble().toStdString(), static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

bool DrumSynthV2DialogModel::isKick() const
{
    return m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::Kick);
}

bool DrumSynthV2DialogModel::isSnare() const
{
    return m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::Snare);
}

bool DrumSynthV2DialogModel::isTom() const
{
    return m_selectedVoice >= static_cast<int>(DrumSynthV2::VoiceIndex::LowTom) && m_selectedVoice <= static_cast<int>(DrumSynthV2::VoiceIndex::HighTom);
}

bool DrumSynthV2DialogModel::isCymbal() const
{
    return m_selectedVoice >= static_cast<int>(DrumSynthV2::VoiceIndex::Crash) && m_selectedVoice <= static_cast<int>(DrumSynthV2::VoiceIndex::ReverseCrash);
}

bool DrumSynthV2DialogModel::hasResonance() const
{
    return (m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::ClosedHiHat) || m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::OpenHiHat)) || isCymbal();
}

bool DrumSynthV2DialogModel::hasAttack() const
{
    return isKick() || (m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::Crash) || m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::ReverseCrash));
}

bool DrumSynthV2DialogModel::hasWobble() const
{
    return m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::Crash) || m_selectedVoice == static_cast<int>(DrumSynthV2::VoiceIndex::ReverseCrash);
}

void DrumSynthV2DialogModel::requestSettings()
{
    DrumPadDialogModel::requestSettings();

    emit voiceTuneChanged();
    emit voiceDecayChanged();
    emit voiceAttackChanged();
    emit kickAttackChanged();
    emit kickClickTuneChanged();
    emit kickPitchDepthChanged();
    emit kickPitchDecayChanged();
    emit rimClickChanged();
    emit snareSnappyChanged();
    emit snareToneChanged();
    emit tomPitchDepthChanged();
    emit tomPitchDecayChanged();
    emit voiceResonanceChanged();
    emit voiceWobbleChanged();
}

} // namespace noteahead
