/**
 * @file strings_table.cpp
 * @ingroup api_ext_fmod
 */

#include "strings_table.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>

namespace audio {

namespace _detail {

/// How one kind of FMOD object is written
struct Kind {
	/// Objects of this kind
	const std::vector<StringsEntry>* entries;
	/// Whether the user wants them
	bool enabled;
	/// Value of the `type` key
	std::string_view type;
	/// Extension of the file
	std::string_view extension;
	/// Asset type the file is recorded as
	std::string_view asset;
	/// What the FMOD path starts with
	std::string_view prefix;
};

/**
 * @brief Makes a name safe to use as a file name on Windows
 * @param name  Part of an FMOD path
 * @return The name with forbidden characters turned into `_`, and `_` in front of an empty name, `.` or `..`
 */
[[nodiscard]]
auto safeName(std::string name) -> std::string {
	for (char& c : name) {
		if (std::string_view {R"(<>:"|?*\/)"}.contains(c) || static_cast<unsigned char>(c) < 32) {
			c = '_';
		}
	}
	if (name.empty() || name == "." || name == "..") {
		name = "_" + name;
	}
	return name;
}

/**
 * @brief Returns what comes after the last slash
 * @param path  FMOD path
 * @return The last part, or the whole path if it has no slash
 */
[[nodiscard]]
auto lastSegment(std::string_view path) -> std::string {
	const usize slash = path.find_last_of('/');
	return std::string(slash == std::string_view::npos ? path : path.substr(slash + 1));
}

}

using namespace _detail;

void sortEntry(StringsTable& table, StringsEntry entry) {
	const std::string_view path = entry.path;
	if (path.starts_with("event:/")) {
		table.events.push_back(std::move(entry));
	} else if (path.starts_with("snapshot:/")) {
		table.snapshots.push_back(std::move(entry));
	} else if (path.starts_with("bus:/")) {
		table.buses.push_back(std::move(entry));
	} else if (path.starts_with("vca:/")) {
		table.vcas.push_back(std::move(entry));
	} else if (path.starts_with("port:/")) {
		table.ports.push_back(std::move(entry));
	}
}

auto formatGuid(u32 data1, u16 data2, u16 data3, const u8 (&data4)[8]) -> std::string {    // NOLINT(modernize-avoid-c-arrays)
	std::array<char, 64> buffer {};
	std::snprintf(
	    buffer.data(),
	    buffer.size(),
	    "{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
	    data1,
	    static_cast<u32>(data2),
	    static_cast<u32>(data3),
	    static_cast<u32>(data4[0]),
	    static_cast<u32>(data4[1]),
	    static_cast<u32>(data4[2]),
	    static_cast<u32>(data4[3]),
	    static_cast<u32>(data4[4]),
	    static_cast<u32>(data4[5]),
	    static_cast<u32>(data4[6]),
	    static_cast<u32>(data4[7])
	);
	return {buffer.data()};
}

auto writeStringsTable(
    assets::ImportContext& ctx, const StringsTable& table, const StringsWriteOptions& options, const std::string& schema_uid
) -> assets::ImportResult {
	const std::array kinds {
	  Kind {   &table.events,    options.events,    "event",    ".tae",    "audio_event",    "event:/"},
	  Kind {     &table.vcas,      options.vcas,      "vca",   ".tvca",      "audio_vca",      "vca:/"},
	  Kind {    &table.buses,     options.buses,      "bus",   ".tbus",      "audio_bus",      "bus:/"},
	  Kind {    &table.ports,     options.ports,     "port", ".taport",     "audio_port",     "port:/"},
	  Kind {&table.snapshots, options.snapshots, "snapshot", ".tasnap", "audio_snapshot", "snapshot:/"},
	};

	usize total = 0;
	for (const auto& kind : kinds) {
		total += kind.enabled ? kind.entries->size() : 0;
	}
	usize done = 0;

	for (const auto& kind : kinds) {
		if (!kind.enabled) {
			continue;
		}
		for (const auto& entry : *kind.entries) {
			if (entry.path.empty()) {
				continue;
			}

			std::string name = lastSegment(entry.path);
			if (entry.path == "bus:/") {
				name = "Master Bus";
			}

			std::filesystem::path out;
			if (kind.type == "event" && options.follow_folder_structure) {
				std::vector<std::string> segments;
				std::string_view rest = std::string_view {entry.path}.substr(kind.prefix.size());
				while (!rest.empty()) {
					const usize slash = rest.find('/');
					segments.push_back(safeName(std::string(rest.substr(0, slash))));
					rest = slash == std::string_view::npos ? std::string_view {} : rest.substr(slash + 1);
				}
				if (segments.empty()) {
					segments.push_back(safeName(name));
				}
				segments.back() += std::string(kind.extension);
				out = ctx.dest_dir;
				for (const auto& segment : segments) {
					out /= segment;
				}
			} else {
				out = ctx.dest_dir / (safeName(name) + std::string(kind.extension));
			}

			std::error_code ec;
			std::filesystem::create_directories(out.parent_path(), ec);

			toml::table file;
			file.insert("schema", schema_uid);
			file.insert("type", std::string(kind.type));
			file.insert("name", name);
			file.insert("path", entry.path);
			file.insert("guid", entry.guid);

			std::ofstream stream(out, std::ios::binary | std::ios::trunc);
			if (!stream) {
				return assets::ImportResult::failure("cannot write " + out.string());
			}
			stream << file << '\n';
			stream.close();

			ctx.wrote(out, std::string(kind.asset));
			ctx.report(static_cast<f32>(++done) / static_cast<f32>(std::max<usize>(total, 1)), entry.path);
		}
	}

	return assets::ImportResult::success();
}

}
