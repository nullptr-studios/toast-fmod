/**
 * @file audio_sphere_emitter.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief AudioSphereEmitter, the emitter that sounds from a sphere
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_emitter_base.hpp"

namespace audio {

/// Plays an event from the closest point of a sphere to the listener, such as a bonfire or a crowd
class [[ToastNode, Color("Beige"), Icon("AudioStreamPlayer")]] AudioSphereEmitter : public AudioEmitterBase {
	/// updateInspectorMessages() checks the shape there
	friend class AudioEmitterBase;

public:
	/**
	 * @brief Sets the radius
	 * @param value  Meters
	 */
	void radius(f32 value);

protected:
	/**
	 * @brief Returns the closest point of the sphere
	 * @param listener  World position of the listener
	 * @return World position on or in the sphere, the listener's own when it's inside
	 */
	auto emitterPosition(const glm::vec3& listener) -> glm::vec3 override;

	/// Radius in meters, the node's scale doesn't change it
	[[Reflect, Range(0.0, 100.0)]]
	f32 m_radius = 2.0F;
};

}
