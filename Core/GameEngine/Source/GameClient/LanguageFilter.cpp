/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////


#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/LanguageFilter.h"
#include "Common/FileSystem.h"
#include "Common/file.h"



LanguageFilter *TheLanguageFilter = nullptr;

LanguageFilter::LanguageFilter()
{
}

LanguageFilter::~LanguageFilter() {
	m_wordList.clear();
}

void LanguageFilter::init() {
	m_wordList.clear();

	// read in the file already.
	File *file1 = TheFileSystem->openFile(BadWordFileName, File::READ | File::BINARY);
	if (file1 == nullptr) {
		return;
	}

	WideChar word[128];
	while (readWord(file1, word)) {
		Int wordLen = wcslen(word);
		if (wordLen == 0) {
			continue;
		}
		for (Int i = 0; i < wordLen; ++i) {
			word[i] = word[i] ^ LANGUAGE_XOR_KEY;
		}
		UnicodeString uniword(word);
		unHaxor(uniword);
		//DEBUG_LOG(("Just read %ls from the bad word file.  Entered as %ls", word, uniword.str()));
		m_wordList[uniword] = true;
	}

	file1->close();
	file1 = nullptr;
}

void LanguageFilter::reset() {
	init();
}

void LanguageFilter::update() {
}

WideChar ignoredChars[] = UNITEXT("-_*'\"");

void LanguageFilter::filterLine(UnicodeString &line)
{
	WideChar *buf = NEW WideChar[line.getLength()+1];
	wcscpy(buf, line.str());

	UnicodeString newLine(line);
	UnicodeString token;

	while (newLine.nextToken(&token, UNITEXT(" ;,.!?:=\\/><`~()&^%#\n\t"))) {
		WideChar *pos = wcsstr(buf, token.str());
		if (pos == nullptr) {
			DEBUG_CRASH(("Couldn't find the token in its own string."));
			continue;
		}

		Int len = token.getLength(); // need to get the length of the original word, not the unhaxor'd word.

		unHaxor(token);
		LangMapIter iter = m_wordList.find(token);
		if (iter != m_wordList.end()) {
			DEBUG_LOG(("Found word %ls in bad word list. Token was %ls", (*iter).first.str(), token.str()));
			for (Int i = 0; i < len; ++i) {
				*pos = UNITEXT('*');
				++pos;
			}
		}
	}

	line.set(buf);
	delete[] buf;
}

void LanguageFilter::unHaxor(UnicodeString &word) {
	Int len = word.getLength();
	UnicodeString newWord;
	for (Int i = 0; i < len; ++i) {
		WideChar c = word.getCharAt(i);
		if ((c == UNITEXT('p')) || (c == UNITEXT('P'))) {
			if (((i + 1) < len) && ((word.getCharAt(i+1) == UNITEXT('h')) || (word.getCharAt(i+1) == UNITEXT('H')))) {
				newWord.concat(UNITEXT('f'));
				++i; // skip the h
			} else {
				// not a problem at all.
				newWord.concat(c);
			}
		} else if (c == UNITEXT('1')) {
			newWord.concat(UNITEXT('l'));
		} else if (c == UNITEXT('3')) {
			newWord.concat(UNITEXT('e'));
		} else if (c == UNITEXT('4')) {
			newWord.concat(UNITEXT('a'));
		} else if (c == UNITEXT('5')) {
			newWord.concat(UNITEXT('s'));
		} else if (c == UNITEXT('6')) {
			newWord.concat(UNITEXT('b'));
		} else if (c == UNITEXT('7')) {
			newWord.concat(UNITEXT('t'));
		} else if (c == UNITEXT('0')) {
			newWord.concat(UNITEXT('o'));
		} else if (c == UNITEXT('@')) {
			newWord.concat(UNITEXT('a'));
		} else if (c == UNITEXT('$')) {
			newWord.concat(UNITEXT('s'));
		} else if (c == UNITEXT('+')) {
			newWord.concat(UNITEXT('t'));
		} else if (wcsrchr(ignoredChars, c) == nullptr) {
			newWord.concat(c);
		}
	}
	word.set(newWord);
}

// returning true means that there are more words in the file.
Bool LanguageFilter::readWord(File *file1, WideChar *buf) {
	Int index = 0;
	Bool retval = TRUE;
	Int val = 0;

	WideChar c;

	val = file1->read(&c, sizeof(WideChar));
	if ((val == -1) || (val == 0)) {
		buf[index] = 0;
		return FALSE;
	}
	buf[index] = c;

	while (buf[index] != UNITEXT(' ')) {
		++index;
		val = file1->read(&c, sizeof(WideChar));
		if ((val == -1) || (val == 0)) {
			c = WEOF;
		}

		if ((c == WEOF) || (c == UNITEXT(' '))) {
			buf[index] = 0;
			if (c == WEOF) {
				retval = FALSE;
			}
			break;
		}
		buf[index] = c;
	}
	return retval;
}

LanguageFilter * createLanguageFilter()
{
	return NEW LanguageFilter;
}
