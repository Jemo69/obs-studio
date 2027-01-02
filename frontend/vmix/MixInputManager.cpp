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

#include "MixInputManager.hpp"

namespace obs::vmix {

bool MixInputManager::CreateMix(uint8_t index, std::string_view name, std::string_view initialProgramUuid,
				std::string_view initialPreviewUuid)
{
	if (!IsValidMixIndex(index) || name.empty() || initialProgramUuid.empty()) {
		return false;
	}
	if (mixes_.find(index) != mixes_.end()) {
		return false;
	}

	mixes_[index] = MixState{
		index,
		std::string(name),
		std::string(initialPreviewUuid.empty() ? initialProgramUuid : initialPreviewUuid),
		std::string(initialProgramUuid),
	};
	return true;
}

bool MixInputManager::RemoveMix(uint8_t index)
{
	return mixes_.erase(index) > 0;
}

bool MixInputManager::SetPreview(uint8_t index, std::string_view sourceUuid)
{
	if (sourceUuid.empty()) {
		return false;
	}
	const auto it = mixes_.find(index);
	if (it == mixes_.end()) {
		return false;
	}
	it->second.previewUuid.assign(sourceUuid);
	return true;
}

bool MixInputManager::SetProgram(uint8_t index, std::string_view sourceUuid)
{
	if (sourceUuid.empty()) {
		return false;
	}
	const auto it = mixes_.find(index);
	if (it == mixes_.end()) {
		return false;
	}
	it->second.programUuid.assign(sourceUuid);
	return true;
}

bool MixInputManager::Cut(uint8_t index)
{
	const auto it = mixes_.find(index);
	if (it == mixes_.end() || it->second.previewUuid.empty()) {
		return false;
	}
	std::swap(it->second.programUuid, it->second.previewUuid);
	return true;
}

std::optional<MixState> MixInputManager::GetMix(uint8_t index) const
{
	const auto it = mixes_.find(index);
	if (it == mixes_.end()) {
		return std::nullopt;
	}
	return it->second;
}

} // namespace obs::vmix
