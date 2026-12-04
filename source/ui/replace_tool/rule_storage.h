#ifndef RME_UI_REPLACE_TOOL_RULE_STORAGE_H_
#define RME_UI_REPLACE_TOOL_RULE_STORAGE_H_

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rme::replace_tool {

	inline constexpr std::string_view kRulesFolderName = "replacer_rules";

	/**
	 * Where replacer rule sets live. Rule sets name client item ids, so they are
	 * kept in the loaded client's folder. The user data folder is the fallback:
	 * it takes new rule sets when no client is loaded or its folder cannot be
	 * written, and it holds the rule sets saved by earlier versions, which stay
	 * readable. A rule set in the client folder shadows one of the same name in
	 * the fallback folder.
	 */
	class RuleStorage {
	public:
		RuleStorage(std::optional<std::filesystem::path> clientDir, std::filesystem::path fallbackDir);

		/**
		 * Picks the folder to write rule sets to and creates it, checking with a
		 * probe file that it can be written. Empty when no folder can be written.
		 */
		[[nodiscard]] std::filesystem::path PrepareWritableDir() const;

		/** Existing folders to read rule sets from, the client folder first. */
		[[nodiscard]] std::vector<std::filesystem::path> ReadDirs() const;

		/** File of the named rule set, the client copy before the fallback one. */
		[[nodiscard]] std::optional<std::filesystem::path> Find(std::string_view name) const;

		/** Every stored copy of the named rule set. */
		[[nodiscard]] std::vector<std::filesystem::path> FindAll(std::string_view name) const;

		/** Names of the rule sets in all folders, each once, sorted ignoring letter case. */
		[[nodiscard]] std::vector<std::string> ListNames() const;

		/** Creates the folder if needed and checks a file can be written in it. */
		[[nodiscard]] static bool IsWritableDir(const std::filesystem::path& dir);

		[[nodiscard]] static std::filesystem::path PathFor(const std::filesystem::path& dir, std::string_view name);

	private:
		std::optional<std::filesystem::path> clientDir;
		std::filesystem::path fallbackDir;
	};

} // namespace rme::replace_tool

#endif
