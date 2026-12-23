/**
 * @file audio_system.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_system.hpp"

#include "assets/audio_bank.hpp"
#include "assets/audio_strings.hpp"
#include "nodes/audio_listener.hpp"
#include "nodes/audio_volume.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <fmod/fmod_errors.h>
#include <format>
#include <ranges>
#include <string>
#include <toast/assets/assets.hpp>
#include <toast/log.hpp>
#include <tuple>

namespace audio {

namespace _detail {

#ifdef _DEBUG
/**
 * @brief Forwards FMOD's own log to ours, in debug builds only
 * @param flags    Level of the message
 * @param func     FMOD function that logged it
 * @param message  The text
 * @return Always FMOD_OK
 */
auto F_CALL fmodLogCallback(FMOD_DEBUG_FLAGS flags, const char* /*file*/, i32 /*line*/, const char* func, const char* message)
    -> FMOD_RESULT {
	const std::string text = std::format("{}: {}", func, message);
	auto severity = logging::Severity::trace;
	if ((flags & FMOD_DEBUG_LEVEL_WARNING) != 0) {
		severity = logging::Severity::warning;
	}
	if ((flags & FMOD_DEBUG_LEVEL_ERROR) != 0) {
		severity = logging::Severity::error;
	}

	const auto [summary, body] = logging::splitFirstLine(text);
	TOAST_MESSAGE(severity, "Audio", summary, body);
	return FMOD_OK;
}
#endif

/**
 * @brief Picks FMOD's stop mode
 * @param allow_fadeout  Let the event fade out
 * @return Fade out or immediate
 */
[[nodiscard]]
auto stopMode(bool allow_fadeout) -> FMOD_STUDIO_STOP_MODE {
	return allow_fadeout ? FMOD_STUDIO_STOP_ALLOWFADEOUT : FMOD_STUDIO_STOP_IMMEDIATE;
}

}

using namespace _detail;

AudioSystem::AudioSystem(AudioSystemConfig config) noexcept : m_config(std::move(config)) {
	ZoneScoped;
	TOAST_ASSERT(s_instance == nullptr, "Audio", "An AudioSystem class already exists");
	s_instance = this;

	auto result = FMOD_Studio_System_Create(&m_system, FMOD_VERSION);
	if (result != FMOD_OK) {
		TOAST_ERROR("Audio", "FMOD could not be created: {}", FMOD_ErrorString(result));
		m_system = nullptr;
		return;
	}

	FMOD_Studio_System_GetCoreSystem(m_system, &m_core_system);

#ifdef _DEBUG
	FMOD_Debug_Initialize(
	    FMOD_DEBUG_LEVEL_LOG | FMOD_DEBUG_LEVEL_WARNING | FMOD_DEBUG_LEVEL_ERROR, FMOD_DEBUG_MODE_CALLBACK, fmodLogCallback, nullptr
	);
#endif

	FMOD_STUDIO_INITFLAGS studio_init_flags = FMOD_STUDIO_INIT_NORMAL;
	if (m_config.live_update) {
		studio_init_flags |= FMOD_STUDIO_INIT_LIVEUPDATE;
	}

	result = FMOD_Studio_System_Initialize(m_system, 512, studio_init_flags, FMOD_INIT_NORMAL, nullptr);
	if (result != FMOD_OK) {
		TOAST_ERROR("Audio", "FMOD could not be initialized: {}", FMOD_ErrorString(result));
		FMOD_Studio_System_Release(m_system);
		m_system = nullptr;
		m_core_system = nullptr;
		return;
	}

	m_listeners.reserve(8);
	m_listener_positions.reserve(8);

	// system stays up without banks shutting it down broke the first import
	if (!loadMasterBanks()) {
		TOAST_WARN(
		    "Audio",
		    "{}.bank or {}.strings.bank is not imported yet; audio stays silent until both are",
		    m_config.master_bank,
		    m_config.master_bank
		);
	}

	// retry next tick since the manifest reload from this event may not have run first
	m_listener.subscribe<event::ReloadAssetsManifest>([this] {
		if (!m_master_banks_loaded) {
			m_retry_master_banks = true;
		}
	});

	TOAST_INFO("Audio", "FMOD instance created");
}

