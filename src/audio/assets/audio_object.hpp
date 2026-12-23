/**
 * @file audio_object.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief AudioObject, the base of every asset that names something inside an FMOD project
 * @ingroup api_ext_fmod
 */

#pragma once

#include <string_view>
#include <toast/assets/data.hpp>

namespace audio {

/**
 * @brief An FMOD object's kind, name, path and GUID, read from a TOML file
 *
 * The strings bank importer writes these files, one per object, so don't edit them by hand. All four getters return an
 * empty string when the key is missing.
 */
class AudioObject : public assets::Data {
public:
	/**
	 * @brief Reads the object from its file
	 * @param table   Parsed TOML
	 * @param schema  Schema the file names
	 */
	explicit AudioObject(const toml::table& table, assets::Handle<assets::Schema> schema = {}) : Data(table, std::move(schema)) { }

	/**
	 * @brief Returns what the object is
	 * @return `event`, `bus`, `vca`, `port` or `snapshot`
	 */
	[[nodiscard]]
	auto kind() const -> std::string_view {
		return text("type");
	}

	/**
	 * @brief Returns the last part of the path
	 * @return `Theme` for `event:/Music/Theme`, `Master Bus` for `bus:/`
	 */
	[[nodiscard]]
	auto name() const -> std::string_view {
		return text("name");
	}

	/**
	 * @brief Returns the FMOD path when the strings bank was imported
	 * @return Something like `event:/Music/Theme`
	 */
	[[nodiscard]]
	auto path() const -> std::string_view {
		return text("path");
	}

	/**
	 * @brief Returns the id FMOD finds the object by, which survives a rename in FMOD Studio
	 * @return Something like `{852d338b-9399-4bed-93f7-c8d2978d2969}`
	 */
	[[nodiscard]]
	auto guid() const -> std::string_view {
		return text("guid");
	}

private:
	/**
	 * @brief Reads one string of the file
	 * @param key  Key at the root of the file
	 * @return Its value, valid as long as the asset, or empty
	 */
	[[nodiscard]]
	auto text(std::string_view key) const -> std::string_view {
		return m_root.contains(key) ? m_root[key].as<std::string_view>() : std::string_view {};
	}
};

}
