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

#include "instrument_settings.hpp"

#include "../../common/constants/parameter_keys.hpp"
#include "../../common/constants/project_keys.hpp"
#include "../../common/utils.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"
#include "../../contrib/SimpleLogger/src/simple_logger.hpp"

namespace noteahead {

static const auto TAG = "InstrumentSettings";

void InstrumentSettings::serializeToXml(ProjectWriter & writer) const
{
    writer.writeStartElement(Constants::NahdXml::xmlKeyInstrumentSettings());

    if (patch.has_value()) {
        writer.writeAttribute(Constants::NahdXml::xmlKeyPatch(), QString::number(*patch));
    }

    if (bank.has_value()) {
        writer.writeAttribute(Constants::NahdXml::xmlKeyBankEnabled(), Constants::NahdXml::xmlValueTrue());
        writer.writeAttribute(Constants::NahdXml::xmlKeyBankLsb(), QString::number(bank->lsb));
        writer.writeAttribute(Constants::NahdXml::xmlKeyBankMsb(), QString::number(bank->msb));
        writer.writeAttribute(Constants::NahdXml::xmlKeyBankByteOrderSwapped(), bank->byteOrderSwapped ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());
    } else {
        writer.writeAttribute(Constants::NahdXml::xmlKeyBankEnabled(), Constants::NahdXml::xmlValueFalse());
    }

    writer.writeAttribute(Constants::NahdXml::xmlKeyTranspose(), QString::number(transpose));
    writer.writeAttribute(Constants::NahdXml::xmlKeyDrumTrack(), drumTrack ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());

    if (timing.sendMidiClock.has_value()) {
        writer.writeAttribute(Constants::NahdXml::xmlKeySendMidiClock(), timing.sendMidiClock.value() ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());
    }
    if (timing.sendTransport.has_value()) {
        writer.writeAttribute(Constants::NahdXml::xmlKeySendTransport(), timing.sendTransport.value() ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());
    }

    writer.writeAttribute(Constants::NahdXml::xmlKeyDelay(), QString::number(timing.delay.count()));
    writer.writeAttribute(Constants::NahdXml::xmlKeyVelocityJitter(), QString::number(midiEffects.velocityJitter));
    writer.writeAttribute(Constants::NahdXml::xmlKeyVelocityKeyTrack(), QString::number(midiEffects.velocityKeyTrack));
    writer.writeAttribute(Constants::NahdXml::xmlKeyVelocityKeyTrackOffset(), QString::number(midiEffects.velocityKeyTrackOffset));

    if (timing.autoNoteOffOffset.has_value()) {
        timing.autoNoteOffOffset->serializeToXmlAttributes(writer);
    }

    for (auto && midiCcSetting : midiCcSettings) {
        midiCcSetting.serializeToXml(writer);
    }

    writer.writeEndElement(); // Settings
}

InstrumentSettings::InstrumentSettingsU InstrumentSettings::deserializeFromXml(ProjectReader & reader)
{
    juzzlin::L(TAG).trace() << "Reading InstrumentSettings";

    auto settings = std::make_unique<InstrumentSettings>();

    settings->patch = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyPatch(), false);
    if (const auto bankEnabled = Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeyBankEnabled(), false); bankEnabled.has_value() && *bankEnabled) {
        const auto bankLsb = static_cast<uint8_t>(*Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyBankLsb()));
        const auto bankMsb = static_cast<uint8_t>(*Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyBankMsb()));
        const auto bankByteOrderSwapped = *Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeyBankByteOrderSwapped());
        settings->bank = { bankLsb, bankMsb, bankByteOrderSwapped };
    }

    settings->transpose = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyTranspose(), false).value_or(0);
    settings->drumTrack = Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeyDrumTrack(), false).value_or(false);

    // Migration: Read old standard MIDI CC settings and convert to generic MIDI CC settings
    if (const auto cutoff = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyCutoff(), false)) {
        settings->midiCcSettings.emplace_back(true, 74, *cutoff);
    }
    if (const auto pan = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyPan(), false)) {
        settings->midiCcSettings.emplace_back(true, 10, *pan);
    }
    if (const auto volume = Utils::Xml::readUIntAttribute(reader, Constants::NahdXml::xmlKeyVolume(), false)) {
        settings->midiCcSettings.emplace_back(true, 7, *volume);
    }

    settings->timing.sendMidiClock = Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeySendMidiClock(), false);
    settings->timing.sendTransport = Utils::Xml::readBoolAttribute(reader, Constants::NahdXml::xmlKeySendTransport(), false);
    // The milliseconds attribute is written whichever mode the override is in, so its presence is
    // what tells an override apart from a channel that just follows the song.
    if (Utils::Xml::readMSecAttribute(reader, Constants::NahdXml::xmlKeyAutoNoteOffOffset(), false).has_value()) {
        settings->timing.autoNoteOffOffset = AutoNoteOffOffset::deserializeFromXmlAttributes(reader);
    }
    settings->timing.delay = std::chrono::milliseconds { Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyDelay(), false).value_or(0) };

    settings->midiEffects.velocityJitter = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyVelocityJitter(), false).value_or(0);
    settings->midiEffects.velocityKeyTrack = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyVelocityKeyTrack(), false).value_or(0);
    settings->midiEffects.velocityKeyTrackOffset = Utils::Xml::readIntAttribute(reader, Constants::NahdXml::xmlKeyVelocityKeyTrackOffset(), false).value_or(0);

    while (!(reader.isEndElement() && !reader.name().compare(Constants::NahdXml::xmlKeyInstrumentSettings()))) {
        juzzlin::L(TAG).trace() << "InstrumentSettings: Current element: " << reader.name().toString().toStdString();
        if (reader.isStartElement() && !reader.name().compare(Constants::NahdXml::xmlKeyMidiCcSetting())) {
            settings->midiCcSettings.push_back(*MidiCcSetting::deserializeFromXml(reader));
        }
        reader.readNext();
    }

    return settings;
}

QString InstrumentSettings::toString() const
{
    auto result = QString { "InstrumentSettings (" };

    result += patch ? QString { " patch=%1" }.arg(*patch) : ", patch=None";

    if (bank) {
        result += QString { ", bank={lsb=%1, msb=%2, byteOrderSwapped=%3}" }
                    .arg(bank->lsb)
                    .arg(bank->msb)
                    .arg(bank->byteOrderSwapped ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());
    } else {
        result += ", bank=None";
    }

    result += QString { ", transpose=%1" }.arg(transpose);

    result += timing.sendMidiClock.has_value() ? QString { ", sendMidiClock=%1" }.arg(timing.sendMidiClock.value() ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse()) : ", sendMidiClock=None";
    result += QString { ", delay=%1" }.arg(timing.delay.count());
    result += QString { ", velocityKeyTrack=%1" }.arg(midiEffects.velocityKeyTrack);
    result += QString { ", velocityKeyTrackOffset=%1" }.arg(midiEffects.velocityKeyTrackOffset);

    for (auto && midiCcSetting : midiCcSettings) {
        result += " ";
        result += midiCcSetting.toString();
    }

    result += " )";
    return result;
}

} // namespace noteahead
