/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// FILE: StrFile.h /////////////////////////////////////////////////////////////
// TheSuperHackers @refactor lucasduffey 21/12/2026 Reader for the text string file format (generals.str, map.str).
// It works on the whole file held in a std::string and uses only the standard library, so it has no
// fixed buffers, no File object and no engine types, and can be shared by every .str reader and tested
// on its own.
//
// Format: a label line; then lines up to END. A line that starts with " holds the text, which may run
// over several lines up to the closing quote. The rest of the line after the closing quote held a speech
// file name in the original tools; the game never used it, so it is skipped and not stored.
// Lines that start with // and empty lines between entries are skipped.
////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <string>
#include <vector>
#include <wctype.h>

struct StrFileEntry
{
	std::string label;
	std::string text;     ///< text between the quotes, escapes kept as written, at most MAX_TEXT characters
	bool hasText;         ///< a quoted text was found
	bool extraText;       ///< more than one quoted text was found; only the first is kept

	StrFileEntry() : hasText(false), extraText(false) {}
};

typedef std::vector<StrFileEntry> StrFileEntryVec;

class StrFileReader
{
public:

	enum
	{
		MAX_TEXT = 10*1024,     ///< longest text kept, as before; the rest of the line after a longer text is skipped
		MAX_LINE = 10*1024 - 1  ///< a longer line is split, as before
	};

	explicit StrFileReader( const std::string& data ) : m_data( data ), m_pos( 0 ) {}

	/// Appends every entry to entries. Returns false if the data ends inside an entry; that entry is
	/// still appended with what was read.
	bool read( StrFileEntryVec& entries )
	{
		std::string line;

		while ( nextLine( line ) )
		{
			if ( line.empty() || line.compare( 0, 2, "//" ) == 0 )
				continue;

			entries.push_back( StrFileEntry() );
			StrFileEntry& entry = entries.back();
			entry.label = line;

			for (;;)
			{
				if ( !nextLine( line ) )
					return false;

				if ( !line.empty() && line[0] == '"' )
				{
					std::string text;
					readQuoted( line, text );

					if ( entry.hasText )
					{
						entry.extraText = true;
					}
					else
					{
						entry.text.swap( text );
						entry.hasText = true;
					}
				}
				else if ( isEnd( line ) )
				{
					break;
				}
			}
		}

		return true;
	}

private:

	/// Next line, at most MAX_LINE characters, cut at a 0 byte, without leading and trailing white space.
	bool nextLine( std::string& line )
	{
		if ( m_pos >= m_data.size() )
			return false;

		size_t len = 0;
		while ( len < (size_t)MAX_LINE && m_pos + len < m_data.size() && m_data[m_pos + len] != '\n' )
			++len;

		line.assign( m_data, m_pos, len );
		m_pos += len;
		if ( len < (size_t)MAX_LINE && m_pos < m_data.size() )
			++m_pos; // the newline

		trim( line );
		return true;
	}

	static void trim( std::string& s )
	{
		const size_t nul = s.find( '\0' );
		if ( nul != std::string::npos )
			s.erase( nul );

		size_t first = 0;
		while ( first < s.size() && iswspace( s[first] ) )
			++first;

		size_t last = s.size();
		while ( last > first && iswspace( s[last - 1] ) )
			--last;

		s = s.substr( first, last - first );
	}

	static bool isEnd( const std::string& s )
	{
		// Same as stricmp( s, "END" ) == 0: only 'E' and 'e' give 'e' when 0x20 is set.
		return s.size() == 3 && ( s[0] | 0x20 ) == 'e' && ( s[1] | 0x20 ) == 'n' && ( s[2] | 0x20 ) == 'd';
	}

	static bool endsEntry( char ch )
	{
		// A byte of 0xFF has always ended a quoted entry (it compared equal to EOF as a signed char).
		return (unsigned char)ch == 0xFF;
	}

	/// Characters of a quoted entry: the rest of its first line, the newline that ended that line, then
	/// the data after it. Returns false at the end of the data.
	struct QuoteSource
	{
		QuoteSource( const std::string& first, const std::string& data, size_t& pos )
			: m_first( first ), m_index( 1 ), m_inFirst( true ), m_data( data ), m_pos( pos ) {}

		bool next( char& ch )
		{
			if ( m_inFirst )
			{
				if ( m_index < m_first.size() )
				{
					ch = m_first[m_index++];
					return true;
				}
				m_inFirst = false;
				ch = '\n';
				return true;
			}
			if ( m_pos >= m_data.size() )
				return false;
			ch = m_data[m_pos++];
			return true;
		}

		const std::string& m_first;
		size_t m_index; // skips the opening quote
		bool m_inFirst;
		const std::string& m_data;
		size_t& m_pos;
	};

	/// firstLine starts with the opening quote.
	void readQuoted( const std::string& firstLine, std::string& text )
	{
		QuoteSource src( firstLine, m_data, m_pos );
		bool slash = false;
		char ch;

		while ( text.size() < (size_t)MAX_TEXT )
		{
			if ( !src.next( ch ) || endsEntry( ch ) )
				return; // no closing quote

			if ( ch == '\n' )
			{
				slash = false;
				ch = ' ';
			}
			else if ( ch == '\\' )
			{
				slash = !slash;
			}
			else if ( ch == '"' && !slash )
			{
				break;
			}
			else
			{
				slash = false;
			}

			if ( iswspace( ch ) )
				ch = ' ';

			text += ch;
		}

		// Skip the rest of the line after the closing quote, or after the text was cut at MAX_TEXT. It held
		// the speech file name, which is not used. A byte of 0xFF stops here too, as it always has.
		while ( src.next( ch ) && ch != '\n' && !endsEntry( ch ) )
		{
		}
	}

	const std::string& m_data;
	size_t m_pos;
};
