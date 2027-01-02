#include "../../frontend/vmix/ReplayController.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using namespace obs::vmix;

namespace {

void TestAnglesAndRecording()
{
	ReplayController replay;
	assert(!replay.StartRecording());
	assert(!replay.ConfigureAngle(0, "cam-1", "/nvme0/replay"));
	assert(!replay.ConfigureAngle(9, "cam-1", "/nvme0/replay"));
	assert(!replay.ConfigureAngle(1, "", "/nvme0/replay"));
	assert(!replay.ConfigureAngle(1, "cam-1", ""));

	// Distinct storage paths emulate multi-drive replay recording.
	assert(replay.ConfigureAngle(1, "cam-1", "/nvme0/replay"));
	assert(replay.ConfigureAngle(2, "cam-2", "/nvme1/replay"));
	assert(replay.ConfiguredAngleMask() == 0x03);
	assert(replay.StartRecording());
	assert(replay.IsRecording());

	assert(replay.SetActiveAngle(2));
	assert(replay.ActiveAngle() == 2);
	assert(!replay.SetActiveAngle(3));

	replay.SetQuadView(true);
	assert(replay.IsQuadView());
}

void TestClipsPlaybackAndSpeed()
{
	ReplayController replay;
	assert(replay.ConfigureAngle(1, "cam-1", "/nvme0"));
	assert(replay.ConfigureAngle(2, "cam-2", "/nvme1"));

	// MarkOut requires prior MarkIn and out > in.
	assert(!replay.MarkOut(5000, 0x03, "no-in"));
	replay.MarkIn(5000);
	assert(!replay.MarkOut(5000, 0x03, "zero-len"));
	assert(!replay.MarkOut(7000, 0x04, "unconfigured-angle"));

	const auto clip1 = replay.MarkOut(9000, 0x07, "Goal");
	assert(clip1.has_value());
	assert(replay.GetClip(*clip1)->angleMask == 0x03);
	assert(replay.GetClip(*clip1)->label == "Goal");

	// Underflow-safe CreateClipFromLast.
	const auto clip2 = replay.CreateClipFromLast(10000, 4000, 0x01, "Save");
	assert(clip2.has_value());
	assert(replay.GetClip(*clip2)->inMs == 0);
	assert(replay.GetClip(*clip2)->outMs == 4000);

	// Speed validation rejects out-of-range and NaN.
	assert(!replay.SetPlaybackSpeed(0.05));
	assert(!replay.SetPlaybackSpeed(1.5));
	assert(!replay.SetPlaybackSpeed(std::numeric_limits<double>::quiet_NaN()));
	assert(replay.SetPlaybackSpeed(0.5));
	assert(std::fabs(replay.PlaybackSpeed() - 0.5) < 1e-9);

	// Transport transitions and delete while playing.
	assert(!replay.Pause());
	assert(!replay.PlayClip(999));
	assert(replay.PlayClip(*clip1));
	assert(replay.TransportState() == ReplayTransportState::Playing);
	assert(replay.Pause());
	assert(replay.TransportState() == ReplayTransportState::Paused);
	assert(replay.DeleteClip(*clip1));
	assert(replay.TransportState() == ReplayTransportState::Live);
	assert(!replay.ActiveClipId().has_value());
	assert(replay.ClipCount() == 1);
}

} // namespace

int main()
{
	TestAnglesAndRecording();
	TestClipsPlaybackAndSpeed();
	std::cout << "test_replay_controller: all 2 test suites passed\n";
	return 0;
}
