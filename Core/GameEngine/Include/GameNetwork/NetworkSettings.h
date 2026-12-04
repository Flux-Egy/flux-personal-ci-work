// GeneralsX @feature Flux Build 05/12/2026 v1.5 netv2: ported from GeneralsOnline genonline-client (GPL-3.0-or-later like this project).
// Flux has no service that sends these (GeneralsOnline reads them from its service config), so the compiled-in
// defaults below are the values: GeneralsOnline's own defaults. Every client of a match uses the same ones.
#pragma once

#include <string>

#if defined(GENERALS_ONLINE)

struct NetworkSettings
{
	struct Send
	{
		std::string mode = "datagram";  // "reliable" = GNS retransmits, "datagram" = unreliable datagrams
		bool direct = false;            // Flux: no direct send (commands keep going through the packet router as in retail)
		int frames_per_packet = 2;      // send interval in frames
		int frames_per_packet_lossy = 1; // send interval in frames while the redundancy depth is above 0, 0 = keep the configured one
		bool flush_every_frame = true;  // flush GNS after each frame
		bool redundancy = true;         // repeat un-acked commands in packets that go out anyway
		int redundancy_window_ms = 0;   // wait before a command is repeated, 0 = max(2 x smoothed rtt, 100 ms)
		int redundancy_burst_ms = 150;  // longest burst of lost packets repaired, caps the depth
		bool fast_resend = true;        // resend after srtt + 2 x jitter (at most 400 ms) instead of 4 x jitter (at most 1 s)

		bool IsDatagram() const { return mode == "datagram"; }
	} send;
	struct InputDelay
	{
		bool controller = true;         // run ahead follows the arrival cushion of each player pair instead of the latency formula
		int margin_frames = 1;          // cushion frames each direction of a pair keeps spare
		int min_frames = 0;             // lowest run ahead, 0 = send interval frames + 3
		int max_frames = 64;            // run ahead cap in frames (128 = retail)
		bool fast_recovery = true;      // the run ahead falls a third of the excess per step, after an isolated spike to the recent need
		int decision_interval_ms = 1000;
		int fps_history_samples = 30;   // median of this many per-second FPS samples
		int slack_percent = 30;         // percent added to the measured round trip, also sets the start run ahead and the rating

		struct Formula
		{
			int latency_window_ms = 0;  // in-band round trip averaging window in ms, 0 = since the last decision
			int decrease_after_decisions = 20; // decisions in a row that must ask for less before the run ahead falls, 0 = follow at once (retail)
			bool repair_budget = true;  // add a send interval while a connection repeats commands
		} formula;
	} input_delay;
};

#endif
