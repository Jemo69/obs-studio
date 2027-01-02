/******************************************************************************
    Copyright (C) 2027 OBS Studio Contributors

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
******************************************************************************/

#pragma once

#include "OverlayEngine.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace obs::vmix {

inline constexpr uint32_t kMaxTriggerDelayMs = 3600000;

enum class TriggerEventType : uint8_t {
	OnTransitionIn = 1,
	OnTransitionOut = 2,
	OnOverlayIn = 3,
	OnOverlayOut = 4,
	OnCompletion = 5,
};

struct TriggerAction {
	std::string function;
	std::string targetUuid;
	std::string value;
};

struct TriggerRule {
	uint64_t id = 0;
	std::string sourceUuid;
	TriggerEventType event = TriggerEventType::OnTransitionIn;
	uint32_t delayMs = 0;
	TriggerAction action;
};

class TriggerEngine {
public:
	using ActionExecutor = std::function<void(const TriggerAction &action)>;

	explicit TriggerEngine(ActionExecutor executor);

	std::optional<uint64_t> AddRule(std::string_view sourceUuid, TriggerEventType event, TriggerAction action,
					uint32_t delayMs = 0);
	bool RemoveRule(uint64_t ruleId);
	size_t RemoveRulesForSource(std::string_view sourceUuid);

	size_t Fire(std::string_view sourceUuid, TriggerEventType event, uint64_t nowMs);
	size_t HandleOverlayEvent(const OverlayEvent &event, uint64_t nowMs);
	size_t Tick(uint64_t nowMs);
	void ClearPending() noexcept;

	size_t RuleCount() const noexcept { return rules_.size(); }
	size_t PendingCount() const noexcept { return pending_.size(); }

private:
	struct PendingAction {
		uint64_t executeAtMs = 0;
		uint64_t sequence = 0;
		uint64_t ruleId = 0;
		TriggerAction action;
	};

	ActionExecutor executor_;
	uint64_t nextRuleId_ = 1;
	uint64_t nextSequence_ = 1;
	std::vector<TriggerRule> rules_{};
	std::vector<PendingAction> pending_{};
};

} // namespace obs::vmix
