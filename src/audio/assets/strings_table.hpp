/**
 * @file strings_table.hpp
 * @author Xein
 * @date 30 Jun 2026
 * @brief Sorting the contents of a strings bank and writing them as asset files, without needing FMOD
 * @ingroup api_ext_fmod
 */

#pragma once

#include <string>
#include <toast/assets/asset_type.hpp>
#include <vector>

namespace audio {

/// One line of a strings bank
struct StringsEntry {
	/// GUID in braces, lowercase
	std::string guid;
	/// FMOD path with its prefix
	std::string path;
};

/// Everything a strings bank names, split by kind
struct StringsTable {
	/// Paths starting with `event:/`
	std::vector<StringsEntry> events;
	/// Paths starting with `bus:/`
	std::vector<StringsEntry> buses;
	/// Paths starting with `vca:/`
	std::vector<StringsEntry> vcas;
	/// Paths starting with `port:/`
	std::vector<StringsEntry> ports;
	/// Paths starting with `snapshot:/`
	std::vector<StringsEntry> snapshots;
};

/// What writeStringsTable() writes, filled from AudioStrings::ImportSettings
struct StringsWriteOptions {
	/// Put events in the folders of their path
	bool follow_folder_structure = true;
	/// Write the events
	bool events = true;
	/// Write the buses
	bool buses = true;
	/// Write the VCAs
	bool vcas = true;
	/// Write the ports
	bool ports = true;
	/// Write the snapshots
	bool snapshots = true;
};

/**
 * @brief Adds an entry to the list its prefix belongs to
 * @param table  Table to add to
 * @param entry  Entry to add, one with an unknown prefix such as `bank:/` is dropped
 */
void sortEntry(StringsTable& table, StringsEntry entry);

/**
 * @brief Formats a GUID the way FMOD reads it back
 * @param data1  First group
 * @param data2  Second group
 * @param data3  Third group
 * @param data4  Last two groups
 * @return Lowercase hex in braces
 */
[[nodiscard]]
auto formatGuid(u32 data1, u16 data2, u16 data3, const u8 (&data4)[8]) -> std::string;    // NOLINT(modernize-avoid-c-arrays)

/**
 * @brief Writes one TOML file per entry and records it in the import
 *
 * Existing files are overwritten. Only events get folders, so two buses with the same last name end up in one file.
 *
 * @param ctx         Destination, outputs and progress of the import
 * @param table       Entries to write
 * @param options     Which kinds to write, and where
 * @param schema_uid  UID written into the `schema` key
 * @return Failure when a file can't be written, with the earlier ones left in place
 */
[[nodiscard]]
auto writeStringsTable(
    assets::ImportContext& ctx, const StringsTable& table, const StringsWriteOptions& options, const std::string& schema_uid
) -> assets::ImportResult;

}
