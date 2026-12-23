/**
 * @file audio_ambience_volume.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_ambience_volume.hpp"

#include "../audio_system.hpp"

#include <algorithm>
#include <cmath>
#include <toast/time.hpp>

namespace audio {

void AmbienceVolume::updateInspectorMessages() {
	Volume::updateInspectorMessages();
	static const toast::NodeMessage events_message {
	  .severity = toast::NodeMessage::warning,
	  .id = 17,
	  .text = "AmbienceVolume requires one AudioEvent",
	};
	static const toast::NodeMessage interval_message {
	  .severity = toast::NodeMessage::error,
	  .id = 18,
	  .text = "Max must be at least Min",
	};

	const bool has_event = std::ranges::any_of(m_events, [](const auto& event) { return event.hasValue(); });
	if (has_event) {
		removeInspectorMessage(events_message);
	} else {
		addInspectorMessage(events_message);
	}
	if (std::isfinite(m_min_interval) && std::isfinite(m_max_interval) && m_min_interval >= 0.0F &&
	    m_max_interval >= m_min_interval) {
		removeInspectorMessage(interval_message);
	} else {
		addInspectorMessage(interval_message);
	}
}

auto AmbienceVolume::evaluateTarget(const toast::VolumeTarget& target, f32 weight) -> bool {
	return trackTarget(target, calculateWeight(target) * weight > 0.0F);
}

void AmbienceVolume::onAudioTargetEnter(const toast::VolumeTarget& /*target*/) {
	m_spawn_timer = 0.0F;
}

void AmbienceVolume::onAudioTargetExit(const toast::VolumeTarget& /*target*/) {
	if (!hasListenersInside()) {
		m_spawn_timer = 0.0F;
	}
}

void AmbienceVolume::onVolumeTick() {
	if (!hasListenersInside() || m_events.empty()) {
		m_spawn_timer = 0.0F;
		return;
	}

	m_spawn_timer -= static_cast<f32>(Time::delta());
	if (m_spawn_timer > 0.0F) {
		return;
	}

	spawnAmbience();
	scheduleNextSpawn();
}

void AmbienceVolume::spawnAmbience() {
	auto event = randomEvent();
	if (!event.hasValue() || !AudioSystem::exists()) {
		return;
	}

	auto& sys = AudioSystem::get();
	const u64 instance = sys.playEvent3D(event->guid());
	if (instance == 0) {
		return;
	}

	sys.set3DAttributes(instance, randomSpawnPosition(), {0.0F, 0.0F, 0.0F}, world_forward, world_up);
	sys.setVolume(instance, m_volume);
}

void AmbienceVolume::scheduleNextSpawn() {
	const f32 min_interval = std::max(0.0F, m_min_interval);
	const f32 max_interval = std::max(min_interval, m_max_interval);
	std::uniform_real_distribution<f32> dist(min_interval, max_interval);
	m_spawn_timer = dist(m_rng);
}

auto AmbienceVolume::randomEvent() -> assets::Handle<AudioEvent> {
	std::vector<assets::Handle<AudioEvent>> candidates;
	candidates.reserve(m_events.size());
	for (const auto& event : m_events) {
		if (event.hasValue()) {
			candidates.push_back(event);
		}
	}
	if (candidates.empty()) {
		return {};
	}

	std::uniform_int_distribution<usize> dist(0, candidates.size() - 1);
	return candidates[dist(m_rng)];
}

auto AmbienceVolume::randomSpawnPosition() -> glm::vec3 {
	if (isGlobal()) {
		return world_position;
	}

	std::uniform_real_distribution<f32> dist(-0.5F, 0.5F);
	const glm::vec3 local {
	  dist(m_rng),
	  dist(m_rng),
	  dist(m_rng),
	};
	return {getWorldTransform() * glm::vec4(local, 1.0F)};
}

}
