/**
 * @file audio_snapshot_volume.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief SnapshotVolume, a mixer snapshot that applies in a region
 * @ingroup api_ext_fmod
 */

#pragma once

#include "../assets/audio_snapshot.hpp"
#include "audio_volume.hpp"

namespace audio {

/**
 * @brief Fades a snapshot in while a listener is inside, for a muffled cave or an underwater mix
 *
 * The intensity goes towards the weight of the listener deepest inside, so the volume's blend distance works as a
 * soft edge. Two volumes with the same snapshot fight over it.
 */
class [[ToastNode, Color("Beige"), Icon("Area")]] SnapshotVolume : public AudioVolume {
public:
	/**
	 * @brief Keeps the highest weight of this round
	 * @param target  Listener being evaluated
	 * @param weight  Multiplies the volume's own weight
	 * @return True when the resulting weight is above 0
	 */
	auto evaluateTarget(const toast::VolumeTarget& target, f32 weight = 1.0F) -> bool override;

	/// Clears the weight, before a new round
	void resetAccumulators() override;

	/**
	 * @brief Does nothing, the weight is all that matters here
	 * @param target  Listener that entered, not used
	 */
	void onAudioTargetEnter(const toast::VolumeTarget& target) override;
	/**
	 * @brief Does nothing, the weight is all that matters here
	 * @param target  Listener that left, not used
	 */
	void onAudioTargetExit(const toast::VolumeTarget& target) override;

private:
	/// Flags a missing snapshot (id 15) and negative fade times (id 16)
	void updateInspectorMessages() override;
	/// Moves the intensity towards the weight, and starts or stops the snapshot
	void onVolumeTick() override;
	/// Lifecycle: picks the snapshot up again at the intensity it had
	void onEnable();
	/// Lifecycle: stops the snapshot
	void onDisable();

	/// Snapshot to apply
	[[Reflect]]
	assets::Handle<AudioSnapshot> m_snapshot;

	/// Seconds to go from 0 to full intensity
	[[Reflect, Unit("s")]]
	f32 m_fade_in = 0.2F;

	/// Seconds to go from full intensity to 0
	[[Reflect, Unit("s")]]
	f32 m_fade_out = 0.2F;

	/// Highest weight of any listener this frame, where the intensity is heading
	f32 m_accumulated_weight = 0.0F;
	/// Intensity last sent to FMOD, 0 to 1
	f32 m_current_intensity = 0.0F;
};

}
