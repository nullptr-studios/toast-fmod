/**
 * @file audio_strings.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioStrings, the strings bank that gives FMOD objects their names
 * @ingroup api_ext_fmod
 */

#pragma once

#include <memory>
#include <string_view>
#include <toast/assets/asset_type.hpp>
#include <vector>

namespace audio {

/**
 * @brief The bytes of a `.strings.bank`, whose import also creates the event, bus, VCA, port and snapshot assets
 *
 * FMOD Studio builds it next to the master bank. It's the only file that maps paths to GUIDs.
 */
class [[ToastAsset(
    Type("audio_strings"), Extension(".strings.bank"), Sources(".strings.bank"), Name("Audio Strings"), Icon("book-headphones"),
    Color("Beige"), Chip("BSTR"), Category("Audio"), ReadOnly
)]] AudioStrings : public assets::Asset {
public:
	/// Options of the import window
	struct [[ToastStruct]] ImportSettings {
		/// Put each event in the folders of its FMOD path, otherwise they all go into the destination folder
		[[Reflect, Name("Follow Folder Structure"), Tooltip("Writes the events in the folders of their FMOD path")]]
		bool follow_folder_structure = true;

		/// Write a `.tae` per event
		[[Reflect, Name("Import Events")]]
		bool import_events = true;

		/// Write a `.tbus` per bus
		[[Reflect, Name("Import Buses")]]
		bool import_buses = true;

		/// Write a `.tvca` per VCA
		[[Reflect, Name("Import VCAs")]]
		bool import_vcas = true;

		/// Write a `.taport` per port
		[[Reflect, Name("Import Ports")]]
		bool import_ports = true;

		/// Write a `.tasnap` per snapshot
		[[Reflect, Name("Import Snapshots")]]
		bool import_snapshots = true;
	};

	/**
	 * @brief Wraps the contents of a strings bank
	 * @param data  Contents of the file
	 */
	explicit AudioStrings(std::vector<u8> data) : m_data(std::move(data)) { }

	/**
	 * @brief Returns the asset type name
	 * @return `audio_strings`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "audio_strings";
	}

	/**
	 * @brief Returns the contents of the file
	 * @return The bytes, valid as long as the asset
	 */
	[[nodiscard]]
	auto get() const noexcept -> const std::vector<u8>& {
		return m_data;
	}

	/**
	 * @brief Creates the asset from its file
	 * @param bytes  Contents of the file
	 * @return The asset, never null
	 */
	static auto load(std::vector<u8> bytes) -> std::unique_ptr<AudioStrings>;

	/**
	 * @brief Copies the strings bank and writes one asset per object it names
	 * @param ctx       Source, destination and progress of the import
	 * @param settings  Which kinds to write, and where
	 * @return Failure when the bank can't be read or a file can't be written
	 */
	static auto import(assets::ImportContext& ctx, const ImportSettings& settings) -> assets::ImportResult;

private:
	/// Contents of the file
	std::vector<u8> m_data;
};

}
