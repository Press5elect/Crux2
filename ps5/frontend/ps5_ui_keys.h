// Crux2 - the controllers' buttons on their way to the interface.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The emulator hands every change of a button to ImGui, by a call queued to the graphics thread. Such a call
// waits until the thread that draws has nothing left to do (GSSplit::Drain), and a pad that says how hard its
// buttons are pressed (a DualShock 3) changes them up to a hundred times a second for as long as one is held:
// in SCES-53247 the two graphics threads stood still for each other 20 to 50 times a second. The interface asks
// only whether a button is down, so only that is passed on, and it is left here for the next picture of the
// interface to take (ImGuiManager::NewFrame): no call, no wait.
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <unordered_set>
#include <utility>
#include <vector>

class PS5UIKeys
{
public:
	struct Change
	{
		int key;
		int layout;
		bool down;
	};

	/// A button of a controller as it is now. `ask`: there is an interface to tell (without one the state is
	/// kept all the same, so that the next press is not taken for the one before it).
	void Note(uint32_t controller, int key, int layout, bool down, bool ask)
	{
		const uint64_t id = (static_cast<uint64_t>(controller) << 32) | static_cast<uint32_t>(key);
		const std::lock_guard lock(m_mutex);
		if (!(down ? m_down.insert(id).second : m_down.erase(id) != 0) || !ask)
			return;
		m_changes.push_back({key, layout, down});
		m_any.store(true, std::memory_order_release);
	}

	/// What changed since the last time, oldest first.
	std::vector<Change> Take()
	{
		if (!m_any.load(std::memory_order_acquire))
			return {};
		const std::lock_guard lock(m_mutex);
		m_any.store(false, std::memory_order_relaxed);
		return std::exchange(m_changes, {});
	}

private:
	std::mutex m_mutex;
	std::unordered_set<uint64_t> m_down;
	std::vector<Change> m_changes;
	std::atomic<bool> m_any{false};
};
