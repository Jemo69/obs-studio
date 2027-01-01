#include "../../frontend/vmix/OverlayEngine.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace obs::vmix;

namespace {

struct RecordedCall {
	std::string op;
	uint32_t channel = 0;
	std::string sourceUuid;
	OverlayTransitionSpec transition;
};

struct Harness {
	std::vector<RecordedCall> calls;
	std::vector<OverlayEvent> events;
	bool nextShowResult = true;

	OverlayEngine MakeEngine()
	{
		OverlayChannelBackend backend;
		backend.show = [this](uint32_t channel, std::string_view sourceUuid,
				      const OverlayTransitionSpec &transition) {
			calls.push_back(RecordedCall{"show", channel, std::string(sourceUuid), transition});
			return nextShowResult;
		};
		backend.hide = [this](uint32_t channel, const OverlayTransitionSpec &transition) {
			calls.push_back(RecordedCall{"hide", channel, "", transition});
		};

		OverlayEngine engine(std::move(backend));
		engine.SetEventHandler([this](const OverlayEvent &event) { events.push_back(event); });
		return engine;
	}
};

void TestChannelMappingAndBounds()
{
	assert(!OverlayEngine::ChannelForSlot(0).has_value());
	assert(!OverlayEngine::ChannelForSlot(9).has_value());
	assert(OverlayEngine::ChannelForSlot(1).value() == 7);
	assert(OverlayEngine::ChannelForSlot(8).value() == 14);

	Harness h;
	OverlayEngine engine = h.MakeEngine();
	assert(!engine.Show(0, "src-a"));
	assert(!engine.Show(9, "src-a"));
	assert(!engine.Show(1, ""));
	assert(!engine.Hide(0));
	assert(!engine.Hide(1));
	assert(!engine.Toggle(0, "src-a"));
	assert(!engine.Toggle(1, ""));
	assert(!engine.GetSlot(0).has_value());
	assert(!engine.IsActive(9));
	assert(engine.ActiveCount() == 0);
	assert(h.calls.empty());
	assert(h.events.empty());
}

void TestTransitionValidationAndClamping()
{
	Harness h;
	OverlayEngine engine = h.MakeEngine();

	// Cut ignores nonzero duration.
	OverlayTransitionSpec cut{OverlayTransitionType::Cut, 999, 1};
	assert(engine.Show(1, "lower-third", cut));
	assert(engine.GetSlot(1)->transition.durationMs == 0);

	// Fade clamps duration to kMaxOverlayDurationMs.
	OverlayTransitionSpec longFade{OverlayTransitionType::Fade, kMaxOverlayDurationMs + 5000, 1};
	assert(engine.Show(2, "bug", longFade));
	assert(engine.GetSlot(2)->transition.durationMs == kMaxOverlayDurationMs);

	// Stinger rejects out-of-range bank indices.
	OverlayTransitionSpec badStinger0{OverlayTransitionType::Stinger, 400, 0};
	OverlayTransitionSpec badStinger9{OverlayTransitionType::Stinger, 400, 9};
	assert(!engine.Show(3, "wipe", badStinger0));
	assert(!engine.Show(3, "wipe", badStinger9));
	assert(!engine.IsActive(3));

	OverlayTransitionSpec okStinger{OverlayTransitionType::Stinger, 450, 8};
	assert(engine.Show(3, "wipe", okStinger));
	assert(engine.GetSlot(3)->transition.stingerIndex == 8);
	assert(engine.GetSlot(3)->transition.durationMs == 450);

	// Invalid enum value is rejected.
	OverlayTransitionSpec invalidType{static_cast<OverlayTransitionType>(0), 100, 1};
	assert(!engine.Show(4, "bad", invalidType));
	assert(!engine.IsActive(4));
}

void TestToggleReplaceAndIdempotency()
{
	Harness h;
	OverlayEngine engine = h.MakeEngine();

	assert(engine.Toggle(1, "src-a", {OverlayTransitionType::Fade, 300, 1}));
	assert(engine.IsActive(1));
	assert(engine.ActiveCount() == 1);
	assert(h.calls.size() == 1);
	assert(h.events.size() == 1);
	assert(h.events[0].type == OverlayEventType::OverlayIn);
	assert(h.events[0].channel == 7);

	// Repeating Show with identical source and transition is a no-op.
	assert(engine.Show(1, "src-a", {OverlayTransitionType::Fade, 300, 1}));
	assert(h.calls.size() == 1);
	assert(h.events.size() == 1);

	// Replacing with another source emits OverlayOut then OverlayIn.
	assert(engine.Show(1, "src-b", {OverlayTransitionType::Cut, 0, 1}));
	assert(engine.GetSlot(1)->sourceUuid == "src-b");
	assert(h.events.size() == 3);
	assert(h.events[1].type == OverlayEventType::OverlayOut);
	assert(h.events[1].sourceUuid == "src-a");
	assert(h.events[2].type == OverlayEventType::OverlayIn);
	assert(h.events[2].sourceUuid == "src-b");

	// Toggle with same source hides slot.
	assert(engine.Toggle(1, "src-b"));
	assert(!engine.IsActive(1));
	assert(engine.ActiveCount() == 0);
	assert(h.calls.back().op == "hide");
	assert(h.events.back().type == OverlayEventType::OverlayOut);
	assert(h.events.back().sourceUuid == "src-b");
}

void TestBackendFailureLeavesStateUnchanged()
{
	Harness h;
	OverlayEngine engine = h.MakeEngine();

	assert(engine.Show(4, "src-a"));
	assert(h.events.size() == 1);

	h.nextShowResult = false;
	assert(!engine.Show(4, "src-b"));
	assert(engine.IsActive(4));
	assert(engine.GetSlot(4)->sourceUuid == "src-a");
	assert(h.events.size() == 1);

	// Unconfigured backend fails cleanly instead of committing ghost state.
	OverlayEngine unattached(OverlayChannelBackend{});
	assert(!unattached.Show(1, "src-x"));
	assert(!unattached.IsActive(1));
}

void TestClearAllOrdering()
{
	Harness h;
	OverlayEngine engine = h.MakeEngine();

	assert(engine.Show(8, "top"));
	assert(engine.Show(2, "lower"));
	assert(engine.Show(5, "mid"));
	assert(engine.ActiveCount() == 3);

	h.events.clear();
	assert(engine.ClearAll() == 3);
	assert(engine.ActiveCount() == 0);
	assert(h.events.size() == 3);
	assert(h.events[0].slot == 2);
	assert(h.events[1].slot == 5);
	assert(h.events[2].slot == 8);
}

} // namespace

int main()
{
	TestChannelMappingAndBounds();
	TestTransitionValidationAndClamping();
	TestToggleReplaceAndIdempotency();
	TestBackendFailureLeavesStateUnchanged();
	TestClearAllOrdering();
	std::cout << "test_overlay_engine: all 5 test suites passed\n";
	return 0;
}
