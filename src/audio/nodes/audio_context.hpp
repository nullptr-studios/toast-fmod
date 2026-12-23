/**
 * @file audio_context.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioContext, the node that keeps banks loaded
 * @ingroup api_ext_fmod
 */

#pragma once

#include "../assets/audio_bank.hpp"

#include <mutex>
#include <string>
#include <toast/assets/assets.hpp>
#include <toast/world/node.hpp>
#include <utility>
#include <vector>

struct FMOD_STUDIO_BANK;

namespace audio {

/**
 * @brief Loads its banks when its scene loads and unloads them when it's destroyed
 *
 * Put one in every scene that needs banks besides the master bank, which is always loaded. The same bank in two living
 * contexts makes FMOD refuse the second load.
 */
class [[ToastNode, Color("Beige")]] AudioContext : public toast::Node {
public:
	/**
	 * @brief Adds a bank to the list, call reload() to load it
	 * @param bank  Bank to add
	 */
	void addBank(const assets::Handle<AudioBank>& bank);

	/**
	 * @brief Unloads a bank and removes it from the list
	 * @param bank  Bank to remove
	 */
	void removeBank(assets::Handle<AudioBank> bank);

	/// Unloads every bank and loads the current list
	[[Button("Reload Banks")]]
	void reload();

private:
	/// Flags a list without any bank (id 20)
	void updateInspectorMessages() override;
	/// Lifecycle: loads the banks, before any node of the scene begins
	void init();

	/// Lifecycle: unloads the banks, which stops their events
	void destroy();

	/// Banks to keep loaded
	[[Reflect]]
	std::vector<assets::Handle<AudioBank>> m_banks;
	/// Guards the lists, since init() can run on a loader thread
	std::mutex m_load_lock;

	/// Paths of every event in the loaded banks, to look at in the Inspector
	[[Reflect, ReadOnly]]
	std::vector<std::string> m_events;

	/// Every bank init() or reload() went through, with null for one FMOD refused
	std::vector<std::pair<assets::Handle<AudioBank>, FMOD_STUDIO_BANK*>> m_loaded_banks;
};

}
