#include "../../frontend/vmix/StingerBank.hpp"

#include <cassert>
#include <iostream>

using namespace obs::vmix;

namespace {

void TestValidationRejectsBadInput()
{
	StingerBank bank;
	assert(!StingerBank::IsValidSlot(0));
	assert(!StingerBank::IsValidSlot(9));
	assert(StingerBank::IsValidSlot(1));
	assert(StingerBank::IsValidSlot(8));

	assert(!bank.Configure(0, "stinger-1", 1000, 500));
	assert(!bank.Configure(9, "stinger-1", 1000, 500));
	assert(!bank.Configure(1, "", 1000, 500));
	assert(!bank.Configure(1, "stinger-1", 0, 0));
	assert(!bank.Configure(1, "stinger-1", kMaxOverlayDurationMs + 1, 500));
	assert(!bank.Configure(1, "stinger-1", 800, 801));
	assert(!bank.Configure(1, "stinger-1", 800, 400, false, static_cast<StingerAudioFadeStyle>(0)));
	assert(!bank.Get(0).has_value());
	assert(!bank.IsConfigured(1));
	assert(bank.ConfiguredCount() == 0);
}

void TestConfigureOverwriteAndClear()
{
	StingerBank bank;
	assert(bank.Configure(1, "stinger-a", 1200, 600, true, StingerAudioFadeStyle::Crossfade));
	assert(bank.Configure(8, "stinger-b", 500, 500, false, StingerAudioFadeStyle::FadeOutFadeIn));
	assert(bank.ConfiguredCount() == 2);

	const StingerSlot s1 = bank.Get(1).value();
	assert(s1.configured);
	assert(s1.sourceUuid == "stinger-a");
	assert(s1.durationMs == 1200);
	assert(s1.cutPointMs == 600);
	assert(s1.audioMuted);
	assert(s1.audioFadeStyle == StingerAudioFadeStyle::Crossfade);

	// Invalid overwrite leaves existing slot intact.
	assert(!bank.Configure(1, "stinger-bad", 500, 700));
	assert(bank.Get(1)->sourceUuid == "stinger-a");

	// Clear returns false when already empty.
	assert(bank.Clear(1));
	assert(!bank.Clear(1));
	assert(!bank.IsConfigured(1));
	assert(bank.ConfiguredCount() == 1);

	assert(bank.ClearAll() == 1);
	assert(bank.ConfiguredCount() == 0);
}

} // namespace

int main()
{
	TestValidationRejectsBadInput();
	TestConfigureOverwriteAndClear();
	std::cout << "test_stinger_bank: all 2 test suites passed\n";
	return 0;
}
