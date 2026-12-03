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


#include "gallery_search_test.hpp"

#include "../../application/service/gallery_search.hpp"
#include "unit_tests/runner/test_runner.hpp"

namespace noteahead {

namespace {

GallerySearch::Entry compressor()
{
    return { "Compressor 2A", "Dynamics", { "LA-2A", "opto", "leveling", "side chain" } };
}

} // namespace

void GallerySearchTest::test_match_emptyFilter_shouldFindTheEntry()
{
    QVERIFY(GallerySearch::match(compressor(), "").has_value());
    QVERIFY(GallerySearch::match(compressor(), "   ").has_value());
}

void GallerySearchTest::test_match_name_shouldFindTheEntryWithoutAKeyword()
{
    const auto match = GallerySearch::match(compressor(), "compressor");
    QVERIFY(match.has_value());
    QVERIFY(!match->keyword.has_value());
}

void GallerySearchTest::test_match_category_shouldFindTheEntryWithoutAKeyword()
{
    const auto match = GallerySearch::match(compressor(), "dynamics");
    QVERIFY(match.has_value());
    QVERIFY(!match->keyword.has_value());
}

void GallerySearchTest::test_match_keyword_shouldReportTheKeyword()
{
    const auto match = GallerySearch::match(compressor(), "opto");
    QVERIFY(match.has_value());
    QCOMPARE(match->keyword, QString { "opto" });
}

void GallerySearchTest::test_match_partOfAWord_shouldFindTheEntry()
{
    QVERIFY(GallerySearch::match(compressor(), "comp").has_value());
    QCOMPARE(GallerySearch::match(compressor(), "level")->keyword, QString { "leveling" });
}

void GallerySearchTest::test_match_everyWord_shouldBeFound()
{
    QVERIFY(GallerySearch::match(compressor(), "compressor opto").has_value());
    QVERIFY(!GallerySearch::match(compressor(), "compressor reverb").has_value());
    QVERIFY(!GallerySearch::match(compressor(), "reverb").has_value());
}

void GallerySearchTest::test_match_wordsInNameAndKeyword_shouldReportTheKeyword()
{
    const auto match = GallerySearch::match(compressor(), "2a opto");
    QVERIFY(match.has_value());
    QCOMPARE(match->keyword, QString { "opto" });
}

void GallerySearchTest::test_match_caseAndPunctuation_shouldNotCount()
{
    QCOMPARE(GallerySearch::match(compressor(), "la2a")->keyword, QString { "LA-2A" });
    QVERIFY(GallerySearch::match(compressor(), "OPTO").has_value());
    QVERIFY(GallerySearch::match({ "EQ 8-Band Parametric", "EQ & Filter", {} }, "8band").has_value());
}

void GallerySearchTest::test_match_spacesInsideAKeyword_shouldNotCount()
{
    QCOMPARE(GallerySearch::match(compressor(), "sidechain")->keyword, QString { "side chain" });
    QCOMPARE(GallerySearch::match(compressor(), "side chain")->keyword, QString { "side chain" });
}

void GallerySearchTest::test_match_punctuationOnlyWord_shouldBeIgnored()
{
    QVERIFY(GallerySearch::match(compressor(), "compressor &").has_value());
}

void GallerySearchTest::test_match_plus_shouldFindBothInAnyOrder()
{
    QCOMPARE(GallerySearch::match(compressor(), "compressor+opto")->keyword, QString { "opto" });
    QVERIFY(GallerySearch::match(compressor(), "opto+compressor").has_value());
    QVERIFY(GallerySearch::match(compressor(), "dynamics+la2a+leveling").has_value());
    QVERIFY(!GallerySearch::match(compressor(), "compressor+reverb").has_value());
}

void GallerySearchTest::test_match_plus_shouldNotJoinTheWords()
{
    // As one word, "optocompressor" would be found nowhere
    QVERIFY(GallerySearch::match(compressor(), "opto+compressor").has_value());
    QVERIFY(GallerySearch::match(compressor(), "+opto").has_value());
    QVERIFY(GallerySearch::match(compressor(), "opto+").has_value());
}

void GallerySearchTest::test_match_plusAndMinus_shouldExclude()
{
    QVERIFY(!GallerySearch::match(compressor(), "compressor+-opto").has_value());
    QVERIFY(GallerySearch::match(compressor(), "compressor+-reverb").has_value());
}

void GallerySearchTest::test_match_minus_shouldLeaveOutTheEntry()
{
    QVERIFY(!GallerySearch::match(compressor(), "compressor -opto").has_value());
    QVERIFY(!GallerySearch::match(compressor(), "-2a").has_value());
    QVERIFY(GallerySearch::match(compressor(), "compressor -reverb").has_value());
    QVERIFY(GallerySearch::match(compressor(), "-reverb").has_value());
}

void GallerySearchTest::test_match_minus_shouldNotCountTowardsTheKeyword()
{
    const auto match = GallerySearch::match(compressor(), "compressor -reverb");
    QVERIFY(match.has_value());
    QVERIFY(!match->keyword.has_value());
}

void GallerySearchTest::test_match_quotes_shouldFindTheWordsTogether()
{
    const GallerySearch::Entry analogBus { "Analog Bus", "Distortion", { "mix bus", "tape" } };

    QCOMPARE(GallerySearch::match(analogBus, "\"mix bus\"")->keyword, QString { "mix bus" });
    // Unquoted, the words may be in different places
    QVERIFY(GallerySearch::match(analogBus, "tape bus").has_value());
    QVERIFY(!GallerySearch::match(analogBus, "\"tape bus\"").has_value());
    QVERIFY(!GallerySearch::match(analogBus, "-\"mix bus\"").has_value());
}

void GallerySearchTest::test_match_unclosedQuote_shouldBeAPhraseOfTheRest()
{
    QCOMPARE(GallerySearch::match(compressor(), "\"side ch")->keyword, QString { "side chain" });
}

void GallerySearchTest::test_match_or_shouldFindEither()
{
    QVERIFY(GallerySearch::match(compressor(), "reverb OR compressor").has_value());
    QVERIFY(GallerySearch::match(compressor(), "reverb | compressor").has_value());
    QVERIFY(GallerySearch::match(compressor(), "reverb|compressor").has_value());
    QVERIFY(!GallerySearch::match(compressor(), "reverb OR delay").has_value());
}

void GallerySearchTest::test_match_or_shouldBindTighterThanTheWordsAround()
{
    // dynamics AND (reverb OR opto)
    QVERIFY(GallerySearch::match(compressor(), "dynamics reverb OR opto").has_value());
    // delay AND (reverb OR opto)
    QVERIFY(!GallerySearch::match(compressor(), "delay reverb OR opto").has_value());
}

void GallerySearchTest::test_match_or_inNameAndKeyword_shouldReportNoKeyword()
{
    const auto match = GallerySearch::match(compressor(), "opto OR compressor");
    QVERIFY(match.has_value());
    QVERIFY(!match->keyword.has_value());
}

void GallerySearchTest::test_match_onlyOperators_shouldFindTheEntry()
{
    QVERIFY(GallerySearch::match(compressor(), "+").has_value());
    QVERIFY(GallerySearch::match(compressor(), "+ - +").has_value());
    QVERIFY(GallerySearch::match(compressor(), "- OR |").has_value());
    QVERIFY(GallerySearch::match(compressor(), "\"").has_value());
}

void GallerySearchTest::test_parse_shouldReadEveryOperator()
{
    const auto groups = GallerySearch::parse("comp+EQ -tape \"Mix Bus\" a OR b");

    QCOMPARE(groups.size(), size_t { 5 });
    QCOMPARE(groups.at(0), (GallerySearch::Alternatives { { "comp", false } }));
    QCOMPARE(groups.at(1), (GallerySearch::Alternatives { { "eq", false } }));
    QCOMPARE(groups.at(2), (GallerySearch::Alternatives { { "tape", true } }));
    QCOMPARE(groups.at(3), (GallerySearch::Alternatives { { "mixbus", false } }));
    QCOMPARE(groups.at(4), (GallerySearch::Alternatives { { "a", false }, { "b", false } }));
}

void GallerySearchTest::test_parse_plusInsideQuotes_shouldStayInThePhrase()
{
    const auto groups = GallerySearch::parse("\"a+b\"");
    QCOMPARE(groups.size(), size_t { 1 });
    QCOMPARE(groups.at(0), (GallerySearch::Alternatives { { "ab", false } }));
}

void GallerySearchTest::test_parse_danglingOr_shouldJoinNothing()
{
    QCOMPARE(GallerySearch::parse("OR a").size(), size_t { 1 });
    QCOMPARE(GallerySearch::parse("a OR").size(), size_t { 1 });
    QCOMPARE(GallerySearch::parse("a OR OR b").size(), size_t { 1 });
    // Lowercase "or" is a word to search for
    QCOMPARE(GallerySearch::parse("a or b").size(), size_t { 3 });
}

void GallerySearchTest::test_parse_orWithExclusion_shouldKeepTheExclusionApart()
{
    QCOMPARE(GallerySearch::parse("a OR -b").size(), size_t { 2 });
    QCOMPARE(GallerySearch::parse("-a OR b").size(), size_t { 2 });
}

void GallerySearchTest::test_normalized_shouldKeepLowercaseLettersAndDigits()
{
    QCOMPARE(GallerySearch::normalized("EQ & Filter"), QString { "eqfilter" });
    QCOMPARE(GallerySearch::normalized("LA-2A"), QString { "la2a" });
    QCOMPARE(GallerySearch::normalized("Säätö"), QString { "säätö" });
}

} // namespace noteahead

NOTEAHEAD_GUILESS_TEST_MAIN(gallery_search_test, noteahead::GallerySearchTest)
