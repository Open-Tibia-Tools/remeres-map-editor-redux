//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UTIL_FILE_SYSTEM_H_
#define RME_UTIL_FILE_SYSTEM_H_

#include <filesystem>
#include <string>
#include <vector>
#include <wx/wx.h>

class FileSystem {
public:
	static wxString GetExecDirectory();
	static wxString GetDataDirectory();
	static wxString GetLocalDataDirectory();
	static wxString GetLocalDirectory();
	static wxString GetExtensionsDirectory();

	static void DiscoverDataDirectory(const wxString& existentFile);
	static wxString GetFoundDataDirectory();

	[[nodiscard]] static std::filesystem::path GetConfigSavePath();
	[[nodiscard]] static std::filesystem::path GetConfigFilePath();
    [[nodiscard]] static std::filesystem::path GetSavedClientsSavePath();
    [[nodiscard]] static std::filesystem::path GetSavedClientsFilePath();
    [[nodiscard]] static std::vector<std::filesystem::path> GetLoadWarningsLogPaths();
	[[nodiscard]] static std::string PathToUtf8(const std::filesystem::path& path);
	[[nodiscard]] static std::filesystem::path ToStdPath(const wxString& path);

private:
	static wxString m_dataDirectory;
};

#endif
