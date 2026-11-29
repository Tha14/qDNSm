#include "Config.hpp"
#include "AutoUpdatePolicy.hpp"
#include "NetUpdate.hpp"
#include "Version.hpp"
#include "Utils/FileSystem.hpp"
#include "Utils/Std.hpp"
#include "LanguageCodec.hpp"
#include <vsh/stdc.hpp>
#include <vsh/allocator.hpp>

Config g_Config;

static const char* CONFIG_FILE_NAME = "qDNSm.ini";

static const char* SECTION_SETTINGS = "Settings";
static const char* SECTION_DNS_SERVER_PREFIX = "DNSServer";

static const char* KEY_SECONDARY_DNS = "SecondaryDNS";
static const char* KEY_SHOW_NOTIFICATION = "ShowNotification";
static const char* KEY_AUTO_RECONNECT = "AutoReconnect";
static const char* KEY_SHOW_SUPPORTED_GAMES = "ShowSupportedGames";
static const char* KEY_AUTO_UPDATE_DAYS = "AutoUpdateDays";
static const char* KEY_LANGUAGE = "Language";
static const char* KEY_MANAGED_FORMAT = "ManagedFormat";
static const char* KEY_ONLINE_VERSION = "OnlineVersion";
static const char* KEY_ONLINE_URL = "OnlineUrl";
static const char* KEY_NAME = "Name";
static const char* KEY_PRIMARY = "Primary";
static const char* KEY_MANAGED = "Managed";

static const size_t MAX_CONFIG_SIZE = 64 * 1024;
static const size_t MAX_DNS_ENTRIES = 256;

static const char* DEFAULT_SECONDARY_DNS = "8.8.8.8";
static const bool DEFAULT_SHOW_NOTIFICATION = true;
static const bool DEFAULT_AUTO_RECONNECT = true;
static const bool DEFAULT_SHOW_SUPPORTED_GAMES = true;
static const int DEFAULT_AUTO_UPDATE_DAYS = 0;
static const char* DEFAULT_LANGUAGE = "auto";
static const char* DEFAULT_ONLINE_URL = QDNSM_UPDATE_URL;

struct DefaultDnsServer
{
	const char* name;
	const char* primary;
};

#include "DefaultDnsServers.generated.hpp"

static const size_t DEFAULT_DNS_SERVER_COUNT = sizeof(DEFAULT_DNS_SERVERS) / sizeof(DEFAULT_DNS_SERVERS[0]);

static void TrimRange(char*& text, size_t& length)
{
	size_t start = 0;
	size_t end = length;

	while ((start < end) && ((text[start] == ' ') || (text[start] == '\t')))
		start++;

	while ((end > start) && ((text[end - 1] == ' ') || (text[end - 1] == '\t')))
		end--;

	text += start;
	length = end - start;
}

static bool RangeEquals(const char* text, size_t length, const char* value)
{
	size_t valueLength = vsh::strlen(value);
	if (length != valueLength)
		return false;

	for (size_t i = 0; i < length; i++)
	{
		if (text[i] != value[i])
			return false;
	}

	return true;
}

static bool RangeStartsWith(const char* text, size_t length, const char* value)
{
	size_t valueLength = vsh::strlen(value);
	if (length < valueLength)
		return false;

	for (size_t i = 0; i < valueLength; i++)
	{
		if (text[i] != value[i])
			return false;
	}

	return true;
}

static void RangeToString(std::string& out, const char* text, size_t length)
{
	out.clear();
	for (size_t i = 0; i < length; i++)
		out += text[i];
}

static void RangeToWString(std::wstring& out, const char* text, size_t length)
{
	out.clear();
	for (size_t i = 0; i < length; i++)
		out += static_cast<wchar_t>(static_cast<unsigned char>(text[i]));
}

std::string WideToAscii(const std::wstring& text)
{
	std::string out;
	for (size_t i = 0; i < text.size(); i++)
	{
		wchar_t character = text[i];
		if ((character < 0x20) || (character > 0x7E))
			continue;

		out += static_cast<char>(character);
	}

	return out;
}

void AsciiToWide(std::wstring& out, const std::string& text)
{
	out.clear();
	for (size_t i = 0; i < text.size(); i++)
		out += static_cast<wchar_t>(static_cast<unsigned char>(text[i]));
}