AudioSystem::~AudioSystem() noexcept {
	if (m_system != nullptr) {
		FMOD_Studio_System_Release(m_system);
	}
	m_system = nullptr;
	m_core_system = nullptr;
	s_instance = nullptr;
	TOAST_INFO("Audio", "FMOD instance destroyed");
}

auto AudioSystem::get() noexcept -> AudioSystem& {
	TOAST_ASSERT(s_instance != nullptr, "Audio", "AudioSystem does not exist yet");
	return *s_instance;
}

auto AudioSystem::exists() noexcept -> bool {
	return s_instance != nullptr;
}

auto AudioSystem::loadMasterBanks() -> bool {
	ZoneScoped;
	if (m_master_banks_loaded) {
		return true;
	}
	if (m_system == nullptr) {
		return false;
	}

	assets::Handle<AudioStrings> strings_handle;
	assets::Handle<AudioBank> master_handle;
	if (const auto found = assets::findByName(m_config.master_bank + ".strings.bank", "audio_strings"); !found.empty()) {
		strings_handle = assets::load<AudioStrings>(found.front());
	}
	if (const auto found = assets::findByName(m_config.master_bank + ".bank", "audio_bank"); !found.empty()) {
		master_handle = assets::load<AudioBank>(found.front());
	}

	if (!strings_handle.hasValue() || !master_handle.hasValue()) {
		return false;
	}

	// strings bank must load before any other bank
	TOAST_TRACE("Audio", "Loading strings bank from {}", strings_handle.path());
	if (loadBankData(strings_handle->get()) == nullptr) {
		return false;
	}
	TOAST_TRACE("Audio", "Loading master bank from {}", master_handle.path());
	if (loadBankData(master_handle->get()) == nullptr) {
		return false;
	}

	m_master_banks_loaded = true;
	TOAST_INFO("Audio", "Master banks loaded");
	return true;
}

auto AudioSystem::loadBankData(const std::vector<u8>& data) const -> FMOD_STUDIO_BANK* {
	ZoneScoped;
	if (m_system == nullptr) {
		return nullptr;
	}

	FMOD_STUDIO_BANK* fmod_bank = nullptr;
	const FMOD_RESULT result = FMOD_Studio_System_LoadBankMemory(
	    m_system,
	    reinterpret_cast<const char*>(data.data()),
	    static_cast<i32>(data.size()),
	    FMOD_STUDIO_LOAD_MEMORY,
	    FMOD_STUDIO_LOAD_BANK_NORMAL,
	    &fmod_bank
	);
	if (result != FMOD_OK) {
		TOAST_ERROR("Audio", "FMOD could not load a bank: {}", FMOD_ErrorString(result));
		return nullptr;
	}
	return fmod_bank;
}

void AudioSystem::tick() noexcept {
	ZoneScoped;
	if (m_system == nullptr) {
		return;
	}

	if (m_retry_master_banks) {
		m_retry_master_banks = false;
		try {
			std::ignore = loadMasterBanks();
		} catch (const std::exception& e) { TOAST_ERROR("Audio", "Loading the master banks failed: {}", e.what()); }
	}

	FMOD_Studio_System_Update(m_system);

	std::scoped_lock lock(m_instances_mutex);
	for (auto it = m_active_instances.begin(); it != m_active_instances.end();) {
		FMOD_STUDIO_PLAYBACK_STATE state {};
		if (FMOD_Studio_EventInstance_GetPlaybackState(it->second, &state) == FMOD_OK && state == FMOD_STUDIO_PLAYBACK_STOPPED) {
			FMOD_Studio_EventInstance_Release(it->second);
			it = m_active_instances.erase(it);
		} else {
			FMOD_STUDIO_EVENTDESCRIPTION* desc = nullptr;
			FMOD_BOOL is_3d = 0;
			if (FMOD_Studio_EventInstance_GetDescription(it->second, &desc) == FMOD_OK && desc != nullptr &&
			    FMOD_Studio_EventDescription_Is3D(desc, &is_3d) == FMOD_OK && is_3d != 0) {
				keepOnListener(it->second);
			}
			++it;
		}
	}

	for (auto it = m_instances_3d.begin(); it != m_instances_3d.end();) {
		FMOD_STUDIO_PLAYBACK_STATE state {};
		if (FMOD_Studio_EventInstance_GetPlaybackState(it->second, &state) == FMOD_OK && state == FMOD_STUDIO_PLAYBACK_STOPPED) {
			FMOD_Studio_EventInstance_Release(it->second);
			it = m_instances_3d.erase(it);
		} else {
			++it;
		}
	}
}

