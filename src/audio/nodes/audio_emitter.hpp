/**
 * @file audio_emitter.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioEmitter, the emitter without a position
 * @ingroup api_ext_fmod
 */

#pragma once

#include "../assets/audio_event.hpp"

#include <toast/assets/assets.hpp>
#include <toast/world/node.hpp>

namespace audio {

/**
 * @brief Plays an event that isn't anywhere in particular, such as UI or narration
 *
 * A 3D event works too, and is kept on the first listener.
 *
 * There's one instance per event in the whole game. Two of these nodes with the same event share it: playing the second
 * restarts the sound, and stopping either one stops it. Use audio::play() for sounds that should overlap.
 *
 * @see @ref manual_ext_fmod for the fields and signals
 */
class [[ToastNode, Color("Beige"), Icon("AudioStreamPlayer")]] AudioEmitter : public toast::Node {
public:
	/// Starts the event, or restarts it if it's already playing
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
	 * @brief Sets a parameter of the event, does nothing while stopped
	 * @param name   Parameter name
	 * @param value  New value
	 */
	[[Reflect]]
	void setParameter(std::string_view name, f32 value);
	/**
	 * @brief Sets a parameter of the event as 1 or 0, does nothing while stopped
	 * @param name   Parameter name
	 * @param value  True for 1, false for 0
	 */
	[[Reflect]]
	void setParameter(std::string_view name, bool value);
	/**
	 * @brief Tells whether the event is starting or playing, from any AudioEmitter
	 * @return True while it plays
	 */
	[[Reflect]]
	auto isPlaying() -> bool;

	/**
	 * @brief Changes the event, and leaves the old one playing if it was
	 * @param path  URI of a `.tae` asset
	 */
	void event(std::string_view path);
	/**
	 * @brief Changes the event, and leaves the old one playing if it was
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
	 * @brief Sets the volume, of the playing event too
	 * @param value  Clamped to 0..1
	 */
	[[Reflect]]
	void volume(f32 value);
	/**
	 * @brief Sets the pitch, of the playing event too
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

	/// Fires with the event's name on every play(), even if FMOD couldn't start it
	signals::Signal<std::string_view> audio_started;
	/// Fires with the event's name on every stop(), not when the event ends by itself
	signals::Signal<std::string_view> audio_stopped;
	/// Fires with the new state on every pause()
	signals::Signal<bool> audio_paused;

private:
	/// Flags a missing event (id 10)
	void updateInspectorMessages() override;
	/// Lifecycle: plays if #m_play_on_enable is on, but not in a scene that's being edited
	void onEnable();
	/// Lifecycle: stops the event
	void onDisable();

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
};

}