bool IsValidIpv4(const std::string& ip)
{
	if (ip.empty() || (ip.size() > 15))
		return false;

	size_t octetCount = 0;
	size_t digits = 0;
	int value = 0;

	for (size_t i = 0; i < ip.size(); i++)
	{
		char character = ip[i];

		if (character == '.')
		{
			if (digits == 0)
				return false;

			octetCount++;
			if (octetCount > 3)
				return false;

			digits = 0;
			value = 0;
			continue;
		}

		if ((character < '0') || (character > '9'))
			return false;

		digits++;
		if (digits > 3)
			return false;

		value = (value * 10) + (character - '0');
		if (value > 255)
			return false;
	}

	return (octetCount == 3) && (digits > 0);
}

static bool RangeToInt(int& out, const char* text, size_t length)
{
	if (length == 0)
		return false;

	int value = 0;

	for (size_t i = 0; i < length; i++)
	{
		if ((text[i] < '0') || (text[i] > '9') || (value > 100000))
			return false;

		value = (value * 10) + (text[i] - '0');
	}

	out = value;
	return true;
}

static bool RangeToBool(const char* text, size_t length)
{
	if (length == 0)
		return false;

	if ((length == 1) && (text[0] == '1'))
		return true;

	if (RangeEquals(text, length, "true") || RangeEquals(text, length, "yes") || RangeEquals(text, length, "on"))
		return true;

	return false;
}

struct ConfigParseFlags
{
	bool autoReconnectPresent;
	bool autoUpdateDaysPresent;
	bool managedFormatPresent;
};

static bool IsDefaultEntry(const DnsServerEntry& entry)
{
	const std::string name = WideToAscii(entry.name);

	for (size_t i = 0; i < DEFAULT_DNS_SERVER_COUNT; i++)
	{
		if ((name == DEFAULT_DNS_SERVERS[i].name) &&
			(entry.primary == DEFAULT_DNS_SERVERS[i].primary))
		{
			return true;
		}
	}

	return false;
}

static void MigrateManagedEntries(Config& config)
{
	for (size_t i = 0; i < config.m_DnsServers.size(); i++)
		config.m_DnsServers[i].managed = IsDefaultEntry(config.m_DnsServers[i]);

	config.m_Settings.managedFormat = true;
}