void AudioSystem::unloadAll() noexcept {
	if (m_system == nullptr) {
		return;
	}
	{
		std::scoped_lock lock(m_instances_mutex);
		for (auto& [guid, instance] : m_active_instances) {
			FMOD_Studio_EventInstance_Stop(instance, FMOD_STUDIO_STOP_IMMEDIATE);
			FMOD_Studio_EventInstance_Release(instance);
		}
		for (auto& [id, instance] : m_instances_3d) {
			FMOD_Studio_EventInstance_Stop(instance, FMOD_STUDIO_STOP_IMMEDIATE);
			FMOD_Studio_EventInstance_Release(instance);
		}
		for (auto& [guid, instance] : m_snapshot_instances) {
			FMOD_Studio_EventInstance_Stop(instance, FMOD_STUDIO_STOP_IMMEDIATE);
			FMOD_Studio_EventInstance_Release(instance);
		}
		m_active_instances.clear();
		m_instances_3d.clear();
		m_snapshot_instances.clear();
	}
	FMOD_Studio_System_UnloadAll(m_system);
	FMOD_Studio_System_Update(m_system);
	m_master_banks_loaded = false;
	m_retry_master_banks = false;
}

void AudioSystem::masterVolume(f32 volume) {
	if (m_core_system == nullptr) {
		return;
	}
	FMOD_CHANNELGROUP* master = nullptr;
	if (FMOD_System_GetMasterChannelGroup(m_core_system, &master) == FMOD_OK && master != nullptr) {
		FMOD_ChannelGroup_SetVolume(master, std::clamp(volume, 0.0F, 1.0F));
	}
}

auto AudioSystem::loadBank(const std::vector<u8>& data) const -> std::pair<FMOD_STUDIO_BANK*, std::vector<std::string>> {
	ZoneScoped;
	if (data.empty()) {
		TOAST_WARN("Audio", "Tried to load empty bank");
		return {nullptr, {}};
	}

	FMOD_STUDIO_BANK* fmod_bank = loadBankData(data);
	if (fmod_bank == nullptr) {
		return {nullptr, {}};
	}

	i32 event_count = 0;
	FMOD_Studio_Bank_GetEventCount(fmod_bank, &event_count);
	std::vector<FMOD_STUDIO_EVENTDESCRIPTION*> events(static_cast<usize>(event_count));
	FMOD_Studio_Bank_GetEventList(fmod_bank, events.data(), event_count, &event_count);
	std::vector<std::string> event_paths;
	for (auto* desc : events) {
		std::array<char, 512> path {};
		i32 retrieved = 0;
		FMOD_Studio_EventDescription_GetPath(desc, path.data(), static_cast<i32>(path.size()), &retrieved);
		// retrieved counts the terminating zero
		event_paths.emplace_back(path.data(), static_cast<usize>(std::max(retrieved - 1, 0)));
	}

	return {fmod_bank, event_paths};
}

void AudioSystem::unloadBank(FMOD_STUDIO_BANK* bank) const {
	if (bank != nullptr && m_system != nullptr) {
		FMOD_Studio_Bank_Unload(bank);
	}
}

void AudioSystem::updateListenerAttributes(
    i32 id, glm::vec3 pos, glm::vec3 velocity, glm::vec3 forward, glm::vec3 up, std::optional<glm::vec3> attenuation_override
) {
	if (m_system == nullptr) {
		return;
	}
	FMOD_3D_ATTRIBUTES attr = {};
	attr.position = {pos.x, pos.y, pos.z};
	attr.velocity = {velocity.x, velocity.y, velocity.z};
	attr.forward = {forward.x, forward.y, forward.z};
	attr.up = {up.x, up.y, up.z};

	FMOD_VECTOR atten = {};
	FMOD_VECTOR* atten_ptr = nullptr;
	if (attenuation_override) {
		atten = {attenuation_override->x, attenuation_override->y, attenuation_override->z};
		atten_ptr = &atten;
	}

	FMOD_Studio_System_SetListenerAttributes(m_system, id, &attr, atten_ptr);
}

