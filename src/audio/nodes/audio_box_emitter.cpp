/**
 * @file audio_box_emitter.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_box_emitter.hpp"

namespace audio {

void AudioBoxEmitter::extents(glm::vec3 value) {
	m_extents = value;
}

auto AudioBoxEmitter::emitterPosition(const glm::vec3& listener) -> glm::vec3 {
	const glm::mat4 world = getWorldTransform();
	const glm::mat4 inv_world = glm::inverse(world);
	const glm::vec3 local_listener = glm::vec3(inv_world * glm::vec4(listener, 1.0F));
	const glm::vec3 half = m_extents * 0.5F;
	const glm::vec3 clamped = glm::clamp(local_listener, -half, half);
	return {world * glm::vec4(clamped, 1.0F)};
}

}
