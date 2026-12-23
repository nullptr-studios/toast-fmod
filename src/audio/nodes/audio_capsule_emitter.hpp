/**
 * @file audio_capsule_emitter.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief AudioCapsuleEmitter, the emitter that sounds from a capsule
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_emitter_base.hpp"

namespace audio {

/// Plays an event from the closest point of a capsule to the listener, such as a stretch of river or a pipe
class [[ToastNode, Color("Beige"), Icon("AudioStreamPlayer")]] AudioCapsuleEmitter : public AudioEmitterBase {
	/// updateInspectorMessages() checks the shape there
	friend class AudioEmitterBase;

public:
	/**
	 * @brief Sets the radius
	 * @param value  Meters
	 */
	void radius(f32 value);
	/**
	 * @brief Sets half the length of the segment inside the capsule
	 * @param value  Meters
	 */
	void halfHeight(f32 value);

protected:
	/**
	 * @brief Returns the closest point of the capsule
	 * @param listener  World position of the listener
	 * @return World position on or in the capsule, the listener's own when it's inside
	 */
	auto emitterPosition(const glm::vec3& listener) -> glm::vec3 override;

	/// Radius in meters, the node's scale doesn't change it
	[[Reflect, Range(0.0, 100.0)]]
	f32 m_radius = 0.5F;

	/// Distance from the center to each end of the segment along the node's forward, the caps go past it by the radius
	[[Reflect, Range(0.0, 100.0)]]
	f32 m_half_height = 1.0F;
};

}