void AudioSystem::updateListenerWeight(i32 id, f32 weight) {
	if (m_system != nullptr) {
		FMOD_Studio_System_SetListenerWeight(m_system, id, weight);
	}
}

void AudioSystem::setListenerPosition(i32 index, glm::vec3 pos) {
	if (index < 0) {
		return;
	}
	std::scoped_lock lock(m_listeners_mutex);
	if (static_cast<usize>(index) >= m_listener_positions.size()) {
		m_listener_positions.resize(static_cast<usize>(index) + 1);
	}
	m_listener_positions[static_cast<usize>(index)] = pos;
}

auto AudioSystem::listenerPositions() const -> std::vector<glm::vec3> {
	std::scoped_lock lock(m_listeners_mutex);
	return m_listener_positions;
}

void AudioSystem::registerListener(AudioListener& listener) {
	std::scoped_lock lock(m_listeners_mutex, m_volumes_mutex);
	const auto box = listener.box().as<AudioListener>();
	if (std::ranges::contains(m_listeners, box)) {
		TOAST_WARN("Audio", "Listener {} is already registered", listener.name());
		return;
	}

	m_listeners.emplace_back(box);

	for (auto& vol : m_volumes) {
		vol->setListeners(m_listeners);
	}

	TOAST_INFO("Audio", "Registering listener {}", listener.name());
}

void AudioSystem::unregisterListener(AudioListener& listener) {
	std::scoped_lock lock(m_listeners_mutex, m_volumes_mutex);
	std::erase(m_listeners, listener.box().as<AudioListener>());

	for (auto& vol : m_volumes) {
		vol->setListeners(m_listeners);
	}

	TOAST_INFO("Audio", "Unregistering listener {}", listener.name());
}

void AudioSystem::registerVolume(AudioVolume& volume) {
	std::scoped_lock lock(m_volumes_mutex, m_listeners_mutex);
	m_volumes.push_back(volume.box().as<AudioVolume>());
	volume.setListeners(m_listeners);
	TOAST_INFO("Audio", "Registering volume {}", volume.name());
}

void AudioSystem::unregisterVolume(AudioVolume& volume) {
	std::scoped_lock lock(m_volumes_mutex);
	std::erase(m_volumes, volume.box().as<AudioVolume>());
	TOAST_INFO("Audio", "Unregistering volume {}", volume.name());
}

void AudioSystem::playEvent(std::string_view guid_str) {
	std::scoped_lock lock(m_instances_mutex);
	FMOD_STUDIO_EVENTINSTANCE* inst = getOrCreateInstance(guid_str);
	if (inst == nullptr) {
		return;
	}

	FMOD_STUDIO_EVENTDESCRIPTION* desc = nullptr;
	FMOD_BOOL is_3d = 0;
	if (FMOD_Studio_EventInstance_GetDescription(inst, &desc) == FMOD_OK && desc != nullptr) {
		FMOD_Studio_EventDescription_Is3D(desc, &is_3d);
	}
	if (is_3d != 0) {
		keepOnListener(inst);
	}

	const FMOD_RESULT result = FMOD_Studio_EventInstance_Start(inst);
	if (result != FMOD_OK) {
		TOAST_ERROR("Audio", "FMOD could not start event {}: {}", guid_str, FMOD_ErrorString(result));
		return;
	}
	TOAST_INFO("Audio", "Playing event {}{}", guid_str, is_3d != 0 ? " (3D event, kept on the listener)" : "");
}

void AudioSystem::keepOnListener(FMOD_STUDIO_EVENTINSTANCE* inst) const {
	FMOD_3D_ATTRIBUTES attr = {};
	const auto positions = listenerPositions();
	if (!positions.empty()) {
		const glm::vec3& pos = positions.front();
		attr.position = {pos.x, pos.y, pos.z};
	}
	attr.forward = {0.0F, 0.0F, 1.0F};
	attr.up = {0.0F, 1.0F, 0.0F};
	FMOD_Studio_EventInstance_Set3DAttributes(inst, &attr);
}

void AudioSystem::stopEvent(std::string_view guid_str, bool allow_fadeout) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_active_instances.find(std::string(guid_str)); it != m_active_instances.end()) {
		FMOD_Studio_EventInstance_Stop(it->second, stopMode(allow_fadeout));
		FMOD_Studio_EventInstance_Release(it->second);
		m_active_instances.erase(it);
	}
}

