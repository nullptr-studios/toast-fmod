/**
 * @file audio_bus.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioBus, a mixer bus as an asset
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_object.hpp"

#include <memory>

namespace audio {

/// A bus of the FMOD Studio mixer, written when its strings bank is imported
class [[ToastAsset(
    Type("audio_bus"), Extension(".tbus"), Loader(schema_toml), Schema("core://FMOD/schemas/audio.schema.json"), Name("Bus"),
    Icon("sliders-vertical"), Color("Beige"), Chip("BUS"), Category("Audio"), ReadOnly
)]] AudioBus : public AudioObject {
public:
	/**
	 * @brief Reads the bus from its file
	 * @param table   Parsed `.tbus` file
	 * @param schema  Schema the file names
	 */
	explicit AudioBus(const toml::table& table, assets::Handle<assets::Schema> schema = {})
	    : AudioObject(table, std::move(schema)) { }

	/**
	 * @brief Returns the asset type name
	 * @return `audio_bus`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "audio_bus";
	}

	/**
	 * @brief Creates the asset from its file
	 * @param table   Parsed `.tbus` file
	 * @param schema  Schema the file names
	 * @return The asset, never null
	 */
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<AudioBus> {
		return std::make_unique<AudioBus>(table, std::move(schema));
	}

	/**
	 * @brief Sets the volume of everything routed through the bus
	 * @param volume  Linear gain, not clamped
	 */
	void setVolume(f32 volume) const;
};

}
