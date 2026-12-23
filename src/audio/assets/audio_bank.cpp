/**
 * @file audio_bank.cpp
 * @ingroup api_ext_fmod
 */

#include "audio_bank.hpp"

#include <filesystem>
#include <string>
#include <system_error>

namespace audio {

auto AudioBank::load(std::vector<u8> bytes) -> std::unique_ptr<AudioBank> {
	return std::make_unique<AudioBank>(std::move(bytes));
}

auto AudioBank::import(assets::ImportContext& ctx, const ImportSettings& settings) -> assets::ImportResult {
	return copyBank(ctx, "audio_bank", settings.overwrite);
}

auto copyBank(assets::ImportContext& ctx, std::string_view type, bool overwrite) -> assets::ImportResult {
	ctx.report(0.0F, "Importing bank...");

	std::error_code ec;
	std::filesystem::create_directories(ctx.dest_dir, ec);
	const auto dest = ctx.dest_dir / ctx.source.filename();
	std::filesystem::copy_file(
	    ctx.source,
	    dest,
	    overwrite ? std::filesystem::copy_options::overwrite_existing : std::filesystem::copy_options::skip_existing,
	    ec
	);
	if (ec) {
		return assets::ImportResult::failure("cannot copy " + ctx.source.string() + ": " + ec.message());
	}

	ctx.wrote(dest, std::string(type));
	ctx.report(1.0F, "Done");
	return assets::ImportResult::success();
}

}
