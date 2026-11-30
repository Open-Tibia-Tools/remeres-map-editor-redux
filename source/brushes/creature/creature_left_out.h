#ifndef RME_BRUSHES_CREATURE_CREATURE_LEFT_OUT_H_
#define RME_BRUSHES_CREATURE_CREATURE_LEFT_OUT_H_

#include "brushes/creature/creature_placement.h"

#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CreaturePlacement {

	// The creatures one paste or move left out, counted per reason (in the order the reasons came up).
	class LeftOut {
	public:
		void add(Result result) {
			if (result == Result::Allowed) {
				return;
			}
			++total_;
			for (auto& [reason, count] : counts_) {
				if (reason == result) {
					++count;
					return;
				}
			}
			counts_.emplace_back(result, 1);
		}

		[[nodiscard]] int total() const {
			return total_;
		}

		[[nodiscard]] const std::vector<std::pair<Result, int>>& counts() const {
			return counts_;
		}

	private:
		std::vector<std::pair<Result, int>> counts_;
		int total_ = 0;
	};

	// Status bar text for the rejected creatures of an operation, e.g. `subject` "pasted creature" and
	// `outcome` "left out", with each reason and its count; empty when none was rejected.
	inline std::string DescribeLeftOut(const LeftOut& left_out, std::string_view subject, std::string_view outcome) {
		if (left_out.total() == 0) {
			return {};
		}
		std::string text = std::format("{} {}{} {}", left_out.total(), subject, left_out.total() == 1 ? "" : "s", outcome);
		if (left_out.counts().size() == 1) {
			return std::format("{}: {}", text, Describe(left_out.counts().front().first));
		}
		text += '.';
		for (const auto& [reason, count] : left_out.counts()) {
			text += std::format(" {}: {}", count, Describe(reason));
		}
		return text;
	}

} // namespace CreaturePlacement

#endif
