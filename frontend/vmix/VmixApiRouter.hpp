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

#include "AudioBusMatrix.hpp"
#include "OverlayEngine.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace obs::vmix {

struct VmixInputSnapshot {
	uint32_t number = 0;
	std::string uuid;
	std::string title;
	std::string type;
	bool muted = false;
	uint8_t volume = 100;
};

struct VmixSwitcherBackend {
	std::function<bool(std::string_view input)> cut;
	std::function<bool(std::string_view input, uint32_t durationMs)> fade;
	std::function<bool(uint8_t stingerIndex, std::string_view input)> stinger;
	std::function<bool(std::string_view input)> setActive;
	std::function<bool(std::string_view input)> setPreview;
	std::function<bool(std::string_view input, uint8_t volume)> setVolume;
	std::function<std::string()> getActiveUuid;
	std::function<std::string()> getPreviewUuid;
	std::function<std::vector<VmixInputSnapshot>()> listInputs;
};

struct VmixApiResponse {
	uint16_t statusCode = 200;
	std::string contentType = "text/plain";
	std::string body;
};

class VmixApiRouter {
public:
	VmixApiRouter(OverlayEngine &overlays, AudioBusMatrix &audio, VmixSwitcherBackend switcher);

	VmixApiResponse DispatchQuery(std::string_view queryString);
	std::string BuildStateXml() const;

private:
	OverlayEngine &overlays_;
	AudioBusMatrix &audio_;
	VmixSwitcherBackend switcher_;
};

} // namespace obs::vmix
