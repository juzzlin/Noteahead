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

#ifndef NOTEAHEAD_UNIT_TEST_RUNNER_HPP
#define NOTEAHEAD_UNIT_TEST_RUNNER_HPP

#include <QTest>

#ifdef NOTEAHEAD_GROUPED_TESTS

#include <QCoreApplication>
#ifdef QT_GUI_LIB
#include <QGuiApplication>
#endif

#include <functional>
#include <string>
#include <utility>

namespace noteahead::unit_test_runner {

using SuiteFn = std::function<int(int, char **)>;

void registerSuite(std::string name, SuiteFn fn);

template<typename TestClass>
int runGuiless(int argc, char ** argv, const char * sourceFile)
{
    QCoreApplication app { argc, argv };
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TestClass tc;
    QTest::setMainSourcePath(sourceFile);
    return QTest::qExec(&tc, argc, argv);
}

#ifdef QT_GUI_LIB
template<typename TestClass>
int runGui(int argc, char ** argv, const char * sourceFile)
{
    QGuiApplication app { argc, argv };
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TestClass tc;
    QTest::setMainSourcePath(sourceFile);
    return QTest::qExec(&tc, argc, argv);
}
#endif

template<typename TestClass>
int runAppless(int argc, char ** argv, const char * sourceFile)
{
    TestClass tc;
    QTest::setMainSourcePath(sourceFile);
    return QTest::qExec(&tc, argc, argv);
}

struct AutoRegister
{
    AutoRegister(const char * name, SuiteFn fn)
    {
        registerSuite(name, std::move(fn));
    }
};

} // namespace noteahead::unit_test_runner

#define NOTEAHEAD_GUILESS_TEST_MAIN(SuiteName, TestClass)                                                \
    namespace {                                                                                          \
    const ::noteahead::unit_test_runner::AutoRegister _noteaheadAutoRegister_##SuiteName {               \
        #SuiteName,                                                                                      \
        [](int suiteArgc, char ** suiteArgv) -> int {                                                    \
            return ::noteahead::unit_test_runner::runGuiless<TestClass>(suiteArgc, suiteArgv, __FILE__); \
        }                                                                                                \
    };                                                                                                   \
    }

#define NOTEAHEAD_GUI_TEST_MAIN(SuiteName, TestClass)                                                \
    namespace {                                                                                      \
    const ::noteahead::unit_test_runner::AutoRegister _noteaheadAutoRegister_##SuiteName {           \
        #SuiteName,                                                                                  \
        [](int suiteArgc, char ** suiteArgv) -> int {                                                \
            return ::noteahead::unit_test_runner::runGui<TestClass>(suiteArgc, suiteArgv, __FILE__); \
        }                                                                                            \
    };                                                                                               \
    }

#define NOTEAHEAD_APPLESS_TEST_MAIN(SuiteName, TestClass)                                                \
    namespace {                                                                                          \
    const ::noteahead::unit_test_runner::AutoRegister _noteaheadAutoRegister_##SuiteName {               \
        #SuiteName,                                                                                      \
        [](int suiteArgc, char ** suiteArgv) -> int {                                                    \
            return ::noteahead::unit_test_runner::runAppless<TestClass>(suiteArgc, suiteArgv, __FILE__); \
        }                                                                                                \
    };                                                                                                   \
    }

#else

#define NOTEAHEAD_GUILESS_TEST_MAIN(SuiteName, TestClass) QTEST_GUILESS_MAIN(TestClass)
#define NOTEAHEAD_GUI_TEST_MAIN(SuiteName, TestClass) QTEST_MAIN(TestClass)
#define NOTEAHEAD_APPLESS_TEST_MAIN(SuiteName, TestClass) QTEST_APPLESS_MAIN(TestClass)

#endif

#endif // NOTEAHEAD_UNIT_TEST_RUNNER_HPP
