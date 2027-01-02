#include "../../frontend/vmix/MixInputManager.hpp"
#include "../../frontend/vmix/MultiCorderController.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace obs::vmix;

namespace {

void TestMultiCorderLifecycleAndBusRouting()
{
	std::vector<std::string> started;
	std::vector<std::string> stopped;
	bool failCam2 = true;

	IsoRecorderBackend backend;
	backend.start = [&](const IsoChannelConfig &cfg) {
		if (failCam2 && cfg.sourceUuid == "cam-2") {
			return false;
		}
		started.push_back(cfg.sourceUuid);
		return true;
	};
	backend.stop = [&](std::string_view uuid) { stopped.emplace_back(uuid); };

	MultiCorderController mc(std::move(backend));
	assert(!mc.ConfigureChannel("", "/iso", AudioBus::Master));
	assert(!mc.ConfigureChannel("cam-1", "", AudioBus::Master));
	assert(!mc.ConfigureChannel("cam-1", "/iso", static_cast<AudioBus>(0)));

	assert(mc.ConfigureChannel("cam-1", "/nvme0/iso", AudioBus::A, IsoContainer::Mkv, true));
	assert(mc.ConfigureChannel("cam-2", "/nvme1/iso", AudioBus::B, IsoContainer::Mp4, true));
	assert(mc.ConfigureChannel("cam-3", "/nvme2/iso", AudioBus::Master, IsoContainer::Mov, false));

	// Partial backend failure only marks succeeded channels recording.
	assert(mc.StartAll() == 1);
	assert(mc.ActiveCount() == 1);
	assert(mc.GetChannel("cam-1")->recording);
	assert(!mc.GetChannel("cam-2")->recording);
	assert(!mc.GetChannel("cam-3")->recording);

	// Cannot mutate audio bus or enabled flag while actively recording.
	assert(!mc.SetChannelAudioBus("cam-1", AudioBus::C));
	assert(!mc.SetChannelEnabled("cam-1", false));
	assert(mc.SetChannelAudioBus("cam-2", AudioBus::D));
	assert(mc.GetChannel("cam-2")->audioBus == AudioBus::D);

	// Retrying StartAll after backend recovers starts cam-2 without restarting cam-1.
	failCam2 = false;
	assert(mc.StartAll() == 1);
	assert(mc.ActiveCount() == 2);

	// Removing an active channel invokes stop.
	assert(mc.RemoveChannel("cam-2"));
	assert(stopped.size() == 1 && stopped[0] == "cam-2");
	assert(mc.StopAll() == 1);
	assert(mc.ActiveCount() == 0);
}

void TestMixInputManagerBoundsAndCut()
{
	MixInputManager mgr;
	assert(!MixInputManager::IsValidMixIndex(1));
	assert(!MixInputManager::IsValidMixIndex(17));
	assert(MixInputManager::IsValidMixIndex(2));
	assert(MixInputManager::IsValidMixIndex(16));

	assert(!mgr.CreateMix(1, "Main", "cam-1"));
	assert(!mgr.CreateMix(2, "", "cam-1"));
	assert(!mgr.CreateMix(2, "Stage", ""));
	assert(mgr.CreateMix(2, "Stage Feed", "cam-1", "cam-2"));
	assert(!mgr.CreateMix(2, "Duplicate", "cam-3"));

	assert(mgr.GetMix(2)->programUuid == "cam-1");
	assert(mgr.GetMix(2)->previewUuid == "cam-2");

	assert(mgr.Cut(2));
	assert(mgr.GetMix(2)->programUuid == "cam-2");
	assert(mgr.GetMix(2)->previewUuid == "cam-1");

	assert(mgr.SetPreview(2, "vset-1"));
	assert(mgr.Cut(2));
	assert(mgr.GetMix(2)->programUuid == "vset-1");

	assert(mgr.RemoveMix(2));
	assert(!mgr.RemoveMix(2));
	assert(mgr.MixCount() == 0);
}

} // namespace

int main()
{
	TestMultiCorderLifecycleAndBusRouting();
	TestMixInputManagerBoundsAndCut();
	std::cout << "test_multicorder_and_mix: all 2 test suites passed\n";
	return 0;
}
