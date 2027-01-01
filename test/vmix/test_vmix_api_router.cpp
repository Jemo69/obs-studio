#include "../../frontend/vmix/VmixApiRouter.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace obs::vmix;

namespace {

struct Fixture {
	OverlayEngine overlays;
	AudioBusMatrix audio;
	std::string activeUuid = "cam-1";
	std::string previewUuid = "cam-2";
	uint32_t lastFadeMs = 0;
	uint8_t lastStinger = 0;
	uint8_t lastVolume = 100;

	Fixture()
		: overlays(OverlayChannelBackend{
			  [](uint32_t, std::string_view, const OverlayTransitionSpec &) { return true; },
			  [](uint32_t, const OverlayTransitionSpec &) {},
		  })
	{
		audio.ApplyBusPreset("ABCD");
		audio.RegisterSource("cam-1");
		audio.RegisterSource("cam-2");
	}

	VmixApiRouter MakeRouter()
	{
		VmixSwitcherBackend switcher;
		switcher.cut = [this](std::string_view input) {
			activeUuid = input.empty() ? previewUuid : std::string(input);
			return true;
		};
		switcher.fade = [this](std::string_view input, uint32_t durationMs) {
			lastFadeMs = durationMs;
			activeUuid = input.empty() ? previewUuid : std::string(input);
			return true;
		};
		switcher.stinger = [this](uint8_t index, std::string_view input) {
			lastStinger = index;
			activeUuid = input.empty() ? previewUuid : std::string(input);
			return true;
		};
		switcher.setActive = [this](std::string_view input) {
			activeUuid = std::string(input);
			return true;
		};
		switcher.setPreview = [this](std::string_view input) {
			previewUuid = std::string(input);
			return true;
		};
		switcher.setVolume = [this](std::string_view, uint8_t volume) {
			lastVolume = volume;
			return true;
		};
		switcher.getActiveUuid = [this]() { return activeUuid; };
		switcher.getPreviewUuid = [this]() { return previewUuid; };
		switcher.listInputs = [this]() {
			return std::vector<VmixInputSnapshot>{
				{1, "cam-1", "Host <A> & \"B\"", "Capture", false, lastVolume},
				{2, "cam-2", "Guest", "WebRTC", true, 80},
			};
		};
		return VmixApiRouter(overlays, audio, std::move(switcher));
	}
};

void TestSwitcherAndOverlayCommands()
{
	Fixture f;
	VmixApiRouter router = f.MakeRouter();

	assert(router.DispatchQuery("?Function=Cut").statusCode == 200);
	assert(f.activeUuid == "cam-2");

	assert(router.DispatchQuery("Function=Fade&Input=cam-1&Duration=750").statusCode == 200);
	assert(f.activeUuid == "cam-1");
	assert(f.lastFadeMs == 750);

	assert(router.DispatchQuery("Function=Stinger8&Input=cam-2").statusCode == 200);
	assert(f.lastStinger == 8);
	assert(router.DispatchQuery("Function=Stinger9&Input=cam-2").statusCode == 404);

	assert(router.DispatchQuery("Function=OverlayInput1In&Input=lower%20third").statusCode == 200);
	assert(f.overlays.GetSlot(1)->sourceUuid == "lower third");
	assert(router.DispatchQuery("Function=OverlayInput1&Input=lower+third").statusCode == 200);
	assert(!f.overlays.IsActive(1));

	assert(router.DispatchQuery("Function=OverlayInput2In&Input=bug").statusCode == 200);
	assert(router.DispatchQuery("Function=OverlayInput2Out").statusCode == 200);
	assert(!f.overlays.IsActive(2));

	assert(router.DispatchQuery("Function=OverlayInput3In&Input=logo").statusCode == 200);
	assert(router.DispatchQuery("Function=ClearOverlays").statusCode == 200);
	assert(f.overlays.ActiveCount() == 0);
}

void TestAudioValidationAndXmlEscaping()
{
	Fixture f;
	VmixApiRouter router = f.MakeRouter();

	assert(router.DispatchQuery("Function=AudioBusOn&Input=cam-1&Value=B").statusCode == 200);
	assert(f.audio.IsSourceOnBus("cam-1", AudioBus::B));
	assert(router.DispatchQuery("Function=AudioBusOff&Input=cam-1&Value=B").statusCode == 200);
	assert(!f.audio.IsSourceOnBus("cam-1", AudioBus::B));
	assert(router.DispatchQuery("Function=AudioBusOn&Input=cam-1&Value=Z").statusCode == 400);

	assert(router.DispatchQuery("Function=SetVolume&Input=cam-1&Value=42").statusCode == 200);
	assert(f.lastVolume == 42);
	assert(router.DispatchQuery("Function=SetVolume&Input=cam-1&Value=101").statusCode == 400);
	assert(router.DispatchQuery("Function=SetVolume&Input=cam-1&Value=abc").statusCode == 400);
	assert(router.DispatchQuery("Function=Fade&Duration=999999").statusCode == 400);
	assert(router.DispatchQuery("Function=%ZZ").statusCode == 400);
	assert(router.DispatchQuery("Function=DoesNotExist").statusCode == 404);

	assert(router.DispatchQuery("Function=OverlayInput4In&Input=title").statusCode == 200);
	const VmixApiResponse xmlResp = router.DispatchQuery("");
	assert(xmlResp.statusCode == 200);
	assert(xmlResp.contentType == "application/xml");
	assert(xmlResp.body.find("Host &lt;A&gt; &amp; &quot;B&quot;") != std::string::npos);
	assert(xmlResp.body.find("<overlay number=\"4\">title</overlay>") != std::string::npos);
	assert(xmlResp.body.find("<overlay number=\"1\" />") != std::string::npos);
}

} // namespace

int main()
{
	TestSwitcherAndOverlayCommands();
	TestAudioValidationAndXmlEscaping();
	std::cout << "test_vmix_api_router: all 2 test suites passed\n";
	return 0;
}