void AudioSystem::pauseEvent(std::string_view guid_str, bool value) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_active_instances.find(std::string(guid_str)); it != m_active_instances.end()) {
		FMOD_Studio_EventInstance_SetPaused(it->second, static_cast<FMOD_BOOL>(value));
	}
}

void AudioSystem::setParameter(std::string_view guid_str, std::string_view name, f32 value) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_active_instances.find(std::string(guid_str)); it != m_active_instances.end()) {
		const std::string null_terminated_name(name);
		FMOD_Studio_EventInstance_SetParameterByName(it->second, null_terminated_name.c_str(), value, false);
	}
}

void AudioSystem::setParameter(std::string_view guid_str, std::string_view name, bool value) {
	setParameter(guid_str, name, value ? 1.0F : 0.0F);
}

void AudioSystem::setVolume(std::string_view guid_str, f32 volume) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_active_instances.find(std::string(guid_str)); it != m_active_instances.end()) {
		FMOD_Studio_EventInstance_SetVolume(it->second, volume);
	}
}

void AudioSystem::setPitch(std::string_view guid_str, f32 pitch) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_active_instances.find(std::string(guid_str)); it != m_active_instances.end()) {
		FMOD_Studio_EventInstance_SetPitch(it->second, pitch);
	}
}

auto AudioSystem::isEventPlaying(std::string_view guid_str) -> bool {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_active_instances.find(std::string(guid_str)); it != m_active_instances.end()) {
		FMOD_STUDIO_PLAYBACK_STATE state {};
		if (FMOD_Studio_EventInstance_GetPlaybackState(it->second, &state) == FMOD_OK) {
			return state == FMOD_STUDIO_PLAYBACK_PLAYING || state == FMOD_STUDIO_PLAYBACK_STARTING;
		}
	}
	return false;
}

void AudioSystem::setGlobalParameter(std::string_view name, f32 value) {
	if (m_system == nullptr) {
		return;
	}
	const std::string null_terminated_name(name);
	const FMOD_RESULT result = FMOD_Studio_System_SetParameterByName(m_system, null_terminated_name.c_str(), value, false);
	if (result != FMOD_OK) {
		TOAST_WARN("Audio", "Could not set the global parameter {}: {}", name, FMOD_ErrorString(result));
	}
}

auto AudioSystem::getOrCreateInstance(std::string_view guid_str) -> FMOD_STUDIO_EVENTINSTANCE* {
	if (m_system == nullptr) {
		return nullptr;
	}
	const std::string null_terminated_guid(guid_str);
	if (auto it = m_active_instances.find(null_terminated_guid); it != m_active_instances.end()) {
		return it->second;
	}

	FMOD_STUDIO_EVENTDESCRIPTION* event_desc = nullptr;
	FMOD_RESULT result = FMOD_Studio_System_GetEvent(m_system, null_terminated_guid.c_str(), &event_desc);

	if (result != FMOD_OK || event_desc == nullptr) {
		TOAST_ERROR("Audio", "Could not find FMOD event description for GUID: {}", guid_str);
		return nullptr;
	}

	FMOD_STUDIO_EVENTINSTANCE* instance_handle = nullptr;
	result = FMOD_Studio_EventDescription_CreateInstance(event_desc, &instance_handle);
	if (result != FMOD_OK || instance_handle == nullptr) {
		TOAST_ERROR("Audio", "Failed to create FMOD instance for GUID: {}", guid_str);
		return nullptr;
	}

	m_active_instances[null_terminated_guid] = instance_handle;
	return instance_handle;
}

auto AudioSystem::playEvent3D(std::string_view guid_str) -> u64 {
	if (m_system == nullptr) {
		return 0;
	}
	FMOD_STUDIO_EVENTDESCRIPTION* event_desc = nullptr;
	const std::string null_terminated_guid(guid_str);

	if (FMOD_Studio_System_GetEvent(m_system, null_terminated_guid.c_str(), &event_desc) != FMOD_OK) {
		return 0;
	}

	FMOD_STUDIO_EVENTINSTANCE* instance = nullptr;
	FMOD_Studio_EventDescription_CreateInstance(event_desc, &instance);

	if (instance != nullptr) {
		std::scoped_lock lock(m_instances_mutex);
		const u64 id = m_next_instance_id++;
		m_instances_3d[id] = instance;
		FMOD_Studio_EventInstance_Start(instance);
		return id;
	}
	return 0;
}

