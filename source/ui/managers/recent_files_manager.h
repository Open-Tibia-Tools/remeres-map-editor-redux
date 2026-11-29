#ifndef RME_RECENT_FILES_MANAGER_H_
#define RME_RECENT_FILES_MANAGER_H_

#include "app/main.h"
#include "ui/welcome/startup_recent_store.h"
#include <wx/docview.h>
#include <cstddef>
#include <vector>

class RecentFilesManager {
public:
	RecentFilesManager();
	~RecentFilesManager();

	void Load();
	void Save();
	void AddFile(const FileName& file);
    bool RemoveFile(const wxString& path);
    std::size_t ClearMissingFiles();
	void UseMenu(wxMenu* menu);

	std::vector<wxString> GetFiles() const;
	int GetBaseId() const;
	size_t GetCount() const;
	wxString GetFile(size_t index) const;

private:
    void SyncFileHistoryMenu();

    rme::ui::welcome::StartupRecentStore m_store;
	wxFileHistory recentFiles;
};

#endif
