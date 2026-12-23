/**
 * @file audio_system.hpp
 * @author Xein
 * @date 29 Jun 2026
 * @brief AudioSystem, the owner of the FMOD Studio system and every playing instance
 * @ingroup api_ext_fmod
 */

#pragma once

#include <filesystem>
#include <fmod/fmod_studio.h>
#include <glm/glm.hpp>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <toast/events/listener.hpp>
#include <toast/types.hpp>
#include <toast/world/box.hpp>
#include <unordered_map>
#include <utility>
#include <vector>

namespace audio {

class AudioBank;
class AudioListener;
class AudioVolume;

struct AudioSystemConfig {
	bool live_update = false;
	std::string master_bank = "Master";
};

/**
 * @brief Wraps the FMOD Studio system, and is the only code that owns banks and event instances
 *
 * AudioExtension creates the one instance and ticks it after the nodes. Nodes and assets reach it with get(), after
 * checking exists().
 *
 * There are three sets of instances, each with its own way to name one:
 *
 * | Instances | Named by | Used by |
 * |---|---|---|
 * | Shared | Event GUID, so there's at most one per event | AudioEmitter |
 * | Individual | A `u64` id from playEvent3D() | The 3D emitters, MusicPlayer, AmbienceVolume, audio::play() |
 * | Snapshots | Snapshot GUID | SnapshotVolume, AudioSnapshot |
 *
 * Functions that take a GUID string also accept an FMOD path once the strings bank is loaded, because FMOD does.
 *
 * Instances are guarded by one mutex and listeners by another, so nodes can call in from any tick thread. A call on an
 * instance that isn't there does nothing.
 */
class AudioSystem {
public:
	/**
	 * @brief Starts FMOD and tries to load the master banks
	 *
	 * If FMOD can't start, it logs an error and running() stays false. Missing banks only log a warning.
	 *
	 * @param config  Start options
	 * @mainthread
	 */
	explicit AudioSystem(AudioSystemConfig config) noexcept;
	~AudioSystem() noexcept;

	AudioSystem(const AudioSystem&) = delete;
	auto operator=(const AudioSystem&) -> AudioSystem& = delete;
	AudioSystem(AudioSystem&&) = delete;
	auto operator=(AudioSystem&&) -> AudioSystem& = delete;

	/**
	 * @brief Returns the one instance, asserts that it exists
	 * @return The system, valid until the extension is destroyed
	 */
	[[nodiscard]]
	static auto get() noexcept -> AudioSystem&;

	/**
	 * @brief Tells whether the system was created, check it before get()
	 * @return True between the extension's init() and destroy(), even if FMOD failed to start
	 */
	[[nodiscard]]
	static auto exists() noexcept -> bool;

	/**
	 * @brief Tells whether FMOD started
	 * @return False when creating or initializing FMOD failed
	 */
	[[nodiscard]]
	auto running() const noexcept -> bool {
		return m_system != nullptr;
	}

	/**
	 * @brief Updates FMOD once a frame
	 *
	 * Retries the master banks if asked, runs the FMOD update, releases instances that finished, and moves shared 3D
	 * instances to the listener.
	 *
	 * @mainthread
	 */
	void tick() noexcept;

	/**
	 * @brief Sets the volume of FMOD's master channel group
	 * @param volume  Linear gain, clamped to 0..1
	 */
	void masterVolume(f32 volume);

	/// Makes the next tick() look for the master banks again, if they aren't loaded
	void retryMasterBanks() noexcept { m_retry_master_banks = !m_master_banks_loaded; }

	/// Stops every instance at once and unloads every bank, for when a project closes
	void unloadAll() noexcept;

	/**
	 * @brief Loads a bank from memory
	 * @param data  Contents of a `.bank` file, FMOD copies them
	 * @return The bank and the paths of its events, null and an empty list if it failed
	 */
	[[nodiscard]]
	auto loadBank(const std::vector<u8>& data) const -> std::pair<FMOD_STUDIO_BANK*, std::vector<std::string>>;
	/**
	 * @brief Unloads a bank, which stops the events that came from it
	 * @param bank  Bank from loadBank(), null is ignored
	 */
	void unloadBank(FMOD_STUDIO_BANK*) const;

