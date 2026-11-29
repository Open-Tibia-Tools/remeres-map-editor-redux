//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "palette/quick_tilesets/quick_tileset_store.h"

#include "palette/quick_tilesets/quick_tileset_json.h"

#include <wx/file.h>
#include <wx/filefn.h>
#include <wx/log.h>

#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <thread>

namespace QuickTilesets {

	namespace {

		std::filesystem::path ToPath(const wxString& path) {
			return std::filesystem::path(path.ToStdWstring());
		}

		// The current file content, or an empty document when there is no file yet.
		nlohmann::json ReadDocument(const wxString& path) {
			if (!wxFileExists(path)) {
				return EmptyDocument();
			}
			std::ifstream input(ToPath(path), std::ios::binary);
			if (!input) {
				throw std::runtime_error("The Quick Tilesets file cannot be read.");
			}
			nlohmann::json document = nlohmann::json::parse(input);
			ValidateDocument(document);
			return document;
		}

		// Exclusive lock for the read-merge-write of one save, shared by every editor instance: a
		// "<file>.lock" created with O_EXCL. A lock older than StaleAfter is left by a crashed
		// instance and is taken over.
		class FileLock {
		public:
			explicit FileLock(const wxString& target) :
				path_(ToPath(target + ".lock")) {
				using namespace std::chrono;
				constexpr auto Timeout = milliseconds(3000);
				constexpr auto Step = milliseconds(25);
				constexpr auto StaleAfter = seconds(10);
				const auto deadline = steady_clock::now() + Timeout;
				while (true) {
					std::error_code error;
					wxFile file;
					const wxLogNull no_log; // an existing lock is expected, not an error to show
					if (file.Create(wxString(path_.wstring()), false)) {
						held_ = true;
						return;
					}
					const auto written = std::filesystem::last_write_time(path_, error);
					if (!error && std::filesystem::file_time_type::clock::now() - written > StaleAfter) {
						std::filesystem::remove(path_, error);
						continue;
					}
					if (steady_clock::now() >= deadline) {
						throw std::runtime_error("Another editor instance is saving Quick Tilesets.");
					}
					std::this_thread::sleep_for(Step);
				}
			}
			~FileLock() {
				if (held_) {
					std::error_code error;
					std::filesystem::remove(path_, error);
				}
			}
			FileLock(const FileLock&) = delete;
			FileLock& operator=(const FileLock&) = delete;

		private:
			std::filesystem::path path_;
			bool held_ = false;
		};

	} // namespace

	std::optional<std::string> Store::Load(wxString path, std::string version) {
		path_ = std::move(path);
		version_ = std::move(version);
		state_ = {};
		saved_section_ = Encode(state_);
		loaded_ = true;
		read_only_ = false;
		try {
			state_ = DecodeVersion(ReadDocument(path_), version_);
			saved_section_ = Encode(state_);
		} catch (const std::exception& error) {
			state_ = {};
			read_only_ = true;
			return std::format("Quick Tilesets could not be loaded from \"{}\": {} The file is left unchanged and changes will not be saved this session.", path_.ToStdString(wxConvUTF8), error.what());
		}
		return std::nullopt;
	}

	void Store::Unload() {
		path_.clear();
		version_.clear();
		state_ = {};
		saved_section_ = nlohmann::json {};
		loaded_ = false;
		read_only_ = false;
	}

	Store::MutateResult Store::Mutate(const std::function<bool(State&)>& change) {
		MutateResult result;
		if (!loaded_) {
			return result;
		}
		result.changed = change(state_);
		if (!result.changed || read_only_) {
			return result;
		}
		if (auto error = Save()) {
			read_only_ = true;
			result.error = std::move(error);
		}
		return result;
	}

	std::optional<std::string> Store::Save() {
		try {
			const FileLock lock(path_);
			nlohmann::json document = ReadDocument(path_);
			if (SectionChangedElsewhere(document, version_, saved_section_)) {
				throw std::runtime_error("Another editor instance changed the sets of this client version; they were not overwritten.");
			}
			MergeVersionSection(document, version_, state_);

			wxTempFile output(path_);
			const std::string text = document.dump(2);
			if (!output.IsOpened() || !output.Write(text.data(), text.size()) || !output.Commit()) {
				throw std::runtime_error("The file could not be written; the previous file is untouched.");
			}
			saved_section_ = Encode(state_);
		} catch (const std::exception& error) {
			return std::format("Quick Tilesets could not be saved to \"{}\": {} Further changes are kept until the editor closes.", path_.ToStdString(wxConvUTF8), error.what());
		}
		return std::nullopt;
	}

	std::string NewTabId() {
		static std::mt19937_64 generator { std::random_device {}() };
		return std::format("{:016x}", generator());
	}

} // namespace QuickTilesets
