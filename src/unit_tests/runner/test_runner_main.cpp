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

#include "unit_tests/runner/test_runner.hpp"

#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace noteahead::unit_test_runner {

namespace {

std::map<std::string, SuiteFn> & suiteRegistry()
{
    static std::map<std::string, SuiteFn> registry {};
    return registry;
}

} // namespace

void registerSuite(std::string name, SuiteFn fn)
{
    suiteRegistry().emplace(std::move(name), std::move(fn));
}

} // namespace noteahead::unit_test_runner

int main(int argc, char ** argv)
{
    const auto & registry = noteahead::unit_test_runner::suiteRegistry();

    if (argc >= 2) {
        const std::string_view suiteName { argv[1] };
        if (suiteName == "--list") {
            for (const auto & [name, fn] : registry) {
                (void)fn;
                std::cout << name << '\n';
            }
            return EXIT_SUCCESS;
        }

        const auto it = registry.find(std::string { suiteName });
        if (it == registry.end()) {
            std::cerr << "Unknown test suite: " << suiteName << '\n';
            return EXIT_FAILURE;
        }

        std::vector<char *> forwarded { argv[0] };
        for (int i = 2; i < argc; ++i) {
            forwarded.push_back(argv[i]);
        }
        return it->second(static_cast<int>(forwarded.size()), forwarded.data());
    }

    int overallStatus { EXIT_SUCCESS };
    for (const auto & [name, fn] : registry) {
        if (const int status = fn(argc, argv); status != 0) {
            std::cerr << "Test suite failed: " << name << " (exit code " << status << ")\n";
            overallStatus = EXIT_FAILURE;
        }
    }
    return overallStatus;
}
