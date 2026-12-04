#include "app/main.h"
#include "ui/replace_tool/rule_manager.h"
#include "app/managers/version_manager.h"
#include "util/file_system.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <wx/stdpaths.h>

// JSON serialization macros
void to_json(nlohmann::json& j, const ReplacementTarget& t) {
	j = nlohmann::json { { "id", t.id }, { "probability", t.probability } };
}
void from_json(const nlohmann::json& j, ReplacementTarget& t) {
	j.at("id").get_to(t.id);
	j.at("probability").get_to(t.probability);
}

void to_json(nlohmann::json& j, const ReplacementRule& r) {
	j = nlohmann::json { { "fromId", r.fromId }, { "targets", r.targets } };
}
void from_json(const nlohmann::json& j, ReplacementRule& r) {
	j.at("fromId").get_to(r.fromId);
	j.at("targets").get_to(r.targets);
}

void to_json(nlohmann::json& j, const RuleGroup& g) {
	j = nlohmann::json { { "sources", g.sources }, { "targets", g.targets }, { "action", g.action == RuleAction::Add ? "add" : "replace" }, { "remove", g.remove } };
}
void from_json(const nlohmann::json& j, RuleGroup& g) {
	g.sources.clear();
	g.targets.clear();
	g.remove = j.value("remove", false);
	g.action = j.value("action", std::string("replace")) == "add" ? RuleAction::Add : RuleAction::Replace;

	if (j.contains("sources")) {
		j.at("sources").get_to(g.sources);
	} else if (j.contains("fromId")) {
		// Rule sets saved before a rule could hold more than one source.
		g.sources.push_back(j.at("fromId").get<uint16_t>());
	}

	if (j.contains("targets")) {
		j.at("targets").get_to(g.targets);

		// A short lived format carried the action on every target; lift it to the
		// rule, where it belongs.
		for (const auto& target : j.at("targets")) {
			if (target.value("action", std::string("replace")) == "add") {
				g.action = RuleAction::Add;
				break;
			}
		}
	}

	// Rule sets saved before delete became a rule mode express it as a single
	// target pointing at the trash sentinel.
	if (!g.remove && g.targets.size() == 1 && g.targets.front().id == TRASH_ITEM_ID) {
		g.remove = true;
		g.targets.clear();
	}
}

void to_json(nlohmann::json& j, const RuleSet& s) {
	j = nlohmann::json { { "name", s.name }, { "chance_scale", kChanceScale }, { "rules", s.rules } };
}
void from_json(const nlohmann::json& j, RuleSet& s) {
	j.at("name").get_to(s.name);
	j.at("rules").get_to(s.rules);

	// Rule sets record the unit their chances are stored in, so files written
	// with a finer scale are converted instead of being read as huge percents.
	if (const int storedScale = j.value("chance_scale", kChanceScale); storedScale > 0 && storedScale != kChanceScale) {
		for (RuleGroup& group : s.rules) {
			for (ReplacementTarget& target : group.targets) {
				target.probability = std::clamp(target.probability * kChanceScale / storedScale, 0, kChanceMax);
			}
		}
	}
}

RuleManager& RuleManager::Get() {
	static RuleManager instance;
	return instance;
}

RuleManager::RuleManager() = default;

// Helper to validate rule set names
static bool IsValidRuleSetName(const std::string& name) {
	if (name.empty()) {
		return false;
	}
	// Allow alphanumeric, -, _, space
	for (char c : name) {
		if (!isalnum(c) && c != '-' && c != '_' && c != ' ') {
			return false;
		}
	}
	return true;
}

rme::replace_tool::RuleStorage RuleManager::GetStorage() const {
	using rme::replace_tool::kRulesFolderName;

	std::optional<std::filesystem::path> clientDir;
	if (g_version.IsVersionLoaded()) {
		const ClientVersion& client = g_version.GetCurrentVersion();
		if (client.hasConfiguredClientPath() && client.getClientPath().DirExists()) {
			clientDir = FileSystem::ToStdPath(client.getClientPath().GetPath(wxPATH_GET_VOLUME)) / kRulesFolderName;
		}
	}
	std::filesystem::path fallbackDir = FileSystem::ToStdPath(wxStandardPaths::Get().GetUserDataDir()) / kRulesFolderName;
	return rme::replace_tool::RuleStorage(std::move(clientDir), std::move(fallbackDir));
}

bool RuleManager::SaveRuleSet(const RuleSet& ruleSet) {
	if (!IsValidRuleSetName(ruleSet.name)) {
		wxLogError("Invalid rule set name: %s", ruleSet.name);
		return false;
	}

	const std::filesystem::path dir = GetStorage().PrepareWritableDir();
	if (dir.empty()) {
		wxLogError("No writable folder for replacer rule sets.");
		return false;
	}

	std::ofstream file(rme::replace_tool::RuleStorage::PathFor(dir, ruleSet.name));
	if (!file.is_open()) {
		return false;
	}

	nlohmann::json j = ruleSet;
	file << j.dump(4);
	return true;
}

RuleSet RuleManager::LoadRuleSet(const std::string& name) {
	RuleSet ruleSet;
	if (!IsValidRuleSetName(name)) {
		wxLogError("Invalid rule set name: %s", name);
		return ruleSet;
	}

	const std::optional<std::filesystem::path> path = GetStorage().Find(name);
	if (!path) {
		return ruleSet;
	}
	std::ifstream file(*path);
	if (!file.is_open()) {
		return ruleSet;
	}

	try {
		nlohmann::json j;
		file >> j;
		ruleSet = j.get<RuleSet>();
	} catch (const std::exception& e) {
		wxLogError("Failed to load rule set '%s': %s", name, e.what());
	} catch (...) {
		wxLogError("Failed to load rule set '%s' due to an unknown error.", name);
	}
	return ruleSet;
}

bool RuleManager::DeleteRuleSet(const std::string& name) {
	if (!IsValidRuleSetName(name)) {
		wxLogError("Invalid rule set name: %s", name);
		return false;
	}

	// Remove every copy, or a legacy copy in the fallback folder would reappear.
	bool removed = false;
	for (const std::filesystem::path& path : GetStorage().FindAll(name)) {
		std::error_code ec;
		removed = std::filesystem::remove(path, ec) || removed;
	}
	return removed;
}

std::vector<std::string> RuleManager::GetAvailableRuleSets() {
	return GetStorage().ListNames();
}

std::vector<ReplacementRule> ExpandRuleGroups(const std::vector<RuleGroup>& groups, std::vector<size_t>& ruleRows) {
	std::vector<ReplacementRule> rules;
	ruleRows.clear();
	for (size_t row = 0; row < groups.size(); ++row) {
		const RuleGroup& group = groups[row];
		if (group.sources.empty()) {
			continue;
		}
		if (!group.remove && group.targets.empty()) {
			continue;
		}
		for (const uint16_t source : group.sources) {
			if (source == 0) {
				continue;
			}
			ReplacementRule rule;
			rule.fromId = source;
			rule.targets = group.targets;
			rule.action = group.action;
			rule.remove = group.remove;
			rules.push_back(std::move(rule));
			ruleRows.push_back(row);
		}
	}
	return rules;
}
