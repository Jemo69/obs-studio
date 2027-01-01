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

#include "DataSourceBinder.hpp"

#include <algorithm>
#include <utility>

namespace obs::vmix {
namespace {

std::optional<std::vector<std::vector<std::string>>> ParseCsv(std::string_view text)
{
	std::vector<std::vector<std::string>> rows;
	std::vector<std::string> row;
	std::string field;
	bool inQuotes = false;
	bool fieldStarted = false;

	auto finishRow = [&]() {
		if (!row.empty() || fieldStarted || !field.empty()) {
			row.push_back(std::move(field));
			field.clear();
			rows.push_back(std::move(row));
			row.clear();
		}
		fieldStarted = false;
	};

	for (size_t i = 0; i < text.size(); ++i) {
		const char ch = text[i];

		if (inQuotes) {
			if (ch == '"') {
				if (i + 1 < text.size() && text[i + 1] == '"') {
					field.push_back('"');
					++i;
				} else {
					inQuotes = false;
				}
			} else {
				field.push_back(ch);
			}
			continue;
		}

		if (ch == '"' && field.empty()) {
			inQuotes = true;
			fieldStarted = true;
		} else if (ch == ',') {
			row.push_back(std::move(field));
			field.clear();
			fieldStarted = true;
		} else if (ch == '\r') {
			finishRow();
			if (i + 1 < text.size() && text[i + 1] == '\n') {
				++i;
			}
		} else if (ch == '\n') {
			finishRow();
		} else {
			field.push_back(ch);
			fieldStarted = true;
		}
	}

	if (inQuotes) {
		return std::nullopt;
	}

	finishRow();
	return rows;
}

std::string BindingKey(std::string_view sourceUuid, std::string_view propertyKey)
{
	std::string key;
	key.reserve(sourceUuid.size() + 1 + propertyKey.size());
	key.append(sourceUuid);
	key.push_back('\0');
	key.append(propertyKey);
	return key;
}

} // namespace

DataSourceBinder::DataSourceBinder(FieldWriter writer) : writer_(std::move(writer)) {}

bool DataSourceBinder::LoadCsv(std::string_view csvText)
{
	auto parsed = ParseCsv(csvText);
	if (!parsed || parsed->empty() || (*parsed)[0].empty()) {
		return false;
	}

	std::vector<std::string> nextHeaders = std::move((*parsed)[0]);
	std::vector<std::vector<std::string>> nextRows;
	nextRows.reserve(parsed->size() - 1);

	for (size_t i = 1; i < parsed->size(); ++i) {
		std::vector<std::string> row = std::move((*parsed)[i]);
		if (row.size() < nextHeaders.size()) {
			row.resize(nextHeaders.size());
		}
		nextRows.push_back(std::move(row));
	}

	headers_ = std::move(nextHeaders);
	rows_ = std::move(nextRows);
	if (rows_.empty()) {
		selectedRow_ = 0;
	} else if (selectedRow_ >= rows_.size()) {
		selectedRow_ = rows_.size() - 1;
	}
	return true;
}

bool DataSourceBinder::SelectRow(size_t rowIndex) noexcept
{
	if (rowIndex >= rows_.size()) {
		return false;
	}
	selectedRow_ = rowIndex;
	return true;
}

bool DataSourceBinder::NextRow(bool wrap) noexcept
{
	if (rows_.empty()) {
		return false;
	}
	if (selectedRow_ + 1 < rows_.size()) {
		++selectedRow_;
		return true;
	}
	if (wrap && selectedRow_ != 0) {
		selectedRow_ = 0;
		return true;
	}
	return false;
}

bool DataSourceBinder::PreviousRow(bool wrap) noexcept
{
	if (rows_.empty()) {
		return false;
	}
	if (selectedRow_ > 0) {
		--selectedRow_;
		return true;
	}
	if (wrap && rows_.size() > 1) {
		selectedRow_ = rows_.size() - 1;
		return true;
	}
	return false;
}

std::optional<size_t> DataSourceBinder::FindColumnIndex(std::string_view columnName) const noexcept
{
	for (size_t i = 0; i < headers_.size(); ++i) {
		if (headers_[i] == columnName) {
			return i;
		}
	}
	return std::nullopt;
}

std::optional<std::string_view> DataSourceBinder::GetValue(size_t rowIndex, std::string_view columnName) const noexcept
{
	if (rowIndex >= rows_.size()) {
		return std::nullopt;
	}
	const auto col = FindColumnIndex(columnName);
	if (!col || *col >= rows_[rowIndex].size()) {
		return std::nullopt;
	}
	return rows_[rowIndex][*col];
}

bool DataSourceBinder::BindField(std::string_view columnName, std::string_view targetSourceUuid,
				 std::string_view propertyKey)
{
	if (columnName.empty() || targetSourceUuid.empty() || propertyKey.empty()) {
		return false;
	}

	for (FieldBinding &binding : bindings_) {
		if (binding.targetSourceUuid == targetSourceUuid && binding.propertyKey == propertyKey) {
			binding.columnName.assign(columnName);
			lastSentValues_.erase(BindingKey(targetSourceUuid, propertyKey));
			return true;
		}
	}

	bindings_.push_back(FieldBinding{
		std::string(columnName),
		std::string(targetSourceUuid),
		std::string(propertyKey),
	});
	return true;
}

bool DataSourceBinder::UnbindField(std::string_view targetSourceUuid, std::string_view propertyKey)
{
	const auto it = std::find_if(bindings_.begin(), bindings_.end(), [&](const FieldBinding &binding) {
		return binding.targetSourceUuid == targetSourceUuid && binding.propertyKey == propertyKey;
	});
	if (it == bindings_.end()) {
		return false;
	}

	bindings_.erase(it);
	lastSentValues_.erase(BindingKey(targetSourceUuid, propertyKey));
	return true;
}

size_t DataSourceBinder::SyncChanged()
{
	return SyncInternal(false);
}

size_t DataSourceBinder::ForceSync()
{
	return SyncInternal(true);
}

size_t DataSourceBinder::SyncInternal(bool force)
{
	if (!writer_ || rows_.empty()) {
		return 0;
	}

	size_t updated = 0;
	for (const FieldBinding &binding : bindings_) {
		const auto val = GetValue(selectedRow_, binding.columnName);
		if (!val) {
			continue;
		}

		const std::string key = BindingKey(binding.targetSourceUuid, binding.propertyKey);
		const auto prev = lastSentValues_.find(key);
		if (!force && prev != lastSentValues_.end() && prev->second == *val) {
			continue;
		}

		if (writer_(binding.targetSourceUuid, binding.propertyKey, *val)) {
			lastSentValues_[key] = std::string(*val);
			++updated;
		}
	}
	return updated;
}

} // namespace obs::vmix
