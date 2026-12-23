/**
 * @file audio_snapshot_volume.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_snapshot_volume.hpp"

#include "../audio_system.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <toast/time.hpp>

namespace audio {

void SnapshotVolume::updateInspectorMessages() {
	Volume::updateInspectorMessages();
	static const toast::NodeMessage snapshot_message {
	  .severity = toast::NodeMessage::warning,
	  .id = 15,
	  .text = "SnapshotVolume requires an AudioSnapshot",
	};
	static const toast::NodeMessage fade_message {
	  .severity = toast::NodeMessage::error,
	  .id = 16,
	  .text = "Snapshot fade times must be non-negative",
	};

	if (m_snapshot.hasValue()) {
		removeInspectorMessage(snapshot_message);
	} else {
		addInspectorMessage(snapshot_message);
	}
	if (std::isfinite(m_fade_in) && m_fade_in >= 0.0F && std::isfinite(m_fade_out) && m_fade_out >= 0.0F) {
		removeInspectorMessage(fade_message);
	} else {
		addInspectorMessage(fade_message);
	}
}

auto SnapshotVolume::evaluateTarget(const toast::VolumeTarget& target, f32 weight) -> bool {
	const f32 w = calculateWeight(target) * weight;
	if (w > 0.0F) {
		m_accumulated_weight = std::max(m_accumulated_weight, w);
		return trackTarget(target, true);
	}
	return trackTarget(target, false);
}

void SnapshotVolume::resetAccumulators() {
	AudioVolume::resetAccumulators();
	m_accumulated_weight = 0.0F;
}

void SnapshotVolume::onAudioTargetEnter(const toast::VolumeTarget& /*target*/) { }

void SnapshotVolume::onAudioTargetExit(const toast::VolumeTarget& /*target*/) { }

void SnapshotVolume::onEnable() {
	if (!m_snapshot.hasValue() || m_current_intensity <= 0.0F || !AudioSystem::exists()) {
		return;
	}

	auto& sys = AudioSystem::get();
	sys.setSnapshotEnabled(m_snapshot->guid(), true);
	sys.setSnapshotIntensity(m_snapshot->guid(), m_current_intensity);
}

void SnapshotVolume::onDisable() {
	if (!m_snapshot.hasValue() || !AudioSystem::exists()) {
		return;
	}

	AudioSystem::get().setSnapshotEnabled(m_snapshot->guid(), false);
}

void SnapshotVolume::onVolumeTick() {
	if (!m_snapshot.hasValue() || !AudioSystem::exists()) {
		return;
	}

	auto& sys = AudioSystem::get();
	const std::string guid {m_snapshot->guid()};

	const f32 target = std::clamp(m_accumulated_weight, 0.0F, 1.0F);
	const f32 dt = static_cast<f32>(Time::delta());

	if (target > m_current_intensity) {
		if (m_fade_in > 0.001F) {
			m_current_intensity += dt / m_fade_in;
			m_current_intensity = std::min(m_current_intensity, target);
		} else {
			m_current_intensity = target;
		}
	} else if (target < m_current_intensity) {
		if (m_fade_out > 0.001F) {
			m_current_intensity -= dt / m_fade_out;
			m_current_intensity = std::max(m_current_intensity, target);
		} else {
			m_current_intensity = target;
		}
	}

	const bool enabled = m_current_intensity > 0.001F;
	sys.setSnapshotEnabled(guid, enabled);
	if (enabled) {
		sys.setSnapshotIntensity(guid, m_current_intensity);
	}
}

}
