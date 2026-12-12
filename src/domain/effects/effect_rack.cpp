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

#include "effect_rack.hpp"

#include "../../common/constants.hpp"
#include "../../common/utils.hpp"
#include "../../common/xml/application_attributes.hpp"
#include "../../common/xml/project_reader.hpp"
#include "../../common/xml/project_writer.hpp"
#include "effect_factory.hpp"
#include "master_calibration.hpp"
#include "master_profile.hpp"

#include <QDateTime>
#include <QStringList>
#include <QVariant>

#include <algorithm>
#include <array>
#include <cmath>

namespace noteahead {

namespace {

template<size_t N>
QString joinDoubles(const std::array<double, N> & values)
{
    QStringList parts;
    parts.reserve(static_cast<qsizetype>(N));
    for (const double value : values) {
        parts.append(QString::number(value, 'g', 9));
    }
    return parts.join(',');
}

template<size_t N>
bool parseDoubles(const QString & text, std::array<double, N> & out)
{
    if (text.isEmpty()) {
        return false;
    }
    const auto parts { text.split(u',') };
    if (parts.size() != static_cast<qsizetype>(N)) {
        return false;
    }
    for (size_t i = 0; i < N; i++) {
        bool ok { false };
        const double value { parts.at(static_cast<qsizetype>(i)).toDouble(&ok) };
        if (!ok || !std::isfinite(value)) {
            return false;
        }
        out[i] = value;
    }
    return true;
}

void serializeMasterCalibrationToXml(ProjectWriter & writer, const MasterCalibration & cal)
{
    if (!cal.valid) {
        return;
    }

    namespace C = Constants::NahdXml;
    writer.writeStartElement(C::xmlKeyMasterCalibration());
    writer.writeAttribute(C::xmlKeyHasMeasuredSpectrum(), cal.hasMeasuredSpectrum ? C::xmlValueTrue() : C::xmlValueFalse());
    writer.writeAttribute(C::xmlKeyMeasuredInputLufs(), QString::number(cal.measuredInputLufs, 'g', 9));
    if (cal.hasMeasuredSpectrum) {
        writer.writeAttribute(C::xmlKeyMeasuredSpectrum(), joinDoubles(cal.measuredBandRelDb));
    }
    writer.writeAttribute(C::xmlKeyAutoEq(), joinDoubles(cal.autoEqBandDb));
    writer.writeAttribute(C::xmlKeyMultibandRefRms(), joinDoubles(cal.multibandRefRmsDb));
    if (cal.peakNotchCount > 0) {
        QStringList notchStrings;
        const size_t count { std::min(cal.peakNotchCount, MasterCalibration::MaxPeakNotches) };
        notchStrings.reserve(static_cast<qsizetype>(count));
        for (size_t i = 0; i < count; i++) {
            const auto & notch { cal.peakNotches[i] };
            notchStrings.push_back(QString { "%1:%2:%3" }
                                     .arg(QString::number(notch.frequencyHz, 'g', 9))
                                     .arg(QString::number(notch.gainDb, 'g', 9))
                                     .arg(QString::number(notch.q, 'g', 9)));
        }
        writer.writeAttribute(C::xmlKeyPeakNotches(), notchStrings.join(QChar { ';' }));
    }
    writer.writeEndElement();
}

MasterCalibration deserializeMasterCalibrationFromXml(ProjectReader & reader)
{
    namespace C = Constants::NahdXml;
    MasterCalibration cal {};
    cal.hasMeasuredSpectrum = reader.attribute(C::xmlKeyHasMeasuredSpectrum()).toString() == C::xmlValueTrue();

    bool lufsOk { false };
    if (const auto lufsStr { reader.attribute(C::xmlKeyMeasuredInputLufs()).toString() }; !lufsStr.isEmpty()) {
        const double lufs { lufsStr.toDouble(&lufsOk) };
        if (lufsOk && std::isfinite(lufs)) {
            cal.measuredInputLufs = lufs;
        }
    }

    const bool autoEqOk { parseDoubles(reader.attribute(C::xmlKeyAutoEq()).toString(), cal.autoEqBandDb) };
    const bool mbOk { parseDoubles(reader.attribute(C::xmlKeyMultibandRefRms()).toString(), cal.multibandRefRmsDb) };
    const bool spectrumOk { !cal.hasMeasuredSpectrum || parseDoubles(reader.attribute(C::xmlKeyMeasuredSpectrum()).toString(), cal.measuredBandRelDb) };

    if (const auto notchesStr { reader.attribute(C::xmlKeyPeakNotches()).toString() }; !notchesStr.isEmpty()) {
        const auto entries { notchesStr.split(QChar { ';' }, Qt::SkipEmptyParts) };
        for (const auto & entry : entries) {
            if (cal.peakNotchCount >= MasterCalibration::MaxPeakNotches) {
                break;
            }
            const auto parts { entry.split(QChar { ':' }) };
            if (parts.size() != 3) {
                continue;
            }
            bool freqOk { false };
            bool gainOk { false };
            bool qOk { false };
            const double freq { parts[0].toDouble(&freqOk) };
            const double gain { parts[1].toDouble(&gainOk) };
            const double q { parts[2].toDouble(&qOk) };
            if (freqOk && gainOk && qOk && std::isfinite(freq) && std::isfinite(gain) && std::isfinite(q) && freq > 0.0 && gain <= 0.0 && q > 0.0) {
                cal.peakNotches[cal.peakNotchCount++] = MasterCalibration::PeakNotch { freq, gain, q };
            }
        }
    }

    reader.skipCurrentElement();

    cal.valid = autoEqOk && mbOk && (!cal.hasMeasuredSpectrum || spectrumOk);
    return cal;
}

void serializeMasterProfileToXml(ProjectWriter & writer, const MasterProfile & profile)
{
    if (!profile.valid) {
        return;
    }

    namespace C = Constants::NahdXml;
    writer.writeStartElement(C::xmlKeyMasterProfile());
    writer.writeAttribute(C::xmlKeyName(), QString::fromStdString(profile.name));
    writer.writeAttribute(C::xmlKeySourceTrackCount(), QString::number(profile.sourceTrackCount));
    writer.writeAttribute(C::xmlKeyContour(), joinDoubles(profile.contour));
    writer.writeAttribute(C::xmlKeyMbVoicing(), joinDoubles(std::array<double, 4> { profile.mbLowAttackMs, profile.mbLowRatioScale, profile.mbLowPushScale, profile.mbThresholdTrimDb }));
    writer.writeAttribute(C::xmlKeyStereoVoicing(), joinDoubles(std::array<double, 3> { profile.stereoMidWidthTrim, profile.stereoHighWidthTrim, profile.stereoSheenOffsetDb }));
    writer.writeAttribute(C::xmlKeyClipperVoicing(), joinDoubles(std::array<double, 2> { profile.clipCeilingOffsetDb, profile.clipKneeDb }));
    writer.writeAttribute(C::xmlKeyTargetLufs(), QString::number(profile.targetLufs, 'g', 9));
    writer.writeAttribute(C::xmlKeyTargetLra(), QString::number(profile.targetLra, 'g', 9));
    writer.writeEndElement();
}

MasterProfile deserializeMasterProfileFromXml(ProjectReader & reader)
{
    namespace C = Constants::NahdXml;
    MasterProfile profile {};
    profile.name = reader.attribute(C::xmlKeyName()).toString().toStdString();

    bool countOk { false };
    if (const auto countVal { reader.attribute(C::xmlKeySourceTrackCount()).toString().toULongLong(&countOk) }; countOk) {
        profile.sourceTrackCount = static_cast<size_t>(countVal);
    }

    const bool contourOk { parseDoubles(reader.attribute(C::xmlKeyContour()).toString(), profile.contour) };

    std::array<double, 4> mb {};
    const bool mbOk { parseDoubles(reader.attribute(C::xmlKeyMbVoicing()).toString(), mb) };
    if (mbOk) {
        profile.mbLowAttackMs = std::clamp(mb[0], 5.0, 100.0);
        profile.mbLowRatioScale = std::clamp(mb[1], 0.5, 2.0);
        profile.mbLowPushScale = std::clamp(mb[2], 0.5, 2.0);
        profile.mbThresholdTrimDb = std::clamp(mb[3], -6.0, 6.0);
    }

    std::array<double, 3> stereo {};
    const bool stereoOk { parseDoubles(reader.attribute(C::xmlKeyStereoVoicing()).toString(), stereo) };
    if (stereoOk) {
        profile.stereoMidWidthTrim = std::clamp(stereo[0], -0.25, 0.25);
        profile.stereoHighWidthTrim = std::clamp(stereo[1], -0.25, 0.30);
        profile.stereoSheenOffsetDb = std::clamp(stereo[2], -18.0, 6.0);
    }

    std::array<double, 2> clipper {};
    const bool clipperOk { parseDoubles(reader.attribute(C::xmlKeyClipperVoicing()).toString(), clipper) };
    if (clipperOk) {
        profile.clipCeilingOffsetDb = std::clamp(clipper[0], 0.0, 6.0);
        profile.clipKneeDb = std::clamp(clipper[1], 0.5, 6.0);
    }

    bool lufsOk { false };
    if (const auto s { reader.attribute(C::xmlKeyTargetLufs()).toString() }; !s.isEmpty()) {
        if (const double v { s.toDouble(&lufsOk) }; lufsOk && std::isfinite(v)) {
            profile.targetLufs = std::clamp(v, -60.0, 0.0);
        }
    }

    bool lraOk { false };
    if (const auto s { reader.attribute(C::xmlKeyTargetLra()).toString() }; !s.isEmpty()) {
        if (const double v { s.toDouble(&lraOk) }; lraOk && std::isfinite(v)) {
            profile.targetLra = std::clamp(v, 0.0, 30.0);
        }
    }

    reader.skipCurrentElement();

    profile.valid = contourOk && mbOk && stereoOk && clipperOk;
    return profile;
}

} // namespace

EffectRack::EffectRack()
{
    m_effects.resize(Constants::effectRackSize(), nullptr);
}

EffectRack::~EffectRack() = default;

void EffectRack::setEffect(size_t index, EffectS effect)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (index < m_effects.size()) {
        // An effect entering a rack is synced here, once. Several effects read their parameters
        // only when told to, and not every one of them does so in its constructor, so without this
        // a freshly added effect would run on its member defaults until the first knob was moved.
        // Loading goes through deserializeEffect(), which has already synced by this point.
        if (effect) {
            effect->sync();
        }
        m_effects[index] = std::move(effect);
        markChanged();
    }
}

