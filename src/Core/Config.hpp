#pragma once
#include <string>
#include <vector>

struct DnsServerEntry
{
	std::wstring name;
	std::string primary;
	bool managed{};
};

struct ConfigSettings
{
	std::string secondaryDns;
	bool showNotification{};
	bool autoReconnect{true};
	bool showSupportedGames{};
	int autoUpdateDays{};
	std::string language{"auto"};
	bool managedFormat{};
	std::string onlineVersion;
	std::string onlineUrl;
};

class Config
{
public:
	Config() = default;

	bool Load();
	bool Save();
	void ResetToDefaults();

	size_t GetServerCount();
	DnsServerEntry* GetServer(size_t index);

	std::string GetFilePath();

public:
	std::vector<DnsServerEntry> m_DnsServers{};
	ConfigSettings m_Settings{};

private:
	std::string m_FilePath{};
};

extern Config g_Config;

std::string WideToAscii(const std::wstring& text);
void AsciiToWide(std::wstring& out, const std::string& text);
bool IsValidIpv4(const std::string& ip);