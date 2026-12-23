/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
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

// Formats 16-bit wide text on platforms where the C library only formats 32-bit wide text.
// Follows the Windows meaning of the text conversions. Numbers are formatted by the C library.

#include <Utility/compat.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace
{

class WideWriter
{
public:
	WideWriter(unichar* buffer, size_t count) : m_buffer(buffer), m_count(count), m_length(0), m_truncated(false) {}

	void put(unichar c)
	{
		if (m_length + 1 < m_count)
			m_buffer[m_length++] = c;
		else
			m_truncated = true;
	}

	void pad(int count)
	{
		for (; count > 0 && !m_truncated; --count)
			put(' ');
	}

	// Narrow characters are widened one by one, as the C locale on Windows does.
	static unichar widen(char c) { return (unsigned char)c; }
	static unichar widen(unichar c) { return c; }

	template<typename CharT>
	void putText(const CharT* text, size_t length, int width, bool leftAlign)
	{
		const int padding = width > 0 && (size_t)width > length ? width - (int)length : 0;
		if (!leftAlign)
			pad(padding);
		for (size_t i = 0; i < length && !m_truncated; ++i)
			put(widen(text[i]));
		if (leftAlign)
			pad(padding);
	}

	int finish()
	{
		if (m_count == 0)
			return -1;
		m_buffer[m_length] = 0;
		return m_truncated ? -1 : (int)m_length;
	}

private:
	unichar* m_buffer;
	size_t m_count;
	size_t m_length;
	bool m_truncated;
};

struct FormatSpec
{
	char flags[6];
	int width;
	int precision; // Negative when there is none.
	enum Size { SIZE_DEFAULT, SIZE_CHAR, SIZE_SHORT, SIZE_LONG, SIZE_LONG_LONG, SIZE_POINTER } size;

	bool leftAlign() const { return strchr(flags, '-') != nullptr; }
};

template<typename CharT>
size_t boundedLength(const CharT* text, int precision)
{
	size_t length = 0;
	while ((precision < 0 || length < (size_t)precision) && text[length])
		++length;
	return length;
}

template<typename CharT>
void formatText(WideWriter& writer, const FormatSpec& spec, const CharT* text)
{
	static const CharT nullText[] = { '(', 'n', 'u', 'l', 'l', ')', 0 };
	if (text == nullptr)
		text = nullText;
	writer.putText(text, boundedLength(text, spec.precision), spec.width, spec.leftAlign());
}

template<typename T>
bool formatNumber(WideWriter& writer, const FormatSpec& spec, const char* sizeText, char conversion, T value)
{
	char format[16];
	snprintf(format, sizeof(format), "%%%s*.*%s%c", spec.flags, sizeText, conversion);

	// Fits every integer, and every double of at most this many decimals.
	char text[1024];
	const int length = snprintf(text, sizeof(text), format, spec.width, spec.precision, value);
	if (length < 0 || (size_t)length >= sizeof(text))
		return false;
	writer.putText(text, length, 0, false);
	return true;
}

int readNumber(const unichar*& format)
{
	int value = 0;
	for (; *format >= '0' && *format <= '9'; ++format)
	{
		if (value < 100000)
			value = value * 10 + (*format - '0');
	}
	return value;
}

FormatSpec::Size readSize(const unichar*& format)
{
	switch (*format)
	{
	case 'h':
		++format;
		if (*format != 'h')
			return FormatSpec::SIZE_SHORT;
		++format;
		return FormatSpec::SIZE_CHAR;
	case 'l':
	case 'w':
		++format;
		if (*format != 'l')
			return FormatSpec::SIZE_LONG;
		++format;
		return FormatSpec::SIZE_LONG_LONG;
	case 'z':
		++format;
		return FormatSpec::SIZE_POINTER;
	case 'I':
		++format;
		if (format[0] == '6' && format[1] == '4')
		{
			format += 2;
			return FormatSpec::SIZE_LONG_LONG;
		}
		if (format[0] == '3' && format[1] == '2')
		{
			format += 2;
			return FormatSpec::SIZE_DEFAULT;
		}
		return FormatSpec::SIZE_POINTER;
	}
	return FormatSpec::SIZE_DEFAULT;
}

} // namespace

