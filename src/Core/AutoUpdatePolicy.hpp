#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>

static const int kAutoUpdateDayValues[] = { 0, 1, 2, 5, 7 };
static const size_t kAutoUpdateDayValueCount =
	sizeof(kAutoUpdateDayValues) / sizeof(kAutoUpdateDayValues[0]);

static const uint32_t kAutoUpdateBootThreshold = 12;
static const int64_t kAutoUpdateMinRtcTime = 1262304000;  /* 2010-01-01 */
static const int64_t kAutoUpdateMaxRtcTime = 4102444800;  /* 2100-01-01 */

struct AutoUpdateState
{
	int64_t lastAttemptTime{};
	uint32_t loadsSinceAttempt{};
};

inline bool AutoUpdate_IsIntervalValid(int days)
{
	for (size_t i = 0; i < kAutoUpdateDayValueCount; i++)
	{
		if (days == kAutoUpdateDayValues[i])
			return true;
	}

	return false;
}

inline int AutoUpdate_NormalizeInterval(int days)
{
	return AutoUpdate_IsIntervalValid(days) ? days : 0;
}

inline int AutoUpdate_IndexForDays(int days)
{
	for (size_t i = 0; i < kAutoUpdateDayValueCount; i++)
	{
		if (kAutoUpdateDayValues[i] == days)
			return static_cast<int>(i);
	}

	return 0;
}

inline bool AutoUpdate_IsRtcPlausible(int64_t seconds)
{
	return (seconds >= kAutoUpdateMinRtcTime) && (seconds <= kAutoUpdateMaxRtcTime);
}

inline bool AutoUpdate_IsDue(bool rtcValid, int64_t now, int days,
	const AutoUpdateState& state)
{
	if (days <= 0)
		return false;

	if (!rtcValid)
		return state.loadsSinceAttempt >= kAutoUpdateBootThreshold;

	if (state.lastAttemptTime <= 0)
		return true;

	if (now < state.lastAttemptTime)
		return false;

	const int64_t interval = static_cast<int64_t>(days) * 24 * 60 * 60;
	return (now - state.lastAttemptTime) >= interval;
}

inline size_t AutoUpdate_TrimLeft(const std::string& text, size_t begin, size_t end)
{
	while ((begin < end) && ((text[begin] == ' ') || (text[begin] == '\t')))
		begin++;

	return begin;
}

inline size_t AutoUpdate_TrimRight(const std::string& text, size_t begin, size_t end)
{
	while ((end > begin) &&
		((text[end - 1] == ' ') || (text[end - 1] == '\t') || (text[end - 1] == '\r')))
	{
		end--;
	}

	return end;
}

inline bool AutoUpdate_ParseUInt64(const std::string& text, size_t begin, size_t end,
	uint64_t& value)
{
	begin = AutoUpdate_TrimLeft(text, begin, end);
	end = AutoUpdate_TrimRight(text, begin, end);

	if (begin == end)
		return false;

	value = 0;

	for (size_t i = begin; i < end; i++)
	{
		if ((text[i] < '0') || (text[i] > '9'))
			return false;

		const uint64_t digit = static_cast<uint64_t>(text[i] - '0');

		if (value > ((0xFFFFFFFFFFFFFFFFULL - digit) / 10))
			return false;

		value = (value * 10) + digit;
	}

	return true;
}

inline bool AutoUpdate_ParseState(const std::string& text, AutoUpdateState& state)
{
	state = AutoUpdateState{};
	bool inSection = false;

	size_t cursor = 0;

	while (cursor < text.size())
	{
		size_t lineEnd = cursor;
		while ((lineEnd < text.size()) && (text[lineEnd] != '\n'))
			lineEnd++;

		size_t lineBegin = AutoUpdate_TrimLeft(text, cursor, lineEnd);
		const size_t lineLength = AutoUpdate_TrimRight(text, lineBegin, lineEnd) - lineBegin;

		cursor = lineEnd + 1;

		if (lineLength == 0)
			continue;

		if ((text[lineBegin] == '#') || (text[lineBegin] == ';'))
			continue;

		if ((lineLength >= 2) && (text[lineBegin] == '[') &&
			(text[lineBegin + lineLength - 1] == ']'))
		{
			const std::string name = text.substr(lineBegin + 1, lineLength - 2);
			inSection = (name == "AutoUpdate");
			continue;
		}

		if (!inSection)
			continue;

		size_t separator = lineBegin;
		while ((separator < (lineBegin + lineLength)) && (text[separator] != '='))
			separator++;

		if (separator == (lineBegin + lineLength))
			continue;

		size_t keyEnd = AutoUpdate_TrimRight(text, lineBegin, separator);
		const std::string key = text.substr(lineBegin, keyEnd - lineBegin);
		uint64_t value = 0;

		if (!AutoUpdate_ParseUInt64(text, separator + 1, lineBegin + lineLength, value))
			return false;

		if (key == "LastAttemptTime")
		{
			if (value > 0x7FFFFFFFFFFFFFFFULL)
				return false;

			state.lastAttemptTime = static_cast<int64_t>(value);
		}
		else if (key == "LoadsSinceAttempt")
		{
			state.loadsSinceAttempt = (value > 0xFFFFFFFFUL)
				? 0xFFFFFFFFUL : static_cast<uint32_t>(value);
		}
	}

	return true;
}

inline void AutoUpdate_AppendUInt64(std::string& out, uint64_t value)
{
	char digits[32];
	size_t count = 0;

	do
	{
		digits[count++] = static_cast<char>('0' + (value % 10));
		value /= 10;
	} while (value != 0);

	while (count > 0)
		out += digits[--count];
}

inline void AutoUpdate_SerializeState(const AutoUpdateState& state, std::string& out)
{
	out.clear();
	out += "[AutoUpdate]\n";
	out += "LastAttemptTime=";
	AutoUpdate_AppendUInt64(out, static_cast<uint64_t>(state.lastAttemptTime));
	out += "\nLoadsSinceAttempt=";
	AutoUpdate_AppendUInt64(out, state.loadsSinceAttempt);
	out += "\n";
}