static ConfigParseFlags ParseConfig(Config& config, char* data, size_t size)
{
	enum
	{
		SectionNone,
		SectionSettings,
		SectionDnsServer,
	};

	config.m_DnsServers.clear();

	config.m_Settings.secondaryDns = DEFAULT_SECONDARY_DNS;
	config.m_Settings.showNotification = DEFAULT_SHOW_NOTIFICATION;
	config.m_Settings.autoReconnect = DEFAULT_AUTO_RECONNECT;
	config.m_Settings.showSupportedGames = DEFAULT_SHOW_SUPPORTED_GAMES;
	config.m_Settings.autoUpdateDays = DEFAULT_AUTO_UPDATE_DAYS;
	config.m_Settings.language = DEFAULT_LANGUAGE;
	config.m_Settings.managedFormat = false;
	config.m_Settings.onlineVersion.clear();
	config.m_Settings.onlineUrl = DEFAULT_ONLINE_URL;

	ConfigParseFlags flags{};

	int currentSection = SectionNone;
	DnsServerEntry pendingEntry{};
	bool pendingHasName = false;
	bool pendingHasPrimary = false;

	auto commitPending = [&]()
	{
		if (pendingHasName && pendingHasPrimary &&
			!pendingEntry.name.empty() && !pendingEntry.primary.empty() &&
			IsValidIpv4(pendingEntry.primary))
		{
			if (config.m_DnsServers.size() < MAX_DNS_ENTRIES)
				config.m_DnsServers.push_back(pendingEntry);
		}

		pendingEntry = DnsServerEntry{};
		pendingHasName = false;
		pendingHasPrimary = false;
	};

	if ((data == nullptr) || (size == 0))
		return flags;

	char* cursor = data;
	char* limit = data + size;

	while (cursor < limit)
	{
		char* lineEnd = cursor;
		while ((lineEnd < limit) && (*lineEnd != '\n'))
			lineEnd++;

		char* line = cursor;
		size_t lineLength = static_cast<size_t>(lineEnd - cursor);

		if ((lineLength > 0) && (line[lineLength - 1] == '\r'))
			lineLength--;

		cursor = lineEnd + 1;

		TrimRange(line, lineLength);
		if (lineLength == 0)
			continue;

		if ((line[0] == '#') || (line[0] == ';'))
			continue;

		if ((lineLength >= 2) && (line[0] == '[') && (line[lineLength - 1] == ']'))
		{
			char* sectionName = line + 1;
			size_t sectionLength = lineLength - 2;

			commitPending();

			if (RangeEquals(sectionName, sectionLength, SECTION_SETTINGS))
				currentSection = SectionSettings;
			else if (RangeStartsWith(sectionName, sectionLength, SECTION_DNS_SERVER_PREFIX))
				currentSection = SectionDnsServer;
			else
				currentSection = SectionNone;

			continue;
		}

		size_t separatorIndex = lineLength;
		for (size_t i = 0; i < lineLength; i++)
		{
			if (line[i] == '=')
			{
				separatorIndex = i;
				break;
			}
		}

		if (separatorIndex == lineLength)
			continue;

		char* key = line;
		size_t keyLength = separatorIndex;

		char* value = line + separatorIndex + 1;
		size_t valueLength = lineLength - separatorIndex - 1;

		TrimRange(key, keyLength);
		TrimRange(value, valueLength);

		if (keyLength == 0)
			continue;

		if (currentSection == SectionSettings)
		{
			if (RangeEquals(key, keyLength, KEY_SECONDARY_DNS))
				RangeToString(config.m_Settings.secondaryDns, value, valueLength);
			else if (RangeEquals(key, keyLength, KEY_SHOW_NOTIFICATION))
				config.m_Settings.showNotification = RangeToBool(value, valueLength);
			else if (RangeEquals(key, keyLength, KEY_AUTO_RECONNECT))
			{
				config.m_Settings.autoReconnect = RangeToBool(value, valueLength);
				flags.autoReconnectPresent = true;
			}
			else if (RangeEquals(key, keyLength, KEY_SHOW_SUPPORTED_GAMES))
				config.m_Settings.showSupportedGames = RangeToBool(value, valueLength);
			else if (RangeEquals(key, keyLength, KEY_AUTO_UPDATE_DAYS))
			{
				int days = DEFAULT_AUTO_UPDATE_DAYS;

				if (RangeToInt(days, value, valueLength) &&
					AutoUpdate_IsIntervalValid(days))
				{
					config.m_Settings.autoUpdateDays = days;
				}
				else
				{
					config.m_Settings.autoUpdateDays = DEFAULT_AUTO_UPDATE_DAYS;
				}

				flags.autoUpdateDaysPresent = true;
			}
			else if (RangeEquals(key, keyLength, KEY_LANGUAGE))
			{
				RangeToString(config.m_Settings.language, value, valueLength);

				if (!Language_IsValidCode(config.m_Settings.language))
					config.m_Settings.language = DEFAULT_LANGUAGE;
			}
			else if (RangeEquals(key, keyLength, KEY_MANAGED_FORMAT))
			{
				config.m_Settings.managedFormat = RangeToBool(value, valueLength);
				if (config.m_Settings.managedFormat)
					flags.managedFormatPresent = true;
			}
			else if (RangeEquals(key, keyLength, KEY_ONLINE_VERSION))
				RangeToString(config.m_Settings.onlineVersion, value, valueLength);
			else if ((valueLength > 0) && RangeEquals(key, keyLength, KEY_ONLINE_URL))
				RangeToString(config.m_Settings.onlineUrl, value, valueLength);
		}
		else if (currentSection == SectionDnsServer)
		{
			if (RangeEquals(key, keyLength, KEY_NAME))
			{
				RangeToWString(pendingEntry.name, value, valueLength);
				pendingHasName = true;
			}
			else if (RangeEquals(key, keyLength, KEY_PRIMARY))
			{
				RangeToString(pendingEntry.primary, value, valueLength);
				pendingHasPrimary = true;
			}
			else if (RangeEquals(key, keyLength, KEY_MANAGED))
			{
				pendingEntry.managed = RangeToBool(value, valueLength);
			}
		}
	}

	commitPending();

	return flags;
}

void Config::ResetToDefaults()
{
	m_DnsServers.clear();

	for (size_t i = 0; i < DEFAULT_DNS_SERVER_COUNT; i++)
	{
		DnsServerEntry entry{};
		RangeToWString(entry.name, DEFAULT_DNS_SERVERS[i].name, vsh::strlen(DEFAULT_DNS_SERVERS[i].name));
		entry.primary = DEFAULT_DNS_SERVERS[i].primary;
		entry.managed = true;

		m_DnsServers.push_back(entry);
	}

	m_Settings.secondaryDns = DEFAULT_SECONDARY_DNS;
	m_Settings.showNotification = DEFAULT_SHOW_NOTIFICATION;
	m_Settings.autoReconnect = DEFAULT_AUTO_RECONNECT;
	m_Settings.showSupportedGames = DEFAULT_SHOW_SUPPORTED_GAMES;
	m_Settings.autoUpdateDays = DEFAULT_AUTO_UPDATE_DAYS;
	m_Settings.language = DEFAULT_LANGUAGE;
	m_Settings.managedFormat = true;
	m_Settings.onlineVersion.clear();
	m_Settings.onlineUrl = DEFAULT_ONLINE_URL;
}

