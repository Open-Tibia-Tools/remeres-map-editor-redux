#include "ui/managers/recent_files_manager.h"
#include <toml++/toml.h>
#include <wx/filename.h>
#include "app/settings.h"

RecentFilesManager::RecentFilesManager() :
    m_store(rme::ui::welcome::kWelcomeRecentMapsLimit), recentFiles(rme::ui::welcome::kMenuRecentFilesLimit)
{
}

RecentFilesManager::~RecentFilesManager() {
}

void RecentFilesManager::SyncFileHistoryMenu()
{
    while (recentFiles.GetCount() > 0) {
        recentFiles.RemoveFileFromHistory(recentFiles.GetCount() - 1);
    }

    std::vector<wxString> existingMenuPaths;
    existingMenuPaths.reserve(rme::ui::welcome::kMenuRecentFilesLimit);
    for (const std::string& raw : m_store.Entries()) {
        const wxString path = wxstr(raw);
        if (wxFileName::FileExists(path)) {
            existingMenuPaths.push_back(path);
            if (existingMenuPaths.size() >= rme::ui::welcome::kMenuRecentFilesLimit) {
                break;
            }
        }
    }

    // AddFileToHistory prepends to index 0, so iterate in reverse to keep MRU order.
    for (size_t i = existingMenuPaths.size(); i > 0; --i) {
        recentFiles.AddFileToHistory(existingMenuPaths[i - 1]);
    }
}

void RecentFilesManager::Load() {
	toml::table& table = g_settings.getTable();
    std::vector<std::string> stored;
	if (auto editor = table["editor"].as_table()) {
		if (auto files = (*editor)["recent_files"].as_array()) {
            stored.reserve(files->size());
            for (const auto& node : *files) {
				if (auto val = node.as_string()) {
                    stored.push_back(val->get());
				}
			}
		}
	}

    m_store.Load(stored);
    SyncFileHistoryMenu();
}

void RecentFilesManager::Save() {
	toml::table& table = g_settings.getTable();
	toml::table* editor = table.get_as<toml::table>("editor");
	if (!editor) {
		table.insert_or_assign("editor", toml::table {});
		editor = table.get_as<toml::table>("editor");
	}

	toml::array files_array;
    for (const std::string& path : m_store.Entries()) {
        files_array.push_back(path);
	}

	editor->insert_or_assign("recent_files", std::move(files_array));
	g_settings.save();
}

void RecentFilesManager::AddFile(const FileName& file) {
    m_store.Touch(nstr(file.GetFullPath()));
    SyncFileHistoryMenu();
}

bool RecentFilesManager::RemoveFile(const wxString& path)
{
    if (!m_store.Remove(nstr(path))) {
        return false;
    }
    SyncFileHistoryMenu();
    Save();
    return true;
}

std::size_t RecentFilesManager::ClearMissingFiles()
{
    const std::size_t removed = m_store.ClearMissing([](const std::string& rawPath) { return wxFileName::FileExists(wxstr(rawPath)); });
    if (removed > 0) {
        SyncFileHistoryMenu();
        Save();
    }
    return removed;
}

void RecentFilesManager::UseMenu(wxMenu* menu) {
	recentFiles.UseMenu(menu);
	recentFiles.AddFilesToMenu();
}

std::vector<wxString> RecentFilesManager::GetFiles() const {
    std::vector<wxString> files;
    const auto& entries = m_store.Entries();
    files.reserve(entries.size());
    for (const std::string& path : entries) {
        files.push_back(wxstr(path));
	}
	return files;
}

int RecentFilesManager::GetBaseId() const {
	return recentFiles.GetBaseId();
}

size_t RecentFilesManager::GetCount() const {
	return recentFiles.GetCount();
}

wxString RecentFilesManager::GetFile(size_t index) const {
	if (index < recentFiles.GetCount()) {
		return recentFiles.GetHistoryFile(index);
	}
	return "";
}
