/**
 * @file music_player.cpp
 * @ingroup api_ext_fmod
 */

#include "music_player.hpp"

#include "../audio_events.hpp"
#include "../audio_system.hpp"

#include <algorithm>
#include <bit>
#include <fmod/fmod_studio.h>
#include <toast/log.hpp>
#include <toast/time.hpp>
#include <utility>

namespace audio {

namespace _detail {

static_assert(
    sizeof(MusicPlayer::ParamID) == sizeof(FMOD_STUDIO_PARAMETER_ID),
    "ParamID must be ABI-compatible with FMOD_STUDIO_PARAMETER_ID"
);

/**
 * @brief Queues beats, markers and the end of a track, runs on FMOD's thread
 * @param type        What happened
 * @param inst        Instance it happened on
 * @param parameters  Details, whose type depends on @p type
 * @return Always FMOD_OK
 */
auto F_CALL musicPlayerCallback(FMOD_STUDIO_EVENT_CALLBACK_TYPE type, FMOD_STUDIO_EVENTINSTANCE* inst, void* parameters)
    -> FMOD_RESULT {
	MusicPlayer::CallbackData* data = nullptr;
	FMOD_Studio_EventInstance_GetUserData(inst, reinterpret_cast<void**>(&data));
	if (data == nullptr) {
		return FMOD_OK;
	}

	// data is never freed so a late fmod callback can read it
	MusicPlayer* self = data->player.load(std::memory_order_acquire);
	if (self == nullptr) {
		return FMOD_OK;
	}
	MusicPlayer::QueuedCb cb;
	cb.instance_id = data->instance_id;

	if (type == FMOD_STUDIO_EVENT_CALLBACK_TIMELINE_BEAT) {
		auto* p = static_cast<FMOD_STUDIO_TIMELINE_BEAT_PROPERTIES*>(parameters);
		cb.type = MusicPlayer::CbType::beat;
		cb.bar = p->bar;
		cb.beat = p->beat;
		cb.position_ms = p->position;
		cb.tempo = p->tempo;
		cb.sig_upper = p->timesignatureupper;
		cb.sig_lower = p->timesignaturelower;
		self->queueCallback(cb);
	} else if (type == FMOD_STUDIO_EVENT_CALLBACK_NESTED_TIMELINE_BEAT) {
		auto* p = static_cast<FMOD_STUDIO_TIMELINE_NESTED_BEAT_PROPERTIES*>(parameters);
		cb.type = MusicPlayer::CbType::beat;
		cb.bar = p->properties.bar;
		cb.beat = p->properties.beat;
		cb.position_ms = p->properties.position;
		cb.tempo = p->properties.tempo;
		cb.sig_upper = p->properties.timesignatureupper;
		cb.sig_lower = p->properties.timesignaturelower;
		self->queueCallback(cb);
	} else if (type == FMOD_STUDIO_EVENT_CALLBACK_TIMELINE_MARKER) {
		auto* p = static_cast<FMOD_STUDIO_TIMELINE_MARKER_PROPERTIES*>(parameters);
		cb.type = MusicPlayer::CbType::marker;
		cb.marker_name = p->name;
		cb.position_ms = p->position;
		self->queueCallback(cb);
	} else if (type == FMOD_STUDIO_EVENT_CALLBACK_STOPPED) {
		cb.type = MusicPlayer::CbType::stopped;
		self->queueCallback(cb);
	}

	return FMOD_OK;
}

}

using namespace _detail;

void MusicPlayer::updateInspectorMessages() {
	static const toast::NodeMessage message {
	  .severity = toast::NodeMessage::warning,
	  .id = 19,
	  .text = "MusicPlayer requires one valid track",
	};

	const bool has_track = std::ranges::any_of(m_tracks, [](const auto& track) { return track.hasValue(); });
	if (has_track) {
		removeInspectorMessage(message);
	} else {
		addInspectorMessage(message);
	}
}

void MusicPlayer::startTrack(i32 track_index, f32 fade_in) {
	if (track_index < 0 || static_cast<usize>(track_index) >= m_tracks.size()) {
		TOAST_WARN("MusicPlayer", "Track index {} out of range", track_index);
		return;
	}

	auto& event = m_tracks[static_cast<usize>(track_index)];
	if (!event.hasValue()) {
		TOAST_WARN("MusicPlayer", "Track {} has no event assigned", track_index);
		return;
	}
	if (!AudioSystem::exists()) {
		return;
	}

	auto& sys = AudioSystem::get();
	const u64 id = sys.playEvent3D(event->guid());
	if (id == 0) {
		TOAST_ERROR("MusicPlayer", "Failed to start track {}", track_index);
		return;
	}

	sys.setPitch(id, m_pitch);

	const f32 initial_vol = (fade_in > 0.0F) ? 0.0F : m_volume;
	sys.setVolume(id, initial_vol);

	ActiveTrack at;
	at.instance_id = id;
	at.track_index = track_index;
	at.current_vol = initial_vol;
	at.target_vol = m_volume;
	at.fade_duration = fade_in;
	at.fade_elapsed = 0.0F;
	m_active_tracks.push_back(at);

	// never deleted since the fmod thread may still hold it
	auto* cb_data = new CallbackData();
	cb_data->player.store(this, std::memory_order_release);
	cb_data->instance_id = id;
	m_callback_data.push_back(cb_data);

	FMOD_STUDIO_EVENTINSTANCE* raw = sys.getRawInstance(id);
	if (raw != nullptr) {
		FMOD_Studio_EventInstance_SetUserData(raw, cb_data);
		FMOD_Studio_EventInstance_SetCallback(
		    raw,
		    musicPlayerCallback,
		    FMOD_STUDIO_EVENT_CALLBACK_TIMELINE_BEAT | FMOD_STUDIO_EVENT_CALLBACK_TIMELINE_MARKER |
		        FMOD_STUDIO_EVENT_CALLBACK_NESTED_TIMELINE_BEAT | FMOD_STUDIO_EVENT_CALLBACK_STOPPED
		);
	}
	audio_started.fire(m_tracks.at(static_cast<usize>(at.track_index))->name());
}

void MusicPlayer::stopTrack(ActiveTrack& at, bool allow_fadeout) {
	if (AudioSystem::exists()) {
		auto& sys = AudioSystem::get();

		FMOD_STUDIO_EVENTINSTANCE* raw = sys.getRawInstance(at.instance_id);
		if (raw != nullptr) {
			FMOD_Studio_EventInstance_SetUserData(raw, nullptr);
			FMOD_Studio_EventInstance_SetCallback(raw, nullptr, 0);
		}

		sys.stopEvent3D(at.instance_id, allow_fadeout);
	}

	// clear player first so an in flight callback no-ops
	std::erase_if(m_callback_data, [&](CallbackData* cd) {
		if (cd->instance_id != at.instance_id) {
			return false;
		}
		cd->player.store(nullptr, std::memory_order_release);
		return true;
	});
	m_param_ids.erase(at.instance_id);
	at.instance_id = 0;
	if (at.track_index >= 0 && static_cast<usize>(at.track_index) < m_tracks.size() &&
	    m_tracks[static_cast<usize>(at.track_index)].hasValue()) {
		audio_stopped.fire(m_tracks[static_cast<usize>(at.track_index)]->name());
	}
}

void MusicPlayer::play(i32 track_index, f32 fade_in) {
	startTrack(track_index, fade_in);
}

void MusicPlayer::stop(bool allow_fadeout) {
	for (auto& at : m_active_tracks) {
		if (at.instance_id != 0) {
			stopTrack(at, allow_fadeout);
		}
	}
	m_active_tracks.clear();
}

void MusicPlayer::crossfadeTo(i32 track_index, f32 duration) {
	for (auto& at : m_active_tracks) {
		at.target_vol = 0.0F;
		at.fade_duration = duration;
		at.fade_elapsed = 0.0F;
	}
	startTrack(track_index, duration);
}

void MusicPlayer::pause(bool value) {
	if (!AudioSystem::exists()) {
		return;
	}
	auto& sys = AudioSystem::get();
	for (auto& at : m_active_tracks) {
		sys.pauseEvent(at.instance_id, value);
	}
	audio_paused.fire(value);
}

void MusicPlayer::keyOff(i32 track_index) {
	if (!AudioSystem::exists()) {
		return;
	}
	auto& sys = AudioSystem::get();
	for (usize i = 0; i < m_active_tracks.size(); ++i) {
		if (track_index == -1 || std::cmp_equal(i, track_index)) {
			sys.keyOffEvent(m_active_tracks[i].instance_id);
		}
	}
}

auto MusicPlayer::getTimelinePosition(i32 track_index) const -> i32 {
	if (track_index < 0 || static_cast<usize>(track_index) >= m_active_tracks.size() || !AudioSystem::exists()) {
		return -1;
	}
	return AudioSystem::get().getTimelinePosition(m_active_tracks[static_cast<usize>(track_index)].instance_id);
}

void MusicPlayer::setTimelinePosition(i32 ms, i32 track_index) {
	if (track_index < 0 || static_cast<usize>(track_index) >= m_active_tracks.size() || !AudioSystem::exists()) {
		return;
	}
	AudioSystem::get().setTimelinePosition(m_active_tracks[static_cast<usize>(track_index)].instance_id, ms);
}

void MusicPlayer::setParameter(std::string_view name, f32 value, i32 track_index) {
	if (!AudioSystem::exists()) {
		return;
	}
	auto& sys = AudioSystem::get();
	for (usize i = 0; i < m_active_tracks.size(); ++i) {
		if (track_index != -1 && std::cmp_not_equal(i, track_index)) {
			continue;
		}
		const u64 id = m_active_tracks[i].instance_id;
		if (id == 0) {
			continue;
		}

		auto& id_map = m_param_ids[id];
		const std::string key(name);
		if (auto it = id_map.find(key); it != id_map.end()) {
			const auto fmod_id = std::bit_cast<FMOD_STUDIO_PARAMETER_ID>(it->second);
			sys.setParameterByID(id, fmod_id, value);
		} else {
			FMOD_STUDIO_EVENTINSTANCE* raw = sys.getRawInstance(id);
			if (raw == nullptr) {
				continue;
			}
			FMOD_STUDIO_EVENTDESCRIPTION* desc = nullptr;
			FMOD_Studio_EventInstance_GetDescription(raw, &desc);
			if (desc == nullptr) {
				continue;
			}
			FMOD_STUDIO_PARAMETER_DESCRIPTION pdesc {};
			if (FMOD_Studio_EventDescription_GetParameterDescriptionByName(desc, key.c_str(), &pdesc) == FMOD_OK) {
				id_map[key] = std::bit_cast<ParamID>(pdesc.id);
				sys.setParameterByID(id, pdesc.id, value);
			} else {
				TOAST_WARN("MusicPlayer", "Parameter '{}' not found on track {}", name, i);
			}
		}
	}
}

void MusicPlayer::setParameter(std::string_view name, bool value, i32 track_index) {
	setParameter(name, value ? 1.0F : 0.0F, track_index);
}

void MusicPlayer::masterVolume(f32 value) {
	m_volume = std::clamp(value, 0.0F, 1.0F);
	if (!AudioSystem::exists()) {
		return;
	}
	auto& sys = AudioSystem::get();
	for (auto& at : m_active_tracks) {
		at.target_vol = m_volume;
		if (at.fade_duration <= 0.0F) {
			at.current_vol = m_volume;
			sys.setVolume(at.instance_id, m_volume);
		}
	}
}

void MusicPlayer::masterPitch(f32 value) {
	m_pitch = std::clamp(value, 0.5F, 2.0F);
	if (!AudioSystem::exists()) {
		return;
	}
	auto& sys = AudioSystem::get();
	for (auto& at : m_active_tracks) {
		sys.setPitch(at.instance_id, m_pitch);
	}
}

void MusicPlayer::onEnable() {
	// onEnable also runs in the editor so only play in game
	if (m_play_on_enable && !m_tracks.empty() && !(owner() != nullptr && owner()->isEditing())) {
		play(0);
	}
}

void MusicPlayer::onDisable() {
	stop(true);
}

void MusicPlayer::destroy() {
	stop(false);
}

void MusicPlayer::tick() {
	if (!AudioSystem::exists()) {
		return;
	}

	std::vector<QueuedCb> local_cbs;
	{
		std::scoped_lock lock(m_cb_mutex);
		local_cbs.swap(m_pending_cbs);
	}

	for (auto& cb : local_cbs) {
		if (cb.type == CbType::beat) {
			event::send<MusicBeat>(cb.bar, cb.beat, cb.position_ms, cb.tempo, cb.sig_upper, cb.sig_lower);
		} else if (cb.type == CbType::marker) {
			event::send<MusicMarker>(cb.marker_name, cb.position_ms);
		} else if (cb.type == CbType::stopped) {
			for (auto& at : m_active_tracks) {
				if (at.instance_id == cb.instance_id) {
					std::erase_if(m_callback_data, [&](CallbackData* cd) {
						if (cd->instance_id != at.instance_id) {
							return false;
						}
						cd->player.store(nullptr, std::memory_order_release);
						return true;
					});
					m_param_ids.erase(at.instance_id);
					at.instance_id = 0;
					break;
				}
			}
			event::send<MusicStopped>();
		}
	}

	const auto dt = static_cast<f32>(Time::delta());
	auto& sys = AudioSystem::get();

	for (auto& at : m_active_tracks) {
		if (at.instance_id == 0 || at.fade_duration <= 0.0F) {
			continue;
		}
		at.fade_elapsed += dt;
		const f32 t = std::clamp(at.fade_elapsed / at.fade_duration, 0.0F, 1.0F);
		at.current_vol = at.current_vol + ((at.target_vol - at.current_vol) * t);
		if (t >= 1.0F) {
			at.current_vol = at.target_vol;
			at.fade_duration = 0.0F;
		}
		sys.setVolume(at.instance_id, at.current_vol);
	}

	std::erase_if(m_active_tracks, [&](ActiveTrack& at) {
		if (at.instance_id == 0) {
			return true;
		}
		if (at.target_vol <= 0.0F && at.current_vol <= 0.001F && at.fade_duration <= 0.0F) {
			stopTrack(at, false);
			return true;
		}
		return false;
	});
}

void MusicPlayer::queueCallback(const QueuedCb& cb) {
	std::scoped_lock lock(m_cb_mutex);
	m_pending_cbs.push_back(cb);
}

}