void AudioSystem::stopEvent3D(u64 instance_id, bool allow_fadeout) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_Studio_EventInstance_Stop(it->second, stopMode(allow_fadeout));
		FMOD_Studio_EventInstance_Release(it->second);
		m_instances_3d.erase(it);
	}
}

void AudioSystem::set3DAttributes(
    u64 instance_id, const glm::vec3& pos, const glm::vec3& vel, const glm::vec3& fwd, const glm::vec3& up
) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_3D_ATTRIBUTES attributes = {};

		attributes.position = {pos.x, pos.y, pos.z};
		attributes.velocity = {vel.x, vel.y, vel.z};
		attributes.forward = {fwd.x, fwd.y, fwd.z};
		attributes.up = {up.x, up.y, up.z};

		FMOD_Studio_EventInstance_Set3DAttributes(it->second, &attributes);
	}
}

void AudioSystem::set3DMinMaxDistance(u64 instance_id, f32 min_distance, f32 max_distance) {
	set3DOverrideAttenuation(instance_id, min_distance, max_distance);
}

void AudioSystem::pauseEvent(u64 instance_id, bool value) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_Studio_EventInstance_SetPaused(it->second, static_cast<FMOD_BOOL>(value));
	}
}

void AudioSystem::setParameter(u64 instance_id, std::string_view name, f32 value) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		const std::string null_terminated_name(name);
		FMOD_Studio_EventInstance_SetParameterByName(it->second, null_terminated_name.c_str(), value, false);
	}
}

void AudioSystem::setParameter(u64 instance_id, std::string_view name, bool value) {
	setParameter(instance_id, name, value ? 1.0F : 0.0F);
}

void AudioSystem::setVolume(u64 instance_id, f32 volume) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_Studio_EventInstance_SetVolume(it->second, volume);
	}
}

void AudioSystem::setPitch(u64 instance_id, f32 pitch) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_Studio_EventInstance_SetPitch(it->second, pitch);
	}
}

auto AudioSystem::isEventPlaying(u64 instance_id) -> bool {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_STUDIO_PLAYBACK_STATE state {};
		if (FMOD_Studio_EventInstance_GetPlaybackState(it->second, &state) == FMOD_OK) {
			return state == FMOD_STUDIO_PLAYBACK_PLAYING || state == FMOD_STUDIO_PLAYBACK_STARTING;
		}
	}
	return false;
}

void AudioSystem::set3DOverrideAttenuation(u64 instance_id, f32 min_distance, f32 max_distance) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_Studio_EventInstance_SetProperty(it->second, FMOD_STUDIO_EVENT_PROPERTY_MINIMUM_DISTANCE, min_distance);
		FMOD_Studio_EventInstance_SetProperty(it->second, FMOD_STUDIO_EVENT_PROPERTY_MAXIMUM_DISTANCE, max_distance);
	}
}

void AudioSystem::setVcaVolume(std::string_view guid_str, f32 volume) {
	if (m_system == nullptr) {
		return;
	}
	FMOD_STUDIO_VCA* vca = nullptr;
	const std::string null_terminated_guid(guid_str);
	if (FMOD_Studio_System_GetVCA(m_system, null_terminated_guid.c_str(), &vca) == FMOD_OK && vca != nullptr) {
		FMOD_Studio_VCA_SetVolume(vca, volume);
	} else {
		TOAST_WARN("Audio", "VCA not found: {}", guid_str);
	}
}

void AudioSystem::setBusVolume(std::string_view guid_str, f32 volume) {
	if (m_system == nullptr) {
		return;
	}
	FMOD_STUDIO_BUS* bus = nullptr;
	const std::string null_terminated_guid(guid_str);
	if (FMOD_Studio_System_GetBus(m_system, null_terminated_guid.c_str(), &bus) == FMOD_OK && bus != nullptr) {
		FMOD_Studio_Bus_SetVolume(bus, volume);
	} else {
		TOAST_WARN("Audio", "Bus not found: {}", guid_str);
	}
}

