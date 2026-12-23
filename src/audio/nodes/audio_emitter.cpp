/**
 * @file audio_emitter.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_emitter.hpp"

#include "../audio_system.hpp"

#include <algorithm>
#include <toast/log.hpp>

namespace audio {

void AudioEmitter::updateInspectorMessages() {
	static const toast::NodeMessage message {
	  .severity = toast::NodeMessage::warning,
	  .id = 10,
	  .text = "AudioEmitter requires an AudioEvent",
	};

	if (m_event.hasValue()) {
		removeInspectorMessage(message);
	} else {
		addInspectorMessage(message);
	}
}

void AudioEmitter::play() {
	if (!m_event.hasValue()) {
		TOAST_WARN("Audio", "{} ({}) has no audio event to play", name(), uid().get());
		return;
	}
	if (!AudioSystem::exists()) {
		return;
	}

	auto& sys = AudioSystem::get();
	const std::string_view guid_str = m_event->guid();

	sys.playEvent(guid_str);
	sys.setVolume(guid_str, m_volume);
	sys.setPitch(guid_str, m_pitch);
	audio_started.fire(m_event->name());
}

void AudioEmitter::stop() {
	if (!m_event.hasValue() || !AudioSystem::exists()) {
		return;
	}
	AudioSystem::get().stopEvent(m_event->guid(), m_allow_fadeout);
	audio_stopped.fire(m_event->name());
}

void AudioEmitter::pause(bool value) {
	if (!m_event.hasValue() || !AudioSystem::exists()) {
		return;
	}
	AudioSystem::get().pauseEvent(m_event->guid(), value);
	audio_paused.fire(value);
}

void AudioEmitter::setParameter(std::string_view name, f32 value) {
	if (!m_event.hasValue() || !AudioSystem::exists()) {
		return;
	}
	AudioSystem::get().setParameter(m_event->guid(), name, value);
}

void AudioEmitter::setParameter(std::string_view name, bool value) {
	if (!m_event.hasValue() || !AudioSystem::exists()) {
		return;
	}
	AudioSystem::get().setParameter(m_event->guid(), name, value);
}

auto AudioEmitter::isPlaying() -> bool {
	if (!m_event.hasValue() || !AudioSystem::exists()) {
		return false;
	}
	return AudioSystem::get().isEventPlaying(m_event->guid());
}

void AudioEmitter::event(std::string_view path) {
	m_event = assets::load<AudioEvent>(path);
}

void AudioEmitter::event(toast::UID uid) {
	m_event = assets::load<AudioEvent>(uid);
}

void AudioEmitter::playOnEnable(bool value) {
	m_play_on_enable = value;
}

void AudioEmitter::volume(f32 value) {
	m_volume = std::clamp(value, 0.0F, 1.0F);
	if (m_event.hasValue() && AudioSystem::exists()) {
		AudioSystem::get().setVolume(m_event->guid(), m_volume);
	}
}

void AudioEmitter::pitch(f32 value) {
	m_pitch = std::clamp(value, 0.5F, 2.0F);
	if (m_event.hasValue() && AudioSystem::exists()) {
		AudioSystem::get().setPitch(m_event->guid(), m_pitch);
	}
}

void AudioEmitter::allowFadeout(bool value) {
	m_allow_fadeout = value;
}

void AudioEmitter::onEnable() {
	// onEnable also runs in the editor so only play in game
	if (m_play_on_enable && !(owner() != nullptr && owner()->isEditing())) {
		play();
	}
}

void AudioEmitter::onDisable() {
	stop();
}

}
