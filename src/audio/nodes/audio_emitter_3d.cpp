/**
 * @file audio_emitter_3d.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_emitter_3d.hpp"

namespace audio {

auto AudioEmitter3D::emitterPosition(const glm::vec3& /*listener*/) -> glm::vec3 {
	return world_position;
}

}