void EffectRack::swapEffects(size_t indexA, size_t indexB)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (indexA < m_effects.size() && indexB < m_effects.size()) {
        std::swap(m_effects[indexA], m_effects[indexB]);
        markChanged();
    }
}

void EffectRack::moveEffect(size_t sourceIndex, size_t targetIndex)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (sourceIndex == targetIndex || sourceIndex >= m_effects.size() || targetIndex >= m_effects.size()) {
        return;
    }
    const auto begin = m_effects.begin();
    const auto source = begin + static_cast<ptrdiff_t>(sourceIndex);
    const auto target = begin + static_cast<ptrdiff_t>(targetIndex);
    if (sourceIndex < targetIndex) {
        std::rotate(source, source + 1, target + 1);
    } else {
        std::rotate(target, source, source + 1);
    }
    markChanged();
}

void EffectRack::removeEffect(size_t index)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (index < m_effects.size()) {
        m_effects.erase(m_effects.begin() + index);
        markChanged();
    }
}

void EffectRack::markChanged()
{
    m_version.fetch_add(1, std::memory_order_release);
}

uint64_t EffectRack::version() const
{
    return m_version.load(std::memory_order_acquire);
}

bool EffectRack::enabled() const
{
    return m_enabled.load();
}

void EffectRack::setEnabled(bool enabled)
{
    m_enabled.store(enabled);
}