	/**
	 * @brief Sends a listener's placement to FMOD
	 * @param id                    Listener index, 0 to 7
	 * @param pos                   World position
	 * @param velocity              Meters per second, for doppler
	 * @param forward               Unit vector the listener looks along
	 * @param up                    Unit vector pointing up, perpendicular to @p forward
	 * @param attenuation_override  Position to measure distances from instead of @p pos, if any
	 */
	void updateListenerAttributes(
	    i32 id, glm::vec3 pos, glm::vec3 velocity, glm::vec3 forward, glm::vec3 up, std::optional<glm::vec3> attenuation_override
	);
	/**
	 * @brief Sets how much a listener counts in the mix
	 * @param id      Listener index, 0 to 7
	 * @param weight  0 to 1
	 */
	void updateListenerWeight(i32 id, f32 weight);
	/**
	 * @brief Stores a listener's position for our own use, FMOD doesn't see it
	 * @param index  Listener index, a negative one is ignored
	 * @param pos    World position
	 * @threadsafe
	 */
	void setListenerPosition(i32 index, glm::vec3 pos);
	/**
	 * @brief Returns the stored listener positions
	 * @return A copy, one entry per index ever used, empty before the first listener ticks
	 * @threadsafe
	 */
	[[nodiscard]]
	auto listenerPositions() const -> std::vector<glm::vec3>;
	/**
	 * @brief Adds a listener and hands the new list to every volume
	 * @param listener  Listener that just went live
	 * @threadsafe
	 */
	void registerListener(AudioListener& listener);
	/**
	 * @brief Removes a listener and hands the new list to every volume
	 * @param listener  Listener that is leaving
	 * @threadsafe
	 */
	void unregisterListener(AudioListener& listener);
	/**
	 * @brief Adds a volume and gives it the current listeners
	 * @param volume  Volume that just went live
	 * @threadsafe
	 */
	void registerVolume(AudioVolume& volume);
	/**
	 * @brief Removes a volume
	 * @param volume  Volume that is leaving
	 * @threadsafe
	 */
	void unregisterVolume(AudioVolume& volume);

	/**
	 * @brief Starts the shared instance of an event, or restarts it if it's already playing
	 * @param guid_str  Event GUID
	 * @threadsafe
	 */
	void playEvent(std::string_view guid_str);
	/**
	 * @brief Stops and releases the shared instance of an event
	 * @param guid_str       Event GUID
	 * @param allow_fadeout  Let it fade out instead of cutting
	 * @threadsafe
	 */
	void stopEvent(std::string_view guid_str, bool allow_fadeout);
	/**
	 * @brief Pauses or resumes the shared instance of an event
	 * @param guid_str  Event GUID
	 * @param value     True to pause
	 * @threadsafe
	 */
	void pauseEvent(std::string_view guid_str, bool value);
	/**
	 * @brief Sets a parameter on the shared instance of an event
	 * @param guid_str  Event GUID
	 * @param name      Parameter name
	 * @param value     New value
	 * @threadsafe
	 */
	void setParameter(std::string_view guid_str, std::string_view name, f32 value);
	/**
	 * @brief Sets a parameter on the shared instance of an event, as 1 or 0
	 * @param guid_str  Event GUID
	 * @param name      Parameter name
	 * @param value     True for 1, false for 0
	 * @threadsafe
	 */
	void setParameter(std::string_view guid_str, std::string_view name, bool value);
	/**
	 * @brief Sets the volume of the shared instance of an event
	 * @param guid_str  Event GUID
	 * @param volume    Linear gain
	 * @threadsafe
	 */
	void setVolume(std::string_view guid_str, f32 volume);
	/**
	 * @brief Sets the pitch of the shared instance of an event
	 * @param guid_str  Event GUID
	 * @param pitch     Multiplier
	 * @threadsafe
	 */
	void setPitch(std::string_view guid_str, f32 pitch);
	/**
	 * @brief Tells whether the shared instance of an event is starting or playing
	 * @param guid_str  Event GUID
	 * @return True while it plays
	 * @threadsafe
	 */
	[[nodiscard]]
	auto isEventPlaying(std::string_view guid_str) -> bool;

	/**
	 * @brief Sets a global parameter, logs a warning when FMOD refuses it
	 * @param name   Parameter name
	 * @param value  New value
	 */
	void setGlobalParameter(std::string_view name, f32 value);

	/**
	 * @brief Sets a VCA's volume, logs a warning when it isn't found
	 * @param guid_str  VCA GUID
	 * @param volume    Linear gain
	 */
	void setVcaVolume(std::string_view guid_str, f32 volume);
	/**
	 * @brief Sets a bus's volume, logs a warning when it isn't found
	 * @param guid_str  Bus GUID
	 * @param volume    Linear gain
	 */
	void setBusVolume(std::string_view guid_str, f32 volume);
	/**
	 * @brief Sets a port's volume, which FMOD treats as a bus
	 * @param guid_str  Port GUID
	 * @param volume    Linear gain
	 */
	void setPortVolume(std::string_view guid_str, f32 volume);

