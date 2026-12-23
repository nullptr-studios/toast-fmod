/**
 * @file audio.hpp
 * @author Xein
 * @date 28 Nov 2026
 * @brief The C++ API for playing sounds, what other extensions and games call
 *
 * @code
 * #include <audio/audio.hpp>
 *
 * const audio::EventHandle rain = audio::play("event:/Ambience/Rain");
 * audio::setVolume(rain, 0.5F);
 * audio::stop(rain);
 * @endcode
 *
 * Every function here is safe to call when FMOD failed to start: it does nothing, or returns 0 or false. The `audio`
 * table in Lua is a thin layer over these.
 *
 * @ingroup api_ext_fmod
 */

#pragma once

#include <string_view>
#include <toast/types.hpp>
#include <toast/uid.hpp>

namespace audio {

/// Identifies one playing instance of an event, 0 is never a valid handle
using EventHandle = u64;

/**
 * @brief Tells whether FMOD started
 * @return True once FMOD is initialized, even if no bank is loaded yet
 */
[[nodiscard]]
AUDIO_API auto isRunning() -> bool;

/**
 * @brief Starts a new instance of an event
 *
 * Every call starts its own instance, so the same event can overlap with itself. A 3D event starts at the first
 * listener's position and stays there.
 *
 * @param event  An FMOD path (`event:/UI/Click`), an FMOD GUID in braces, or the URI of a `.tae` asset
 * @return Handle to the instance, 0 if the event wasn't found
 * @threadsafe
 * @see @ref manual_ext_fmod for what each kind of name needs
 */
AUDIO_API auto play(std::string_view event) -> EventHandle;

/**
 * @brief Starts a new instance of an event
 * @param event  UID of an AudioEvent asset
 * @return Handle to the instance, 0 if the asset or the event wasn't found
 * @threadsafe
 */
AUDIO_API auto play(toast::UID event) -> EventHandle;

/**
 * @brief Stops an instance and forgets its handle
 * @param handle         Instance to stop, an unknown handle is ignored
 * @param allow_fadeout  Let the event play its release and fade out instead of cutting
 * @threadsafe
 */
AUDIO_API void stop(EventHandle handle, bool allow_fadeout = true);
/**
 * @brief Pauses or resumes an instance
 * @param handle  Instance to change
 * @param paused  True to pause, false to resume
 * @threadsafe
 */
AUDIO_API void pause(EventHandle handle, bool paused);

/**
 * @brief Tells whether an instance is starting or playing
 * @param handle  Instance to ask about
 * @return True while it plays, also while paused, and false once stop() was called even if it's still fading out
 * @threadsafe
 */
[[nodiscard]]
AUDIO_API auto isPlaying(EventHandle handle) -> bool;

/**
 * @brief Sets a local parameter of one instance
 * @param handle  Instance to change
 * @param name    Parameter name as written in FMOD Studio
 * @param value   New value, a name the event doesn't have is ignored without a message
 * @threadsafe
 */
AUDIO_API void setParameter(EventHandle handle, std::string_view name, f32 value);
/**
 * @brief Sets the volume of one instance
 * @param handle  Instance to change
 * @param volume  Linear gain where 1 is the level set in FMOD Studio, not clamped
 * @threadsafe
 */
AUDIO_API void setVolume(EventHandle handle, f32 volume);
/**
 * @brief Sets the pitch of one instance
 * @param handle  Instance to change
 * @param pitch   Multiplier where 1 is unchanged and 2 is an octave up, not clamped
 * @threadsafe
 */
AUDIO_API void setPitch(EventHandle handle, f32 pitch);

/**
 * @brief Sets a global parameter, the kind every event can read
 * @param name   Parameter name as written in FMOD Studio
 * @param value  New value, a name that doesn't exist logs a warning
 * @threadsafe
 */
AUDIO_API void setGlobalParameter(std::string_view name, f32 value);

/**
 * @brief Sets the volume of a mixer bus
 * @param bus     An FMOD path (`bus:/SFX`), an FMOD GUID in braces, or the URI of a `.tbus` asset
 * @param volume  Linear gain, not clamped
 * @threadsafe
 */
AUDIO_API void setBusVolume(std::string_view bus, f32 volume);

/**
 * @brief Sets the volume of a VCA
 * @param vca     An FMOD path (`vca:/Music`), an FMOD GUID in braces, or the URI of a `.tvca` asset
 * @param volume  Linear gain, not clamped
 * @threadsafe
 */
AUDIO_API void setVcaVolume(std::string_view vca, f32 volume);

/**
 * @brief Sets the volume of everything
 *
 * This doesn't write the `audio.master_volume` setting, and the next change to that setting replaces it.
 *
 * @param volume  Linear gain, clamped to 0..1
 * @threadsafe
 */
AUDIO_API void setMasterVolume(f32 volume);

}
