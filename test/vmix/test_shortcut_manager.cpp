#include "../../frontend/vmix/ShortcutManager.hpp"

#include <cassert>
#include <iostream>

using namespace obs::vmix;

namespace {

void TestValidationAndStackedActions()
{
	ShortcutManager mgr;
	assert(!mgr.AddBinding("", "Function=Cut"));
	assert(!mgr.AddBinding("Space", ""));
	assert(!mgr.AddBinding("   ", "Function=Cut"));
	assert(!mgr.AddBinding("Space", "Function=Cut", static_cast<ShortcutScope>(0)));

	// Stacked actions on the same key fire in registration order.
	const auto a = mgr.AddBinding("Space", "Function=Cut", ShortcutScope::Global);
	const auto b = mgr.AddBinding("space", "Function=ClearOverlays", ShortcutScope::Global);
	assert(a.has_value() && b.has_value());

	const auto actions = mgr.Resolve(" SPACE ");
	assert(actions.size() == 2);
	assert(actions[0] == "Function=Cut");
	assert(actions[1] == "Function=ClearOverlays");

	// Local scope overrides Global scope for the same combo.
	assert(mgr.AddBinding("Space", "Function=Fade&Duration=300", ShortcutScope::Local));
	const auto overridden = mgr.Resolve("Space");
	assert(overridden.size() == 1);
	assert(overridden[0] == "Function=Fade&Duration=300");

	// Clearing Local restores Global fallback.
	assert(mgr.ClearScope(ShortcutScope::Local) == 1);
	assert(mgr.Resolve("Space").size() == 2);

	assert(mgr.RemoveBinding(*a));
	assert(!mgr.RemoveBinding(*a));
	assert(mgr.BindingCount() == 1);
}

} // namespace

int main()
{
	TestValidationAndStackedActions();
	std::cout << "test_shortcut_manager: passed\n";
	return 0;
}
