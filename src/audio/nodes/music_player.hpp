/**
 * @file music_player.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief MusicPlayer, a list of tracks with fades and crossfades
 * @ingroup api_ext_fmod
 */

#pragma once

#include "../assets/audio_event.hpp"

#include <atomic>
#include <mutex>
#include <string>
#include <toast/assets/assets.hpp>
#include <toast/events/signals.hpp>
#include <toast/world/node.hpp>
#include <unordered_map>
#include <vector>

namespace audio {

/**
 * @brief Plays the tracks of a list, several at once if you ask for it
 *
 * It sends MusicBeat, MusicMarker and MusicStopped as the music goes. FMOD reports those from its own thread, so they're
 * queued and sent from tick().
 *
 * Functions with a `track_index` mean two different things by it. play() and crossfadeTo() take a position in the
 * Tracks list. The others take a position among the tracks playing now, in the order they were started.
 *
 * None of these functions are reflected or exported, so games can't call them yet, only code in this extension.
 *
 * @see @ref manual_ext_fmod
 */
class [[ToastNode, Color("Beige"), Icon("AudioStreamMP3")]] MusicPlayer : public toast::Node {
public:
	/**
	 * @brief Starts a track on top of the ones already playing
	 * @param track_index  Position in the Tracks list
	 * @param fade_in      Seconds to reach full volume, 0 starts at full volume
	 */
	void play(i32 track_index = 0, f32 fade_in = 0.0F);
	/**
	 * @brief Stops every track
	 * @param allow_fadeout  Let the events fade out instead of cutting
	 */
	void stop(bool allow_fadeout = true);
	/**
	 * @brief Fades every playing track out while a new one fades in
	 * @param track_index  Position in the Tracks list
	 * @param duration     Seconds, above 0 since with 0 the old tracks never stop
	 */
	void crossfadeTo(i32 track_index, f32 duration);
	/**
	 * @brief Pauses or resumes every playing track
	 * @param value  True to pause
	 */
	void pause(bool value);
	/**
	 * @brief Lets tracks continue past the sustain point they're holding on
	 * @param track_index  Position among the playing tracks, or -1 for all
	 */
	void keyOff(i32 track_index = -1);

	/**
	 * @brief Returns where a playing track is on its timeline
	 * @param track_index  Position among the playing tracks
	 * @return Milliseconds, or -1 if there's no such track
	 */
	[[nodiscard]]
	auto getTimelinePosition(i32 track_index = 0) const -> i32;
	/**
	 * @brief Moves a playing track along its timeline
	 * @param ms           Milliseconds from the start
	 * @param track_index  Position among the playing tracks
	 */
	void setTimelinePosition(i32 ms, i32 track_index = 0);

	/**
	 * @brief Sets a parameter of playing tracks, logs a warning when a track doesn't have it
	 * @param name         Parameter name
	 * @param value        New value
	 * @param track_index  Position among the playing tracks, or -1 for all
	 */
	void setParameter(std::string_view name, f32 value, i32 track_index = -1);
	/**
	 * @brief Sets a parameter of playing tracks as 1 or 0
	 * @param name         Parameter name
	 * @param value        True for 1, false for 0
	 * @param track_index  Position among the playing tracks, or -1 for all
	 */
	void setParameter(std::string_view name, bool value, i32 track_index = -1);

	/**
	 * @brief Sets the volume of the player, for the playing tracks too
	 * @param value  Clamped to 0..1, during a crossfade it also brings back the tracks that were fading out
	 */
	void masterVolume(f32 value);
	/**
	 * @brief Sets the pitch of the player, for the playing tracks too
	 * @param value  Clamped to 0.5..2
	 */
	void masterPitch(f32 value);

private:
	/// Flags a list without any track (id 19)
	void updateInspectorMessages() override;
	/// Lifecycle: plays the first track if #m_play_on_enable is on, but not in a scene that's being edited
	void onEnable();
	/// Lifecycle: stops every track, letting them fade out
	void onDisable();
	/// Lifecycle: sends the queued events, advances the fades and drops finished tracks
	void tick();
	/// Lifecycle: cuts every track
	void destroy();

public:
	/// One playing track
	struct ActiveTrack {
		/// AudioSystem id of the instance, 0 once it ended
		u64 instance_id = 0;
		/// Position in the Tracks list
		i32 track_index = -1;
		/// Volume last sent to FMOD
		f32 current_vol = 0.0F;
		/// Volume the fade is heading to
		f32 target_vol = 1.0F;
		/// Length of the fade in seconds, 0 when there's none
		f32 fade_duration = 0.0F;
		/// Seconds since the fade started
		f32 fade_elapsed = 0.0F;
	};

