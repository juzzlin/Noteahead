// This file is part of Noteahead.
// Copyright (C) 2025 Jussi Lind <jussi.lind@iki.fi>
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

#include "midi_cc_setting.hpp"

#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/utils.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"

namespace noteahead {

MidiCcSetting::MidiCcSetting(bool enabled, uint32_t controller, uint32_t value)
  : m_enabled { enabled }
  , m_controller { controller }
  , m_value { value }
{
}

MidiCcSetting::MidiCcSetting()
{
}

bool MidiCcSetting::enabled() const
{
    return m_enabled;
}

void MidiCcSetting::setEnabled(bool enabled)
{
    m_enabled = enabled;
}

uint32_t MidiCcSetting::controller() const
{
    return m_controller;
}

void MidiCcSetting::setController(uint32_t controller)
{
    m_controller = controller;
}

uint32_t MidiCcSetting::value() const
{
    return m_value;
}

void MidiCcSetting::setValue(uint32_t value)
{
    m_value = value;
}

void MidiCcSetting::serializeToXml(ProjectWriter & writer) const
{
    writer.writeStartElement(Constants::NahdXml::xmlKeyMidiCcSetting());
    writer.writeAttribute(Constants::NahdXml::xmlKeyEnabled(), m_enabled ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());
    writer.writeAttribute(Constants::NahdXml::xmlKeyController(), QString::number(m_controller));
    writer.writeAttribute(Constants::NahdXml::xmlKeyValue(), QString::number(m_value));
    writer.writeEndElement();
}

std::unique_ptr<MidiCcSetting> MidiCcSetting::deserializeFromXml(ProjectReader & reader)
{
    const auto enabled = static_cast<bool>(Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeyEnabled(), false).value_or(false));
    const auto controller = static_cast<uint8_t>(*Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyController()));
    const auto value = static_cast<uint8_t>(*Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyValue()));
    return std::make_unique<MidiCcSetting>(enabled, controller, value);
}

QString MidiCcSetting::toString() const
{
    return QString { "MidiCcSetting ( enabled=%1, controller=%2, value=%32 )" }
      .arg(m_enabled)
      .arg(m_controller)
      .arg(m_value);
}

} // namespace noteahead
