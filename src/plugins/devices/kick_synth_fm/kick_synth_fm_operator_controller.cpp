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

#include "kick_synth_fm_operator_controller.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "../../../domain/dsp/drum/fm_drum_engine.hpp"
#include "../fm_synth/fm_synth_device.hpp"
#include "kick_synth_fm_dialog_model.hpp"
#include "kick_synth_fm_keys.hpp"

#include <algorithm>

namespace noteahead {

namespace NahdXml = Constants::NahdXml;

KickSynthFmOperatorController::KickSynthFmOperatorController(size_t index, KickSynthFmDialogModel & owner)
  : QObject { &owner }
  , m_index { index }
  , m_owner { owner }
{
}

int KickSynthFmOperatorController::index() const
{
    return static_cast<int>(m_index);
}

QString KickSynthFmOperatorController::title() const
{
    return tr("Op") + " " + QString::number(m_index + 1);
}

bool KickSynthFmOperatorController::enabled() const
{
    return m_owner.knob(NahdXml::xmlKeyOperatorEnabled(m_index)) >= 500;
}

void KickSynthFmOperatorController::setEnabled(bool enabled)
{
    m_owner.setKnob(NahdXml::xmlKeyOperatorEnabled(m_index), enabled ? static_cast<int>(Constants::uiInternalScaling()) : 0);
}

int KickSynthFmOperatorController::waveform() const
{
    return m_owner.choice(NahdXml::xmlKeyOperatorWaveform(m_index));
}

void KickSynthFmOperatorController::setWaveform(int waveform)
{
    m_owner.setChoice(NahdXml::xmlKeyOperatorWaveform(m_index), waveform);
}

int KickSynthFmOperatorController::ratio() const
{
    return m_owner.knob(NahdXml::xmlKeyOperatorRatio(m_index));
}

void KickSynthFmOperatorController::setRatio(int ratio)
{
    m_owner.setKnob(NahdXml::xmlKeyOperatorRatio(m_index), ratio);
}

int KickSynthFmOperatorController::level() const
{
    return m_owner.knob(NahdXml::xmlKeyOperatorLevel(m_index));
}

void KickSynthFmOperatorController::setLevel(int level)
{
    m_owner.setKnob(NahdXml::xmlKeyOperatorLevel(m_index), level);
}

int KickSynthFmOperatorController::attack() const
{
    return m_owner.knob(NahdXml::xmlKeyOperatorAttack(m_index));
}

void KickSynthFmOperatorController::setAttack(int attack)
{
    m_owner.setKnob(NahdXml::xmlKeyOperatorAttack(m_index), attack);
}

int KickSynthFmOperatorController::decay() const
{
    return m_owner.knob(NahdXml::xmlKeyOperatorDecay(m_index));
}

void KickSynthFmOperatorController::setDecay(int decay)
{
    m_owner.setKnob(NahdXml::xmlKeyOperatorDecay(m_index), decay);
}

int KickSynthFmOperatorController::curve() const
{
    return m_owner.knob(NahdXml::xmlKeyOperatorCurve(m_index));
}

void KickSynthFmOperatorController::setCurve(int curve)
{
    m_owner.setKnob(NahdXml::xmlKeyOperatorCurve(m_index), curve);
}

bool KickSynthFmOperatorController::carrier() const
{
    const auto & algorithms = FmSynthDevice::algorithms();
    const auto algorithm = std::clamp(static_cast<size_t>(std::max(0, m_owner.algorithm())), size_t { 0 }, algorithms.size() - 1);
    return (algorithms.at(algorithm).carriers & (1u << m_index)) != 0;
}

QVariantList KickSynthFmOperatorController::modulatedBy() const
{
    const auto & algorithms = FmSynthDevice::algorithms();
    const auto algorithm = std::clamp(static_cast<size_t>(std::max(0, m_owner.algorithm())), size_t { 0 }, algorithms.size() - 1);
    QVariantList sources {};
    for (size_t source { 0 }; source < FmDrumEngine::OperatorCount; source++) {
        if ((algorithms.at(algorithm).modulators.at(m_index) & (1u << source)) != 0) {
            sources << static_cast<int>(source) + 1;
        }
    }
    return sources;
}

bool KickSynthFmOperatorController::feedbackOperator() const
{
    return m_index == FmDrumEngine::FeedbackOperator;
}

} // namespace noteahead