void AudioSystem::setPortVolume(std::string_view guid_str, f32 volume) {
	setBusVolume(guid_str, volume);
}

auto AudioSystem::getRawInstance(u64 instance_id) -> FMOD_STUDIO_EVENTINSTANCE* {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		return it->second;
	}
	return nullptr;
}

void AudioSystem::keyOffEvent(u64 instance_id) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		const FMOD_RESULT result = FMOD_Studio_EventInstance_KeyOff(it->second);
		if (result != FMOD_OK) {
			TOAST_WARN("Audio", "KeyOff failed: {}", FMOD_ErrorString(result));
		}
	}
}

auto AudioSystem::getTimelinePosition(u64 instance_id) -> i32 {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		i32 position = -1;
		FMOD_Studio_EventInstance_GetTimelinePosition(it->second, &position);
		return position;
	}
	return -1;
}

void AudioSystem::setTimelinePosition(u64 instance_id, i32 ms) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		const FMOD_RESULT result = FMOD_Studio_EventInstance_SetTimelinePosition(it->second, ms);
		if (result != FMOD_OK) {
			TOAST_WARN("Audio", "SetTimelinePosition failed: {}", FMOD_ErrorString(result));
		}
	}
}

void AudioSystem::setParameterByID(u64 instance_id, FMOD_STUDIO_PARAMETER_ID id, f32 value) {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_Studio_EventInstance_SetParameterByID(it->second, id, value, false);
	}
}

auto AudioSystem::getPlaybackState(u64 instance_id) -> FMOD_STUDIO_PLAYBACK_STATE {
	std::scoped_lock lock(m_instances_mutex);
	if (auto it = m_instances_3d.find(instance_id); it != m_instances_3d.end()) {
		FMOD_STUDIO_PLAYBACK_STATE state = FMOD_STUDIO_PLAYBACK_STOPPED;
		FMOD_Studio_EventInstance_GetPlaybackState(it->second, &state);
		return state;
	}
	return FMOD_STUDIO_PLAYBACK_STOPPED;
}

void AudioSystem::setSnapshotIntensity(std::string_view guid_str, f32 intensity) {
	std::scoped_lock lock(m_instances_mutex);
	const std::string key(guid_str);
	if (auto it = m_snapshot_instances.find(key); it != m_snapshot_instances.end() && it->second != nullptr) {
		const f32 clamped = std::clamp(intensity, 0.0F, 1.0F);
		FMOD_Studio_EventInstance_SetParameterByName(it->second, "intensity", clamped, false);
	} else {
		TOAST_WARN("Audio", "Snapshot intensity set for inactive snapshot {} -> {}", guid_str, intensity);
	}
}

void AudioSystem::setSnapshotEnabled(std::string_view guid_str, bool enabled) {
	if (m_system == nullptr) {
		return;
	}
	std::scoped_lock lock(m_instances_mutex);
	const std::string key(guid_str);
	if (enabled) {
		if (!m_snapshot_instances.contains(key)) {
			FMOD_STUDIO_EVENTDESCRIPTION* desc = nullptr;
			if (FMOD_Studio_System_GetEvent(m_system, key.c_str(), &desc) == FMOD_OK && desc != nullptr) {
				FMOD_STUDIO_EVENTINSTANCE* inst = nullptr;
				if (FMOD_Studio_EventDescription_CreateInstance(desc, &inst) == FMOD_OK && inst != nullptr) {
					m_snapshot_instances[key] = inst;
					FMOD_Studio_EventInstance_Start(inst);
					TOAST_INFO("Audio", "Snapshot {} enabled", guid_str);
				} else {
					TOAST_WARN("Audio", "Failed to create snapshot instance for {}", guid_str);
				}
			} else {
				TOAST_WARN("Audio", "Snapshot event not found: {}", guid_str);
			}
		}
	} else {
		if (auto it = m_snapshot_instances.find(key); it != m_snapshot_instances.end()) {
			FMOD_Studio_EventInstance_Stop(it->second, FMOD_STUDIO_STOP_ALLOWFADEOUT);
			FMOD_Studio_EventInstance_Release(it->second);
			m_snapshot_instances.erase(it);
			TOAST_INFO("Audio", "Snapshot {} disabled", guid_str);
		}
	}
}

}
