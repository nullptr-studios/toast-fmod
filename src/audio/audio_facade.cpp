/**
 * @file audio_facade.cpp
 * @ingroup api_ext_fmod
 */

#include "assets/audio_bus.hpp"
#include "assets/audio_event.hpp"
#include "assets/audio_vca.hpp"
#include "audio.hpp"
#include "audio_system.hpp"

#include <string>
#include <toast/assets/assets.hpp>
#include <toast/log.hpp>

namespace audio {

namespace _detail {

/**
 * @brief Tells whether a name can go to FMOD as it is
 * @param name  What the caller passed
 * @return True for an FMOD path or a GUID in braces, false for anything else, which is taken as an asset URI
 */
[[nodiscard]]
auto isFmodName(std::string_view name) -> bool {
	return name.starts_with("event:/") || name.starts_with("bus:/") || name.starts_with("vca:/") ||
	       name.starts_with("snapshot:/") || name.starts_with("{");
}

/**
 * @brief Turns what the caller passed into something FMOD understands
 * @tparam T    Asset class to load when it's a URI
 * @param name  FMOD path, GUID or asset URI
 * @return The path or GUID, empty when the asset can't be loaded
 */
template<typename T>
[[nodiscard]]
auto fmodNameOf(std::string_view name) -> std::string {
	if (isFmodName(name)) {
		return std::string(name);
	}
	auto handle = assets::load<T>(name);
	return handle.hasValue() ? std::string(handle->guid()) : std::string {};
}

/**
 * @brief Starts an instance and places it on the first listener
 * @param guid  FMOD path or GUID
 * @return Handle to the instance, or 0
 */
auto startEvent(const std::string& guid) -> EventHandle {
	if (guid.empty() || !AudioSystem::exists()) {
		return 0;
	}
	auto& sys = AudioSystem::get();
	const EventHandle handle = sys.playEvent3D(guid);
	if (handle != 0) {
		const auto listeners = sys.listenerPositions();
		const glm::vec3 position = listeners.empty() ? glm::vec3 {0.0F} : listeners.front();
		sys.set3DAttributes(handle, position, glm::vec3 {0.0F}, glm::vec3 {0.0F, 0.0F, 1.0F}, glm::vec3 {0.0F, 1.0F, 0.0F});
	}
	return handle;
}

}

using namespace _detail;

auto isRunning() -> bool {
	return AudioSystem::exists() && AudioSystem::get().running();
}

auto play(std::string_view event) -> EventHandle {
	const std::string guid = fmodNameOf<AudioEvent>(event);
	if (guid.empty()) {
		TOAST_WARN("Audio", "audio.play: '{}' is not an audio event", event);
		return 0;
	}
	return startEvent(guid);
}

auto play(toast::UID event) -> EventHandle {
	auto handle = assets::load<AudioEvent>(event);
	if (!handle.hasValue()) {
		TOAST_WARN("Audio", "audio.play: {} is not an audio event", event.get());
		return 0;
	}
	return startEvent(std::string(handle->guid()));
}

void stop(EventHandle handle, bool allow_fadeout) {
	if (AudioSystem::exists()) {
		AudioSystem::get().stopEvent3D(handle, allow_fadeout);
	}
}

void pause(EventHandle handle, bool paused) {
	if (AudioSystem::exists()) {
		AudioSystem::get().pauseEvent(handle, paused);
	}
}

auto isPlaying(EventHandle handle) -> bool {
	return AudioSystem::exists() && AudioSystem::get().isEventPlaying(handle);
}

void setParameter(EventHandle handle, std::string_view name, f32 value) {
	if (AudioSystem::exists()) {
		AudioSystem::get().setParameter(handle, name, value);
	}
}

void setVolume(EventHandle handle, f32 volume) {
	if (AudioSystem::exists()) {
		AudioSystem::get().setVolume(handle, volume);
	}
}

void setPitch(EventHandle handle, f32 pitch) {
	if (AudioSystem::exists()) {
		AudioSystem::get().setPitch(handle, pitch);
	}
}

void setGlobalParameter(std::string_view name, f32 value) {
	if (AudioSystem::exists()) {
		AudioSystem::get().setGlobalParameter(name, value);
	}
}

void setBusVolume(std::string_view bus, f32 volume) {
	const std::string guid = fmodNameOf<AudioBus>(bus);
	if (guid.empty()) {
		TOAST_WARN("Audio", "audio.setBusVolume: '{}' is not an audio bus", bus);
		return;
	}
	if (AudioSystem::exists()) {
		AudioSystem::get().setBusVolume(guid, volume);
	}
}

void setVcaVolume(std::string_view vca, f32 volume) {
	const std::string guid = fmodNameOf<AudioVca>(vca);
	if (guid.empty()) {
		TOAST_WARN("Audio", "audio.setVcaVolume: '{}' is not an audio VCA", vca);
		return;
	}
	if (AudioSystem::exists()) {
		AudioSystem::get().setVcaVolume(guid, volume);
	}
}

void setMasterVolume(f32 volume) {
	if (AudioSystem::exists()) {
		AudioSystem::get().masterVolume(volume);
	}
}

}
