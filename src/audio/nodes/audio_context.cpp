/**
 * @file audio_context.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_context.hpp"

#include "../audio_system.hpp"

#include <algorithm>
#include <iterator>
#include <ranges>
#include <toast/log.hpp>

namespace audio {

namespace _detail {

/**
 * @brief Loads a bank asset into FMOD
 * @param bank  Asset to load
 * @return The bank and its event paths, null when the asset is empty or FMOD refused it
 */
auto loadBankOf(const assets::Handle<AudioBank>& bank) -> std::pair<FMOD_STUDIO_BANK*, std::vector<std::string>> {
	if (!bank.hasValue() || !AudioSystem::exists()) {
		return {nullptr, {}};
	}
	return AudioSystem::get().loadBank(bank->get());
}

/**
 * @brief Unloads a bank, if AudioSystem is still there
 * @param bank  Bank to unload, may be null
 */
void unloadBankOf(FMOD_STUDIO_BANK* bank) {
	if (AudioSystem::exists()) {
		AudioSystem::get().unloadBank(bank);
	}
}

}

using namespace _detail;

void AudioContext::updateInspectorMessages() {
	static const toast::NodeMessage message {
	  .severity = toast::NodeMessage::warning,
	  .id = 20,
	  .text = "AudioContext requires at least one AudioBank",
	};

	std::scoped_lock lock(m_load_lock);
	const bool has_bank = std::ranges::any_of(m_banks, [](const auto& bank) { return bank.hasValue(); });
	if (has_bank) {
		removeInspectorMessage(message);
	} else {
		addInspectorMessage(message);
	}
}

void AudioContext::addBank(const assets::Handle<AudioBank>& bank) {
	TOAST_INFO("Audio", "Added bank to AudioContext {}", name());
	std::scoped_lock lock(m_load_lock);
	m_banks.emplace_back(bank);
}

void AudioContext::removeBank(assets::Handle<AudioBank> bank) {
	TOAST_INFO("Audio", "Removed bank from AudioContext {}", name());
	std::scoped_lock lock(m_load_lock);

	if (auto it = std::ranges::find_if(m_loaded_banks, [&bank](const auto& v) { return v.first == bank; });
	    it != m_loaded_banks.end()) {
		unloadBankOf(it->second);
		m_loaded_banks.erase(it);
	}

	std::erase(m_banks, bank);
}

void AudioContext::reload() {
	TOAST_INFO("Audio", "Reloading {} banks on {}", m_banks.size(), name());
	std::scoped_lock lock(m_load_lock);

	TOAST_TRACE("Audio", "Unloading {} banks", m_loaded_banks.size());
	for (auto* bank : m_loaded_banks | std::views::values) {
		unloadBankOf(bank);
	}
	m_loaded_banks.clear();
	m_events.clear();

	for (const auto& b : m_banks) {
		auto [fmod_bank, events] = loadBankOf(b);
		m_loaded_banks.emplace_back(b, fmod_bank);
		std::ranges::copy(events, std::back_inserter(m_events));
	}
	TOAST_TRACE("Audio", "Loaded {} banks", m_loaded_banks.size());
}

void AudioContext::init() {
	std::scoped_lock lock(m_load_lock);
	for (const auto& b : m_banks) {
		auto [fmod_bank, events] = loadBankOf(b);
		m_loaded_banks.emplace_back(b, fmod_bank);
		std::ranges::copy(events, std::back_inserter(m_events));
	}

	TOAST_INFO("Audio", "Loaded {} banks to {}", m_loaded_banks.size(), name());
}

void AudioContext::destroy() {
	std::scoped_lock lock(m_load_lock);
	TOAST_INFO("Audio", "Unloaded {} banks from {}", m_loaded_banks.size(), name());
	for (auto* bank : m_loaded_banks | std::views::values) {
		unloadBankOf(bank);
	}
	m_loaded_banks.clear();
}

}
