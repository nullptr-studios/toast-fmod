/**
 * @file audio_volume.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_volume.hpp"

#include "../audio_system.hpp"
#include "audio_listener.hpp"

#include <algorithm>

namespace audio {

void AudioVolume::begin() {
	if (AudioSystem::exists()) {
		AudioSystem::get().registerVolume(*this);
	}
}

void AudioVolume::end() {
	if (AudioSystem::exists()) {
		AudioSystem::get().unregisterVolume(*this);
	}
}

auto AudioVolume::evaluateTarget(const toast::VolumeTarget& target, f32 weight) -> bool {
	return trackTarget(target, calculateWeight(target) * weight > 0.0F);
}

void AudioVolume::onEnable() { }

void AudioVolume::onDisable() { }

void AudioVolume::setListeners(const std::vector<toast::Box<AudioListener>>& listeners) {
	m_listeners = listeners;
}

void AudioVolume::resetAccumulators() {
	m_pending_targets.clear();
}

auto AudioVolume::hasListenersInside() const -> bool {
	return not m_listeners_inside.empty();
}

auto AudioVolume::trackTarget(const toast::VolumeTarget& target, bool inside) -> bool {
	const usize key = m_evaluating;

	auto pending = std::ranges::find_if(m_pending_targets, [key](const ListenerState& state) { return state.key == key; });
	if (pending == m_pending_targets.end()) {
		m_pending_targets.push_back({key, target, inside});
	} else {
		pending->target = target;
		pending->inside = inside;
	}

	auto active = std::ranges::find_if(m_listeners_inside, [key](const ListenerState& state) { return state.key == key; });
	if (inside) {
		if (active == m_listeners_inside.end()) {
			m_listeners_inside.push_back({key, target, true});
			onAudioTargetEnter(target);
		} else {
			active->target = target;
			active->inside = true;
		}
	}

	return inside;
}

void AudioVolume::finalizeAccumulators() {
	for (auto it = m_listeners_inside.begin(); it != m_listeners_inside.end();) {
		auto pending = std::ranges::find_if(m_pending_targets, [&it](const ListenerState& state) { return state.key == it->key; });

		if (pending == m_pending_targets.end() || not pending->inside) {
			const ListenerState exiting = pending != m_pending_targets.end() ? *pending : *it;
			it = m_listeners_inside.erase(it);
			onAudioTargetExit(exiting.target);
		} else {
			it->target = pending->target;
			++it;
		}
	}
}

void AudioVolume::lateTick() {
	resetAccumulators();

	for (auto& listener : m_listeners) {
		if (!listener.exists()) {
			continue;
		}

		m_evaluating = listener.rid();
		const toast::VolumeTarget target {
		  .source = {},
		  .position = listener->world_position,
		  .forward = listener->forward(),
		};
		evaluateTarget(target);
	}
	m_evaluating = 0;

	finalizeAccumulators();
	onVolumeTick();
}

}
