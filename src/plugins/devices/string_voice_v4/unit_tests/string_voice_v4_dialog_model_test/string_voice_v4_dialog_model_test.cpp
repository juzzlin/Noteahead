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

#include "string_voice_v4_dialog_model_test.hpp"

#include "../../../../../common/constants/ui_keys.hpp"
#include "../../string_voice_v4_device.hpp"
#include "../../string_voice_v4_dialog_model.hpp"
#include "../../string_voice_v4_presets.hpp"
#include "unit_tests/runner/test_runner.hpp"

#include <QSignalSpy>
#include <QTest>
#include <cmath>

namespace noteahead {

void StringVoiceV4DialogModelTest::test_properties_shouldUpdateDeviceAndEmitSignals()
{
    const auto synth = std::make_shared<StringVoiceV4Device>("Test V4");
    StringVoiceV4DialogModel controller { synth };

    QSignalSpy sibSpy { &controller, &StringVoiceV4DialogModel::vocoderSibilanceChanged };
    QSignalSpy pbSpy { &controller, &StringVoiceV4DialogModel::pitchBendRangeChanged };
    QSignalSpy balSpy { &controller, &StringVoiceV4DialogModel::stringsBalanceChanged };

    controller.setVocoderSibilance(620);
    controller.setPitchBendRange(12);
    controller.setStringsBalance(450);

    QCOMPARE(controller.vocoderSibilance(), 620);
    QCOMPARE(controller.pitchBendRange(), 12);
    QCOMPARE(controller.stringsBalance(), 450);
    QVERIFY(std::abs(synth->vocoderSibilance() - 0.62f) < 1.0e-5f);
    QCOMPARE(synth->pitchBendRange(), 12);
    QVERIFY(std::abs(synth->stringsBalance() - 0.45f) < 1.0e-5f);
    QVERIFY(sibSpy.count() >= 1);
    QVERIFY(pbSpy.count() >= 1);
    QVERIFY(balSpy.count() >= 1);
}

void StringVoiceV4DialogModelTest::test_deviceChange_andReset_shouldRefreshProperties()
{
    const auto synth1 = std::make_shared<StringVoiceV4Device>("Synth 1");
    const auto synth2 = std::make_shared<StringVoiceV4Device>("Synth 2");
    synth2->setPitchBendRange(9);
    synth2->setVocoderSibilance(0.8f);

    StringVoiceV4DialogModel controller { synth1 };
    QCOMPARE(controller.pitchBendRange(), 2);

    controller.setDevice(synth2);
    QCOMPARE(controller.pitchBendRange(), 9);
    QCOMPARE(controller.vocoderSibilance(), static_cast<int>(std::round(0.8f * Constants::uiInternalScaling())));

    synth2->reset();
    QCOMPARE(controller.pitchBendRange(), 2);
    QCOMPARE(controller.vocoderSibilance(), static_cast<int>(std::round(0.25f * Constants::uiInternalScaling())));
}

void StringVoiceV4DialogModelTest::test_factoryPresets_shouldListAndApply()
{
    const auto synth = std::make_shared<StringVoiceV4Device>("Test V4");
    StringVoiceV4DialogModel controller { synth };

    const auto names = controller.presetNames();
    QCOMPARE(names.size(), static_cast<int>(StringVoiceV4Presets::presets().size()));
    QVERIFY(names.first().endsWith("Init"));

    controller.loadPreset(1); // Analog Strings
    QCOMPARE(controller.currentPresetIndex(), 1);
    QCOMPARE(synth->voiceBalance(), 0.0f);
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(string_voice_v4_dialog_model_test, noteahead::StringVoiceV4DialogModelTest)
