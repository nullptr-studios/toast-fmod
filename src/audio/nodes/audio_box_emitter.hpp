/**
 * @file audio_box_emitter.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief AudioBoxEmitter, the emitter that sounds from a box
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_emitter_base.hpp"

namespace audio {

/// Plays an event from the closest point of a box to the listener, such as a waterfall or a wall of machines
class [[ToastNode, Color("Beige"), Icon("AudioStreamPlayer")]] AudioBoxEmitter : public AudioEmitterBase {
	/// updateInspectorMessages() checks the shape there
	friend class AudioEmitterBase;

public:
	/**
	 * @brief Sets the size of the box
	 * @param value  Full size on each local axis, scaled and rotated with the node
	 */
	void extents(glm::vec3 value);

protected:
	/**
	 * @brief Returns the closest point of the box
	 * @param listener  World position of the listener
	 * @return World position on or in the box, the listener's own when it's inside
	 */
	auto emitterPosition(const glm::vec3& listener) -> glm::vec3 override;

	/// Full size on each local axis, in meters before the node's scale
	[[Reflect]]
	glm::vec3 m_extents = glm::vec3 {1.0F};
};

}
