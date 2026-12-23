/**
 * @file audio_snapshot.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioSnapshot, a mixer snapshot as an asset
 * @ingroup api_ext_fmod
 */

#pragma once

#include "audio_object.hpp"

#include <memory>

namespace audio {

/**
 * @brief A snapshot of the FMOD Studio mixer, written when its strings bank is imported
 * @see SnapshotVolume, which drives one from the listener's position
 */
class [[ToastAsset(
    Type("audio_snapshot"), Extension(".tasnap"), Loader(schema_toml), Schema("core://FMOD/schemas/audio.schema.json"),
    Name("Snapshot"), Icon("activity"), Color("Beige"), Chip("SNAP"), Category("Audio"), ReadOnly
)]] AudioSnapshot : public AudioObject {
public:
	/**
	 * @brief Reads the snapshot from its file
	 * @param table   Parsed `.tasnap` file
	 * @param schema  Schema the file names
	 */
	explicit AudioSnapshot(const toml::table& table, assets::Handle<assets::Schema> schema = {})
	    : AudioObject(table, std::move(schema)) { }

	/**
	 * @brief Returns the asset type name
	 * @return `audio_snapshot`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "audio_snapshot";
	}

	/**
	 * @brief Creates the asset from its file
	 * @param table   Parsed `.tasnap` file
	 * @param schema  Schema the file names
	 * @return The asset, never null
	 */
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<AudioSnapshot> {
		return std::make_unique<AudioSnapshot>(table, std::move(schema));
	}

	/**
	 * @brief Sets how strongly the snapshot applies, call setEnabled() first
	 * @param intensity  Clamped to 0..1, needs the intensity exposed as a parameter in FMOD Studio
	 */
	void setIntensity(f32 intensity) const;
	/**
	 * @brief Starts or stops the snapshot
	 * @param enabled  True to start it, false to stop it with its fade out
	 */
	void setEnabled(bool enabled) const;
};

}
