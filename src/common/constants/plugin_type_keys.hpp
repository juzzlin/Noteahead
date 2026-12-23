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

#ifndef PLUGIN_TYPE_KEYS_HPP
#define PLUGIN_TYPE_KEYS_HPP

#include <QString>

namespace noteahead::Constants {

QString samplerDeviceName();
QString synthDeviceName();
QString wavetableSynthDeviceName();
QString bassSynthDeviceName();
QString bassSynthTdDeviceName();
QString bassSynthTdV2DeviceName();
QString drumSynthDeviceName();
QString drumSynthV2DeviceName();
QString juSynthDeviceName();
QString audioTrackDeviceName();
QString pianoSynthDeviceName();
QString pianoSynthV2DeviceName();
QString pianoSynthV3DeviceName();
QString kick808DeviceName();
QString kickSynthDeviceName();
QString kickSynthEdmDeviceName();
QString kickSynthFmDeviceName();
QString kick909DeviceName();
QString electricBassDeviceName();
QString pianoSynthAcousticDeviceName();
QString synthDDeviceName();
QString snareSynthDeviceName();
QString stereoPercussionsDeviceName();
QString subMixerDeviceName();
QString stringVoiceDeviceName();
QString stringVoiceV2DeviceName();
QString stringVoiceV3DeviceName();
QString stringEnsembleDeviceName();
QString speechDeviceName();
QString speechV2DeviceName();
QString fmSynthDeviceName();
QString fmDrumsDeviceName();
QString drumSynth808DeviceName();
QString drumSynth909DeviceName();
QString lfoDeviceName();
QString xyPadDeviceName();
QString noiseFxDeviceName();

namespace RackEffectType {

QString reverb();
QString compressor();
QString compressor2A();
QString compressor76();
QString compressorVca();
QString multibandCompressor();
QString delay();
QString dimension();
QString doubler();
QString earlyReflections();
QString chorus();
QString clipper();
QString drive();
QString analogFuzz();
QString bassGrinder();
QString saturator();
QString tubeStage();
QString waveDesigner();
QString stereoEnhancer();
QString stereoExciter();
QString stereoWidener();
QString stereoFieldMeter();
QString limiter();
QString endless();
QString panner();
QString autoPanner();
QString autoDucker();
QString autoFilter();
QString phaser();
QString eq8BandParametric();
QString eq32BandGraphical();
QString vintagePassiveEq();
QString airBandEq();
QString simpleEq();
QString allPassFilter();
QString lufsMeter();
QString dbtpMeter();
QString rta();
QString monitor();
QString phaseScope();
QString dynamicEq();
QString ambience();
QString reverb224();
QString crossfeed();
QString reference();
QString gain();
QString gate();
QString bitCrusher();
QString flanger();
QString tremolo();
QString analogBus();
QString truePeakLimiter();
QString magicMaster();

} // namespace RackEffectType

} // namespace noteahead::Constants

#endif // PLUGIN_TYPE_KEYS_HPP
