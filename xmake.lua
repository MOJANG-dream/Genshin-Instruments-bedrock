add_rules("mode.debug", "mode.release")

add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

option("target_type")
    set_default("server")
    set_showmenu(true)
    set_values("server", "client")
option_end()

add_requires("levilamina", {configs = {target_type = get_config("target_type")}})

add_requires("levibuildscript")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

local modVersion = os.getenv("MOD_VERSION") or "0.1.0"

target("genshin-instruments")
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker")
    if is_plat("windows") then
        add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1")
        -- GetForegroundWindow lives in user32; the game links it but the mod does not inherit it.
        add_syslinks("user32")
        set_exceptions("none")
        add_cxflags("/EHa", "/utf-8", "/W4", "/w44265", "/w44289", "/w44296", "/w45263", "/w44738", "/w45204")
        add_cxflags(
            "/EHs",
            "-Wno-microsoft-cast",
            "-Wno-invalid-offsetof",
            "-Wno-c++2b-extensions",
            "-Wno-microsoft-include",
            "-Wno-overloaded-virtual",
            "-Wno-ignored-qualifiers",
            "-Wno-missing-field-initializers",
            "-Wno-potentially-evaluated-expression",
            "-Wno-pragma-system-header-outside-header",
            {tools = {"clang_cl"}}
        )
        set_toolchains("clang-cl")
    end
    add_packages("levilamina")
    set_version(modVersion)
    set_kind("shared")
    set_languages("c++20")
    set_symbols("debug")
    add_headerfiles("src/**.h")
    add_files("src/**.cpp")
    add_includedirs("src")

-- Ship the resource/behaviour packs next to the built binary.  Only the client
-- needs them: the server side never loads textures or sounds.  The folder names
-- are what LeviLamina scans at start-up, i.e. <mod dir>/resource_packs/<pack>
-- and <mod dir>/behavior_packs/<pack> -- no code has to register them.
if is_config("target_type", "client") then
    after_build(function(target)
        local root = path.join(os.projectdir(), "data", "packs")
        if not os.isdir(root) then
            return
        end
        local outputdir = path.join(os.projectdir(), "bin", target:name())
        os.cp(path.join(root, "RP", "genshin_instruments"), path.join(outputdir, "resource_packs", "genshin_instruments"))
        os.cp(path.join(root, "BP", "genshin_instruments"), path.join(outputdir, "behavior_packs", "genshin_instruments"))
    end)
end
