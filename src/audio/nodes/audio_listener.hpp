/**
 * @file audio_listener.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioListener, the ears of the game
 * @ingroup api_ext_fmod
 */

#pragma once

#include <optional>
#include <toast/world/node_3d.hpp>

namespace audio {

/**
 * @brief The place 3D sound is heard from, usually a child of the camera
 *
 * It's sent to FMOD in lateTick(), after everything moved, and only when it moved or turned.
 */
class [[ToastNode, Color("Beige"), Icon("AudioListener")]] AudioListener : public toast::Node3D {
public:
	/**
	 * @brief Changes which FMOD listener this is
	 * @param value  0 to 7
	 */
	void index(i32 value);
	/**
	 * @brief Sets how much this listener counts in the mix
	 * @param value  0 to 1
	 */
	void weight(f32 value);

private:
	/// Lifecycle: registers with AudioSystem
	void begin();
	/// Lifecycle: sends the placement to FMOD
	void lateTick();
	/// Lifecycle: unregisters from AudioSystem
	void end();

	/// Which FMOD listener this is, two nodes with the same index overwrite each other
	[[Reflect, Range(0, 7)]]
	i32 m_index = 0;

	/// How much it counts when there are several listeners
	[[Reflect, Range(0.0, 1.0)]]
	f32 m_weight = 1.0F;

	/// Node to measure distances from instead, such as the character in a third person game, read through its local position
	[[Reflect]]
	toast::Box<toast::Node3D> attenuation_override;

	/// The weight has to be sent on the next lateTick()
	bool m_weight_changed = true;

	/// Position last sent to FMOD
	glm::vec3 m_prev_position {0.0F};
	/// Rotation last sent to FMOD, as Euler angles
	glm::vec3 m_prev_rotation {0.0F};
	/// False until the first send, or after the index changed
	bool m_has_prev = false;
};

}