int vswprintf(unichar* buffer, size_t count, const unichar* format, va_list args)
{
	WideWriter writer(buffer, count);

	while (*format)
	{
		if (*format != '%')
		{
			writer.put(*format++);
			continue;
		}
		++format;

		FormatSpec spec;
		size_t flagCount = 0;
		for (; *format && *format < 128 && strchr("-+ #0", (char)*format); ++format)
		{
			spec.flags[flagCount] = 0;
			if (!strchr(spec.flags, (char)*format))
				spec.flags[flagCount++] = (char)*format;
		}
		spec.flags[flagCount] = 0;

		if (*format == '*')
		{
			++format;
			spec.width = va_arg(args, int);
			if (spec.width < 0)
			{
				spec.width = -spec.width;
				if (!spec.leftAlign())
				{
					spec.flags[flagCount++] = '-';
					spec.flags[flagCount] = 0;
				}
			}
		}
		else
		{
			spec.width = readNumber(format);
		}

		spec.precision = -1;
		if (*format == '.')
		{
			++format;
			if (*format == '*')
			{
				++format;
				spec.precision = va_arg(args, int);
			}
			else
			{
				spec.precision = readNumber(format);
			}
		}

		spec.size = readSize(format);

		const unichar conversion = *format;
		if (!conversion)
			break;
		++format;

		bool ok = true;
		switch (conversion)
		{
		case '%':
			writer.put('%');
			break;

		case 's':
		case 'S':
			if (spec.size == FormatSpec::SIZE_LONG || (conversion == 's' && spec.size == FormatSpec::SIZE_DEFAULT))
				formatText(writer, spec, va_arg(args, const unichar*));
			else
				formatText(writer, spec, va_arg(args, const char*));
			break;

		case 'c':
		case 'C':
		{
			const int value = va_arg(args, int);
			const bool wide = spec.size == FormatSpec::SIZE_LONG || (conversion == 'c' && spec.size == FormatSpec::SIZE_DEFAULT);
			const unichar c = wide ? (unichar)value : WideWriter::widen((char)value);
			writer.putText(&c, 1, spec.width, spec.leftAlign());
			break;
		}

		case 'd':
		case 'i':
		case 'u':
		case 'x':
		case 'X':
		case 'o':
			switch (spec.size)
			{
			case FormatSpec::SIZE_LONG:
				ok = formatNumber(writer, spec, "l", (char)conversion, va_arg(args, long));
				break;
			case FormatSpec::SIZE_LONG_LONG:
				ok = formatNumber(writer, spec, "ll", (char)conversion, va_arg(args, long long));
				break;
			case FormatSpec::SIZE_POINTER:
				ok = formatNumber(writer, spec, "z", (char)conversion, va_arg(args, size_t));
				break;
			case FormatSpec::SIZE_SHORT:
				ok = formatNumber(writer, spec, "h", (char)conversion, va_arg(args, int));
				break;
			case FormatSpec::SIZE_CHAR:
				ok = formatNumber(writer, spec, "hh", (char)conversion, va_arg(args, int));
				break;
			default:
				ok = formatNumber(writer, spec, "", (char)conversion, va_arg(args, int));
				break;
			}
			break;

		case 'e':
		case 'E':
		case 'f':
		case 'F':
		case 'g':
		case 'G':
			ok = formatNumber(writer, spec, "", (char)conversion, va_arg(args, double));
			break;

		case 'p':
			// Windows prints pointers as upper case digits that fill the pointer size.
			spec.precision = sizeof(void*) * 2;
			ok = formatNumber(writer, spec, "z", 'X', (size_t)va_arg(args, void*));
			break;

		default:
			// The argument size is unknown from here on. Never write through %n.
			ok = false;
			break;
		}

		if (!ok)
		{
			writer.finish();
			return -1;
		}
	}

	return writer.finish();
}

int swprintf(unichar* buffer, size_t count, const unichar* format, ...)
{
	va_list args;
	va_start(args, format);
	const int result = vswprintf(buffer, count, format, args);
	va_end(args);
	return result;
}

size_t wcsftime(unichar* buffer, size_t count, const unichar* format, const struct tm* time)
{
	char narrowFormat[128];
	const size_t formatLength = wcslen(format);
	if (count == 0 || formatLength >= sizeof(narrowFormat))
		return 0;
	for (size_t i = 0; i <= formatLength; ++i)
		narrowFormat[i] = (char)format[i];

	char text[256];
	const size_t length = strftime(text, sizeof(text), narrowFormat, time);
	if (length == 0 || length >= count)
		return 0;
	for (size_t i = 0; i <= length; ++i)
		buffer[i] = WideWriter::widen(text[i]);
	return length;
}