EffectRack::EffectS EffectRack::effect(size_t index) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (index < m_effects.size()) {
        return m_effects[index];
    }
    return nullptr;
}

std::vector<EffectRack::EffectS> EffectRack::effects() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_effects;
}

void EffectRack::effects(std::vector<EffectS> & out) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    out.clear();
    for (const auto & effect : m_effects) {
        if (effect) {
            out.push_back(effect);
        }
    }
}

size_t EffectRack::effectCount() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return m_effects.size();
}

bool EffectRack::hasEffects() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return std::ranges::any_of(m_effects, [](const auto & effect) { return effect != nullptr; });
}

void EffectRack::process(AudioContext & outputContext, const double * sendBus, size_t effectIndex)
{
    if (!m_enabled.load()) {
        return;
    }

    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (effectIndex >= m_effects.size())
        return;

    auto & effect = m_effects[effectIndex];
    if (!effect || !effect->enabled())
        return;

    effect->ensureSampleRate(outputContext.sampleRate);
    effect->setOversampleFactor(outputContext.oversampleFactor);
    // Same contract as the engine's send path below: only the difference is mixed into the output.
    effect->setSendMode(true);
    effect->sync();

    // Call block-based process if available (via default implementation or override)
    // but we need to mix into outputContext.
    // The previous implementation was doing a sample-by-sample delta mix.

    for (uint32_t i = 0; i < outputContext.frameCount; i++) {
        double l = sendBus[i * 2];
        double r = sendBus[i * 2 + 1];

        double wetL = l;
        double wetR = r;
        effect->process(wetL, wetR);

        outputContext.buffer[i * 2] += (wetL - l);
        outputContext.buffer[i * 2 + 1] += (wetR - r);
    }
}

