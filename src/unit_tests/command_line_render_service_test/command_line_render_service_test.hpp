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

#ifndef COMMAND_LINE_RENDER_SERVICE_TEST_HPP
#define COMMAND_LINE_RENDER_SERVICE_TEST_HPP

#include <QObject>

namespace noteahead {

class CommandLineRenderServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void test_start_master_shouldRenderToOutputFile();
    void test_start_master_noOutput_shouldUseTheDialogsNameNextToTheProject();
    void test_start_master_wrongSuffix_shouldFailWithoutRendering();
    void test_start_stems_shouldRenderEveryInternalTrack();
    void test_start_missingProject_shouldFail();
    void test_start_corruptProject_shouldFail();
    void test_start_externalMidiOnly_shouldFailWithoutRendering();
    void test_cancel_duringRender_shouldFinishAsFailed();
    void test_cancel_whenIdle_shouldReturnFalse();
};

} // namespace noteahead

#endif // COMMAND_LINE_RENDER_SERVICE_TEST_HPP
