/**
 * @file audio_emitter_3d.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief AudioEmitter3D, the emitter that sounds from a point
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_emitter_base.hpp"

namespace audio {

/// Plays an event from the node's own position
class [[ToastNode, Color("Beige"), Icon("AudioStreamPlayer")]] AudioEmitter3D : public AudioEmitterBase {
protected:
	/**
	 * @brief Returns the node's position, wherever the listener is
	 * @param listener  World position of the listener, not used
	 * @return World position of the node
	 */
	auto emitterPosition(const glm::vec3& listener) -> glm::vec3 override;
};

}
