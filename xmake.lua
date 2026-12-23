--[[
 * @file xmake.lua
 * @author Xein
 * @date 12 Dec 2026
]]

set_project("toast-fmod")
set_xmakever("3.0.0")
add_rules("mode.debug", "mode.releasedbg", "mode.release")

includes(path.join(os.getenv("TOAST_SDK"), "xmake"))

-- debug links the fmodL logging libs
local function fmod_lib_dir()
	local flavor = is_mode("debug") and "debug" or "release"
	local arch = is_arch("arm64") and "arm64" or "x86_64"
	return path.join("external", "lib", is_plat("windows") and "windows" or "linux", arch, flavor)
end

local function fmod_names()
	local suffix = is_mode("debug") and "L" or ""
	if is_plat("windows") then
		return { "fmod" .. suffix .. "_vc", "fmodstudio" .. suffix .. "_vc" }
	end
	return { "fmod" .. suffix, "fmodstudio" .. suffix }
end

target("audio", function()
	add_rules("toast.extension")
	add_toast_public_headers("audio/audio_events.hpp")
	add_files("src/**.cpp")

	add_includedirs("external/inc")
	add_linkdirs(fmod_lib_dir())
	add_links(fmod_names())

	if is_plat("windows") then
		add_toast_bin_files(path.join(fmod_lib_dir(), "*.dll"))
	end
end)
