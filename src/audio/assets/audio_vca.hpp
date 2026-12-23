/**
 * @file audio_vca.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioVca, a VCA as an asset
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_object.hpp"

#include <memory>

namespace audio {

/// A VCA of the FMOD Studio mixer, written when its strings bank is imported
class [[ToastAsset(
    Type("audio_vca"), Extension(".tvca"), Loader(schema_toml), Schema("core://FMOD/schemas/audio.schema.json"), Name("VCA"),
    Icon("sliders-horizontal"), Color("Beige"), Chip("VCA"), Category("Audio"), ReadOnly
)]] AudioVca : public AudioObject {
public:
	/**
	 * @brief Reads the VCA from its file
	 * @param table   Parsed `.tvca` file
	 * @param schema  Schema the file names
	 */
	explicit AudioVca(const toml::table& table, assets::Handle<assets::Schema> schema = {})
	    : AudioObject(table, std::move(schema)) { }

	/**
	 * @brief Returns the asset type name
	 * @return `audio_vca`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "audio_vca";
	}

	/**
	 * @brief Creates the asset from its file
	 * @param table   Parsed `.tvca` file
	 * @param schema  Schema the file names
	 * @return The asset, never null
	 */
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<AudioVca> {
		return std::make_unique<AudioVca>(table, std::move(schema));
	}

	/**
	 * @brief Sets the volume of every bus the VCA controls
	 * @param volume  Linear gain, not clamped
	 */
	void setVolume(f32 volume) const;
};

}
