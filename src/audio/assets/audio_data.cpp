/**
 * @file audio_data.cpp
 * @ingroup api_ext_fmod
 */

#include "../audio_system.hpp"
#include "audio_bus.hpp"
#include "audio_port.hpp"
#include "audio_snapshot.hpp"
#include "audio_vca.hpp"

namespace audio {

namespace _detail {

/**
 * @brief Tells whether AudioSystem can be called
 * @return True while the extension is up
 */
[[nodiscard]]
auto ready() -> bool {
	return AudioSystem::exists();
}

}

using namespace _detail;

void AudioBus::setVolume(f32 volume) const {
	if (ready()) {
		AudioSystem::get().setBusVolume(guid(), volume);
	}
}

void AudioVca::setVolume(f32 volume) const {
	if (ready()) {
		AudioSystem::get().setVcaVolume(guid(), volume);
	}
}

void AudioPort::setVolume(f32 volume) const {
	if (ready()) {
		AudioSystem::get().setPortVolume(guid(), volume);
	}
}

void AudioSnapshot::setIntensity(f32 intensity) const {
	if (ready()) {
		AudioSystem::get().setSnapshotIntensity(guid(), intensity);
	}
}

void AudioSnapshot::setEnabled(bool enabled) const {
	if (ready()) {
		AudioSystem::get().setSnapshotEnabled(guid(), enabled);
	}
}

}
