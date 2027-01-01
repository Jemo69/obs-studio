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

#include "VmixApiRouter.hpp"

#include <limits>
#include <optional>
#include <unordered_map>
#include <utility>

namespace obs::vmix {
namespace {

int HexDigitValue(char ch) noexcept
{
	if (ch >= '0' && ch <= '9') {
		return ch - '0';
	}
	if (ch >= 'a' && ch <= 'f') {
		return 10 + (ch - 'a');
	}
	if (ch >= 'A' && ch <= 'F') {
		return 10 + (ch - 'A');
	}
	return -1;
}

std::optional<std::string> UrlDecode(std::string_view encoded)
{
	std::string out;
	out.reserve(encoded.size());

	for (size_t i = 0; i < encoded.size(); ++i) {
		const char ch = encoded[i];
		if (ch == '+') {
			out.push_back(' ');
			continue;
		}
		if (ch == '%') {
			if (i + 2 >= encoded.size()) {
				return std::nullopt;
			}
			const int hi = HexDigitValue(encoded[i + 1]);
			const int lo = HexDigitValue(encoded[i + 2]);
			if (hi < 0 || lo < 0) {
				return std::nullopt;
			}
			out.push_back(static_cast<char>((hi << 4) | lo));
			i += 2;
			continue;
		}
		out.push_back(ch);
	}
	return out;
}

std::optional<std::unordered_map<std::string, std::string>> ParseQueryString(std::string_view query)
{
	if (!query.empty() && query.front() == '?') {
		query.remove_prefix(1);
	}

	std::unordered_map<std::string, std::string> params;
	size_t start = 0;

	while (start < query.size()) {
		const size_t amp = query.find('&', start);
		const std::string_view pair =
			(amp == std::string_view::npos) ? query.substr(start) : query.substr(start, amp - start);
		start = (amp == std::string_view::npos) ? query.size() : amp + 1;

		if (pair.empty()) {
			continue;
		}

		const size_t eq = pair.find('=');
		const std::string_view rawKey = (eq == std::string_view::npos) ? pair : pair.substr(0, eq);
		const std::string_view rawVal = (eq == std::string_view::npos) ? std::string_view{} : pair.substr(eq + 1);

		const std::optional<std::string> key = UrlDecode(rawKey);
		const std::optional<std::string> val = UrlDecode(rawVal);
		if (!key || !val) {
			return std::nullopt;
		}
		params[*key] = *val;
	}

	return params;
}

std::optional<uint32_t> ParseUint32(std::string_view text) noexcept
{
	if (text.empty()) {
		return std::nullopt;
	}

	uint64_t value = 0;
	for (char ch : text) {
		if (ch < '0' || ch > '9') {
			return std::nullopt;
		}
		value = value * 10u + static_cast<uint64_t>(ch - '0');
		if (value > std::numeric_limits<uint32_t>::max()) {
			return std::nullopt;
		}
	}
	return static_cast<uint32_t>(value);
}

std::optional<uint8_t> ParseIndexedSuffix(std::string_view fn, std::string_view prefix, std::string_view suffix,
					  uint8_t maxIndex) noexcept
{
	if (fn.size() != prefix.size() + 1 + suffix.size()) {
		return std::nullopt;
	}
	if (fn.substr(0, prefix.size()) != prefix || fn.substr(prefix.size() + 1) != suffix) {
		return std::nullopt;
	}
	const char digit = fn[prefix.size()];
	if (digit < '1' || digit > static_cast<char>('0' + maxIndex)) {
		return std::nullopt;
	}
	return static_cast<uint8_t>(digit - '0');
}

std::string XmlEscape(std::string_view input)
{
	std::string out;
	out.reserve(input.size());
	for (char ch : input) {
		switch (ch) {
		case '&':
			out += "&amp;";
			break;
		case '<':
			out += "&lt;";
			break;
		case '>':
			out += "&gt;";
			break;
		case '"':
			out += "&quot;";
			break;
		case '\'':
			out += "&apos;";
			break;
		default:
			out.push_back(ch);
			break;
		}
	}
	return out;
}

std::string FindParam(const std::unordered_map<std::string, std::string> &params, const std::string &key)
{
	const auto it = params.find(key);
	return (it == params.end()) ? std::string{} : it->second;
}

VmixApiResponse Ok(std::string body = "Function completed successfully.")
{
	return VmixApiResponse{200, "text/plain", std::move(body)};
}

VmixApiResponse BadRequest(std::string body)
{
	return VmixApiResponse{400, "text/plain", std::move(body)};
}

VmixApiResponse NotFound(std::string body)
{
	return VmixApiResponse{404, "text/plain", std::move(body)};
}

} // namespace

VmixApiRouter::VmixApiRouter(OverlayEngine &overlays, AudioBusMatrix &audio, VmixSwitcherBackend switcher)
	: overlays_(overlays),
	  audio_(audio),
	  switcher_(std::move(switcher))
{
}

VmixApiResponse VmixApiRouter::DispatchQuery(std::string_view queryString)
{
	const auto params = ParseQueryString(queryString);
	if (!params) {
		return BadRequest("Malformed percent-encoding in query string.");
	}

	const std::string fn = FindParam(*params, "Function");
	if (fn.empty() || fn == "GetState") {
		return VmixApiResponse{200, "application/xml", BuildStateXml()};
	}

	const std::string input = FindParam(*params, "Input");
	const std::string value = FindParam(*params, "Value");
	const std::string durationText = FindParam(*params, "Duration");

	if (fn == "Cut") {
		if (!switcher_.cut || !switcher_.cut(input)) {
			return BadRequest("Cut failed.");
		}
		return Ok();
	}

	if (fn == "Fade") {
		uint32_t durationMs = 500;
		if (!durationText.empty()) {
			const auto parsed = ParseUint32(durationText);
			if (!parsed || *parsed > kMaxOverlayDurationMs) {
				return BadRequest("Invalid Duration parameter.");
			}
			durationMs = *parsed;
		}
		if (!switcher_.fade || !switcher_.fade(input, durationMs)) {
			return BadRequest("Fade failed.");
		}
		return Ok();
	}

	if (const auto stingerIndex = ParseIndexedSuffix(fn, "Stinger", "", kStingerBankCount)) {
		if (!switcher_.stinger || !switcher_.stinger(*stingerIndex, input)) {
			return BadRequest("Stinger transition failed.");
		}
		return Ok();
	}

	if (const auto overlaySlot = ParseIndexedSuffix(fn, "OverlayInput", "", kOverlaySlotCount)) {
		if (!overlays_.Toggle(*overlaySlot, input)) {
			return BadRequest("Overlay toggle failed.");
		}
		return Ok();
	}

	if (const auto overlayInSlot = ParseIndexedSuffix(fn, "OverlayInput", "In", kOverlaySlotCount)) {
		if (!overlays_.Show(*overlayInSlot, input)) {
			return BadRequest("Overlay show failed.");
		}
		return Ok();
	}

	if (const auto overlayOutSlot = ParseIndexedSuffix(fn, "OverlayInput", "Out", kOverlaySlotCount)) {
		if (!overlays_.Hide(*overlayOutSlot)) {
			return BadRequest("Overlay hide failed.");
		}
		return Ok();
	}

	if (fn == "ClearOverlays") {
		overlays_.ClearAll();
		return Ok();
	}

	if (fn == "ActiveInput") {
		if (input.empty() || !switcher_.setActive || !switcher_.setActive(input)) {
			return BadRequest("ActiveInput failed.");
		}
		return Ok();
	}

	if (fn == "PreviewInput") {
		if (input.empty() || !switcher_.setPreview || !switcher_.setPreview(input)) {
			return BadRequest("PreviewInput failed.");
		}
		return Ok();
	}

	if (fn == "AudioBusOn" || fn == "AudioBusOff") {
		const auto bus = AudioBusMatrix::BusFromName(value);
		if (!bus || input.empty()) {
			return BadRequest("AudioBus command requires valid Input and Value (M, A..G).");
		}
		const bool enabled = (fn == "AudioBusOn");
		if (!audio_.SetSourceBus(input, *bus, enabled)) {
			return BadRequest("AudioBus update failed.");
		}
		return Ok();
	}

	if (fn == "SetVolume") {
		const auto volume = ParseUint32(value);
		if (input.empty() || !volume || *volume > 100u) {
			return BadRequest("SetVolume requires Input and integer Value in 0..100.");
		}
		if (!switcher_.setVolume || !switcher_.setVolume(input, static_cast<uint8_t>(*volume))) {
			return BadRequest("SetVolume failed.");
		}
		return Ok();
	}

	return NotFound("Unknown Function: " + fn);
}

std::string VmixApiRouter::BuildStateXml() const
{
	std::string xml = "<vmix>\n";
	xml += "  <active>" + XmlEscape(switcher_.getActiveUuid ? switcher_.getActiveUuid() : "") + "</active>\n";
	xml += "  <preview>" + XmlEscape(switcher_.getPreviewUuid ? switcher_.getPreviewUuid() : "") + "</preview>\n";

	xml += "  <overlays>\n";
	for (uint8_t slot = 1; slot <= kOverlaySlotCount; ++slot) {
		const auto state = overlays_.GetSlot(slot);
		xml += "    <overlay number=\"" + std::to_string(slot) + "\"";
		if (state && state->active) {
			xml += ">" + XmlEscape(state->sourceUuid) + "</overlay>\n";
		} else {
			xml += " />\n";
		}
	}
	xml += "  </overlays>\n";

	xml += "  <inputs>\n";
	if (switcher_.listInputs) {
		for (const VmixInputSnapshot &item : switcher_.listInputs()) {
			xml += "    <input key=\"" + XmlEscape(item.uuid) + "\" number=\"" +
			       std::to_string(item.number) + "\" type=\"" + XmlEscape(item.type) + "\" title=\"" +
			       XmlEscape(item.title) + "\" muted=\"" + (item.muted ? "True" : "False") +
			       "\" volume=\"" + std::to_string(item.volume) + "\" />\n";
		}
	}
	xml += "  </inputs>\n";
	xml += "</vmix>\n";
	return xml;
}

} // namespace obs::vmix
