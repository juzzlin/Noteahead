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


#ifndef GALLERY_SEARCH_TEST_HPP
#define GALLERY_SEARCH_TEST_HPP

#include <QObject>

namespace noteahead {

class GallerySearchTest : public QObject
{
    Q_OBJECT

private slots:
    void test_match_emptyFilter_shouldFindTheEntry();
    void test_match_name_shouldFindTheEntryWithoutAKeyword();
    void test_match_category_shouldFindTheEntryWithoutAKeyword();
    void test_match_keyword_shouldReportTheKeyword();
    void test_match_partOfAWord_shouldFindTheEntry();
    void test_match_everyWord_shouldBeFound();
    void test_match_wordsInNameAndKeyword_shouldReportTheKeyword();
    void test_match_caseAndPunctuation_shouldNotCount();
    void test_match_spacesInsideAKeyword_shouldNotCount();
    void test_match_punctuationOnlyWord_shouldBeIgnored();
    void test_match_plus_shouldFindBothInAnyOrder();
    void test_match_plus_shouldNotJoinTheWords();
    void test_match_plusAndMinus_shouldExclude();
    void test_match_minus_shouldLeaveOutTheEntry();
    void test_match_minus_shouldNotCountTowardsTheKeyword();
    void test_match_quotes_shouldFindTheWordsTogether();
    void test_match_unclosedQuote_shouldBeAPhraseOfTheRest();
    void test_match_or_shouldFindEither();
    void test_match_or_shouldBindTighterThanTheWordsAround();
    void test_match_or_inNameAndKeyword_shouldReportNoKeyword();
    void test_match_onlyOperators_shouldFindTheEntry();
    void test_parse_shouldReadEveryOperator();
    void test_parse_plusInsideQuotes_shouldStayInThePhrase();
    void test_parse_danglingOr_shouldJoinNothing();
    void test_parse_orWithExclusion_shouldKeepTheExclusionApart();
    void test_normalized_shouldKeepLowercaseLettersAndDigits();
};

} // namespace noteahead

#endif // GALLERY_SEARCH_TEST_HPP
