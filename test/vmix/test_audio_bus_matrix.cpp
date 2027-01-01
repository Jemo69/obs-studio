#include "../../frontend/vmix/AudioBusMatrix.hpp"

#include <cassert>
#include <iostream>

using namespace obs::vmix;

namespace {

void TestBusNamesAndPresets()
{
	assert(AudioBusMatrix::BusFromName("M") == AudioBus::Master);
	assert(AudioBusMatrix::BusFromName("Master") == AudioBus::Master);
	assert(AudioBusMatrix::BusFromName("A") == AudioBus::A);
	assert(AudioBusMatrix::BusFromName("G") == AudioBus::G);
	assert(!AudioBusMatrix::BusFromName("H").has_value());
	assert(AudioBusMatrix::BusName(AudioBus::D) == "D");
	assert(AudioBusMatrix::BusName(static_cast<AudioBus>(0)).empty());

	AudioBusMatrix matrix;
	assert(matrix.IsBusEnabled(AudioBus::Master));
	assert(!matrix.IsBusEnabled(AudioBus::A));
	assert(!matrix.SetBusEnabled(AudioBus::Master, false));
	assert(!matrix.SetBusEnabled(static_cast<AudioBus>(9), true));

	assert(matrix.ApplyBusPreset("DEFG"));
	assert(matrix.IsBusEnabled(AudioBus::Master));
	assert(!matrix.IsBusEnabled(AudioBus::A));
	assert(matrix.IsBusEnabled(AudioBus::D));
	assert(matrix.IsBusEnabled(AudioBus::E));
	assert(matrix.IsBusEnabled(AudioBus::F));
	assert(matrix.IsBusEnabled(AudioBus::G));

	assert(!matrix.ApplyBusPreset("UNKNOWN"));
	assert(matrix.IsBusEnabled(AudioBus::G));

	assert(matrix.ApplyBusPreset("ALL"));
	assert(matrix.EnabledBusMask() == kAllAudioBusBits);
}

void TestSourceRoutingAndEffectiveMask()
{
	AudioBusMatrix matrix;
	assert(!matrix.RegisterSource(""));
	assert(matrix.RegisterSource("host-mic"));
	assert(matrix.RegisterSource("music"));
	assert(!matrix.SetSourceBus("missing", AudioBus::A, true));
	assert(!matrix.SetSourceBus("host-mic", static_cast<AudioBus>(0), true));

	assert(matrix.SetSourceBus("host-mic", AudioBus::A, true));
	assert(matrix.IsSourceOnBus("host-mic", AudioBus::Master));
	assert(matrix.IsSourceOnBus("host-mic", AudioBus::A));
	// Bus A is disabled by default so it is masked out of the effective mixer mask.
	assert(matrix.GetEffectiveMixerMask("host-mic") == AudioBusMatrix::BusBit(AudioBus::Master));

	assert(matrix.SetBusEnabled(AudioBus::A, true));
	const uint8_t expected = static_cast<uint8_t>(AudioBusMatrix::BusBit(AudioBus::Master) |
						      AudioBusMatrix::BusBit(AudioBus::A));
	assert(matrix.GetEffectiveMixerMask("host-mic") == expected);

	assert(matrix.RemoveSource("music"));
	assert(!matrix.RemoveSource("music"));
	assert(!matrix.HasSource("music"));
}

void TestMixMinusSafetyAndRouting()
{
	AudioBusMatrix matrix;
	assert(matrix.ApplyBusPreset("ABCD"));
	assert(matrix.RegisterSource("host"));
	assert(matrix.RegisterSource("guest-1"));
	assert(matrix.RegisterSource("media"));

	// Master and unknown sources are rejected.
	assert(!matrix.ApplyMixMinus(AudioBus::Master, "guest-1"));
	assert(!matrix.ApplyMixMinus(AudioBus::A, "unknown"));
	assert(!matrix.ApplyMixMinus(AudioBus::A, ""));

	// Pre-assign guest-1 to A to verify mix-minus clears it.
	assert(matrix.SetSourceBus("guest-1", AudioBus::A, true));
	assert(matrix.ApplyMixMinus(AudioBus::A, "guest-1"));

	assert(matrix.IsSourceOnBus("host", AudioBus::A));
	assert(matrix.IsSourceOnBus("media", AudioBus::A));
	assert(!matrix.IsSourceOnBus("guest-1", AudioBus::A));
	assert(matrix.IsSourceOnBus("guest-1", AudioBus::Master));
}

} // namespace

int main()
{
	TestBusNamesAndPresets();
	TestSourceRoutingAndEffectiveMask();
	TestMixMinusSafetyAndRouting();
	std::cout << "test_audio_bus_matrix: all 3 test suites passed\n";
	return 0;
}
