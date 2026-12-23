/**
 * @file audio_events.hpp
 * @author Xein
 * @date 01 Jul 2026
 * @brief Events a MusicPlayer sends when its music hits a beat or a marker, or ends
 *
 * FMOD reports these from its own thread. MusicPlayer queues them and sends them from its tick, so listeners get them on
 * the frame after, like any other event. In Lua they are `Events.MusicBeat`, `Events.MusicMarker` and
 * `Events.MusicStopped`.
 *
 * @ingroup api_ext_fmod
 */

#pragma once

#include <string>
#include <toast/events/event.hpp>
#include <toast/types.hpp>
#include <utility>

namespace audio {

// TODO: refactor when we have the message system

/**
 * @brief Sent on every beat of a track that has a tempo marker in FMOD Studio
 *
 * The event doesn't say which player or track it came from.
 */
struct MusicBeat : event::Event<MusicBeat> {
	/// Bar number, starting at 1
	i32 bar;
	/// Beat within the bar, starting at 1
	i32 beat;
	/// Timeline position of the beat, in milliseconds
	i32 position_ms;
	/// Tempo at the beat, in beats per minute
	f32 tempo;
	/// Beats per bar, the 3 in 3/4
	i32 time_sig_upper;
	/// Note value of a beat, the 4 in 3/4
	i32 time_sig_lower;

	/**
	 * @brief Fills every field
	 * @param bar          Bar number
	 * @param beat         Beat within the bar
	 * @param position_ms  Timeline position in milliseconds
	 * @param tempo        Beats per minute
	 * @param upper        Beats per bar
	 * @param lower        Note value of a beat
	 */
	MusicBeat(i32 bar, i32 beat, i32 position_ms, f32 tempo, i32 upper, i32 lower)
	    : bar(bar),
	      beat(beat),
	      position_ms(position_ms),
	      tempo(tempo),
	      time_sig_upper(upper),
	      time_sig_lower(lower) { }
};

/// Sent when a track passes a named marker on its timeline
struct MusicMarker : event::Event<MusicMarker> {
	/// Marker name as written in FMOD Studio
	std::string name;
	/// Timeline position of the marker, in milliseconds
	i32 position_ms;

	/**
	 * @brief Fills every field
	 * @param name         Marker name
	 * @param position_ms  Timeline position in milliseconds
	 */
	MusicMarker(std::string name, i32 position_ms) : name(std::move(name)), position_ms(position_ms) { }
};

/**
 * @brief Sent when a track reaches its end by itself
 *
 * MusicPlayer::stop() doesn't send it, and it doesn't say which track ended.
 */
struct MusicStopped : event::Event<MusicStopped> {
	// TODO: refactor when we have the message system
};

}