	/**
	 * @brief What an FMOD instance keeps as its user data
	 *
	 * It's never freed, so the callback can read it even after the MusicPlayer is gone. Public so the callback, a free
	 * function, can see it.
	 */
	struct CallbackData {
		/// Player to report to, null once the track was stopped
		std::atomic<MusicPlayer*> player {nullptr};
		/// Track it belongs to
		u64 instance_id = 0;
	};

	/// What FMOD reported
	enum class CbType : u8 {
		/// A beat of the timeline
		beat,
		/// A named marker
		marker,
		/// The end of the track
		stopped
	};

	/// One FMOD callback, copied so it can be handled in tick()
	struct QueuedCb {
		/// What happened, the fields below only matter for some of them
		CbType type = CbType::beat;
		/// Track it happened on
		u64 instance_id = 0;
		/// Bar number, for a beat
		i32 bar = 0;
		/// Beat within the bar, for a beat
		i32 beat = 0;
		/// Timeline position in milliseconds, for a beat or a marker
		i32 position_ms = 0;
		/// Beats per minute, for a beat
		f32 tempo = 0.0F;
		/// Beats per bar, for a beat
		i32 sig_upper = 4;
		/// Note value of a beat, for a beat
		i32 sig_lower = 4;
		/// Marker name, for a marker
		std::string marker_name;
	};

	/**
	 * @brief Copy of `FMOD_STUDIO_PARAMETER_ID`, so this header doesn't need FMOD's
	 *
	 * FMOD finds a parameter faster by id than by name.
	 */
	struct ParamID {
		/// First half of the id
		u32 data1 = 0;
		/// Second half of the id
		u32 data2 = 0;
	};

	/**
	 * @brief Stores a callback for the next tick()
	 * @param cb  What happened
	 * @threadsafe
	 */
	void queueCallback(const QueuedCb& cb);

	/// Fires with the event's name when a track starts
	signals::Signal<std::string_view> audio_started;
	/// Fires with the event's name when stop() or a finished fade out ends a track, not when it ends by itself
	signals::Signal<std::string_view> audio_stopped;
	/// Fires with the new state on every pause()
	signals::Signal<bool> audio_paused;

private:
	/**
	 * @brief Starts a track and hooks its callbacks up
	 * @param track_index  Position in the Tracks list
	 * @param fade_in      Seconds to reach full volume
	 */
	void startTrack(i32 track_index, f32 fade_in);
	/**
	 * @brief Unhooks a track's callbacks and stops it
	 * @param at             Track to stop, its instance id becomes 0
	 * @param allow_fadeout  Let the event fade out instead of cutting
	 */
	void stopTrack(ActiveTrack& at, bool allow_fadeout);

	/// The Tracks list
	[[Reflect, Name("Tracks")]]
	std::vector<assets::Handle<AudioEvent>> m_tracks;

	/// Play the first track when the node becomes enabled
	[[Reflect]]
	bool m_play_on_enable = true;

	/// Volume of every track
	[[Reflect, Range(0.0, 1.0)]]
	f32 m_volume = 1.0F;

	/// Pitch multiplier of every track
	[[Reflect, Range(0.5, 2.0)]]
	f32 m_pitch = 1.0F;

	/// Tracks playing now, in the order they started
	std::vector<ActiveTrack> m_active_tracks;
	/// Callback data of the playing tracks, never freed because FMOD's thread may still hold it
	std::vector<CallbackData*> m_callback_data;

	/// Guards #m_pending_cbs
	std::mutex m_cb_mutex;
	/// Callbacks waiting for tick()
	std::vector<QueuedCb> m_pending_cbs;

	/// Parameter ids by instance and name, filled the first time each one is set
	std::unordered_map<u64, std::unordered_map<std::string, ParamID>> m_param_ids;
};

}
