#include "../../frontend/vmix/TriggerEngine.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace obs::vmix;

namespace {

void TestValidationAndImmediateExecution()
{
	std::vector<TriggerAction> executed;
	TriggerEngine engine([&executed](const TriggerAction &action) { executed.push_back(action); });

	assert(!engine.AddRule("", TriggerEventType::OnTransitionIn, {"Cut", "", ""}));
	assert(!engine.AddRule("cam-1", static_cast<TriggerEventType>(0), {"Cut", "", ""}));
	assert(!engine.AddRule("cam-1", TriggerEventType::OnTransitionIn, {"", "", ""}));
	assert(!engine.AddRule("cam-1", TriggerEventType::OnTransitionIn, {"Cut", "", ""}, kMaxTriggerDelayMs + 1));
	assert(engine.RuleCount() == 0);

	const auto id1 = engine.AddRule("cam-1", TriggerEventType::OnTransitionIn, {"AudioOn", "mic-1", ""});
	const auto id2 = engine.AddRule("cam-1", TriggerEventType::OnTransitionIn, {"OverlayInput1In", "title-1", ""});
	assert(id1.has_value() && id2.has_value() && *id1 != *id2);

	assert(engine.Fire("cam-1", TriggerEventType::OnTransitionIn, 1000) == 2);
	assert(executed.size() == 2);
	assert(executed[0].function == "AudioOn");
	assert(executed[1].function == "OverlayInput1In");
	assert(engine.PendingCount() == 0);
}

void TestDelayedOrderingAndCancellation()
{
	std::vector<std::string> executed;
	TriggerEngine engine([&executed](const TriggerAction &action) { executed.push_back(action.function); });

	const auto late = engine.AddRule("intro", TriggerEventType::OnTransitionIn, {"Late", "", ""}, 500);
	const auto early = engine.AddRule("intro", TriggerEventType::OnTransitionIn, {"Early", "", ""}, 200);
	const auto canceled = engine.AddRule("intro", TriggerEventType::OnTransitionIn, {"Canceled", "", ""}, 300);
	const auto sameTime = engine.AddRule("intro", TriggerEventType::OnTransitionIn, {"EarlySecond", "", ""}, 200);
	assert(late && early && canceled && sameTime);

	assert(engine.Fire("intro", TriggerEventType::OnTransitionIn, 1000) == 4);
	assert(engine.PendingCount() == 4);
	assert(executed.empty());

	// Removing a rule cancels its already-queued action.
	assert(engine.RemoveRule(*canceled));
	assert(!engine.RemoveRule(*canceled));
	assert(engine.PendingCount() == 3);

	assert(engine.Tick(1199) == 0);
	assert(engine.Tick(1200) == 2);
	assert(executed.size() == 2);
	assert(executed[0] == "Early");
	assert(executed[1] == "EarlySecond");

	assert(engine.Tick(1600) == 1);
	assert(executed[2] == "Late");
	assert(engine.PendingCount() == 0);
}

void TestOverlayIntegrationAndSourceRemoval()
{
	std::vector<std::string> executed;
	TriggerEngine trigger([&executed](const TriggerAction &action) { executed.push_back(action.function); });

	OverlayChannelBackend backend;
	backend.show = [](uint32_t, std::string_view, const OverlayTransitionSpec &) { return true; };
	backend.hide = [](uint32_t, const OverlayTransitionSpec &) {};

	OverlayEngine overlays(std::move(backend));
	uint64_t nowMs = 5000;
	overlays.SetEventHandler([&trigger, &nowMs](const OverlayEvent &event) {
		trigger.HandleOverlayEvent(event, nowMs);
	});

	assert(trigger.AddRule("lower-third", TriggerEventType::OnOverlayIn, {"AutoHide", "lower-third", ""}, 1000));
	assert(trigger.AddRule("lower-third", TriggerEventType::OnOverlayOut, {"LogHidden", "", ""}, 0));

	assert(overlays.Show(1, "lower-third"));
	assert(trigger.PendingCount() == 1);
	assert(trigger.Tick(6000) == 1);
	assert(executed.size() == 1);
	assert(executed[0] == "AutoHide");

	assert(overlays.Hide(1));
	assert(executed.size() == 2);
	assert(executed[1] == "LogHidden");

	assert(trigger.RemoveRulesForSource("lower-third") == 2);
	assert(trigger.RemoveRulesForSource("lower-third") == 0);
	assert(trigger.RuleCount() == 0);
}

void TestReEntrantTickSafety()
{
	std::vector<std::string> executed;
	TriggerEngine engine([&](const TriggerAction &action) {
		executed.push_back(action.function);
		if (action.function == "Step1") {
			engine.Fire("seq", TriggerEventType::OnCompletion, 2000);
		}
	});

	assert(engine.AddRule("seq", TriggerEventType::OnTransitionIn, {"Step1", "", ""}, 100));
	assert(engine.AddRule("seq", TriggerEventType::OnCompletion, {"Step2", "", ""}, 50));

	assert(engine.Fire("seq", TriggerEventType::OnTransitionIn, 1000) == 1);
	assert(engine.Tick(1100) == 1);
	assert(engine.PendingCount() == 1);
	assert(engine.Tick(2050) == 1);
	assert(executed.size() == 2);
	assert(executed[0] == "Step1");
	assert(executed[1] == "Step2");
}

} // namespace

int main()
{
	TestValidationAndImmediateExecution();
	TestDelayedOrderingAndCancellation();
	TestOverlayIntegrationAndSourceRemoval();
	TestReEntrantTickSafety();
	std::cout << "test_trigger_engine: all 4 test suites passed\n";
	return 0;
}
