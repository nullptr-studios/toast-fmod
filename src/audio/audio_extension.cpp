/**
 * @file audio_extension.cpp
 *
 * @ingroup api_ext_fmod
 */

#include "audio.hpp"
#include "audio_system.hpp"

#include <memory>
#include <optional>
#include <string>
#include <toast/extensions/extension.hpp>
#include <toast/log.hpp>
#include <toast/scripting/lua.hpp>
#include <toast/settings/group.hpp>

namespace audio {

namespace _detail {

#ifdef _DEBUG
constexpr bool k_live_update_default = true;
#else
constexpr bool k_live_update_default = false;
#endif

struct Settings : toast::params::Group<"audio"> {
	f32 master_volume = param(
	    &master_volume, "master_volume", 1.0F,
	    {.name = "Master volume", .min = 0.0F, .max = 1.0F, .description = "Volume of everything that is played"}
	);

	bool live_update = param(
	    &live_update, "live_update", k_live_update_default,
	    {.name = "Live update",
			 .description = "Lets FMOD Studio connect to the game to edit the mix while it runs",
			 .requires_restart = true}
	);

	std::string master_bank = param(
	    &master_bank, "master_bank", std::string("Master"),
	    {.name = "Master bank",
			 .description = "Name of the strings bank and the bank that are loaded before the others (Master for Master.bank)",
			 .requires_restart = true}
	);
};

class AudioExtension : public toast::Extension {
public:
	void init(toast::ExtensionContext& ctx) override {
		TOAST_INFO("Audio", "{} {} is starting", ctx.manifest().name, ctx.manifest().versionString());
		m_settings = std::make_unique<Settings>();

		m_system = std::make_unique<AudioSystem>(
		    AudioSystemConfig {.live_update = m_settings->live_update, .master_bank = m_settings->master_bank}
		);
		applyMasterVolume();

		bindLua(ctx);
	}

	void load(toast::ExtensionContext& /*ctx*/) override {
		TOAST_INFO("Audio", "project open, looking for the master banks");
		if (m_system) {
			m_system->retryMasterBanks();
		}
	}

	void tick(toast::ExtensionContext& /*ctx*/) override {
		if (!m_system) {
			return;
		}
		if (m_settings->master_volume != m_applied_volume) {
			applyMasterVolume();
		}
		m_system->tick();
	}

	void unload(toast::ExtensionContext& /*ctx*/) override {
		TOAST_INFO("Audio", "project closed, unloading the banks");
		if (m_system) {
			m_system->unloadAll();
		}
	}

	void destroy(toast::ExtensionContext& /*ctx*/) override {
		TOAST_INFO("Audio", "FMOD is shutting down");
		m_system.reset();
		m_settings.reset();
	}

private:
	void applyMasterVolume() {
		m_applied_volume = m_settings->master_volume;
		m_system->masterVolume(m_applied_volume);
	}

	static void bindLua(toast::ExtensionContext& ctx) {
		auto lua = ctx.lua();
		lua.function("play", [](const std::string& event) -> u64 { return play(event); });
		lua.function("stop", [](u64 handle, std::optional<bool> allow_fadeout) { stop(handle, allow_fadeout.value_or(true)); });
		lua.function("pause", [](u64 handle, bool paused) { pause(handle, paused); });
		lua.function("isPlaying", [](u64 handle) -> bool { return isPlaying(handle); });
		lua.function("isRunning", [] { return isRunning(); });

		lua.function("setParameter", [](const std::string& name, f32 value) { setGlobalParameter(name, value); });
		lua.function("setEventParameter", [](u64 handle, const std::string& name, f32 value) { setParameter(handle, name, value); });
		lua.function("setVolume", [](u64 handle, f32 volume) { setVolume(handle, volume); });
		lua.function("setPitch", [](u64 handle, f32 pitch) { setPitch(handle, pitch); });

		lua.function("setBusVolume", [](const std::string& bus, f32 volume) { setBusVolume(bus, volume); });
		lua.function("setVcaVolume", [](const std::string& vca, f32 volume) { setVcaVolume(vca, volume); });
		lua.function("setMasterVolume", [](f32 volume) { setMasterVolume(volume); });
	}

	std::unique_ptr<Settings> m_settings;
	std::unique_ptr<AudioSystem> m_system;
	f32 m_applied_volume = 1.0F;
};

}

using namespace _detail;

}

TOAST_EXTENSION(audio::AudioExtension)
