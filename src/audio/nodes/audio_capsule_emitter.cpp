/**
 * @file audio_capsule_emitter.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_capsule_emitter.hpp"

namespace audio {

void AudioCapsuleEmitter::radius(f32 value) {
	m_radius = value;
}

void AudioCapsuleEmitter::halfHeight(f32 value) {
	m_half_height = value;
}

auto AudioCapsuleEmitter::emitterPosition(const glm::vec3& listener) -> glm::vec3 {
	const glm::vec3 center = world_position;
	const glm::vec3 axis = forward();
	const glm::vec3 a = center - axis * m_half_height;
	const glm::vec3 b = center + axis * m_half_height;

	const glm::vec3 ab = b - a;
	const f32 ab_len_sq = glm::dot(ab, ab);
	if (ab_len_sq == 0.0F) {
		return center;
	}

	const f32 t = glm::clamp(glm::dot(listener - a, ab) / ab_len_sq, 0.0F, 1.0F);
	const glm::vec3 closest_on_segment = a + t * ab;

	const glm::vec3 diff = listener - closest_on_segment;
	const f32 dist = glm::length(diff);
	if (dist <= m_radius) {
		return listener;
	}
	return closest_on_segment + (diff / dist) * m_radius;
}

}
