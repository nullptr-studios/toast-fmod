/**
 * @file audio_emitter_base.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief AudioEmitterBase, what every emitter with a position in the world shares
 * @ingroup api_ext_fmod
 */

#pragma once

#include "../assets/audio_event.hpp"

#include <toast/assets/assets.hpp>
#include <toast/world/node_3d.hpp>

namespace audio {

/**
 * @brief Plays one event from a place in the world
 *
 * Each node has its own instance, unlike AudioEmitter. The subclasses only decide which point the sound comes from, by
 * overriding emitterPosition(): a point, or the closest point of a shape to the listener.
 *
 * It's `Hidden`, so you add AudioEmitter3D or one of the shapes instead.
 *
 * @see @ref manual_ext_fmod for the fields and signals
 */
class [[ToastNode, Hidden, Color("Beige"), Icon("AudioStreamPlayer")]] AudioEmitterBase : public toast::Node3D {
public:
	/// Starts the event, stopping the instance this node was already playing
	[[Reflect, Button]]
	void play();

	/// Stops the event, fading out if #m_allow_fadeout is on
	[[Reflect, Button]]
	void stop();

	/**
	 * @brief Pauses or resumes the event
	 * @param value  True to pause
	 */
	[[Reflect]]
	void pause(bool value);
	/**
	 * @brief Sets a parameter of the playing instance, does nothing while stopped
	 * @param name   Parameter name
	 * @param value  New value
	 */
	[[Reflect]]
	void setParameter(std::string_view name, f32 value) const;
	/**
	 * @brief Sets a parameter of the playing instance as 1 or 0, does nothing while stopped
	 * @param name   Parameter name
	 * @param value  True for 1, false for 0
	 */
	[[Reflect]]
	void setParameter(std::string_view name, bool value) const;
	/**
	 * @brief Tells whether this node's event is starting or playing
	 * @return True while it plays
	 */
	[[nodiscard, Reflect]]
	auto isPlaying() const -> bool;

	/**
	 * @brief Changes the event, heard from the next play()
	 * @param path  URI of a `.tae` asset
	 */
	void event(std::string_view path);
	/**
	 * @brief Changes the event, heard from the next play()
	 * @param uid  UID of an AudioEvent asset
	 */
	[[Reflect]]
	void event(toast::UID uid);
	/**
	 * @brief Sets whether it plays by itself when enabled
	 * @param value  New value
	 */
	[[Reflect]]
	void playOnEnable(bool value);
	/**
	 * @brief Sets the volume, of the playing instance too
	 * @param value  Clamped to 0..1
	 */
	[[Reflect]]
	void volume(f32 value);
	/**
	 * @brief Sets the pitch, of the playing instance too
	 * @param value  Clamped to 0.5..2
	 */
	[[Reflect]]
	void pitch(f32 value);
	/**
	 * @brief Sets whether stopping fades out
	 * @param value  New value
	 */
	[[Reflect]]
	void allowFadeout(bool value);

	/**
	 * @brief Scales the velocity FMOD computes doppler from
	 * @param value  1 is realistic, 0 turns doppler off
	 */
	[[Reflect]]
	void dopplerScale(f32 value);
	/**
	 * @brief Sets whether the node's movement is turned into a velocity
	 * @param value  False reports no velocity, so no doppler from the emitter
	 */
	[[Reflect]]
	void calculateVelocity(bool value);
	/**
	 * @brief Sets whether #m_min_distance and #m_max_distance replace the event's own
	 * @param value  Turning it off only takes effect at the next play()
	 */
	[[Reflect]]
	void overrideAttenuation(bool value);
	/**
	 * @brief Sets the distance up to which the event plays at full volume
	 * @param value  Meters, only used with the override on
	 */
	[[Reflect]]
	void minDistance(f32 value);
	/**
	 * @brief Sets the distance at which the attenuation ends
	 * @param value  Meters, only used with the override on
	 */
	[[Reflect]]
	void maxDistance(f32 value);

	/// Fires with the event's name when play() starts it
	signals::Signal<std::string_view> audio_started;
	/// Fires with the event's name when stop() runs, not when the event ends by itself
	signals::Signal<std::string_view> audio_stopped;
	/// Fires with the new state when pause() is called while playing
	signals::Signal<bool> audio_paused;

protected:
	/**
	 * @brief Returns where the sound comes from for a listener
	 * @param listener  World position of the listener
	 * @return World position, the node's own unless a subclass overrides it
	 */
	virtual auto emitterPosition(const glm::vec3& listener) -> glm::vec3;
	/**
	 * @brief Returns the direction the source faces
	 * @return Unit vector, the node's forward
	 */
	virtual auto emitterForward() -> glm::vec3;
	/**
	 * @brief Returns the source's up direction
	 * @return Unit vector, the node's up
	 */
	virtual auto emitterUp() -> glm::vec3;

private:
	/// Flags a missing event (id 10), bad attenuation distances (id 11) and a negative shape (id 12)
	void updateInspectorMessages() override;
	/// Lifecycle: plays if #m_play_on_enable is on, but not in a scene that's being edited
	void onEnable();
	/// Lifecycle: stops the event
	void onDisable();
	/// Lifecycle: starts measuring velocity from here
	void begin();
	/// Lifecycle: moves the playing instance after everything else moved
	void lateTick();
	/// Sends position, velocity and direction to FMOD, using the candidate closest to any listener
	void update3DState();
	/// Sends the attenuation override to FMOD, if it's on
	void applyProperties() const;

	/// Event to play
	[[Reflect, Name("Audio Event")]]
	assets::Handle<AudioEvent> m_event;

	/// Play when the node becomes enabled
	[[Reflect]]
	bool m_play_on_enable = false;

	/// Linear gain on top of the event's own
	[[Reflect, Range(0.0, 1.0)]]
	f32 m_volume = 1.0F;

	/// Pitch multiplier
	[[Reflect, Range(0.5, 2.0)]]
	f32 m_pitch = 1.0F;

	/// Let the event fade out when it's stopped
	[[Reflect]]
	bool m_allow_fadeout = true;

	/// Multiplies the velocity sent to FMOD
	[[Reflect, Range(0.0, 5.0)]]
	f32 m_doppler_scale = 1.0F;

	/// Work out the velocity from the node's movement
	[[Reflect]]
	bool m_calculate_velocity = true;

	/// Use the two distances below instead of the event's own
	[[Reflect, Group("Override Attenuation")]]
	bool m_override_attenuation = false;

	/// Meters up to which it plays at full volume
	[[Reflect, Group("Override Attenuation")]]
	f32 m_min_distance = 1.0F;

	/// Meters at which the attenuation ends
	[[Reflect, Group("Override Attenuation")]]
	f32 m_max_distance = 20.0F;

	/// AudioSystem id of the instance, 0 while stopped
	u64 m_instance_id = 0;
	/// Position last frame, for the velocity
	glm::vec3 m_last_position {0.0F};
};

}
