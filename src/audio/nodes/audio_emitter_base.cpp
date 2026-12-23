/**
 * @file audio_emitter_base.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_emitter_base.hpp"

#include "../audio_system.hpp"
#include "audio_box_emitter.hpp"
#include "audio_capsule_emitter.hpp"
#include "audio_sphere_emitter.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <toast/log.hpp>
#include <toast/time.hpp>

namespace audio {

void AudioEmitterBase::updateInspectorMessages() {
	static const toast::NodeMessage event_message {
	  .severity = toast::NodeMessage::warning,
	  .id = 10,
	  .text = "3D audio emitters require an AudioEvent",
	};
	static const toast::NodeMessage attenuation_message {
	  .severity = toast::NodeMessage::error,
	  .id = 11,
	  .text = "Attenuation distances must be non-negative",
	};
	static const toast::NodeMessage shape_message {
	  .severity = toast::NodeMessage::error,
	  .id = 12,
	  .text = "Audio emitter shape must be non-negative",
	};

	if (m_event.hasValue()) {
		removeInspectorMessage(event_message);
	} else {
		addInspectorMessage(event_message);
	}

	const bool valid_attenuation = !m_override_attenuation || (std::isfinite(m_min_distance) && std::isfinite(m_max_distance) &&
	                                                           m_min_distance >= 0.0F && m_max_distance >= m_min_distance);
	if (valid_attenuation) {
		removeInspectorMessage(attenuation_message);
	} else {
		addInspectorMessage(attenuation_message);
	}

	bool valid_shape = true;
	if (const auto sphere = box().as<AudioSphereEmitter>(); sphere.exists()) {
		valid_shape = std::isfinite(sphere->m_radius) && sphere->m_radius >= 0.0F;
	} else if (const auto capsule = box().as<AudioCapsuleEmitter>(); capsule.exists()) {
		valid_shape = std::isfinite(capsule->m_radius) && capsule->m_radius >= 0.0F && std::isfinite(capsule->m_half_height) &&
		              capsule->m_half_height >= 0.0F;
	} else if (const auto cube = box().as<AudioBoxEmitter>(); cube.exists()) {
		valid_shape = std::isfinite(cube->m_extents.x) && cube->m_extents.x >= 0.0F && std::isfinite(cube->m_extents.y) &&
		              cube->m_extents.y >= 0.0F && std::isfinite(cube->m_extents.z) && cube->m_extents.z >= 0.0F;
	}
	if (valid_shape) {
		removeInspectorMessage(shape_message);
	} else {
		addInspectorMessage(shape_message);
	}
}

void AudioEmitterBase::play() {
	if (!m_event.hasValue()) {
		TOAST_WARN("Audio", "{} ({}) has no audio event to play", name(), uid().get());
		return;
	}
	if (!AudioSystem::exists()) {
		return;
	}
	auto& sys = AudioSystem::get();
	if (m_instance_id != 0) {
		sys.stopEvent3D(m_instance_id, m_allow_fadeout);
	}
	m_instance_id = sys.playEvent3D(m_event->guid());
	if (m_instance_id != 0) {
		sys.setVolume(m_instance_id, m_volume);
		sys.setPitch(m_instance_id, m_pitch);
		update3DState();
		applyProperties();
		audio_started.fire(m_event->name());
	}
}

void AudioEmitterBase::stop() {
	if (m_instance_id != 0) {
		if (AudioSystem::exists()) {
			AudioSystem::get().stopEvent3D(m_instance_id, m_allow_fadeout);
		}
		m_instance_id = 0;
		audio_stopped.fire(m_event.hasValue() ? m_event->name() : std::string_view {});
	}
}

void AudioEmitterBase::pause(bool value) {
	if (m_instance_id != 0 && AudioSystem::exists()) {
		AudioSystem::get().pauseEvent(m_instance_id, value);
		audio_paused.fire(value);
	}
}

void AudioEmitterBase::setParameter(std::string_view name, f32 value) const {
	if (m_instance_id != 0 && AudioSystem::exists()) {
		AudioSystem::get().setParameter(m_instance_id, name, value);
	}
}

void AudioEmitterBase::setParameter(std::string_view name, bool value) const {
	if (m_instance_id != 0 && AudioSystem::exists()) {
		AudioSystem::get().setParameter(m_instance_id, name, value);
	}
}

auto AudioEmitterBase::isPlaying() const -> bool {
	if (m_instance_id == 0 || !AudioSystem::exists()) {
		return false;
	}
	return AudioSystem::get().isEventPlaying(m_instance_id);
}

void AudioEmitterBase::event(std::string_view path) {
	m_event = assets::load<AudioEvent>(path);
}

void AudioEmitterBase::event(toast::UID uid) {
	m_event = assets::load<AudioEvent>(uid);
}

void AudioEmitterBase::playOnEnable(bool value) {
	m_play_on_enable = value;
}

void AudioEmitterBase::allowFadeout(bool value) {
	m_allow_fadeout = value;
}

void AudioEmitterBase::dopplerScale(f32 value) {
	m_doppler_scale = value;
}

void AudioEmitterBase::calculateVelocity(bool value) {
	m_calculate_velocity = value;
}

void AudioEmitterBase::volume(f32 value) {
	m_volume = std::clamp(value, 0.0F, 1.0F);
	if (m_instance_id != 0 && AudioSystem::exists()) {
		AudioSystem::get().setVolume(m_instance_id, m_volume);
	}
}

void AudioEmitterBase::pitch(f32 value) {
	m_pitch = std::clamp(value, 0.5F, 2.0F);
	if (m_instance_id != 0 && AudioSystem::exists()) {
		AudioSystem::get().setPitch(m_instance_id, m_pitch);
	}
}

void AudioEmitterBase::overrideAttenuation(bool value) {
	m_override_attenuation = value;
	applyProperties();
}

void AudioEmitterBase::minDistance(f32 value) {
	m_min_distance = value;
	applyProperties();
}

void AudioEmitterBase::maxDistance(f32 value) {
	m_max_distance = value;
	applyProperties();
}

void AudioEmitterBase::applyProperties() const {
	if (m_instance_id == 0 || !AudioSystem::exists()) {
		return;
	}
	if (m_override_attenuation) {
		AudioSystem::get().set3DOverrideAttenuation(m_instance_id, m_min_distance, m_max_distance);
	}
}

void AudioEmitterBase::begin() {
	m_last_position = world_position;
}

void AudioEmitterBase::lateTick() {
	if (m_instance_id != 0 && isPlaying()) {
		update3DState();
		applyProperties();
	}
}

void AudioEmitterBase::update3DState() {
	auto& sys = AudioSystem::get();
	const auto listeners = sys.listenerPositions();

	const glm::vec3 transform_pos = world_position;
	glm::vec3 render_pos = transform_pos;
	f32 best_dist = std::numeric_limits<f32>::max();

	for (const auto& listener : listeners) {
		const glm::vec3 candidate = emitterPosition(listener);
		const f32 dist = glm::distance(listener, candidate);
		if (dist < best_dist) {
			best_dist = dist;
			render_pos = candidate;
		}
	}

	glm::vec3 vel {0.0F};
	if (m_calculate_velocity && Time::delta() > 0.0) {
		vel = (transform_pos - m_last_position) / static_cast<f32>(Time::delta());
		vel *= m_doppler_scale;
	}
	m_last_position = transform_pos;

	sys.set3DAttributes(m_instance_id, render_pos, vel, emitterForward(), emitterUp());
}

auto AudioEmitterBase::emitterPosition(const glm::vec3& /*listener*/) -> glm::vec3 {
	return world_position;
}

auto AudioEmitterBase::emitterForward() -> glm::vec3 {
	return forward();
}

auto AudioEmitterBase::emitterUp() -> glm::vec3 {
	return up();
}

void AudioEmitterBase::onEnable() {
	// onEnable also runs in the editor so only play in game
	if (m_play_on_enable && !(owner() != nullptr && owner()->isEditing())) {
		play();
	}
}

void AudioEmitterBase::onDisable() {
	stop();
}

}