bool Config::Load()
{
	m_FilePath = GetCurrentDir() + CONFIG_FILE_NAME;

	bool exists = FileExist(m_FilePath);

	std::string content;

	bool read = ReadFileText(m_FilePath, content, MAX_CONFIG_SIZE);
	size_t size = content.size();

	if (!read)
	{
		ResetToDefaults();

		/*
		 * Only write the defaults back when there was genuinely no file. If the file is
		 * there but could not be read, overwriting it would destroy the user's DNS list -
		 * and a transient failure at boot is exactly when that is most likely to happen.
		 */
		return exists ? true : Save();
	}

	ConfigParseFlags flags = ParseConfig(*this, size > 0 ? &content[0] : nullptr, size);

	bool needsSave = false;

	if (!flags.autoReconnectPresent && (size > 0))
	{
		m_Settings.autoReconnect = DEFAULT_AUTO_RECONNECT;
		needsSave = true;
	}

	if (!flags.autoUpdateDaysPresent && (size > 0))
	{
		m_Settings.autoUpdateDays = DEFAULT_AUTO_UPDATE_DAYS;
		needsSave = true;
	}

	if (!flags.managedFormatPresent && (size > 0))
	{
		MigrateManagedEntries(*this);
		needsSave = true;
	}

	if (needsSave)
		Save();

	return true;
}

bool Config::Save()
{
	if (IsNetUpdateBusy())
		return false;

	if (m_FilePath.empty())
		m_FilePath = GetCurrentDir() + CONFIG_FILE_NAME;

	std::string content;

	content += "[";
	content += SECTION_SETTINGS;
	content += "]\n";
	content += KEY_SECONDARY_DNS;
	content += "=";
	content += m_Settings.secondaryDns;
	content += "\n";
	content += KEY_SHOW_NOTIFICATION;
	content += "=";
	content += (m_Settings.showNotification ? "1" : "0");
	content += "\n";
	content += KEY_AUTO_RECONNECT;
	content += "=";
	content += (m_Settings.autoReconnect ? "1" : "0");
	content += "\n";
	content += KEY_SHOW_SUPPORTED_GAMES;
	content += "=";
	content += (m_Settings.showSupportedGames ? "1" : "0");
	content += "\n";
	content += KEY_AUTO_UPDATE_DAYS;
	content += "=";
	content += to_string(static_cast<uint64_t>(m_Settings.autoUpdateDays));
	content += "\n";
	content += KEY_LANGUAGE;
	content += "=";
	content += m_Settings.language;
	content += "\n";
	content += KEY_MANAGED_FORMAT;
	content += "=";
	content += (m_Settings.managedFormat ? "1" : "0");
	content += "\n";
	content += KEY_ONLINE_VERSION;
	content += "=";
	content += m_Settings.onlineVersion;
	content += "\n";
	content += KEY_ONLINE_URL;
	content += "=";
	content += m_Settings.onlineUrl;
	content += "\n\n";

	for (size_t i = 0; i < m_DnsServers.size(); i++)
	{
		content += "[";
		content += SECTION_DNS_SERVER_PREFIX;
		content += to_string(static_cast<uint64_t>(i));
		content += "]\n";
		content += KEY_NAME;
		content += "=";
		content += WideToAscii(m_DnsServers[i].name);
		content += "\n";
		content += KEY_PRIMARY;
		content += "=";
		content += m_DnsServers[i].primary;
		content += "\n";
		content += KEY_MANAGED;
		content += "=";
		content += (m_DnsServers[i].managed ? "1" : "0");
		content += "\n\n";
	}

	if (content.size() > MAX_CONFIG_SIZE)
		return false;

	return SaveFile(m_FilePath, content.data(), content.size());
}

size_t Config::GetServerCount()
{
	return m_DnsServers.size();
}

DnsServerEntry* Config::GetServer(size_t index)
{
	if (index >= m_DnsServers.size())
		return nullptr;

	return &m_DnsServers[index];
}

std::string Config::GetFilePath()
{
	if (m_FilePath.empty())
		m_FilePath = GetCurrentDir() + CONFIG_FILE_NAME;

	return m_FilePath;
}