void EffectRack::processInPlace(AudioContext & context)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    processInPlaceRange(context, 0, m_effects.size());
}

void EffectRack::processInPlaceRange(AudioContext & context, size_t startIndex, size_t endIndex)
{
    if (!m_enabled.load()) {
        return;
    }

    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    const size_t clampedEnd = endIndex < m_effects.size() ? endIndex : m_effects.size();
    for (size_t i = startIndex; i < clampedEnd; i++) {
        auto & effect = m_effects[i];
        if (!effect || !effect->enabled())
            continue;

        effect->ensureSampleRate(context.sampleRate);
        // An insert rack: the effect owns the whole signal, dry included.
        effect->setSendMode(false);
        effect->process(context);
    }
}

bool EffectRack::isSettled() const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return std::ranges::all_of(m_effects, [](const auto & effect) {
        return !effect || !effect->enabled() || effect->isSettled();
    });
}

size_t EffectRack::latencyFrames(double sampleRate) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    return latencyFramesRange(sampleRate, 0, m_effects.size());
}

size_t EffectRack::latencyFramesRange(double sampleRate, size_t startIndex, size_t endIndex) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    size_t total = 0;
    const size_t clampedEnd = endIndex < m_effects.size() ? endIndex : m_effects.size();
    for (size_t i = startIndex; i < clampedEnd; i++) {
        const auto & effect = m_effects[i];
        if (effect && effect->enabled()) {
            total += effect->latencyFrames(sampleRate);
        }
    }
    return total;
}

std::vector<size_t> EffectRack::sidechainDependencies() const
{
    std::vector<size_t> dependencies;
    sidechainDependencies(dependencies);
    return dependencies;
}

void EffectRack::sidechainDependencies(std::vector<size_t> & out) const
{
    out.clear();
    appendSidechainDependencies(out);
}

