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
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace obs::vmix {

struct FieldBinding {
	std::string columnName;
	std::string targetSourceUuid;
	std::string propertyKey;
};

class DataSourceBinder {
public:
	using FieldWriter = std::function<bool(std::string_view targetSourceUuid, std::string_view propertyKey,
					       std::string_view value)>;

	explicit DataSourceBinder(FieldWriter writer);

	bool LoadCsv(std::string_view csvText);

	size_t ColumnCount() const noexcept { return headers_.size(); }
	size_t RowCount() const noexcept { return rows_.size(); }
	size_t SelectedRow() const noexcept { return selectedRow_; }

	bool SelectRow(size_t rowIndex) noexcept;
	bool NextRow(bool wrap = false) noexcept;
	bool PreviousRow(bool wrap = false) noexcept;

	std::optional<std::string_view> GetValue(size_t rowIndex, std::string_view columnName) const noexcept;

	bool BindField(std::string_view columnName, std::string_view targetSourceUuid, std::string_view propertyKey);
	bool UnbindField(std::string_view targetSourceUuid, std::string_view propertyKey);
	size_t BindingCount() const noexcept { return bindings_.size(); }

	size_t SyncChanged();
	size_t ForceSync();

private:
	std::optional<size_t> FindColumnIndex(std::string_view columnName) const noexcept;
	size_t SyncInternal(bool force);

	FieldWriter writer_;
	std::vector<std::string> headers_{};
	std::vector<std::vector<std::string>> rows_{};
	size_t selectedRow_ = 0;
	std::vector<FieldBinding> bindings_{};
	std::unordered_map<std::string, std::string> lastSentValues_{};
};

} // namespace obs::vmix
