//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ui/menubar_loader.h"
#include "ui/gui_ids.h"
#include "util/image_manager.h"
#include "ui/gui.h"
#include "ui/main_frame.h"
#include "ui/main_menubar.h"
#include "ui/menubar/palette_menu_handler.h"
#include "ui/menubar/script_menu_handler.h"
#include <wx/wx.h>
#include <algorithm>

bool MenuBarLoader::Load(const FileName& path, wxMenuBar* menubar, MainMenuBar* mb, std::unordered_map<MenuBar::ActionID, std::list<wxMenuItem*>>& items, const std::unordered_map<std::string, std::unique_ptr<MenuBar::Action>>& actions, RecentFilesManager& recentFilesManager, std::vector<std::string>& warnings, wxString& error) {
	// Open the XML file
	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(path.GetFullPath().ToStdString().c_str());
	if (!result) {
		error = "Could not open " + path.GetFullName() + " (file not found or syntax error)";
		return false;
	}

	pugi::xml_node node = doc.child("menubar");
	if (!node) {
		error = path.GetFullName() + ": Invalid rootheader.";
		return false;
	}

	// Clear the menu
	while (menubar->GetMenuCount() > 0) {
		menubar->Remove(0);
	}

	// Load succeded
	for (pugi::xml_node menuNode = node.first_child(); menuNode; menuNode = menuNode.next_sibling()) {
		// For each child node, load it
		wxObject* i = LoadItem(menuNode, nullptr, mb, items, actions, recentFilesManager, warnings, error, std::string());
		wxMenu* m = dynamic_cast<wxMenu*>(i);
		if (m) {
			menubar->Append(m, m->GetTitle());
#ifdef __APPLE__
			m->SetTitle(m->GetTitle());
#else
			m->SetTitle("");
#endif
		} else if (i) {
			delete i;
			warnings.push_back((path.GetFullName() + ": Only menus can be subitems of main menu").ToStdString());
		}
	}

	return true;
}

namespace {
	// "Edit > Border Options > Item": the menu labels without their mnemonic marks.
	std::string joinMenuPath(const std::string& menu_path, std::string label) {
		std::erase(label, '$');
		std::erase(label, '&');
		return menu_path.empty() ? label : menu_path + " > " + label;
	}
}

wxObject* MenuBarLoader::LoadItem(pugi::xml_node node, wxMenu* parent, MainMenuBar* mb, std::unordered_map<MenuBar::ActionID, std::list<wxMenuItem*>>& items, const std::unordered_map<std::string, std::unique_ptr<MenuBar::Action>>& actions, RecentFilesManager& recentFilesManager, std::vector<std::string>& warnings, wxString& error, const std::string& menu_path) {
	pugi::xml_attribute attribute;

	const std::string& nodeName = as_lower_str(node.name());
	if (nodeName == "menu") {
		if (!(attribute = node.attribute("name"))) {
			return nullptr;
		}

		std::string name = attribute.as_string();
		const std::string path = joinMenuPath(menu_path, name);
		std::replace(name.begin(), name.end(), '$', '&');

		wxMenu* menu = new wxMenu;
		if ((attribute = node.attribute("special")) && std::string(attribute.as_string()) == "RECENT_FILES") {
			recentFilesManager.UseMenu(menu);
		} else if ((attribute = node.attribute("special")) && std::string(attribute.as_string()) == "PALETTE") {
			if (mb && mb->paletteMenuHandler) {
				mb->paletteMenuHandler->LoadPaletteMenu(menu);
			}
		} else if ((attribute = node.attribute("special")) && std::string(attribute.as_string()) == "SCRIPTS") {
			for (pugi::xml_node menuNode = node.first_child(); menuNode; menuNode = menuNode.next_sibling()) {
				LoadItem(menuNode, menu, mb, items, actions, recentFilesManager, warnings, error, path);
			}
			if (mb && mb->scriptMenuHandler) {
				mb->scriptMenuHandler->LoadScriptsMenu(menu);
			}
		} else {
			for (pugi::xml_node menuNode = node.first_child(); menuNode; menuNode = menuNode.next_sibling()) {
				// Load an add each item in order
				LoadItem(menuNode, menu, mb, items, actions, recentFilesManager, warnings, error, path);
			}
		}

		// If we have a parent, add ourselves.
		// If not, we just return the item and the parent function
		// is responsible for adding us to wherever
		if (parent) {
			parent->AppendSubMenu(menu, wxstr(name));
		} else {
			menu->SetTitle((name));
		}
		return menu;
	} else if (nodeName == "item") {
		// We must have a parent when loading items
		if (!parent) {
			return nullptr;
		} else if (!(attribute = node.attribute("name"))) {
			return nullptr;
		}

		std::string name = attribute.as_string();
		const std::string path = joinMenuPath(menu_path, name);
		std::replace(name.begin(), name.end(), '$', '&');
		if (!(attribute = node.attribute("action"))) {
			return nullptr;
		}

		const std::string& action = attribute.as_string();
		const std::string default_hotkey = node.attribute("hotkey").as_string();

		const std::string& help = node.attribute("help").as_string();

		auto it = actions.find(action);
		if (it == actions.end()) {
			warnings.push_back(("Invalid action type '" + wxstr(action) + "'.").ToStdString());
			return nullptr;
		}

		const MenuBar::Action& act = *it->second;

		// The user's shortcut for this command, if any, replaces the one in menubar.xml.
		std::string hotkey = default_hotkey;
		if (mb) {
			mb->RegisterShortcutEntry(action, MenuBar::ActionID(act.id), path, default_hotkey);
			hotkey = rme::ui::shortcuts::EffectiveShortcut(mb->GetShortcutOverrides(), action, default_hotkey);
		}
		if (!hotkey.empty()) {
			name += '\t' + hotkey;
		}

		if (!default_hotkey.empty() && !MainMenuBar::IsValidShortcut(default_hotkey)) {
			warnings.push_back("Invalid hotkey '" + default_hotkey + "' for " + path + " in menubar.xml.");
		}

		wxMenuItem* tmp = parent->Append(
			MAIN_FRAME_MENU + act.id, // ID
			wxstr(name), // Title of button
			wxstr(help), // Help text
			act.kind // Kind of item
		);
		if (!act.icon.empty()) {
			tmp->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(act.icon));
		}
		items[MenuBar::ActionID(act.id)].push_back(tmp);
		return tmp;
	} else if (nodeName == "separator") {
		// We must have a parent when loading items
		if (!parent) {
			return nullptr;
		}
		return parent->AppendSeparator();
	}
	return nullptr;
}
