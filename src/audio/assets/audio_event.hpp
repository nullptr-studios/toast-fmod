/**
 * @file audio_event.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioEvent, an FMOD event as an asset
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_object.hpp"

#include <memory>

namespace audio {

/**
 * @brief An event of the FMOD Studio project, written when its strings bank is imported
 *
 * It holds the event's path and GUID, not the sound. The sound is in the bank the event was assigned to, and that
 * bank has to be loaded before the event can play.
 */
class [[ToastAsset(
    Type("audio_event"), Extension(".tae"), Loader(schema_toml), Schema("core://FMOD/schemas/audio.schema.json"),
    Name("Audio Event"), Icon("volume-2"), Color("Beige"), Chip("EVENT"), Category("Audio"), ReadOnly
)]] AudioEvent : public AudioObject {
public:
	/**
	 * @brief Reads the event from its file
	 * @param table   Parsed `.tae` file
	 * @param schema  Schema the file names
	 */
	explicit AudioEvent(const toml::table& table, assets::Handle<assets::Schema> schema = {})
	    : AudioObject(table, std::move(schema)) { }

	/**
	 * @brief Returns the asset type name
	 * @return `audio_event`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "audio_event";
	}

	/**
	 * @brief Creates the asset from its file
	 * @param table   Parsed `.tae` file
	 * @param schema  Schema the file names
	 * @return The asset, never null
	 */
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<AudioEvent> {
		return std::make_unique<AudioEvent>(table, std::move(schema));
	}
};

}
