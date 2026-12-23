/**
 * @file audio_bank.hpp
 * @author Xein
 * @date 29 Jun 2026
 * @brief AudioBank, a `.bank` file built by FMOD Studio
 * @ingroup api_ext_fmod
 */

#pragma once

#include <memory>
#include <string_view>
#include <toast/assets/asset_type.hpp>
#include <vector>

namespace audio {

/**
 * @brief The bytes of a bank, for an AudioContext to load into FMOD
 *
 * Importing one copies the file as it is.
 */
class [[ToastAsset(
    Type("audio_bank"), Extension(".bank"), Sources(".bank"), Name("Audio Bank"), Icon("audio-waveform"), Color("Beige"),
    Chip("BANK"), Category("Audio"), ReadOnly
)]] AudioBank : public assets::Asset {
public:
	/// Options of the import window
	struct [[ToastStruct]] ImportSettings {
		/// Replace the bank if it was already imported, otherwise keep the old file
		[[Reflect, Name("Overwrite"), Tooltip("Replaces the bank when it was already imported")]]
		bool overwrite = true;
	};

	/**
	 * @brief Wraps the contents of a bank
	 * @param data  Contents of the file
	 */
	explicit AudioBank(std::vector<u8> data) : m_data(std::move(data)) { }

	/**
	 * @brief Returns the asset type name
	 * @return `audio_bank`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "audio_bank";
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
	static auto load(std::vector<u8> bytes) -> std::unique_ptr<AudioBank>;

	/**
	 * @brief Copies the bank into the project
	 * @param ctx       Source, destination and progress of the import
	 * @param settings  Options from the import window
	 * @return Failure when the file can't be copied
	 */
	static auto import(assets::ImportContext& ctx, const ImportSettings& settings) -> assets::ImportResult;

private:
	/// Contents of the file
	std::vector<u8> m_data;
};

/**
 * @brief Copies the source of an import to its destination and records it, shared with AudioStrings
 * @param ctx        Source, destination and progress of the import
 * @param type       Asset type the copy is recorded as
 * @param overwrite  Replace a file that's already there, otherwise keep it
 * @return Failure when the file can't be copied
 */
auto copyBank(assets::ImportContext& ctx, std::string_view type, bool overwrite = true) -> assets::ImportResult;

}