void EffectRack::appendSidechainDependencies(std::vector<size_t> & out) const
{
    if (!m_enabled.load()) {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    for (const auto & effect : m_effects) {
        if (effect && effect->enabled()) {
            if (const auto sourceIndex = effect->sidechainSourceDeviceIndex(); sourceIndex) {
                out.push_back(*sourceIndex);
            }
        }
    }
}

void EffectRack::reset()
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    for (auto & effect : m_effects) {
        if (effect) {
            effect->reset();
        }
    }
}

void EffectRack::setBpm(float bpm)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    for (auto & effect : m_effects) {
        if (effect) {
            effect->setBpm(bpm);
        }
    }
}

void EffectRack::clear()
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    std::fill(m_effects.begin(), m_effects.end(), nullptr);
    markChanged();
}

void EffectRack::serializeEffectsToXml(ProjectWriter & writer) const
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };

    // Rack-level enabled flag. Written as an attribute on the parent element the caller opened
    // (<InsertEffects> / <SendEffects>), so it must precede any child element.
    writer.writeAttribute(Constants::NahdXml::xmlKeyEnabled(), m_enabled.load() ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());

    for (size_t i = 0; i < m_effects.size(); i++) {
        const auto & effect = m_effects[i];
        if (effect) {
            writer.writeStartElement(Constants::NahdXml::xmlKeyEffect());
            writer.writeAttribute("slot", QString::number(i));
            writer.writeAttribute(Constants::NahdXml::xmlKeyTypeId(), QString::fromStdString(effect->typeId()));
            writer.writeAttribute(Constants::NahdXml::xmlKeyType(), QString::fromStdString(effect->type()));
            writer.writeAttribute(Constants::NahdXml::xmlKeyId(), QString::fromStdString(effect->id()));
            writer.writeAttribute(Constants::NahdXml::xmlKeyEnabled(), effect->enabled() ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());
            effect->serializeParametersToXml(writer);
            if (const auto consumer { std::dynamic_pointer_cast<MasterCalibrationConsumer>(effect) }; consumer) {
                serializeMasterCalibrationToXml(writer, consumer->calibration());
            }
            if (const auto profileConsumer { std::dynamic_pointer_cast<MasterProfileConsumer>(effect) }; profileConsumer) {
                serializeMasterProfileToXml(writer, profileConsumer->customProfile());
            }
            writer.writeEndElement(); // Effect
        }
    }
}

void EffectRack::deserializeEffectsFromXml(ProjectReader & reader)
{
    std::lock_guard<std::recursive_mutex> lock { m_mutex };
    std::fill(m_effects.begin(), m_effects.end(), nullptr);
    markChanged();

    // Rack-level enabled flag from the parent element's attribute. Defaults to enabled for older
    // projects that predate this attribute.
    m_enabled.store(reader.attribute(Constants::NahdXml::xmlKeyEnabled()).toString() != Constants::NahdXml::xmlValueFalse());

    while (reader.readNextStartElement()) {
        if (reader.name() == Constants::NahdXml::xmlKeyEffect()) {
            deserializeEffect(reader);
        } else {
            reader.skipCurrentElement();
        }
    }
}

