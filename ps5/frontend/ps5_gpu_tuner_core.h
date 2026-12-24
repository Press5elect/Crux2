// Crux2 - the GPU tuner's measuring: which of a few ways of working the same picture off takes the graphics
// chip less time in this game (ps5_gpu_tuner.h has the ways and the runtime; this part has no PCSX2 in it).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// One way at a time is tried on top of those already kept, in short turns: without it, with it, with it,
// without it, and so on. A scene that grows heavier or lighter meanwhile weighs on both sides alike, and only
// neighbouring turns are compared. It is kept when the middle of all the comparisons is at least KEEP_GAIN
// faster and three in four of them say so; anything less is left as it was.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

class PS5GpuTunerCore
{
public:
	static constexpr uint32_t SETTLE_FRAMES = 6;  // after a change: frames still on their way with the old way
	static constexpr uint32_t COUNT_FRAMES = 18;  // measured (even: a 30 fps game draws every other one)
	static constexpr uint32_t PAIRS = 16;         // comparisons for each way
	static constexpr uint32_t WARM_FRAMES = 240;  // a way with shaders of its own: time to have them made
	static constexpr float KEEP_GAIN = 0.015f;

	struct Result
	{
		uint32_t bit = 0;
		bool kept = false;
		float without_ms = 0, with_ms = 0; // the average of all turns
		float gain = 0;                    // the middle comparison: 0.05 is 5% less time
		uint32_t faster = 0;               // comparisons that found it faster, of PAIRS
	};

	/// Tries the bits of `ways`, lowest first; those of `with_shaders` get WARM_FRAMES before they are measured.
	void Start(uint32_t ways, uint32_t with_shaders)
	{
		*this = {};
		m_left = ways;
		m_with_shaders = with_shaders;
		Next();
	}

	bool Running() const { return m_bit != 0; }
	/// The ways to use for the next frame.
	uint32_t Ways() const { return m_kept | (m_warm != 0 || (m_bit != 0 && TurnHasWay()) ? m_bit : 0); }
	uint32_t Kept() const { return m_kept; }
	/// The way being tried (0: none).
	uint32_t Trying() const { return m_bit; }

	/// A frame was shown. `steady`: it says something (the game running at normal speed, no shaders being made);
	/// a frame that does not starts the turn again. True when a way was decided (`Last` has it).
	bool Frame(float gpu_ms, bool steady)
	{
		if (!Running())
			return false;
		if (m_warm != 0)
		{
			// Shaders still being made keep the last of the warm-up from running out.
			if (steady)
				m_warm--;
			else
				m_warm = std::max(m_warm, SETTLE_FRAMES);
			return false;
		}
		if (!steady)
		{
			m_frame = 0;
			m_sum = 0;
			return false;
		}
		if (m_frame++ < SETTLE_FRAMES)
			return false;
		m_sum += gpu_ms;
		if (m_frame < SETTLE_FRAMES + COUNT_FRAMES)
			return false;

		m_turn_ms[TurnHasWay() ? 1 : 0] = static_cast<float>(m_sum / COUNT_FRAMES);
		m_frame = 0;
		m_sum = 0;
		if ((m_turn++ & 1) == 0)
			return false;

		// Both sides of a comparison are there. One with nothing drawn says nothing: made again.
		if (m_turn_ms[0] < 0.5f || m_turn_ms[1] < 0.5f)
		{
			m_turn -= 2;
			return false;
		}
		m_ratio[m_pairs++] = m_turn_ms[1] / m_turn_ms[0];
		m_total[0] += m_turn_ms[0];
		m_total[1] += m_turn_ms[1];
		if (m_pairs < PAIRS)
			return false;
		Decide();
		return true;
	}

	const Result& Last() const { return m_last; }

private:
	// Turns in the order without, with, with, without.
	bool TurnHasWay() const { return ((m_turn + 1) & 2) != 0; }

	void Next()
	{
		m_bit = m_left & (~m_left + 1);
		m_left &= ~m_bit;
		m_warm = (m_bit & m_with_shaders) ? WARM_FRAMES : 0;
		m_frame = m_turn = m_pairs = 0;
		m_sum = 0;
		m_total = {};
	}

	void Decide()
	{
		std::array<float, PAIRS> sorted = m_ratio;
		std::sort(sorted.begin(), sorted.end());
		m_last = {};
		m_last.bit = m_bit;
		m_last.without_ms = static_cast<float>(m_total[0] / PAIRS);
		m_last.with_ms = static_cast<float>(m_total[1] / PAIRS);
		m_last.gain = 1.0f - (sorted[PAIRS / 2 - 1] + sorted[PAIRS / 2]) * 0.5f;
		m_last.faster = static_cast<uint32_t>(std::count_if(sorted.begin(), sorted.end(), [](float r) { return r < 1.0f; }));
		m_last.kept = m_last.gain >= KEEP_GAIN && m_last.faster * 4 >= PAIRS * 3;
		if (m_last.kept)
			m_kept |= m_bit;
		Next();
	}

	uint32_t m_left = 0, m_with_shaders = 0, m_kept = 0, m_bit = 0;
	uint32_t m_warm = 0, m_frame = 0, m_turn = 0, m_pairs = 0;
	double m_sum = 0;
	std::array<double, 2> m_total{};
	std::array<float, 2> m_turn_ms{};
	std::array<float, PAIRS> m_ratio{};
	Result m_last;
};