	/**
	 * @brief Sets the `intensity` parameter of an active snapshot, logs a warning when it isn't active
	 *
	 * The snapshot only reacts if its intensity is exposed as a parameter in FMOD Studio.
	 *
	 * @param guid_str   Snapshot GUID
	 * @param intensity  Clamped to 0..1
	 * @threadsafe
	 */
	void setSnapshotIntensity(std::string_view guid_str, f32 intensity);
	/**
	 * @brief Starts a snapshot, or stops it with its fade out
	 * @param guid_str  Snapshot GUID
	 * @param enabled   True to start, does nothing if it's already in that state
	 * @threadsafe
	 */
	void setSnapshotEnabled(std::string_view guid_str, bool enabled);

	/**
	 * @brief Starts a new individual instance, of a 2D event too
	 *
	 * It has no position until set3DAttributes(), so call that right after for a 3D event.
	 *
	 * @param guid_str  Event GUID
	 * @return Id of the instance, 0 if the event wasn't found
	 * @threadsafe
	 */
	[[nodiscard]]
	auto playEvent3D(std::string_view guid_str) -> u64;
	/**
	 * @brief Stops and releases an instance, its id is dead from here on
	 * @param instance_id    Id from playEvent3D()
	 * @param allow_fadeout  Let it fade out instead of cutting
	 * @threadsafe
	 */
	void stopEvent3D(u64 instance_id, bool allow_fadeout);
	/**
	 * @brief Places an instance in the world
	 * @param instance_id  Id from playEvent3D()
	 * @param pos          World position
	 * @param vel          Meters per second, for doppler
	 * @param fwd          Unit vector the source faces, for events with a sound cone
	 * @param up           Unit vector pointing up, perpendicular to @p fwd
	 * @threadsafe
	 */
	void set3DAttributes(u64 instance_id, const glm::vec3& pos, const glm::vec3& vel, const glm::vec3& fwd, const glm::vec3& up);
	/**
	 * @brief Same as set3DOverrideAttenuation()
	 * @param instance_id   Id from playEvent3D()
	 * @param min_distance  Meters
	 * @param max_distance  Meters
	 * @threadsafe
	 */
	void set3DMinMaxDistance(u64 instance_id, f32 min_distance, f32 max_distance);
	/**
	 * @brief Pauses or resumes an instance
	 * @param instance_id  Id from playEvent3D()
	 * @param value        True to pause
	 * @threadsafe
	 */
	void pauseEvent(u64 instance_id, bool value);
	/**
	 * @brief Sets a parameter on an instance
	 * @param instance_id  Id from playEvent3D()
	 * @param name         Parameter name
	 * @param value        New value
	 * @threadsafe
	 */
	void setParameter(u64 instance_id, std::string_view name, f32 value);
	/**
	 * @brief Sets a parameter on an instance, as 1 or 0
	 * @param instance_id  Id from playEvent3D()
	 * @param name         Parameter name
	 * @param value        True for 1, false for 0
	 * @threadsafe
	 */
	void setParameter(u64 instance_id, std::string_view name, bool value);
	/**
	 * @brief Sets the volume of an instance
	 * @param instance_id  Id from playEvent3D()
	 * @param volume       Linear gain
	 * @threadsafe
	 */
	void setVolume(u64 instance_id, f32 volume);
	/**
	 * @brief Sets the pitch of an instance
	 * @param instance_id  Id from playEvent3D()
	 * @param pitch        Multiplier
	 * @threadsafe
	 */
	void setPitch(u64 instance_id, f32 pitch);
	/**
	 * @brief Tells whether an instance is starting or playing
	 * @param instance_id  Id from playEvent3D()
	 * @return True while it plays
	 * @threadsafe
	 */
	[[nodiscard]]
	auto isEventPlaying(u64 instance_id) -> bool;
	/**
	 * @brief Replaces the distances the event was authored with
	 * @param instance_id   Id from playEvent3D()
	 * @param min_distance  Meters up to which it plays at full volume
	 * @param max_distance  Meters at which the attenuation ends
	 * @threadsafe
	 */
	void set3DOverrideAttenuation(u64 instance_id, f32 min_distance, f32 max_distance);

