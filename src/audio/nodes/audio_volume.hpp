/**
 * @file audio_volume.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief AudioVolume, the base of volumes that react to audio listeners
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_listener.hpp"

#include <toast/world/box.hpp>
#include <toast/world/volume.hpp>
#include <vector>

namespace audio {

/**
 * @brief A volume that knows which listeners are inside it
 *
 * Every frame it evaluates itself against every AudioListener, calls onAudioTargetEnter() and onAudioTargetExit() for
 * the ones that crossed, and then onVolumeTick(). It drives itself instead of going through
 * toast::Volume::evaluateTargets(), so `node_entered` and `node_exited` never fire on it.
 *
 * @see SnapshotVolume and AmbienceVolume
 */
class [[ToastNode, Hidden, Color("Beige")]] AudioVolume : public toast::Volume {
public:
	/**
	 * @brief Notes whether a target is inside
	 * @param target  Listener being evaluated
	 * @param weight  Multiplies the volume's own weight
	 * @return True when the resulting weight is above 0
	 */
	auto evaluateTarget(const toast::VolumeTarget& target, f32 weight = 1.0F) -> bool override;

	/// Called when a listener enters, blend zone included
	virtual void onAudioTargetEnter(const toast::VolumeTarget& /*target*/) { }

	/// Called when a listener leaves, or is destroyed while inside
	virtual void onAudioTargetExit(const toast::VolumeTarget& /*target*/) { }

	/// Forgets this frame's targets, before a new round
	void resetAccumulators() override;
	/// Reports the listeners that were inside and no longer are, after every target was evaluated
	void finalizeAccumulators();

	/**
	 * @brief Replaces the listeners to evaluate, AudioSystem calls it when they change
	 * @param listeners  Every live listener
	 */
	void setListeners(const std::vector<toast::Box<AudioListener>>& listeners);

protected:
	/**
	 * @brief Records a target, and reports it if it just entered
	 * @param target  Listener being evaluated
	 * @param inside  Whether it's inside now
	 * @return @p inside
	 */
	[[nodiscard]]
	auto trackTarget(const toast::VolumeTarget& target, bool inside) -> bool;
	/**
	 * @brief Tells whether any listener is inside
	 * @return True if there's at least one
	 */
	[[nodiscard]]
	auto hasListenersInside() const -> bool;

	/// Called once a frame, after every listener was evaluated
	virtual void onVolumeTick() { }

private:
	/// Lifecycle: registers with AudioSystem
	void begin();
	/// Lifecycle: unregisters from AudioSystem
	void end();
	/// Lifecycle: nothing at this level
	void onEnable();
	/// Lifecycle: nothing at this level
	void onDisable();
	/// Lifecycle: evaluates every listener and runs the callbacks
	void lateTick();

	/// What we know about one listener
	struct ListenerState {
		/// The listener's Box id
		usize key = 0;
		/// Its placement when it was last evaluated
		toast::VolumeTarget target;
		/// Whether it was inside then
		bool inside = false;
	};

	/// Listeners inside as of the last round
	std::vector<ListenerState> m_listeners_inside;
	/// Listeners evaluated in this round
	std::vector<ListenerState> m_pending_targets;
	/// Listeners to evaluate
	std::vector<toast::Box<AudioListener>> m_listeners;

	/// Key of the listener being evaluated, since VolumeTarget can't carry it
	usize m_evaluating = 0;
};

}
