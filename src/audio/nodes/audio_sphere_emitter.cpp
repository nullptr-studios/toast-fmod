/**
 * @file audio_sphere_emitter.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_sphere_emitter.hpp"

namespace audio {

void AudioSphereEmitter::radius(f32 value) {
	m_radius = value;
}

auto AudioSphereEmitter::emitterPosition(const glm::vec3& listener) -> glm::vec3 {
	const glm::vec3 center = world_position;
	const glm::vec3 diff = listener - center;
	const f32 dist = glm::length(diff);
	if (dist <= m_radius) {
		return listener;
	}
	return center + (diff / dist) * m_radius;
}

}