	/**
	 * @brief Lets an instance continue past the sustain point it's holding on
	 * @param instance_id  Id from playEvent3D()
	 * @threadsafe
	 */
	void keyOffEvent(u64 instance_id);
	/**
	 * @brief Returns where an instance is on its timeline
	 * @param instance_id  Id from playEvent3D()
	 * @return Milliseconds, -1 for an unknown id
	 * @threadsafe
	 */
	[[nodiscard]]
	auto getTimelinePosition(u64 instance_id) -> i32;
	/**
	 * @brief Moves an instance along its timeline
	 * @param instance_id  Id from playEvent3D()
	 * @param ms           Milliseconds from the start
	 * @threadsafe
	 */
	void setTimelinePosition(u64 instance_id, i32 ms);
	/**
	 * @brief Sets a parameter without the lookup by name
	 * @param instance_id  Id from playEvent3D()
	 * @param id           Id from the event's parameter description
	 * @param value        New value
	 * @threadsafe
	 */
	void setParameterByID(u64 instance_id, FMOD_STUDIO_PARAMETER_ID id, f32 value);
	/**
	 * @brief Returns FMOD's playback state of an instance
	 * @param instance_id  Id from playEvent3D()
	 * @return The state, stopped for an unknown id
	 * @threadsafe
	 */
	[[nodiscard]]
	auto getPlaybackState(u64 instance_id) -> FMOD_STUDIO_PLAYBACK_STATE;

	/**
	 * @brief Returns the FMOD instance behind an id, for calls this class doesn't wrap
	 * @param instance_id  Id from playEvent3D()
	 * @return Owned by AudioSystem, which releases it in the tick() after it stops, or null for an unknown id
	 * @threadsafe
	 */
	[[nodiscard]]
	auto getRawInstance(u64 instance_id) -> FMOD_STUDIO_EVENTINSTANCE*;

private:
	/// The one instance, see get()
	static inline AudioSystem* s_instance = nullptr;

	/**
	 * @brief Finds and loads the strings bank and then the master bank
	 *
	 * They're found by file name anywhere in the project. The strings bank goes first, since names don't resolve without it.
	 *
	 * @return True once both are loaded
	 */
	auto loadMasterBanks() -> bool;

	/**
	 * @brief Loads a bank from memory, logs an error when FMOD refuses it
	 * @param data  Contents of a `.bank` file
	 * @return The bank, or null
	 */
	[[nodiscard]]
	auto loadBankData(const std::vector<u8>& data) const -> FMOD_STUDIO_BANK*;

	/**
	 * @brief Returns the shared instance of an event, creating it the first time
	 *
	 * The caller holds #m_instances_mutex.
	 *
	 * @param guid_str  Event GUID
	 * @return The instance, or null when the event isn't in any loaded bank
	 */
	auto getOrCreateInstance(std::string_view guid_str) -> FMOD_STUDIO_EVENTINSTANCE*;

	/**
	 * @brief Moves a 3D instance to the first listener, so it's heard at full volume
	 * @param inst  Instance to move
	 */
	void keepOnListener(FMOD_STUDIO_EVENTINSTANCE* inst) const;

	/// Options FMOD was started with
	AudioSystemConfig m_config;
	/// The FMOD Studio system, null if it didn't start
	FMOD_STUDIO_SYSTEM* m_system = nullptr;
	/// The core system under it, for the master volume
	FMOD_SYSTEM* m_core_system = nullptr;

	/// Set once both master banks are in
	bool m_master_banks_loaded = false;
	/// The next tick() tries the master banks again
	bool m_retry_master_banks = false;
	/// Hears `ReloadAssetsManifest`, so banks imported while running get loaded
	event::Listener m_listener;

	/// Guards the three instance maps and the id counter
	mutable std::mutex m_instances_mutex;
	/// Shared instances by event GUID
	std::unordered_map<std::string, FMOD_STUDIO_EVENTINSTANCE*> m_active_instances;

	/// Next id playEvent3D() hands out
	u64 m_next_instance_id = 1;    // 0 = null
	/// Individual instances by id
	std::unordered_map<u64, FMOD_STUDIO_EVENTINSTANCE*> m_instances_3d;

	/// Active snapshots by GUID
	std::unordered_map<std::string, FMOD_STUDIO_EVENTINSTANCE*> m_snapshot_instances;

	/// Last position per listener index, entries stay after the listener is gone
	std::vector<glm::vec3> m_listener_positions;
	/// Live listeners
	std::vector<toast::Box<AudioListener>> m_listeners;
	/// Guards #m_listeners and #m_listener_positions
	mutable std::mutex m_listeners_mutex;

	/// Live volumes
	std::vector<toast::Box<AudioVolume>> m_volumes;
	/// Guards #m_volumes
	std::mutex m_volumes_mutex;
};

}
