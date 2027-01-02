#include "../../frontend/vmix/PtzController.hpp"

#include <cassert>
#include <iostream>
#include <vector>

using namespace obs::vmix;

namespace {

void TestViscaPacketEncodingAndSequence()
{
	PtzController ptz;

	const auto pan = ptz.EncodePanTilt(PtzPanDirection::Right, 12, PtzTiltDirection::Up, 8);
	assert(pan.has_value());
	const std::vector<uint8_t> expectedPan = {
		0x01, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x01,
		0x81, 0x01, 0x06, 0x01, 12,   8,    0x02, 0x01, 0xFF,
	};
	assert(*pan == expectedPan);

	const auto home = ptz.EncodeHome();
	assert(home.has_value());
	const std::vector<uint8_t> expectedHome = {
		0x01, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x02,
		0x81, 0x01, 0x06, 0x04, 0xFF,
	};
	assert(*home == expectedHome);

	const auto zoomIn = ptz.EncodeZoom(PtzZoomDirection::Tele, 5);
	assert(zoomIn.has_value());
	assert((*zoomIn)[7] == 0x03);
	assert((*zoomIn)[12] == 0x25);

	const auto zoomOut = ptz.EncodeZoom(PtzZoomDirection::Wide, 3);
	assert(zoomOut.has_value());
	assert((*zoomOut)[12] == 0x33);

	const auto store = ptz.EncodePresetStore(7);
	assert(store.has_value());
	assert((*store)[12] == 0x01 && (*store)[13] == 7);

	const auto recall = ptz.EncodePresetRecall(7);
	assert(recall.has_value());
	assert((*recall)[12] == 0x02 && (*recall)[13] == 7);
	assert(ptz.NextSequenceNumber() == 7);

	// Invalid parameters rejected without consuming sequence numbers.
	assert(!ptz.EncodePanTilt(PtzPanDirection::Left, 0, PtzTiltDirection::Stop, 1));
	assert(!ptz.EncodePanTilt(PtzPanDirection::Left, 25, PtzTiltDirection::Stop, 1));
	assert(!ptz.EncodePanTilt(PtzPanDirection::Left, 1, PtzTiltDirection::Stop, 21));
	assert(!ptz.EncodePanTilt(static_cast<PtzPanDirection>(0), 1, PtzTiltDirection::Stop, 1));
	assert(!ptz.EncodeZoom(PtzZoomDirection::Tele, 8));
	assert(!ptz.EncodeZoom(static_cast<PtzZoomDirection>(0), 0));
	assert(!ptz.EncodePresetStore(128));
	assert(!ptz.EncodePresetRecall(128));
	assert(ptz.NextSequenceNumber() == 7);
}

void TestPresetLabels()
{
	PtzController ptz;
	assert(!ptz.SetPresetLabel("", 1, "Wide"));
	assert(!ptz.SetPresetLabel("cam-ptz", 128, "Invalid"));
	assert(!ptz.SetPresetLabel("cam-ptz", 1, ""));

	assert(ptz.SetPresetLabel("cam-ptz", 5, "Podium"));
	assert(ptz.SetPresetLabel("cam-ptz", 1, "Wide Shot"));
	assert(ptz.GetPresetLabel("cam-ptz", 5) == "Podium");
	assert(!ptz.GetPresetLabel("cam-ptz", 2).has_value());

	const auto list = ptz.ListPresets("cam-ptz");
	assert(list.size() == 2);
	assert(list[0].index == 1 && list[0].label == "Wide Shot");
	assert(list[1].index == 5 && list[1].label == "Podium");

	assert(ptz.RemovePreset("cam-ptz", 1));
	assert(!ptz.RemovePreset("cam-ptz", 1));
	assert(ptz.ListPresets("cam-ptz").size() == 1);
}

} // namespace

int main()
{
	TestViscaPacketEncodingAndSequence();
	TestPresetLabels();
	std::cout << "test_ptz_controller: all 2 test suites passed\n";
	return 0;
}
