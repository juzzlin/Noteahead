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

#include "space_fx_sweep_controller.hpp"

#include "../../../common/constants/parameter_keys.hpp"
#include "../../../common/constants/ui_keys.hpp"
#include "space_fx_device.hpp"
#include "space_fx_dialog_model.hpp"

#include <cmath>

namespace noteahead {

namespace NahdXml = Constants::NahdXml;

SpaceFxSweepController::SpaceFxSweepController(size_t index, SpaceFxDialogModel & owner)
  : QObject { &owner }
  , m_index { index }
  , m_owner { owner }
{
}

int SpaceFxSweepController::index() const
{
    return static_cast<int>(m_index);
}

int SpaceFxSweepController::knob(const QString & key) const
{
    const auto device = m_owner.spaceFxDevice();
    return device ? static_cast<int>(std::round(device->sweepParameterValue(m_index, key) * Constants::uiInternalScaling())) : 0;
}

void SpaceFxSweepController::setKnob(const QString & key, int value)
{
    if (const auto device = m_owner.spaceFxDevice(); device) {
        device->setSweepParameterValue(m_index, key, static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int SpaceFxSweepController::choice(const QString & key) const
{
    const auto device = m_owner.spaceFxDevice();
    return device ? static_cast<int>(std::lround(device->sweepParameterValue(m_index, key))) : 0;
}

void SpaceFxSweepController::setChoice(const QString & key, int value)
{
    if (const auto device = m_owner.spaceFxDevice(); device) {
        device->setSweepParameterValue(m_index, key, static_cast<float>(value));
    }
}

int SpaceFxSweepController::target(size_t destination) const
{
    const auto device = m_owner.spaceFxDevice();
    return device ? static_cast<int>(device->sweepTarget(m_index, destination)) : 0;
}

void SpaceFxSweepController::setTarget(size_t destination, int value)
{
    if (const auto device = m_owner.spaceFxDevice(); device) {
        device->setSweepTarget(m_index, destination, static_cast<SpaceFxDevice::Destination>(value));
    }
}

int SpaceFxSweepController::depth(size_t destination) const
{
    const auto device = m_owner.spaceFxDevice();
    return device ? static_cast<int>(std::round(device->sweepDepth(m_index, destination) * Constants::uiInternalScaling())) : 0;
}

void SpaceFxSweepController::setDepth(size_t destination, int value)
{
    if (const auto device = m_owner.spaceFxDevice(); device) {
        device->setSweepDepth(m_index, destination, static_cast<float>(value) / Constants::uiInternalScaling());
    }
}

int SpaceFxSweepController::start() const
{
    return knob(NahdXml::xmlKeyStart());
}

void SpaceFxSweepController::setStart(int value)
{
    setKnob(NahdXml::xmlKeyStart(), value);
}

int SpaceFxSweepController::end() const
{
    return knob(NahdXml::xmlKeyEnd());
}

void SpaceFxSweepController::setEnd(int value)
{
    setKnob(NahdXml::xmlKeyEnd(), value);
}

int SpaceFxSweepController::curve() const
{
    return knob(NahdXml::xmlKeyCurve());
}

void SpaceFxSweepController::setCurve(int value)
{
    setKnob(NahdXml::xmlKeyCurve(), value);
}

int SpaceFxSweepController::length() const
{
    return knob(NahdXml::xmlKeyLength());
}

void SpaceFxSweepController::setLength(int value)
{
    setKnob(NahdXml::xmlKeyLength(), value);
}

int SpaceFxSweepController::mode() const
{
    return choice(NahdXml::xmlKeyMode());
}

void SpaceFxSweepController::setMode(int value)
{
    setChoice(NahdXml::xmlKeyMode(), value);
}

bool SpaceFxSweepController::sync() const
{
    return choice(NahdXml::xmlKeySync()) != 0;
}

void SpaceFxSweepController::setSync(bool value)
{
    setChoice(NahdXml::xmlKeySync(), value ? 1 : 0);
}

int SpaceFxSweepController::syncLength() const
{
    return choice(NahdXml::xmlKeySyncLength());
}

void SpaceFxSweepController::setSyncLength(int value)
{
    setChoice(NahdXml::xmlKeySyncLength(), value);
}

int SpaceFxSweepController::target1() const
{
    return target(0);
}

void SpaceFxSweepController::setTarget1(int value)
{
    setTarget(0, value);
}

int SpaceFxSweepController::depth1() const
{
    return depth(0);
}

void SpaceFxSweepController::setDepth1(int value)
{
    setDepth(0, value);
}

int SpaceFxSweepController::target2() const
{
    return target(1);
}

void SpaceFxSweepController::setTarget2(int value)
{
    setTarget(1, value);
}

int SpaceFxSweepController::depth2() const
{
    return depth(1);
}

void SpaceFxSweepController::setDepth2(int value)
{
    setDepth(1, value);
}

} // namespace noteahead
