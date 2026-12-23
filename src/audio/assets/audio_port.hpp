/**
 * @file audio_port.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioPort, an output port as an asset
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_object.hpp"

#include <memory>

namespace audio {

/// A port of the FMOD Studio mixer, such as a controller speaker, written when its strings bank is imported
class [[ToastAsset(
    Type("audio_port"), Extension(".taport"), Loader(schema_toml), Schema("core://FMOD/schemas/audio.schema.json"), Name("Port"),
    Icon("speaker"), Color("Beige"), Chip("PORT"), Category("Audio"), ReadOnly
)]] AudioPort : public AudioObject {
public:
	/**
	 * @brief Reads the port from its file
	 * @param table   Parsed `.taport` file
	 * @param schema  Schema the file names
	 */
	explicit AudioPort(const toml::table& table, assets::Handle<assets::Schema> schema = {})
	    : AudioObject(table, std::move(schema)) { }

	/**
	 * @brief Returns the asset type name
	 * @return `audio_port`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "audio_port";
	}

	/**
	 * @brief Creates the asset from its file
	 * @param table   Parsed `.taport` file
	 * @param schema  Schema the file names
	 * @return The asset, never null
	 */
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<AudioPort> {
		return std::make_unique<AudioPort>(table, std::move(schema));
	}

	/**
	 * @brief Sets the volume of everything routed to the port
	 * @param volume  Linear gain, not clamped
	 */
	void setVolume(f32 volume) const;
};

}
