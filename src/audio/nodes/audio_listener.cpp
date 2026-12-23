/**
 * @file audio_listener.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_listener.hpp"

#include "../audio_system.hpp"

#include <glm/gtc/quaternion.hpp>
#include <toast/log.hpp>
#include <toast/time.hpp>

namespace audio {

void AudioListener::index(i32 value) {
	TOAST_INFO("Audio", "Index from Listener {} changed from {} to {}", name(), m_index, value);
	m_index = value;
	m_has_prev = false;
}

void AudioListener::weight(f32 value) {
	m_weight = value;
	m_weight_changed = true;
}

void AudioListener::begin() {
	m_prev_position = world_position;
	m_prev_rotation = glm::eulerAngles(world_rotation);
	m_has_prev = false;
	if (AudioSystem::exists()) {
		AudioSystem::get().registerListener(*this);
	}
}

void AudioListener::end() {
	if (AudioSystem::exists()) {
		AudioSystem::get().unregisterListener(*this);
	}
}

void AudioListener::lateTick() {
	if (!AudioSystem::exists()) {
		return;
	}
	auto& sys = AudioSystem::get();

	sys.setListenerPosition(m_index, world_position);

	// velocity for doppler
	const glm::vec3 pos = world_position;
	const glm::vec3 rot = glm::eulerAngles(world_rotation);
	glm::vec3 velocity {0.0F};
	if (Time::delta() > 0.0) {
		velocity = (pos - m_prev_position) / static_cast<f32>(Time::delta());
	}

	if (m_weight_changed) {
		sys.updateListenerWeight(m_index, m_weight);
		m_weight_changed = false;
	}

	if (m_has_prev && pos == m_prev_position && rot == m_prev_rotation) {
		return;    // no need to update the fmod position
	}

	const std::optional<glm::vec3> attenuation =
	    attenuation_override.exists() ? std::optional {attenuation_override->position} : std::nullopt;
	sys.updateListenerAttributes(m_index, pos, velocity, forward(), up(), attenuation);

	m_prev_position = pos;
	m_prev_rotation = rot;
	m_has_prev = true;
}

}