void EffectRack::deserializeEffect(ProjectReader & reader)
{
    const auto slot = Utils::Xml::readIntAttribute(reader, "slot", false);
    const auto typeId = reader.attribute(Constants::NahdXml::xmlKeyTypeId()).toString().toStdString();
    const auto type = reader.attribute(Constants::NahdXml::xmlKeyType()).toString().toStdString();
    const auto enabled = reader.attribute(Constants::NahdXml::xmlKeyEnabled()).toString() != Constants::NahdXml::xmlValueFalse();
    const auto id = reader.attribute(Constants::NahdXml::xmlKeyId()).toString().toStdString();

    const auto effect = EffectFactory::createEffect(typeId, type);

    if (effect) {
        // A project saved before effects had ids keeps the fresh one the effect was created with,
        // and is written out with it from then on.
        if (!id.empty()) {
            effect->setId(id);
        }
        effect->setEnabled(enabled);
        const auto calibrationConsumer { std::dynamic_pointer_cast<MasterCalibrationConsumer>(effect) };
        const auto profileConsumer { std::dynamic_pointer_cast<MasterProfileConsumer>(effect) };
        while (reader.readNextStartElement()) {
            if (reader.name() == Constants::NahdXml::xmlKeyParameter()) {
                effect->deserializeParameter(reader);
            } else if (calibrationConsumer && reader.name() == Constants::NahdXml::xmlKeyMasterCalibration()) {
                if (const auto cal { deserializeMasterCalibrationFromXml(reader) }; cal.valid) {
                    calibrationConsumer->setCalibration(cal);
                }
            } else if (profileConsumer && reader.name() == Constants::NahdXml::xmlKeyMasterProfile()) {
                if (const auto profile { deserializeMasterProfileFromXml(reader) }; profile.valid) {
                    profileConsumer->setCustomProfile(profile);
                }
            } else {
                reader.skipCurrentElement();
            }
        }
        effect->sync();
        const size_t targetIndex = slot.has_value() ? static_cast<size_t>(slot.value()) : 0;
        std::lock_guard<std::recursive_mutex> lock { m_mutex };
        if (targetIndex >= m_effects.size()) {
            m_effects.resize(targetIndex + 1, nullptr);
        }
        m_effects[targetIndex] = std::move(effect);
        markChanged();
    } else {
        reader.skipCurrentElement();
    }
}

bool EffectRack::exportEffectSettings(size_t index, ProjectWriter & writer) const
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (index >= m_effects.size() || !m_effects[index]) {
        return false;
    }

    const auto & effect = m_effects[index];

    writer.writeStartDocument();
    writer.writeStartElement(Constants::NahdXml::xmlKeySettings());
    writer.writeAttribute(Constants::NahdXml::xmlKeyFileFormatVersion(), Constants::fileFormatVersion());
    writeApplicationAttributes(writer);
    writer.writeAttribute(Constants::NahdXml::xmlKeyCreatedDate(), QDateTime::currentDateTime().toString(Qt::DateFormat::ISODateWithMs));

    writer.writeStartElement(Constants::NahdXml::xmlKeyEffect());
    writer.writeAttribute("slot", QString::number(index));
    writer.writeAttribute(Constants::NahdXml::xmlKeyTypeId(), QString::fromStdString(effect->typeId()));
    writer.writeAttribute(Constants::NahdXml::xmlKeyType(), QString::fromStdString(effect->type()));
    writer.writeAttribute(Constants::NahdXml::xmlKeyEnabled(), effect->enabled() ? Constants::NahdXml::xmlValueTrue() : Constants::NahdXml::xmlValueFalse());
    effect->serializeParametersToXml(writer);
    writer.writeEndElement(); // Effect

    writer.writeEndElement(); // Settings
    writer.writeEndDocument();

    return true;
}

