//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_MAIN_FRAME_H_
#define RME_UI_MAIN_FRAME_H_

#include "app/main.h"

#include <chrono>

class Editor;
class MainMenuBar;
class MainToolBar;
class MapTab;
class wxActivityIndicator;

class MainFrame : public wxFrame {
public:
	MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size);
	~MainFrame() override;

	void UpdateMenubar();
	bool DoQueryClose();
	bool DoQuerySave(bool doclose = true);
    bool DoQuerySave(Editor& editor, MapTab* map_tab, bool doclose = true);
    bool DoQuerySaveTileset(bool doclose = true);
	bool DoQueryImportCreatures();
	bool LoadMap(FileName name);

	void AddRecentFile(const FileName& file);
    bool RemoveRecentFile(const wxString& path);
    std::size_t ClearMissingRecentFiles();
	void LoadRecentFiles();
	void SaveRecentFiles();
	std::vector<wxString> GetRecentFiles();

    MainToolBar* GetAuiToolBar() const
    {
		return tool_bar.get();
	}

    MainMenuBar* GetMainMenuBar() const
    {
		return menu_bar.get();
	}

	void OnUpdateMenus(wxCommandEvent& event);
	void UpdateFloorMenu();
	void StartBusyAnimation();
	void StopBusyAnimation();
	void OnIdle(wxIdleEvent& event);
	void OnExit(wxCloseEvent& event);

#ifdef _USE_UPDATER_
	void OnUpdateDataReceived(const std::string& data);
#endif

#ifdef __WINDOWS__
	virtual bool MSWTranslateMessage(WXMSG* msg);
#endif

	void PrepareDC(wxDC& dc);

protected:
	std::unique_ptr<MainMenuBar> menu_bar;
	std::unique_ptr<MainToolBar> tool_bar;
	wxActivityIndicator* m_activity_indicator = nullptr;
	// Throttles the idle pass that re-evaluates the menu bar and toolbar.
	std::chrono::steady_clock::time_point last_ui_update_ {};

	friend class Application;
	friend class GUI;
};

#endif
