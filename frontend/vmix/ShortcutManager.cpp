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

#include "ShortcutManager.hpp"

#include <algorithm>
#include <cctype>

namespace obs::vmix {
namespace {

bool IsValidScope(ShortcutScope scope) noexcept
{
	return scope == ShortcutScope::Local || scope == ShortcutScope::Global;
}

std::string NormalizeKeyCombo(std::string_view raw)
{
	std::string out;
	out.reserve(raw.size());
	for (char ch : raw) {
		if (!std::isspace(static_cast<unsigned char>(ch))) {
			out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
		}
	}
	return out;
}

} // namespace

std::optional<uint64_t> ShortcutManager::AddBinding(std::string_view keyCombo, std::string_view apiQuery,
						    ShortcutScope scope)
{
	const std::string normalized = NormalizeKeyCombo(keyCombo);
	if (normalized.empty() || apiQuery.empty() || !IsValidScope(scope)) {
		return std::nullopt;
	}

	const uint64_t id = nextId_++;
	bindings_.push_back(ShortcutBinding{
		id,
		normalized,
		std::string(apiQuery),
		scope,
	});
	return id;
}

bool ShortcutManager::RemoveBinding(uint64_t id)
{
	const auto it = std::find_if(bindings_.begin(), bindings_.end(),
				     [id](const ShortcutBinding &b) { return b.id == id; });
	if (it == bindings_.end()) {
		return false;
	}
	bindings_.erase(it);
	return true;
}

size_t ShortcutManager::ClearScope(ShortcutScope scope)
{
	const size_t before = bindings_.size();
	bindings_.erase(std::remove_if(bindings_.begin(), bindings_.end(),
				       [scope](const ShortcutBinding &b) { return b.scope == scope; }),
			bindings_.end());
	return before - bindings_.size();
}

std::vector<std::string> ShortcutManager::Resolve(std::string_view keyCombo) const
{
	const std::string normalized = NormalizeKeyCombo(keyCombo);
	std::vector<std::string> localMatches;
	std::vector<std::string> globalMatches;

	for (const ShortcutBinding &binding : bindings_) {
		if (binding.keyCombo != normalized) {
			continue;
		}
		if (binding.scope == ShortcutScope::Local) {
			localMatches.push_back(binding.apiQuery);
		} else {
			globalMatches.push_back(binding.apiQuery);
		}
	}

	return localMatches.empty() ? globalMatches : localMatches;
}

} // namespace obs::vmix
