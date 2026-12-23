/**
 * @file audio_ambience_volume.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief AmbienceVolume, random one-shots inside a region
 * @ingroup api_ext_fmod
 */

#pragma once

#include "../assets/audio_event.hpp"
#include "audio_volume.hpp"

#include <random>

namespace audio {

/**
 * @brief Plays random events at random spots of its box while a listener is inside, such as birds in a forest
 *
 * The first one plays as soon as a listener enters. After that it waits a random time between the two intervals. The
 * events have to be one-shots: nothing stops them, so a looping one plays forever.
 */
class [[ToastNode]] AmbienceVolume : public AudioVolume {
public:
	/**
	 * @brief Notes whether a target is inside
	 * @param target  Listener being evaluated
	 * @param weight  Multiplies the volume's own weight
	 * @return True when the resulting weight is above 0
	 */
	auto evaluateTarget(const toast::VolumeTarget& target, f32 weight = 1.0F) -> bool override;

	/**
	 * @brief Makes the next event play right away
	 * @param target  Listener that entered, not used
	 */
	void onAudioTargetEnter(const toast::VolumeTarget& target) override;
	/**
	 * @brief Resets the timer once nobody is inside
	 * @param target  Listener that left, not used
	 */
	void onAudioTargetExit(const toast::VolumeTarget& target) override;

private:
	/// Flags a list without any event (id 17) and intervals in the wrong order (id 18)
	void updateInspectorMessages() override;
	/// Counts down and plays the next event
	void onVolumeTick() override;

	/// Plays one random event at a random spot
	void spawnAmbience();
	/// Picks the wait until the next event
	void scheduleNextSpawn();
	/**
	 * @brief Picks one of the events that are loaded
	 * @return The event, empty when there are none
	 */
	auto randomEvent() -> assets::Handle<AudioEvent>;
	/**
	 * @brief Picks a spot inside the box
	 * @return World position, the node's own when the volume is global
	 */
	auto randomSpawnPosition() -> glm::vec3;

	/// Events to pick from, each one as likely as the others
	[[Reflect, Name("Audio Events")]]
	std::vector<assets::Handle<AudioEvent>> m_events;

	/// Shortest wait between two events, in seconds
	[[Reflect, Range(0.25, 30.0), Unit("s")]]
	f32 m_min_interval = 2.0F;

	/// Longest wait between two events, in seconds
	[[Reflect, Range(0.25, 60.0), Unit("s")]]
	f32 m_max_interval = 8.0F;

	/// Linear gain of every event it plays
	[[Reflect, Range(0.0, 1.0)]]
	f32 m_volume = 1.0F;

	/// Seconds until the next event
	f32 m_spawn_timer = 0.0F;
	/// Random source, seeded differently every run
	std::mt19937 m_rng {std::random_device {}()};
};

}
