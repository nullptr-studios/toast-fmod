/**
 * @file audio_strings.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_strings.hpp"

#include "audio_bank.hpp"
#include "strings_table.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fmod/fmod_errors.h>
#include <fmod/fmod_studio.h>
#include <optional>
#include <string>
#include <toast/assets/assets.hpp>
#include <toast/log.hpp>

namespace audio {

namespace _detail {

/// UID of the audio schema, used when its URI can't be resolved
constexpr std::string_view k_legacy_schema_uid = "EsFCxxgiok0";
/// Where the schema of the written files lives
constexpr std::string_view k_schema_uri = "core://FMOD/schemas/audio.schema.json";

/**
 * @brief Lists every path and GUID in a strings bank
 *
 * It starts a second, silent FMOD system just for this and releases it at the end, so it works whether or not the game
 * is playing anything.
 *
 * @param file   Strings bank to read
 * @param table  Receives the entries, sorted by path within each kind
 * @return Failure when FMOD can't start or can't read the file
 */
auto readTable(const std::filesystem::path& file, StringsTable& table) -> assets::ImportResult {
	FMOD_STUDIO_SYSTEM* system = nullptr;
	FMOD_RESULT result = FMOD_Studio_System_Create(&system, FMOD_VERSION);
	if (result != FMOD_OK) {
		return assets::ImportResult::failure(
		    std::string("could not create an FMOD system to read the bank: ") + FMOD_ErrorString(result)
		);
	}

	FMOD_SYSTEM* core = nullptr;
	FMOD_Studio_System_GetCoreSystem(system, &core);
	FMOD_System_SetOutput(core, FMOD_OUTPUTTYPE_NOSOUND);

	result = FMOD_Studio_System_Initialize(system, 1, FMOD_STUDIO_INIT_NORMAL, FMOD_INIT_NORMAL, nullptr);
	if (result != FMOD_OK) {
		FMOD_Studio_System_Release(system);
		return assets::ImportResult::failure(
		    std::string("could not initialize an FMOD system to read the bank: ") + FMOD_ErrorString(result)
		);
	}

	// blocks until loaded unless FMOD_STUDIO_LOAD_BANK_NONBLOCKING
	FMOD_STUDIO_BANK* bank = nullptr;
	result = FMOD_Studio_System_LoadBankFile(system, file.string().c_str(), FMOD_STUDIO_LOAD_BANK_NORMAL, &bank);
	if (result != FMOD_OK || bank == nullptr) {
		FMOD_Studio_System_Release(system);
		return assets::ImportResult::failure("FMOD could not read " + file.string() + ": " + FMOD_ErrorString(result));
	}

	i32 string_count = 0;
	FMOD_Studio_Bank_GetStringCount(bank, &string_count);

	std::vector<char> path_buffer(256);
	for (i32 i = 0; i < string_count; ++i) {
		FMOD_GUID guid {};
		i32 retrieved = 0;
		result = FMOD_Studio_Bank_GetStringInfo(bank, i, &guid, path_buffer.data(), static_cast<i32>(path_buffer.size()), &retrieved);
		if (result == FMOD_ERR_TRUNCATED) {
			// long path so retrieved is the size it needs
			path_buffer.resize(static_cast<usize>(retrieved));
			result =
			    FMOD_Studio_Bank_GetStringInfo(bank, i, &guid, path_buffer.data(), static_cast<i32>(path_buffer.size()), &retrieved);
		}
		if (result != FMOD_OK) {
			continue;
		}

		const u8 data4[8] = {
		  // NOLINT(modernize-avoid-c-arrays)
		  static_cast<u8>(guid.Data4[0]),
		  static_cast<u8>(guid.Data4[1]),
		  static_cast<u8>(guid.Data4[2]),
		  static_cast<u8>(guid.Data4[3]),
		  static_cast<u8>(guid.Data4[4]),
		  static_cast<u8>(guid.Data4[5]),
		  static_cast<u8>(guid.Data4[6]),
		  static_cast<u8>(guid.Data4[7]),
		};
		sortEntry(
		    table,
		    {formatGuid(guid.Data1, static_cast<u16>(guid.Data2), static_cast<u16>(guid.Data3), data4),
				 std::string(path_buffer.data())}
		);
	}

	// releasing the throwaway system unloads its bank
	FMOD_Studio_System_Release(system);

	const auto by_path = [](const StringsEntry& a, const StringsEntry& b) { return a.path < b.path; };
	std::ranges::sort(table.events, by_path);
	std::ranges::sort(table.buses, by_path);
	std::ranges::sort(table.vcas, by_path);
	std::ranges::sort(table.ports, by_path);
	std::ranges::sort(table.snapshots, by_path);
	return assets::ImportResult::success();
}

}

using namespace _detail;

auto AudioStrings::load(std::vector<u8> bytes) -> std::unique_ptr<AudioStrings> {
	return std::make_unique<AudioStrings>(std::move(bytes));
}

auto AudioStrings::import(assets::ImportContext& ctx, const ImportSettings& settings) -> assets::ImportResult {
	ctx.report(0.0F, "Reading the strings bank...");

	StringsTable table;
	if (auto read = readTable(ctx.source, table); !read.ok) {
		return read;
	}

	ctx.report(0.1F, "Importing strings bank...");
	if (auto copied = copyBank(ctx, "audio_strings"); !copied.ok) {
		return copied;
	}

	std::string schema = std::string(k_legacy_schema_uid);
	if (const auto uid = assets::resolveURI(k_schema_uri)) {
		schema = uid->get();
	}

	const StringsWriteOptions options {
	  .follow_folder_structure = settings.follow_folder_structure,
	  .events = settings.import_events,
	  .buses = settings.import_buses,
	  .vcas = settings.import_vcas,
	  .ports = settings.import_ports,
	  .snapshots = settings.import_snapshots,
	};
	return writeStringsTable(ctx, table, options, schema);
}

}
