//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_MENUBAR_LOADER_H_
#define RME_UI_MENUBAR_LOADER_H_

#include "ui/main_menubar.h"
#include "ext/pugixml.hpp"
#include <unordered_map>
#include <list>
#include <string>

class MenuBarLoader {
public:
	static bool Load(const FileName& path, wxMenuBar* menubar, MainMenuBar* mb, std::unordered_map<MenuBar::ActionID, std::list<wxMenuItem*>>& items, const std::unordered_map<std::string, std::unique_ptr<MenuBar::Action>>& actions, RecentFilesManager& recentFilesManager, std::vector<std::string>& warnings, wxString& error);

private:
	// menu_path names the menus above the node ("Edit > Border Options"), for the shortcut list.
	static wxObject* LoadItem(pugi::xml_node node, wxMenu* parent, MainMenuBar* mb, std::unordered_map<MenuBar::ActionID, std::list<wxMenuItem*>>& items, const std::unordered_map<std::string, std::unique_ptr<MenuBar::Action>>& actions, RecentFilesManager& recentFilesManager, std::vector<std::string>& warnings, wxString& error, const std::string& menu_path);
};

#endif
