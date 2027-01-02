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

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace obs::vmix {

enum class ShortcutScope : uint8_t {
	Local = 1,
	Global = 2,
};

struct ShortcutBinding {
	uint64_t id = 0;
	std::string keyCombo;
	std::string apiQuery;
	ShortcutScope scope = ShortcutScope::Local;
};

class ShortcutManager {
public:
	std::optional<uint64_t> AddBinding(std::string_view keyCombo, std::string_view apiQuery,
					   ShortcutScope scope = ShortcutScope::Local);
	bool RemoveBinding(uint64_t id);
	size_t ClearScope(ShortcutScope scope);

	// Returns stacked API queries matching keyCombo in registration order.
	// Local bindings take precedence when any Local binding matches; otherwise Global bindings fire.
	std::vector<std::string> Resolve(std::string_view keyCombo) const;
	size_t BindingCount() const noexcept { return bindings_.size(); }

private:
	uint64_t nextId_ = 1;
	std::vector<ShortcutBinding> bindings_{};
};

} // namespace obs::vmix