bool EffectRack::importEffectSettings(size_t index, ProjectReader & reader)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (index >= m_effects.size()) {
        return false;
    }

    while (!reader.atEnd() && !reader.hasError()) {
        if (const auto token = reader.readNext(); token == ProjectReader::TokenType::StartElement) {
            if (reader.name() == Constants::NahdXml::xmlKeySettings()) {
                while (reader.readNextStartElement()) {
                    if (reader.name() == Constants::NahdXml::xmlKeyEffect()) {
                        const auto typeId = reader.attribute(Constants::NahdXml::xmlKeyTypeId()).toString().toStdString();
                        const auto type = reader.attribute(Constants::NahdXml::xmlKeyType()).toString().toStdString();
                        const auto enabled = reader.attribute(Constants::NahdXml::xmlKeyEnabled()).toString() != Constants::NahdXml::xmlValueFalse();

                        if (const auto effect = EffectFactory::createEffect(typeId, type); effect) {
                            effect->setEnabled(enabled);
                            effect->deserializeParametersFromXml(reader);
                            effect->sync();
                            m_effects[index] = std::move(effect);
                            markChanged();
                            return true;
                        } else {
                            reader.skipCurrentElement();
                        }
                    } else if (reader.name() == Constants::NahdXml::xmlKeyInsertEffects() || reader.name() == Constants::NahdXml::xmlKeySendEffects()) {
                        // Backwards compatibility for old .nahdeff files that contained the whole rack
                        while (reader.readNextStartElement()) {
                            if (reader.name() == Constants::NahdXml::xmlKeyEffect()) {
                                const auto typeId = reader.attribute(Constants::NahdXml::xmlKeyTypeId()).toString().toStdString();
                                const auto type = reader.attribute(Constants::NahdXml::xmlKeyType()).toString().toStdString();
                                const auto enabled = reader.attribute(Constants::NahdXml::xmlKeyEnabled()).toString() != Constants::NahdXml::xmlValueFalse();

                                if (const auto effect = EffectFactory::createEffect(typeId, type); effect) {
                                    effect->setEnabled(enabled);
                                    effect->deserializeParametersFromXml(reader);
                                    effect->sync();
                                    m_effects[index] = std::move(effect);
                                    markChanged();
                                    return true;
                                } else {
                                    reader.skipCurrentElement();
                                }
                            } else {
                                reader.skipCurrentElement();
                            }
                        }
                    } else {
                        reader.skipCurrentElement();
                    }
                }
            }
        }
    }

    return false;
}

EffectRack::EffectS EffectRack::cloneEffect(const EffectS & source) const
{
    auto clone = EffectFactory::createEffect(source->typeId(), source->type());
    if (!clone) {
        return nullptr;
    }

    clone->setEnabled(source->enabled());
    for (const auto & [name, parameter] : source->parameters()) {
        if (const auto target = clone->parameter(name); target) {
            target->get().update(parameter.value());
        }
    }
    clone->sync();

    return clone;
}

bool EffectRack::copyEffect(size_t sourceIndex, size_t targetIndex)
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    if (sourceIndex == targetIndex || sourceIndex >= m_effects.size() || !m_effects[sourceIndex]) {
        return false;
    }

    auto clone = cloneEffect(m_effects[sourceIndex]);
    if (!clone) {
        return false;
    }

    if (targetIndex >= m_effects.size()) {
        m_effects.resize(targetIndex + 1, nullptr);
    }
    m_effects[targetIndex] = std::move(clone);
    markChanged();

    return true;
}

void EffectRack::copyFrom(const EffectRack & other, IdPolicy idPolicy)
{
    if (&other == this) {
        return;
    }

    const auto sourceEffects = other.effects();

    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    // The slot count is fixed by the constructor and setEffect() refuses to grow it, so empty the
    // slots in place rather than rebuilding the vector out of the source
    std::fill(m_effects.begin(), m_effects.end(), nullptr);
    if (sourceEffects.size() > m_effects.size()) {
        m_effects.resize(sourceEffects.size(), nullptr);
    }
    for (size_t i = 0; i < sourceEffects.size(); i++) {
        if (sourceEffects[i]) {
            m_effects[i] = cloneEffect(sourceEffects[i]);
            if (m_effects[i] && idPolicy == IdPolicy::Keep) {
                m_effects[i]->setId(sourceEffects[i]->id());
            }
        }
    }
    setEnabled(other.enabled());
    markChanged();
}

void EffectRack::renewEffectIds()
{
    const std::lock_guard<std::recursive_mutex> lock { m_mutex };
    for (auto && effect : m_effects) {
        if (effect) {
            effect->renewId();
        }
    }
}

} // namespace noteahead
