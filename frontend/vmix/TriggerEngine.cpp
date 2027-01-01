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

#include "TriggerEngine.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace obs::vmix {
namespace {

bool IsValidEvent(TriggerEventType event) noexcept
{
	switch (event) {
	case TriggerEventType::OnTransitionIn:
	case TriggerEventType::OnTransitionOut:
	case TriggerEventType::OnOverlayIn:
	case TriggerEventType::OnOverlayOut:
	case TriggerEventType::OnCompletion:
		return true;
	}
	return false;
}

} // namespace

TriggerEngine::TriggerEngine(ActionExecutor executor) : executor_(std::move(executor)) {}

std::optional<uint64_t> TriggerEngine::AddRule(std::string_view sourceUuid, TriggerEventType event,
					       TriggerAction action, uint32_t delayMs)
{
	if (sourceUuid.empty() || !IsValidEvent(event) || action.function.empty() || delayMs > kMaxTriggerDelayMs) {
		return std::nullopt;
	}

	const uint64_t id = nextRuleId_++;
	rules_.push_back(TriggerRule{
		id,
		std::string(sourceUuid),
		event,
		delayMs,
		std::move(action),
	});
	return id;
}

bool TriggerEngine::RemoveRule(uint64_t ruleId)
{
	const auto it = std::find_if(rules_.begin(), rules_.end(),
				     [ruleId](const TriggerRule &rule) { return rule.id == ruleId; });
	if (it == rules_.end()) {
		return false;
	}

	rules_.erase(it);
	pending_.erase(std::remove_if(pending_.begin(), pending_.end(),
				      [ruleId](const PendingAction &item) { return item.ruleId == ruleId; }),
		       pending_.end());
	return true;
}

size_t TriggerEngine::RemoveRulesForSource(std::string_view sourceUuid)
{
	std::vector<uint64_t> removedIds;
	for (const TriggerRule &rule : rules_) {
		if (rule.sourceUuid == sourceUuid) {
			removedIds.push_back(rule.id);
		}
	}

	if (removedIds.empty()) {
		return 0;
	}

	rules_.erase(std::remove_if(rules_.begin(), rules_.end(),
				    [sourceUuid](const TriggerRule &rule) { return rule.sourceUuid == sourceUuid; }),
		     rules_.end());

	pending_.erase(std::remove_if(pending_.begin(), pending_.end(),
				      [&removedIds](const PendingAction &item) {
					      return std::find(removedIds.begin(), removedIds.end(), item.ruleId) !=
						     removedIds.end();
				      }),
		       pending_.end());
	return removedIds.size();
}

size_t TriggerEngine::Fire(std::string_view sourceUuid, TriggerEventType event, uint64_t nowMs)
{
	if (sourceUuid.empty() || !IsValidEvent(event)) {
		return 0;
	}

	std::vector<TriggerAction> immediate;
	size_t matched = 0;

	for (const TriggerRule &rule : rules_) {
		if (rule.sourceUuid != sourceUuid || rule.event != event) {
			continue;
		}
		++matched;

		if (rule.delayMs == 0) {
			immediate.push_back(rule.action);
			continue;
		}

		const uint64_t executeAt = (nowMs > std::numeric_limits<uint64_t>::max() - rule.delayMs)
						   ? std::numeric_limits<uint64_t>::max()
						   : nowMs + rule.delayMs;
		pending_.push_back(PendingAction{
			executeAt,
			nextSequence_++,
			rule.id,
			rule.action,
		});
	}

	if (executor_) {
		for (const TriggerAction &action : immediate) {
			executor_(action);
		}
	}

	return matched;
}

size_t TriggerEngine::HandleOverlayEvent(const OverlayEvent &event, uint64_t nowMs)
{
	if (event.type == OverlayEventType::OverlayIn) {
		return Fire(event.sourceUuid, TriggerEventType::OnOverlayIn, nowMs);
	}
	if (event.type == OverlayEventType::OverlayOut) {
		return Fire(event.sourceUuid, TriggerEventType::OnOverlayOut, nowMs);
	}
	return 0;
}

size_t TriggerEngine::Tick(uint64_t nowMs)
{
	std::vector<PendingAction> due;
	std::vector<PendingAction> remaining;

	for (PendingAction &item : pending_) {
		if (item.executeAtMs <= nowMs) {
			due.push_back(std::move(item));
		} else {
			remaining.push_back(std::move(item));
		}
	}

	pending_ = std::move(remaining);

	std::sort(due.begin(), due.end(), [](const PendingAction &a, const PendingAction &b) {
		if (a.executeAtMs != b.executeAtMs) {
			return a.executeAtMs < b.executeAtMs;
		}
		return a.sequence < b.sequence;
	});

	if (executor_) {
		for (const PendingAction &item : due) {
			executor_(item.action);
		}
	}

	return due.size();
}

void TriggerEngine::ClearPending() noexcept
{
	pending_.clear();
}

} // namespace obs::vmix
